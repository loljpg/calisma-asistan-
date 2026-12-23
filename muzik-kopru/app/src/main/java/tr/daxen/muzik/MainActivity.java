package tr.daxen.muzik;

import android.annotation.SuppressLint;
import android.app.Activity;
import android.app.AlertDialog;
import android.content.ComponentName;
import android.content.Context;
import android.content.Intent;
import android.content.SharedPreferences;
import android.content.pm.PackageManager;
import android.content.pm.ResolveInfo;
import android.graphics.Typeface;
import android.graphics.drawable.GradientDrawable;
import android.media.projection.MediaProjectionConfig;
import android.media.projection.MediaProjectionManager;
import android.net.Uri;
import android.os.Build;
import android.os.Bundle;
import android.os.Handler;
import android.os.Looper;
import android.os.PowerManager;
import android.provider.MediaStore;
import android.provider.Settings;
import android.view.Gravity;
import android.view.View;
import android.view.ViewGroup;
import android.widget.LinearLayout;
import android.widget.ScrollView;
import android.widget.Switch;
import android.widget.TextView;

import java.util.ArrayList;
import java.util.LinkedHashSet;
import java.util.List;
import java.util.Set;

/** Tek ekran: durum, Başlat, izinler, müzik uygulaması, tanı */
public final class MainActivity extends Activity {
    private static final int BG = 0xFF0A0D11, SURF = 0xFF151A20, LINE = 0xFF20262E, TEXT = 0xFFC5C9CE, TEXT2 = 0xFF858B91, ACC = 0xFF7892A5, OK = 0xFF78B082, WARN = 0xFFC8963C;
    private static final int REQ_PERM = 1, REQ_SHARE = 2, REQ_FILES = 3;

    private SharedPreferences prefs;
    private TextView state, detail, main, share, app, diag, diagHead;
    private final List<Runnable> rows = new ArrayList<>();
    private final Handler h = new Handler(Looper.getMainLooper());
    private boolean diagOpen;

    /** Aramayı karşılayan ya da medya oturumu sunan kurulu uygulamalar */
    static List<String> players(Context c) {
        PackageManager pm = c.getPackageManager();
        Set<String> r = new LinkedHashSet<>();
        for (ResolveInfo i : pm.queryIntentActivities(new Intent(MediaStore.INTENT_ACTION_MEDIA_PLAY_FROM_SEARCH), 0)) r.add(i.activityInfo.packageName);
        for (ResolveInfo i : pm.queryIntentServices(new Intent("android.media.browse.MediaBrowserService"), 0)) r.add(i.serviceInfo.packageName);
        r.remove(c.getPackageName());
        return new ArrayList<>(r);
    }

    private int dp(float v) {
        return (int) (v * getResources().getDisplayMetrics().density + 0.5f);
    }

    private GradientDrawable box(int color, int r) {
        GradientDrawable g = new GradientDrawable();
        g.setColor(color);
        g.setCornerRadius(dp(r));
        return g;
    }

    private TextView text(String s, int sp, int color) {
        TextView t = new TextView(this);
        t.setText(s);
        t.setTextSize(sp);
        t.setTextColor(color);
        return t;
    }

    private TextView button(String s, int color, View.OnClickListener l) {
        TextView t = text(s, 15, TEXT);
        t.setGravity(Gravity.CENTER);
        t.setMinHeight(dp(48));
        t.setPadding(dp(14), dp(8), dp(14), dp(8));
        t.setBackground(box(color, 8));
        t.setOnClickListener(l);
        return t;
    }

    private static LinearLayout.LayoutParams wide(int top) {
        LinearLayout.LayoutParams p = new LinearLayout.LayoutParams(ViewGroup.LayoutParams.MATCH_PARENT, ViewGroup.LayoutParams.WRAP_CONTENT);
        p.topMargin = top;
        return p;
    }

