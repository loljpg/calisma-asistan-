package com.loljpg.calismaasistani;

import android.app.job.JobInfo;
import android.app.job.JobScheduler;
import android.content.ComponentName;
import android.content.Context;
import android.content.SharedPreferences;
import java.io.ByteArrayOutputStream;
import java.io.IOException;
import java.io.InputStream;
import java.io.OutputStream;
import java.net.HttpURLConnection;
import java.net.URL;
import java.net.URLEncoder;
import java.nio.charset.StandardCharsets;
import java.util.ArrayList;
import java.util.Iterator;
import java.util.List;
import org.json.JSONArray;
import org.json.JSONException;
import org.json.JSONObject;

/**
 * Takvim ile kart arasındaki köprü: device/plan → takvim, takvimin 7 günü → device/ajanda.
 * Uygulama açıkken hemen, kapalıyken JobScheduler ile en sık 15 dakikada bir çalışır. Günlüğe hiçbir şey yazmaz.
 */
final class Esitle {
    private static final int IS = 4107;
    private static final Object KILIT = new Object();
    private static String jeton = "";
    private static long jetonSon = 0;

    /** Oturum düştü ya da kurallar izin vermedi: beklemek düzeltmez. */
    static final class Izinsiz extends IOException {
        Izinsiz(String s) {
            super(s);
        }
    }

    private Esitle() {}

    static SharedPreferences ayar(Context c) {
        return c.getSharedPreferences("daxen", Context.MODE_PRIVATE);
    }

    static boolean acik(Context c) {
        return ayar(c).getBoolean("acik", false);
    }

    static void kimlik(Context c, String db, String anahtar, String yenileme, String uid) {
        synchronized (KILIT) {
            SharedPreferences a = ayar(c);
            if (!uid.equals(a.getString("uid", ""))) a.edit().remove("kayit").remove("ajanda").apply();  // başka hesap
            a.edit().putString("db", db).putString("anahtar", anahtar).putString("yenileme", yenileme).putString("uid", uid).apply();
            jeton = "";
        }
    }

    static void ac(Context c) {
        ayar(c).edit().putBoolean("acik", true).remove("ajanda").apply();
        kur(c);
    }

    static void kur(Context c) {
        JobScheduler js = c.getSystemService(JobScheduler.class);
        if (js == null || js.getPendingJob(IS) != null) return;
        js.schedule(new JobInfo.Builder(IS, new ComponentName(c, EsitleIsi.class))
            .setPeriodic(15 * 60000L)
            .setRequiredNetworkType(JobInfo.NETWORK_TYPE_ANY)
            .setPersisted(true)
            .build());
    }

    /** Kapatır: kartın ajandası buluttan silinir, takvimdeki etkinliklere dokunulmaz. */
    static void kapat(Context c) {
        JobScheduler js = c.getSystemService(JobScheduler.class);
        if (js != null) js.cancel(IS);
        synchronized (KILIT) {
            SharedPreferences a = ayar(c);
            if (a.getBoolean("acik", false)) {
                try {
                    istek(c, "PUT", "device/ajanda", "null");
                } catch (IOException | JSONException e) {
                    // çevrimdışı: kart eski 7 günü gösterir, günler geçtikçe boşalır
                }
            }
            a.edit().putBoolean("acik", false).remove("ajanda").remove("yenileme").remove("anahtar").remove("hata").apply();  // eşleme kalır
            jeton = "";
        }
    }

    /** Bir tur; sonucu ayarlara ("son", "sayi", "hata") yazar. */
    static void calis(Context c) {
        synchronized (KILIT) {
            SharedPreferences a = ayar(c);
            if (!a.getBoolean("acik", false)) return;
            String hata = "";
            try {
                if (!Takvim.izin(c)) throw new Izinsiz("Takvim izni kapalı");
                tur(c, a);
                a.edit().putLong("son", System.currentTimeMillis()).apply();
            } catch (Izinsiz e) {
                hata = e.getMessage();
            } catch (IOException e) {
                hata = "Buluta bağlanılamadı";
            } catch (JSONException e) {
                hata = "Buluttaki kayıt okunamadı";
            } catch (RuntimeException e) {  // takvim sağlayıcısı (bazı telefonlarda izinli olsa da hata verir)
                hata = "Takvim okunamadı";
            }
            a.edit().putString("hata", hata).apply();
        }
    }

    private static void tur(Context c, SharedPreferences a) throws IOException, JSONException {
        long simdi = System.currentTimeMillis();
        Takvim takvim = new Takvim(c);
        String ham = istek(c, "GET", "device/plan", null);
        List<Esle.Kayit> eski = kayitOku(a.getString("kayit", "[]"));
        List<Esle.Kayit> yeni = Esle.isle(planOku(ham), eski, takvim, simdi);
        a.edit().putString("kayit", kayitYaz(yeni)).commit();  // etkinlik açıldıysa eşlemesi kaybolmasın

        JSONArray p = new JSONArray();
        List<Takvim.Satir> satirlar = takvim.yediGun(simdi);
        for (Esle.Kayit k : yeni) {  // 7 günden uzaktaki karttan eklenenler de geri bildirilir
            Esle.Etkinlik e = takvim.bul(k.etkinlik);
            if (e == null || e.t <= simdi + 7 * Esle.GUN) continue;
            Takvim.Satir s = new Takvim.Satir();
            s.id = k.etkinlik;
            s.t = e.t;
            s.a = e.a;
            s.butunGun = e.butunGun;
            s.tekrarli = e.tekrarli;
            satirlar.add(s);
        }
        int uzak = 0;
        for (Takvim.Satir s : satirlar) if (s.t > simdi + 7 * Esle.GUN) uzak++;
        int yakin = 0;
        for (Takvim.Satir s : satirlar) {
            if (s.t <= simdi + 7 * Esle.GUN && ++yakin > Takvim.EN_COK - uzak) continue;
            JSONObject o = new JSONObject().put("t", s.t).put("a", s.a.isEmpty() ? "Adsız etkinlik" : s.a);
            if (s.butunGun) o.put("g", 1);
            if (!s.tekrarli) for (Esle.Kayit k : yeni) if (k.etkinlik == s.id) o.put("k", k.k);
            p.put(o);
        }
        a.edit().putInt("sayi", p.length()).apply();
        String imza = p.toString();
        if (imza.equals(a.getString("ajanda", ""))) return;
        JSONObject g = new JSONObject().put("p", p).put("at", new JSONObject().put(".sv", "timestamp"));
        istek(c, "PUT", "device/ajanda", g.toString());
        a.edit().putString("ajanda", imza).apply();
    }

