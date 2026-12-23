package tr.daxen.muzik;

import android.content.Context;

import org.json.JSONArray;
import org.json.JSONException;
import org.json.JSONObject;

import java.io.File;
import java.io.IOException;
import java.nio.charset.StandardCharsets;
import java.nio.file.Files;

/** Zamanlı sözler: LRCLIB (lrclib.net, açık söz arşivi). Bulunanlar telefonda saklanır. */
final class Lyrics {
    private final File dir;

    Lyrics(Context c) {
        dir = new File(c.getCacheDir(), "soz");
        dir.mkdirs();
    }

    /** null: zamanlı söz yok. IOException: sorulamadı (sonra yeniden denenebilir) */
    Names.Lrc find(String title, String artist, long durMs) throws IOException {
        String[] s = Names.split(artist, title);
        Names.Lrc l = find1(s[0], s[1], durMs);
        String t = Names.clean(title);  // "Ad - ek" ayrımı yanlış tuttuysa düz adıyla da aranır
        return l != null || t.equals(s[1]) || artist.isEmpty() ? l : find1(artist, t, durMs);
    }

    private Names.Lrc find1(String a, String t, long durMs) throws IOException {
        if (t.isEmpty()) return null;
        File f = new File(dir, Integer.toHexString((Names.fold(a) + "/" + Names.fold(t) + "/" + durMs / 5000).hashCode()) + ".lrc");
        if (f.exists()) {
            String c = new String(Files.readAllBytes(f.toPath()), StandardCharsets.UTF_8);
            if (!c.isEmpty()) return Names.lrc(c);
            if (System.currentTimeMillis() - f.lastModified() < 7 * 86400000L) return null;  // bir hafta önce yoktu
        }
        String best = null;
        try {
            best = pick(new JSONArray(Net.text("https://lrclib.net/api/search?track_name=" + Net.enc(t) + (a.isEmpty() ? "" : "&artist_name=" + Net.enc(a)))), a, t, durMs);
            if (best == null) best = pick(new JSONArray(Net.text("https://lrclib.net/api/search?q=" + Net.enc((a + " " + t).trim()))), a, t, durMs);
        } catch (JSONException e) {
            throw new IOException("söz yanıtı okunamadı");
        }
        trim();
        Files.write(f.toPath(), (best == null ? "" : best).getBytes(StandardCharsets.UTF_8));
        return best == null ? null : Names.lrc(best);
    }

    /** Ad, sanatçı ve süre en iyi tutan; süresi 7 saniyeden çok ayrılan sözün zamanı da tutmaz */
    static String pick(JSONArray r, String artist, String title, long durMs) {
        String best = null, a = Names.fold(artist), t = Names.fold(title);
        double top = 0;
        for (int i = 0; i < r.length(); i++) {
            JSONObject o = r.optJSONObject(i);
            if (o == null || o.isNull("syncedLyrics")) continue;
            String l = o.optString("syncedLyrics"), ot = Names.fold(Names.clean(o.optString("trackName"))), oa = Names.fold(o.optString("artistName"));
            if (l.length() < 40 || ot.isEmpty()) continue;
            double s = ot.equals(t) ? 40 : ot.contains(t) || t.contains(ot) ? 22 : 0;
            if (s == 0) continue;
            s += a.isEmpty() ? 5 : oa.equals(a) ? 30 : oa.contains(a) || a.contains(oa) ? 22 : 0;
            double d = Math.abs(o.optDouble("duration", 0) - durMs / 1000.0);
            if (durMs > 0 && d > 7) continue;
            s += durMs > 0 ? 30 - 4 * d : 0;
            if (s > top) {
                top = s;
                best = l;
            }
        }
        return top >= 45 ? best : null;
    }

    private void trim() {
        File[] f = dir.listFiles();
        if (f == null || f.length < 800) return;
        java.util.Arrays.sort(f, java.util.Comparator.comparingLong(File::lastModified));
        for (int i = 0; i < f.length - 600; i++) f[i].delete();
    }
}
