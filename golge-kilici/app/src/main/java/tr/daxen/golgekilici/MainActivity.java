package tr.daxen.golgekilici;

import android.app.Activity;
import android.app.AlertDialog;
import android.content.Context;
import android.content.Intent;
import android.content.SharedPreferences;
import android.content.pm.PackageInfo;
import android.net.Uri;
import android.os.Build;
import android.os.Bundle;
import android.text.InputType;
import android.view.View;
import android.view.WindowManager;
import android.widget.EditText;

import org.json.JSONArray;
import org.json.JSONObject;

import java.io.InputStream;
import java.net.HttpURLConnection;
import java.net.InetAddress;
import java.net.URL;
import java.util.Scanner;

/**
 * Gölge Kılıcı: telefon kılıçtır. Sensörler CYD'ye akar, CYD'nin olayları burada sese ve titreşime döner.
 * Uygulama ön plandayken çalışır; arka plana geçince sensörler ve bağlantı durur (CYD oyunu duraklatır).
 */
public final class MainActivity extends Activity implements Link.Listener, GameView.Host {
    private static final String REPO = "loljpg/calisma-asistan-";
    private Link link;
    private Sfx sfx;
    private GameView view;
    private volatile String updText, updUrl;
    private int lastPhase = -1;

    static int versionCode(Context c) {
        try {
            PackageInfo pi = c.getPackageManager().getPackageInfo(c.getPackageName(), 0);
            if (Build.VERSION.SDK_INT >= 28) return (int) pi.getLongVersionCode();
            return legacyCode(pi);
        } catch (Exception e) {
            return 1;
        }
    }

    @SuppressWarnings("deprecation")
    private static int legacyCode(PackageInfo pi) {
        return pi.versionCode;
    }

    static void savePrefs(Context c, Sfx s) {
        c.getSharedPreferences("ayar", MODE_PRIVATE).edit().putBoolean("ses", s.sound).putBoolean("titresim", s.vibrate)
                .apply();
    }

    @Override
    protected void onCreate(Bundle b) {
        super.onCreate(b);
        getWindow().addFlags(WindowManager.LayoutParams.FLAG_KEEP_SCREEN_ON);
        sfx = new Sfx(this);
        SharedPreferences sp = getSharedPreferences("ayar", MODE_PRIVATE);
        sfx.sound = sp.getBoolean("ses", true);
        sfx.vibrate = sp.getBoolean("titresim", true);
        link = new Link(this, this);
        String ip = sp.getString("ip", null);
        if (ip != null) setManualIp(ip, false);
        view = new GameView(this, this);
        setContentView(view);
        checkUpdate();
    }

    @SuppressWarnings("deprecation")
    private void immersive() {
        view.setSystemUiVisibility(View.SYSTEM_UI_FLAG_IMMERSIVE_STICKY | View.SYSTEM_UI_FLAG_FULLSCREEN
                | View.SYSTEM_UI_FLAG_HIDE_NAVIGATION | View.SYSTEM_UI_FLAG_LAYOUT_STABLE
                | View.SYSTEM_UI_FLAG_LAYOUT_HIDE_NAVIGATION | View.SYSTEM_UI_FLAG_LAYOUT_FULLSCREEN);
    }

    @Override
    protected void onResume() {
        super.onResume();
        immersive();
        link.start();
        sfx.ambient(true);
        view.invalidate();
    }

    @Override
    protected void onPause() {
        link.stop();
        sfx.ambient(false);
        super.onPause();
    }

    @Override
    protected void onDestroy() {
        sfx.release();
        super.onDestroy();
    }

    @Override
    public void onWindowFocusChanged(boolean hasFocus) {
        super.onWindowFocusChanged(hasFocus);
        if (hasFocus) immersive();
    }

    // ---------------------------------------------------------------- Link.Listener (ağ ve sensör görevlerinden)
    @Override
    public void onEvent(int code, int val) {
        sfx.event(code, val);
    }