    private LinearLayout card(LinearLayout to) {
        LinearLayout l = new LinearLayout(this);
        l.setOrientation(LinearLayout.VERTICAL);
        l.setBackground(box(SURF, 12));
        l.setPadding(dp(16), dp(14), dp(16), dp(14));
        to.addView(l, wide(dp(12)));
        return l;
    }

    private interface Check {
        boolean ok();
    }

    /** İzin satırı: ad, açıklama, durum. Dokununca açılır */
    private void row(LinearLayout to, String name, String why, boolean must, Check ok, Runnable go) {
        LinearLayout l = new LinearLayout(this);
        l.setGravity(Gravity.CENTER_VERTICAL);
        l.setMinimumHeight(dp(56));
        l.setPadding(0, dp(6), 0, dp(6));
        LinearLayout t = new LinearLayout(this);
        t.setOrientation(LinearLayout.VERTICAL);
        t.addView(text(name, 15, TEXT));
        t.addView(text(why, 13, TEXT2));
        l.addView(t, new LinearLayout.LayoutParams(0, ViewGroup.LayoutParams.WRAP_CONTENT, 1));
        TextView st = text("", 13, TEXT2);
        st.setPadding(dp(12), 0, 0, 0);
        l.addView(st);
        l.setOnClickListener(v -> go.run());
        to.addView(l);
        rows.add(() -> {
            boolean o = ok.ok();
            st.setText(o ? "Verildi" : must ? "Gerekli" : "İsteğe bağlı");
            st.setTextColor(o ? OK : must ? WARN : TEXT2);
        });
    }

    private boolean has(String p) {
        return checkSelfPermission(p) == PackageManager.PERMISSION_GRANTED;
    }

    private void open(Intent... tries) {
        for (Intent i : tries)
            try {
                startActivity(i);
                return;
            } catch (RuntimeException ignored) {
            }
    }