    // --- biçimler ---
    static List<Esle.Plan> planOku(String ham) throws JSONException {
        List<Esle.Plan> v = new ArrayList<>();
        if (ham == null || ham.trim().equals("null")) return v;
        JSONObject o = new JSONObject(ham);
        for (Iterator<String> i = o.keys(); i.hasNext(); ) {
            String ad = i.next();
            JSONObject x = o.optJSONObject(ad);
            if (x == null || !ad.matches("k[0-9]{1,5}")) continue;
            v.add(new Esle.Plan(Integer.parseInt(ad.substring(1)), x.optLong("t"), Esle.kisalt(x.optString("a")), x.optInt("s") == 1));
        }
        return v;
    }

    private static List<Esle.Kayit> kayitOku(String s) throws JSONException {
        List<Esle.Kayit> v = new ArrayList<>();
        JSONArray d = new JSONArray(s);
        for (int i = 0; i < d.length(); i++) {
            JSONObject o = d.getJSONObject(i);
            v.add(new Esle.Kayit(o.getInt("k"), o.getLong("t"), o.getString("a"), o.getLong("e")));
        }
        return v;
    }

    private static String kayitYaz(List<Esle.Kayit> v) throws JSONException {
        JSONArray d = new JSONArray();
        for (Esle.Kayit k : v) d.put(new JSONObject().put("k", k.k).put("t", k.t).put("a", k.a).put("e", k.etkinlik));
        return d.toString();
    }

    // --- Firebase (REST, app/www/js/cloud.js ile aynı uçlar) ---
    private static String kimlikJetonu(SharedPreferences a) throws IOException, JSONException {
        if (!jeton.isEmpty() && System.currentTimeMillis() < jetonSon) return jeton;
        String yenileme = a.getString("yenileme", "");
        if (yenileme.isEmpty()) throw new Izinsiz("Buluta giriş yapılmamış");
        String govde = "grant_type=refresh_token&refresh_token=" + URLEncoder.encode(yenileme, "UTF-8");
        String[] r = http("POST", "https://securetoken.googleapis.com/v1/token?key=" + URLEncoder.encode(a.getString("anahtar", ""), "UTF-8"),
            "application/x-www-form-urlencoded", govde);
        if (r[0].equals("400") || r[0].equals("401") || r[0].equals("403")) throw new Izinsiz("Oturum kapanmış, uygulamadan yeniden giriş yap");
        if (!r[0].equals("200")) throw new IOException(r[0]);
        JSONObject o = new JSONObject(r[1]);
        jeton = o.getString("id_token");
        jetonSon = System.currentTimeMillis() + Math.max(60, o.optLong("expires_in", 3600) - 120) * 1000;
        return jeton;
    }

    private static String istek(Context c, String yontem, String yol, String govde) throws IOException, JSONException {
        SharedPreferences a = ayar(c);
        String db = a.getString("db", "");
        if (!db.matches("https://[a-z0-9.-]+\\.(firebasedatabase\\.app|firebaseio\\.com)")) throw new Izinsiz("Veritabanı adresi yok");
        for (int deneme = 0; ; deneme++) {
            String url = db + "/users/" + a.getString("uid", "") + "/" + yol + ".json?auth=" + URLEncoder.encode(kimlikJetonu(a), "UTF-8");
            String[] r = http(yontem, url, "application/json", govde);
            if (r[0].equals("200")) return r[1];
            if (!r[0].equals("401")) throw new IOException(r[0]);
            jeton = "";
            if (deneme > 0) throw new Izinsiz("Bulut erişim izni yok");
        }
    }

    private static String[] http(String yontem, String url, String tur, String govde) throws IOException {
        HttpURLConnection h = (HttpURLConnection) new URL(url).openConnection();
        try {
            h.setConnectTimeout(15000);
            h.setReadTimeout(20000);
            h.setRequestMethod(yontem);
            if (govde != null) {
                h.setDoOutput(true);
                h.setRequestProperty("Content-Type", tur);
                try (OutputStream o = h.getOutputStream()) {
                    o.write(govde.getBytes(StandardCharsets.UTF_8));
                }
            }
            int kod = h.getResponseCode();
            ByteArrayOutputStream b = new ByteArrayOutputStream();
            try (InputStream i = kod < 400 ? h.getInputStream() : h.getErrorStream()) {
                byte[] t = new byte[4096];
                for (int n; i != null && (n = i.read(t)) > 0 && b.size() < 200000; ) b.write(t, 0, n);
            }
            return new String[] {String.valueOf(kod), new String(b.toByteArray(), StandardCharsets.UTF_8)};
        } finally {
            h.disconnect();
        }
    }
}