    @Override
    public void onState() {
        int ph = link.phase;
        if (ph != lastPhase) {
            lastPhase = ph;
            // kalibrasyon ve kartlarda ortam sesi kısılmaz; yalnız oyun bitince susar
            final boolean on = ph != Proto.P_OVER;
            runOnUiThread(() -> sfx.ambient(on));
        }
        view.postInvalidate();
    }

    @Override
    public void onWhoosh(float speed) {
        int ph = link.phase;
        if (link.connected && (ph == Proto.P_PLAY || ph == Proto.P_TEST || ph == Proto.P_CAL)) sfx.whoosh(speed);
    }

    // ---------------------------------------------------------------- GameView.Host
    @Override
    public Link link() {
        return link;
    }

    @Override
    public Sfx sfx() {
        return sfx;
    }

    @Override
    public void askIp() {
        EditText et = new EditText(this);
        et.setInputType(InputType.TYPE_CLASS_TEXT | InputType.TYPE_TEXT_VARIATION_URI);
        et.setHint("192.168.1.23");
        String old = getSharedPreferences("ayar", MODE_PRIVATE).getString("ip", "");
        et.setText(old);
        new AlertDialog.Builder(this)
                .setTitle("CYD'nin adresi")
                .setMessage("CYD'de Gölge Kılıcı menüsünde yazan IP adresi")
                .setView(et)
                .setPositiveButton("Bağlan", (d, w) -> setManualIp(et.getText().toString().trim(), true))
                .setNegativeButton("Vazgeç", null)
                .show();
    }

    private void setManualIp(String ip, boolean save) {
        if (ip.isEmpty()) return;
        new Thread(() -> {
            try {
                InetAddress a = InetAddress.getByName(ip);
                link.setManual(a);
                if (save) getSharedPreferences("ayar", MODE_PRIVATE).edit().putString("ip", ip).apply();
            } catch (Exception ignored) {
            }
        }).start();
    }

    @Override
    public void openUpdate() {
        if (updUrl == null) return;
        try {
            startActivity(new Intent(Intent.ACTION_VIEW, Uri.parse(updUrl)));
        } catch (Exception ignored) {
        }
    }

    @Override
    public String updateText() {
        return updText;
    }

    /** GitHub'da daha yeni bir kilic-vN sürümü varsa üstte bir şerit çıkar (dokununca indirme sayfası). */
    private void checkUpdate() {
        final int mine = versionCode(this);
        new Thread(() -> {
            HttpURLConnection c = null;
            try {
                c = (HttpURLConnection) new URL("https://api.github.com/repos/" + REPO + "/releases?per_page=30").openConnection();
                c.setRequestProperty("Accept", "application/vnd.github+json");
                c.setConnectTimeout(6000);
                c.setReadTimeout(8000);
                if (c.getResponseCode() != 200) return;
                InputStream in = c.getInputStream();
                Scanner sc = new Scanner(in, "UTF-8").useDelimiter("\\A");
                String body = sc.hasNext() ? sc.next() : "";
                JSONArray arr = new JSONArray(body);
                int best = 0;
                String url = null;
                for (int i = 0; i < arr.length(); i++) {
                    JSONObject r = arr.getJSONObject(i);
                    String tag = r.optString("tag_name", "");
                    if (!tag.startsWith("kilic-v")) continue;
                    int n;
                    try {
                        n = Integer.parseInt(tag.substring(7));
                    } catch (NumberFormatException e) {
                        continue;
                    }
                    if (n > best) {
                        best = n;
                        url = r.optString("html_url", null);
                        JSONArray as = r.optJSONArray("assets");
                        if (as != null)
                            for (int k = 0; k < as.length(); k++) {
                                JSONObject a = as.getJSONObject(k);
                                if (a.optString("name", "").endsWith(".apk")) url = a.optString("browser_download_url", url);
                            }
                    }
                }
                if (best > mine && url != null) {
                    updUrl = url;
                    updText = "Yeni sürüm var (1." + best + "): indirmek için dokun";
                    view.postInvalidate();
                }
            } catch (Exception ignored) {
            } finally {
                if (c != null) c.disconnect();
            }
        }).start();
    }
}