    @SuppressLint("BatteryLife")
    @Override
    protected void onCreate(Bundle b) {
        super.onCreate(b);
        prefs = Engine.prefs(this);
        Uri me = Uri.parse("package:" + getPackageName());
        LinearLayout root = new LinearLayout(this);
        root.setOrientation(LinearLayout.VERTICAL);
        root.setPadding(dp(16), dp(20), dp(16), dp(32));
        TextView head = text("Müzik Köprüsü", 22, TEXT);
        head.setTypeface(Typeface.DEFAULT_BOLD);
        root.addView(head);
        root.addView(text("Telefonda çalan müzik Wi-Fi'den karta gider, kart kulaklığa çalar.", 14, TEXT2), wide(dp(4)));

        LinearLayout c = card(root);
        state = text("", 18, TEXT);
        detail = text("", 14, TEXT2);
        c.addView(state);
        c.addView(detail, wide(dp(2)));
        main = button("", LINE, v -> {
            if (Engine.now != null) KopruService.stop(this);
            else begin();
        });
        c.addView(main, wide(dp(14)));
        share = button("Ses paylaşımını yeniden aç", LINE, v -> askShare());
        c.addView(share, wide(dp(8)));

        c = card(root);
        c.addView(text("İzinler", 13, ACC));
        row(c, "Ses", "Müzik uygulamasının sesini almak için. Mikrofon dinlenmez.", true, () -> has("android.permission.RECORD_AUDIO"),
                () -> requestPermissions(new String[]{"android.permission.RECORD_AUDIO"}, REQ_FILES));
        row(c, "Bildirim erişimi", "Şarkının adını okumak ve karttan şarkı açmak için. Bildirimlerin okunmaz.", true, () -> Sessions.allowed(this), () ->
                new AlertDialog.Builder(this).setTitle("Bildirim erişimi")
                        .setMessage("Açılan sayfada Müzik Köprüsü'nü seçip izin ver.\n\nAnahtar soluksa ya da “kısıtlı ayar” uyarısı çıkarsa: önce “Uygulama bilgisi”ne gir, sağ üstteki üç noktadan “Kısıtlanmış ayarlara izin ver”i seç, sonra buraya dön.")
                        .setPositiveButton("İzin sayfası", (d, w) -> {
                            Intent one = new Intent("android.settings.NOTIFICATION_LISTENER_DETAIL_SETTINGS")
                                    .putExtra("android.provider.extra.NOTIFICATION_LISTENER_COMPONENT_NAME", new ComponentName(this, NotifAccess.class).flattenToString());
                            open(one, new Intent(Settings.ACTION_NOTIFICATION_LISTENER_SETTINGS));
                        })
                        .setNeutralButton("Uygulama bilgisi", (d, w) -> open(new Intent(Settings.ACTION_APPLICATION_DETAILS_SETTINGS, me)))
                        .setNegativeButton("Vazgeç", null).show());
        row(c, "Pil kısıtlaması olmasın", "Ekran kapalıyken ses kesilmesin.", true, () -> getSystemService(PowerManager.class).isIgnoringBatteryOptimizations(getPackageName()),
                () -> open(new Intent(Settings.ACTION_REQUEST_IGNORE_BATTERY_OPTIMIZATIONS, me), new Intent(Settings.ACTION_IGNORE_BATTERY_OPTIMIZATION_SETTINGS)));
        row(c, "Üstte gösterme", "Müzik uygulaması kapalıyken de karttan şarkı açabilmek için.", false, () -> Settings.canDrawOverlays(this),
                () -> open(new Intent(Settings.ACTION_MANAGE_OVERLAY_PERMISSION, me)));
        row(c, "Telefondaki müzikler", "Telefona inmiş şarkıları karttan seçmek için.", false, () -> Finder.allowed(this),
                () -> requestPermissions(new String[]{Build.VERSION.SDK_INT >= 33 ? "android.permission.READ_MEDIA_AUDIO" : "android.permission.READ_EXTERNAL_STORAGE"}, REQ_FILES));

        c = card(root);
        c.addView(text("Müzik", 13, ACC));
        app = text("", 15, TEXT);
        app.setMinHeight(dp(48));
        app.setGravity(Gravity.CENTER_VERTICAL);
        app.setOnClickListener(v -> pickApp());
        c.addView(app);
        Switch q = new Switch(this);
        q.setText("Kart çalarken telefonun sesini kıs");
        q.setTextSize(15);
        q.setTextColor(TEXT);
        q.setMinHeight(dp(48));
        q.setChecked(prefs.getBoolean("kis", true));
        q.setOnCheckedChangeListener((v, on) -> prefs.edit().putBoolean("kis", on).apply());
        c.addView(q, wide(0));
        c.addView(text("Spotify sesini başka uygulamalara vermiyor, bu yüzden karta gönderilemez. YouTube Music, Deezer gibi uygulamalar ve telefondaki dosyalar için kullan. İnternet radyosu için uygulama gerekmez.", 13, TEXT2), wide(dp(4)));

        c = card(root);
        diagHead = text("Tanı", 13, ACC);
        diagHead.setMinHeight(dp(32));
        diagHead.setGravity(Gravity.CENTER_VERTICAL);
        diagHead.setOnClickListener(v -> {
            diagOpen = !diagOpen;
            refresh();
        });
        c.addView(diagHead, wide(0));
        diag = text("", 12, TEXT2);
        diag.setTypeface(Typeface.MONOSPACE);
        diag.setOnClickListener(v -> {
            Engine e = Engine.now;
            if (e != null) startActivity(Intent.createChooser(new Intent(Intent.ACTION_SEND).setType("text/plain").putExtra(Intent.EXTRA_TEXT, e.report()), "Tanıyı paylaş"));
        });
        c.addView(diag);

        ScrollView s = new ScrollView(this);
        s.setBackgroundColor(BG);
        s.addView(root);
        setContentView(s);
        refresh();
    }

