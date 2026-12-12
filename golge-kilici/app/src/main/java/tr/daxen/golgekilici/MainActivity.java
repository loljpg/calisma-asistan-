package tr.daxen.golgekilici;

import android.app.Activity;
import android.app.AlertDialog;
import android.content.Context;
import android.content.Intent;
import android.content.SharedPreferences;
import android.content.pm.PackageInfo;
import android.database.Cursor;
import android.net.Uri;
import android.os.Build;
import android.os.Bundle;
import android.provider.OpenableColumns;
import android.text.InputType;
import android.view.View;
import android.view.WindowManager;
import android.widget.EditText;
import android.widget.Toast;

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
    private int lastMusic = -1;
    // Oyuncunun telefonundan seçtiği sesler: fon müziği, şövalye müziği, sandık sesi
    static final String[] SLOTS = {"fon", "sovalye", "sandik"};
    private static final String[] SLOT_NAME = {"Fon müziği", "Şövalye müziği", "Sandık sesi"};
    private static final String[] SLOT_NONE = {"yerleşik ortam sesi", "yok (fon sürer)", "yerleşik"};
    private static final int REQ_PICK = 40;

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
        applyAudio();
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
        lastMusic = -1;
        refreshMusic();
        view.invalidate();
    }

    @Override
    protected void onPause() {
        link.stop();
        sfx.music(Sfx.M_OFF);
        lastMusic = Sfx.M_OFF;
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
        runOnUiThread(this::refreshMusic);
        view.postInvalidate();
    }

    /** Evreye göre müzik: şövalye gelirken ve dövüşürken şövalye müziği, oyun bitince sessizlik, diğer her yerde fon */
    private int musicMode() {
        if (!link.connected) return Sfx.M_BG;
        int ph = link.phase;
        if (ph == Proto.P_OVER) return Sfx.M_OFF;
        boolean boss = (link.flags & Proto.F_BOSS) != 0;
        if (boss && (ph == Proto.P_READY || ph == Proto.P_PLAY || ph == Proto.P_PAUSE)) return Sfx.M_BOSS;
        return Sfx.M_BG;
    }

    @Override
    public void onWhoosh(float speed) {
        int ph = link.phase;
        if (link.connected && (ph == Proto.P_PLAY || ph == Proto.P_TEST || ph == Proto.P_CAL)) sfx.whoosh(speed);
    }

    // ---------------------------------------------------------------- GameView.Host
    @Override
    public void refreshMusic() {
        int m = sfx.sound ? musicMode() : Sfx.M_OFF;
        if (m == lastMusic) return;
        lastMusic = m;
        sfx.music(m);
    }

    private Uri slotUri(int i) {
        String s = getSharedPreferences("ayar", MODE_PRIVATE).getString("m_" + SLOTS[i], null);
        return s != null ? Uri.parse(s) : null;
    }

    String slotName(int i) {
        return getSharedPreferences("ayar", MODE_PRIVATE).getString("mn_" + SLOTS[i], null);
    }

    private void applyAudio() {
        sfx.setTracks(slotUri(0), slotUri(1));
        sfx.setChest(slotUri(2));
        lastMusic = -1;
        refreshMusic();
    }

    @Override
    public String musicName() {
        String n = slotName(0);
        return n != null ? n : null;
    }

    @Override
    public void musicMenu() {
        String[] items = new String[SLOTS.length];
        for (int i = 0; i < SLOTS.length; i++) {
            String n = slotName(i);
            items[i] = SLOT_NAME[i] + ": " + (n != null ? n : SLOT_NONE[i]);
        }
        new AlertDialog.Builder(this)
                .setTitle("Müzik ve sesler")
                .setItems(items, (d, which) -> slotMenu(which))
                .setNegativeButton("Kapat", null)
                .show();
    }

    private void slotMenu(int i) {
        if (slotUri(i) == null) {
            pick(i);
            return;
        }
        new AlertDialog.Builder(this)
                .setTitle(SLOT_NAME[i])
                .setItems(new String[] {"Başka dosya seç", "Kaldır (" + SLOT_NONE[i] + ")"}, (d, w) -> {
                    if (w == 0) pick(i);
                    else setSlot(i, null, null);
                })
                .show();
    }

    private void pick(int i) {
        Intent it = new Intent(Intent.ACTION_OPEN_DOCUMENT);
        it.addCategory(Intent.CATEGORY_OPENABLE);
        it.setType("audio/*");
        it.putExtra(Intent.EXTRA_MIME_TYPES, new String[] {"audio/*", "application/ogg"});
        try {
            startActivityForResult(it, REQ_PICK + i);
        } catch (Exception e) {
            Toast.makeText(this, "Dosya seçici açılamadı", Toast.LENGTH_SHORT).show();
        }
    }

    @Override
    protected void onActivityResult(int req, int res, Intent data) {
        super.onActivityResult(req, res, data);
        int i = req - REQ_PICK;
        if (i < 0 || i >= SLOTS.length || res != RESULT_OK || data == null || data.getData() == null) return;
        Uri u = data.getData();
        try {  // izin kalıcı olsun: uygulama yeniden açılınca da çalsın
            getContentResolver().takePersistableUriPermission(u, Intent.FLAG_GRANT_READ_URI_PERMISSION);
        } catch (Exception ignored) {
        }
        String name = null;
        try (Cursor c = getContentResolver().query(u, new String[] {OpenableColumns.DISPLAY_NAME}, null, null, null)) {
            if (c != null && c.moveToFirst()) name = c.getString(0);
        } catch (Exception ignored) {
        }
        if (name == null) name = u.getLastPathSegment();
        setSlot(i, u, name);
        Toast.makeText(this, SLOT_NAME[i] + ": " + name, Toast.LENGTH_SHORT).show();
        if (i == 2) view.postDelayed(sfx::chest, 450);  // seçilen sandık sesini duyur (yüklenmesi bir an sürer)
    }

    private void setSlot(int i, Uri u, String name) {
        SharedPreferences.Editor e = getSharedPreferences("ayar", MODE_PRIVATE).edit();
        if (u == null) {
            Uri old = slotUri(i);
            if (old != null) try {
                getContentResolver().releasePersistableUriPermission(old, Intent.FLAG_GRANT_READ_URI_PERMISSION);
            } catch (Exception ignored) {
            }
            e.remove("m_" + SLOTS[i]).remove("mn_" + SLOTS[i]);
        } else {
            e.putString("m_" + SLOTS[i], u.toString()).putString("mn_" + SLOTS[i], name);
        }
        e.commit();
        applyAudio();
        view.invalidate();
    }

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