    private void pickApp() {
        List<String> p = players(this);
        String[] n = new String[p.size()];
        for (int i = 0; i < n.length; i++) n[i] = Engine.appName(this, p.get(i)) + (p.get(i).equals("com.spotify.music") ? " (sesi alınamıyor)" : "");
        new AlertDialog.Builder(this).setTitle("Karttan istenen şarkı nerede açılsın?")
                .setSingleChoiceItems(n, p.indexOf(Engine.app(this)), (d, i) -> {
                    prefs.edit().putString("uygulama", p.get(i)).apply();
                    d.dismiss();
                    refresh();
                }).setNegativeButton("Vazgeç", null).show();
    }

    // ---------------------------------------------------------------- başlatma: izinler → ses paylaşımı → servis
    private void begin() {
        List<String> need = new ArrayList<>();
        if (!has("android.permission.RECORD_AUDIO")) need.add("android.permission.RECORD_AUDIO");
        if (Build.VERSION.SDK_INT >= 33 && !has("android.permission.POST_NOTIFICATIONS")) need.add("android.permission.POST_NOTIFICATIONS");
        if (need.isEmpty()) askShare();
        else requestPermissions(need.toArray(new String[0]), REQ_PERM);
    }

    private void askShare() {
        if (!has("android.permission.RECORD_AUDIO")) {
            KopruService.start(this, null);  // yalnız radyo ve dosyalar
            return;
        }
        MediaProjectionManager m = getSystemService(MediaProjectionManager.class);
        startActivityForResult(Build.VERSION.SDK_INT >= 34 ? m.createScreenCaptureIntent(MediaProjectionConfig.createConfigForDefaultDisplay()) : m.createScreenCaptureIntent(), REQ_SHARE);
    }

    @Override
    public void onRequestPermissionsResult(int req, String[] p, int[] r) {
        super.onRequestPermissionsResult(req, p, r);
        if (req == REQ_PERM) askShare();
        else if (r.length > 0 && r[0] != PackageManager.PERMISSION_GRANTED && !shouldShowRequestPermissionRationale(p[0]))  // artık sorulmuyor
            open(new Intent(Settings.ACTION_APPLICATION_DETAILS_SETTINGS, Uri.parse("package:" + getPackageName())));
        refresh();
    }

    @Override
    protected void onActivityResult(int req, int res, Intent data) {
        super.onActivityResult(req, res, data);
        if (req == REQ_SHARE) KopruService.start(this, res == RESULT_OK ? data : null);
    }

    // ---------------------------------------------------------------- ekran
    private void refresh() {
        Engine e = Engine.now;
        String[] s = e == null ? new String[]{"Kapalı", "Başlat'a dokun; ses paylaşımı sorusuna izin ver"} : e.status();
        state.setText(s[0]);
        detail.setText(s[1]);
        main.setText(e == null ? "Başlat" : "Durdur");
        main.setBackground(box(e == null ? 0xFF2C4253 : LINE, 8));
        share.setVisibility(e != null && !e.sharing() ? View.VISIBLE : View.GONE);
        String p = Engine.app(this);
        app.setText(p.isEmpty() ? "Aranabilen müzik uygulaması yok" : "Karttan istenen şarkı: " + Engine.appName(this, p));
        for (Runnable r : rows) r.run();
        diagHead.setText(diagOpen ? "Tanı (paylaşmak için yazıya dokun)" : "Tanı: göster");
        diag.setVisibility(diagOpen ? View.VISIBLE : View.GONE);
        if (diagOpen) diag.setText(e == null ? "Köprü kapalı" : e.report());
    }

    private final Runnable tick = new Runnable() {
        @Override
        public void run() {
            refresh();
            h.postDelayed(this, 700);
        }
    };

    @Override
    protected void onResume() {
        super.onResume();
        h.removeCallbacks(tick);
        h.post(tick);
    }

    @Override
    protected void onPause() {
        super.onPause();
        h.removeCallbacks(tick);
    }
}
