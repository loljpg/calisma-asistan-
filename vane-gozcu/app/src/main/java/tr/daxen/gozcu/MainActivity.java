package tr.daxen.gozcu;

import android.app.Activity;
import android.app.AlertDialog;
import android.content.Context;
import android.content.SharedPreferences;
import android.graphics.Canvas;
import android.graphics.Color;
import android.graphics.Paint;
import android.graphics.Typeface;
import android.graphics.drawable.GradientDrawable;
import android.hardware.Sensor;
import android.hardware.SensorEvent;
import android.hardware.SensorEventListener;
import android.hardware.SensorManager;
import android.os.Bundle;
import android.os.SystemClock;
import android.os.VibrationEffect;
import android.os.Vibrator;
import android.text.InputType;
import android.view.Gravity;
import android.view.View;
import android.view.ViewGroup;
import android.view.WindowManager;
import android.widget.Button;
import android.widget.EditText;
import android.widget.FrameLayout;
import android.widget.HorizontalScrollView;
import android.widget.LinearLayout;
import android.widget.ScrollView;
import android.widget.TextView;
import android.widget.Toast;

import java.io.File;
import java.io.FileInputStream;
import java.io.FileOutputStream;
import java.text.SimpleDateFormat;
import java.util.ArrayList;
import java.util.Date;
import java.util.List;
import java.util.Locale;

/**
 * DAXEN Gözcü: Oda Nöbetçisi ve Ağ Radarı'nı canlı izler, ev haritasını çizer ve karta gönderir.
 * İki sekme: Canlı (nöbetçi, olaylar, cihazlar) ve Harita (çizim, düzeltme, oda öğretme, cihazların odası).
 */
public class MainActivity extends Activity implements Link.Listener, MapView.Listener, SensorEventListener {
    private static final int BG = 0xFF0A0D11, SURF = 0xFF151A20, TEXT = 0xFFC5C9CE, TEXT2 = 0xFF858B91, TEXT3 = 0xFF555B60,
            ACC = 0xFF7892A5, RED = 0xFFD05550, AMBER = 0xFFC8963C, GREEN = 0xFF78B082;

    private Link link;
    private SharedPreferences prefs;
    private TextView status, nbState, nbDetail, nbEvents, devHead, banner, mapHelp, calInfo;
    private ScoreView graph;
    private Button armBtn, sensBtn, roomBtn, walkBtn, tabLive, tabMap;
    private final List<Button> toolBtns = new ArrayList<>();
    private LinearLayout devList;
    private ScrollView livePage, mapPage;
    private MapView mapView;
    private Proto.State st;
    private List<Proto.Dev> devs = new ArrayList<>();
    private int lastEvN = -1, devOnline;
    private boolean approved, dirty;
    private long calUntil;
    // yürüyerek çizim
    private SensorManager sm;
    private final float[] rot = new float[9], ori = new float[3];
    private float azimuth, head0, accF = 9.81f;
    private boolean below = true, haveAz;
    private long lastStep;

    // ---------------------------------------------------------------- yardımcılar
    private int dp(float v) {
        return (int) (v * getResources().getDisplayMetrics().density + 0.5f);
    }

    private TextView tv(String s, float sp, int color, boolean bold) {
        TextView t = new TextView(this);
        t.setText(s);
        t.setTextSize(sp);
        t.setTextColor(color);
        if (bold) t.setTypeface(Typeface.DEFAULT_BOLD);
        return t;
    }

    private Button btn(String s, View.OnClickListener l) {
        Button b = new Button(this);
        b.setText(s);
        b.setAllCaps(false);
        b.setTextSize(14);
        b.setTextColor(TEXT);
        GradientDrawable g = new GradientDrawable();
        g.setColor(0xFF20262E);
        g.setCornerRadius(dp(8));
        b.setBackground(g);
        b.setPadding(dp(12), dp(6), dp(12), dp(6));
        b.setOnClickListener(l);
        return b;
    }

    private void setBtnColor(Button b, int color) {
        GradientDrawable g = new GradientDrawable();
        g.setColor(color);
        g.setCornerRadius(dp(8));
        b.setBackground(g);
    }

    private LinearLayout card() {
        LinearLayout l = new LinearLayout(this);
        l.setOrientation(LinearLayout.VERTICAL);
        GradientDrawable g = new GradientDrawable();
        g.setColor(SURF);
        g.setCornerRadius(dp(12));
        l.setBackground(g);
        l.setPadding(dp(14), dp(12), dp(14), dp(12));
        return l;
    }

    private LinearLayout.LayoutParams lp(int w, int h, int top) {
        LinearLayout.LayoutParams p = new LinearLayout.LayoutParams(w, h);
        p.topMargin = dp(top);
        return p;
    }

    private LinearLayout row() {
        LinearLayout r = new LinearLayout(this);
        r.setOrientation(LinearLayout.HORIZONTAL);
        r.setGravity(Gravity.CENTER_VERTICAL);
        return r;
    }

    private void addBtn(LinearLayout r, Button b) {
        LinearLayout.LayoutParams p = new LinearLayout.LayoutParams(ViewGroup.LayoutParams.WRAP_CONTENT, dp(42));
        p.rightMargin = dp(8);
        r.addView(b, p);
    }

    private void toast(String s) {
        Toast.makeText(this, s, Toast.LENGTH_SHORT).show();
    }

    // ---------------------------------------------------------------- yaşam döngüsü
    @Override
    protected void onCreate(Bundle b) {
        super.onCreate(b);
        getWindow().addFlags(WindowManager.LayoutParams.FLAG_KEEP_SCREEN_ON);
        getWindow().setStatusBarColor(BG);
        prefs = getSharedPreferences("gozcu", MODE_PRIVATE);
        approved = prefs.getBoolean("onayli", false);
        link = new Link(this, this);
        sm = (SensorManager) getSystemService(Context.SENSOR_SERVICE);

        LinearLayout root = new LinearLayout(this);
        root.setOrientation(LinearLayout.VERTICAL);
        root.setBackgroundColor(BG);
        root.setPadding(dp(14), dp(14), dp(14), 0);

        root.addView(tv("DAXEN Gözcü", 22, TEXT, true));
        status = tv("Kart aranıyor… Telefon ve DAXEN VANE aynı Wi-Fi'de olmalı.", 13, TEXT2, false);
        root.addView(status, lp(-1, -2, 2));

        LinearLayout tabs = row();
        tabLive = btn("Canlı", v -> showTab(0));
        tabMap = btn("Harita", v -> showTab(1));
        tabs.addView(tabLive, new LinearLayout.LayoutParams(0, dp(42), 1));
        View gap = new View(this);
        tabs.addView(gap, new LinearLayout.LayoutParams(dp(8), 1));
        tabs.addView(tabMap, new LinearLayout.LayoutParams(0, dp(42), 1));
        root.addView(tabs, lp(-1, -2, 10));

        FrameLayout pages = new FrameLayout(this);
        livePage = new ScrollView(this);
        mapPage = new ScrollView(this);
        pages.addView(livePage);
        pages.addView(mapPage);
        root.addView(pages, lp(-1, 0, 8));
        ((LinearLayout.LayoutParams) pages.getLayoutParams()).weight = 1;
        buildLive();
        buildMap();
        setContentView(root);
        loadMap();
        showTab(0);
    }

    @Override
    protected void onResume() {
        super.onResume();
        link.start();
        if (sm != null) {
            Sensor a = sm.getDefaultSensor(Sensor.TYPE_ACCELEROMETER);
            Sensor r = sm.getDefaultSensor(Sensor.TYPE_ROTATION_VECTOR);
            if (a != null) sm.registerListener(this, a, SensorManager.SENSOR_DELAY_GAME);
            if (r != null) sm.registerListener(this, r, SensorManager.SENSOR_DELAY_GAME);
        }
    }

    @Override
    protected void onPause() {
        super.onPause();
        link.stop();
        if (sm != null) sm.unregisterListener(this);
        if (mapView.walking) toggleWalk();
        saveMap();
    }

    private void showTab(int t) {
        livePage.setVisibility(t == 0 ? View.VISIBLE : View.GONE);
        mapPage.setVisibility(t == 1 ? View.VISIBLE : View.GONE);
        setBtnColor(tabLive, t == 0 ? 0xFF2E3E4C : 0xFF20262E);
        setBtnColor(tabMap, t == 1 ? 0xFF2E3E4C : 0xFF20262E);
    }

    // ---------------------------------------------------------------- Canlı
    private void buildLive() {
        LinearLayout l = new LinearLayout(this);
        l.setOrientation(LinearLayout.VERTICAL);
        l.setPadding(0, 0, 0, dp(24));

        LinearLayout nb = card();
        nb.addView(tv("Oda Nöbetçisi", 13, TEXT2, false));
        nbState = tv("—", 24, TEXT, true);
        nb.addView(nbState, lp(-1, -2, 4));
        nbDetail = tv("", 13, TEXT2, false);
        nb.addView(nbDetail, lp(-1, -2, 2));
        graph = new ScoreView(this);
        nb.addView(graph, lp(-1, dp(70), 10));
        HorizontalScrollView hs = new HorizontalScrollView(this);
        LinearLayout br = row();
        armBtn = btn("Nöbeti kur", v -> {
            if (st != null) link.arm(st.armed == 0);
        });
        addBtn(br, armBtn);
        addBtn(br, btn("Odayı yeniden tanı", v -> {
            link.relearn();
            toast("Kart odayı yeniden öğreniyor; birkaç saniye hareket etme");
        }));
        sensBtn = btn("Duyarlılık: Orta", v -> {
            if (st == null) return;
            int next = st.sens == Proto.SS_MID ? Proto.SS_HIGH : st.sens == Proto.SS_HIGH ? Proto.SS_LOW : Proto.SS_MID;
            link.sens(next);
        });
        addBtn(br, sensBtn);
        hs.addView(br);
        nb.addView(hs, lp(-1, -2, 10));
        nbEvents = tv("Olay yok", 14, TEXT2, false);
        nb.addView(nbEvents, lp(-1, -2, 10));
        l.addView(nb, lp(-1, -2, 0));

        LinearLayout dv = card();
        LinearLayout hr = row();
        devHead = tv("Cihazlar", 16, TEXT, true);
        hr.addView(devHead, new LinearLayout.LayoutParams(0, -2, 1));
        Button sc = btn("Tara", v -> {
            link.scan();
            toast("Ağ taranıyor (~20 sn)");
        });
        hr.addView(sc, new LinearLayout.LayoutParams(-2, dp(40)));
        dv.addView(hr);
        dv.addView(tv("Uzaklık sinyal gücünden tahmin: duvar ve vücut onu büyütür. Yön ölçülemez. Odalar, Harita'da \"Oda öğret\" yapılınca görünür.", 12, TEXT3, false), lp(-1, -2, 6));
        devList = new LinearLayout(this);
        devList.setOrientation(LinearLayout.VERTICAL);
        dv.addView(devList, lp(-1, -2, 6));
        l.addView(dv, lp(-1, -2, 12));
        livePage.addView(l);
    }

    private static String fmtTime(long ut) {
        if (ut <= 0) return "--:--";
        return new SimpleDateFormat("HH:mm", Locale.getDefault()).format(new Date(ut * 1000));
    }

    private static String dur(int s) {
        if (s < 60) return s + " sn";
        if (s < 3600) return (s / 60) + " dk" + (s % 60 > 0 ? " " + s % 60 + " sn" : "");
        return (s / 3600) + " sa " + (s % 3600) / 60 + " dk";
    }

    @Override
    public void onState(Proto.State s) {
        boolean newEvent = st != null && s.evN > lastEvN && lastEvN >= 0 && s.armed == 1;
        st = s;
        String state;
        int col = TEXT;
        switch (s.mode) {
            case Proto.SM_ARMING:
                state = "Kuruluyor · " + s.armLeft + " sn";
                col = AMBER;
                break;
            case Proto.SM_LEARN:
                state = "Öğreniyor %" + s.learnPct;
                col = AMBER;
                break;
            case Proto.SM_WATCH:
                state = s.motion == 1 ? "HAREKET VAR" : "Sakin";
                col = s.motion == 1 ? RED : GREEN;
                break;
            default:
                state = "Kapalı";
                col = TEXT2;
        }
        nbState.setText(state);
        nbState.setTextColor(col);
        String src = s.src == Proto.SRC_CSI ? "Wi-Fi CSI" : s.src == Proto.SRC_RSSI ? "sinyal gücü" : "kaynak yok";
        String head = s.armed == 1 ? "Nöbet kurulu" : "Kurulu değil · canlı izleme";
        String sub = s.mode == Proto.SM_LEARN ? " · bu sırada hareket etme" : s.mode == Proto.SM_WATCH ? String.format(Locale.US, " · puan %.1f / 1", s.score100 / 100f) : "";
        nbDetail.setText(head + " · " + src + sub);
        armBtn.setText(s.armed == 1 ? "Nöbeti kaldır" : "Nöbeti kur");
        sensBtn.setText("Duyarlılık: " + (s.sens < 3 ? Proto.SENS[s.sens] : "?"));
        graph.set(s.graph);
        StringBuilder ev = new StringBuilder();
        for (int i = s.evT.length - 1; i >= 0; i--) {
            if (ev.length() > 0) ev.append('\n');
            ev.append(fmtTime(s.evT[i])).append("  ");
            if (s.evKind[i] == Proto.SE_MOTION) ev.append("Hareket · ").append(dur(s.evSecs[i]));
            else ev.append(s.evVal[i] >= 0 ? "Işık yandı +%" + s.evVal[i] : "Işık karardı -%" + (-s.evVal[i]));
        }
        nbEvents.setText(ev.length() > 0 ? "Son olaylar (" + s.evN + ")\n" + ev : "Olay yok");
        if (newEvent) {
            Vibrator vb = (Vibrator) getSystemService(Context.VIBRATOR_SERVICE);
            if (vb != null) vb.vibrate(VibrationEffect.createWaveform(new long[] {0, 200, 120, 200}, -1));
            toast("Nöbetçi: yeni olay");
        }
        lastEvN = s.evN;
        if (mapView.motion != (s.motion == 1 && s.mode == Proto.SM_WATCH)) {
            mapView.motion = s.motion == 1 && s.mode == Proto.SM_WATCH;
            mapView.invalidate();
        }
    }

    @Override
    public void onDevices(List<Proto.Dev> list, int online) {
        devs = list;
        devOnline = online;
        int total = 0;
        for (Proto.Dev d : list) total += d.self() ? 0 : 1;
        devHead.setText("Cihazlar · " + online + " açık" + (total > online ? " · " + (total - online) + " uykuda" : ""));
        List<Proto.Dev> sorted = new ArrayList<>(list);
        sorted.sort((a, b) -> {
            int ra = a.self() ? 0 : a.away() ? 2 : 1, rb = b.self() ? 0 : b.away() ? 2 : 1;
            if (ra != rb) return ra - rb;
            int sa = a.rssi != 0 ? a.rssi : -127, sb = b.rssi != 0 ? b.rssi : -127;
            return sb - sa;
        });
        devList.removeAllViews();
        for (Proto.Dev d : sorted) devList.addView(devRow(d));
        mapView.devs = list;
        mapView.invalidate();
    }

    private View devRow(Proto.Dev d) {
        LinearLayout r = row();
        r.setPadding(0, dp(8), 0, dp(8));
        View dot = new View(this);
        GradientDrawable g = new GradientDrawable();
        g.setShape(GradientDrawable.OVAL);
        int col = d.self() ? TEXT : Proto.KIND_COLOR[Math.min(d.kind, Proto.KIND_COLOR.length - 1)];
        if (d.away()) g.setStroke(dp(2), col);
        else g.setColor(col);
        dot.setBackground(g);
        LinearLayout.LayoutParams dp1 = new LinearLayout.LayoutParams(dp(12), dp(12));
        dp1.rightMargin = dp(12);
        r.addView(dot, dp1);
        LinearLayout tx = new LinearLayout(this);
        tx.setOrientation(LinearLayout.VERTICAL);
        tx.addView(tv(d.title + ((d.flags & Proto.F_NEW) != 0 ? "  · yeni" : ""), 15, d.away() ? TEXT3 : TEXT, !d.away()));
        StringBuilder sub = new StringBuilder();
        if (d.self()) sub.append("bu kart");
        else if (d.away()) sub.append("uykuda · ").append(Proto.ago(d.ago));
        else {
            String room = roomText(d.room);
            if (!room.isEmpty()) sub.append(room).append(" · ");
            if (d.rssi != 0) sub.append(d.rssi).append(" dBm · ").append(Proto.meters(d.rssi));
            else sub.append("sinyali henüz duyulmadı");
            String mv = Proto.moveText(d.trend, d.spread);
            if (!mv.isEmpty()) sub.append(" · ").append(mv);
        }
        String ip = d.ipText();
        if (!d.self()) sub.append(ip.isEmpty() ? "" : " · " + ip);
        tx.addView(tv(sub.toString(), 12, TEXT2, false));
        r.addView(tx, new LinearLayout.LayoutParams(0, -2, 1));
        if (!d.self()) r.setOnClickListener(v -> renameDialog(d));
        return r;
    }

    private String roomText(int room) {
        if (room == 0) return "";
        String n = mapView.map.roomName(Math.abs(room));
        return room < 0 ? n + "?" : n;
    }

    private void renameDialog(Proto.Dev d) {
        EditText e = new EditText(this);
        e.setText(d.title);
        e.setInputType(InputType.TYPE_CLASS_TEXT | InputType.TYPE_TEXT_FLAG_CAP_SENTENCES);
        new AlertDialog.Builder(this)
                .setTitle("Cihaza ad ver")
                .setMessage(d.macText())
                .setView(e)
                .setPositiveButton("Kaydet", (dl, w) -> link.rename(d.mac, e.getText().toString().trim()))
                .setNegativeButton("Vazgeç", null)
                .show();
    }

    @Override
    public void onLink(boolean c) {
        if (c) {
            status.setText("DAXEN VANE'ye bağlı" + (link.fwBuild > 0 ? " · fw-v" + link.fwBuild : ""));
            status.setTextColor(GREEN);
            VaneMap m = mapView.map;
            if (link.cardMapVer > 0 && (m.empty() || link.cardMapVer > m.ver) && !dirty) link.requestMap();
        } else {
            status.setText("Kart aranıyor… Telefon ve DAXEN VANE aynı Wi-Fi'de olmalı.");
            status.setTextColor(TEXT2);
        }
    }

    // ---------------------------------------------------------------- Harita
    private void buildMap() {
        LinearLayout l = new LinearLayout(this);
        l.setOrientation(LinearLayout.VERTICAL);
        l.setPadding(0, 0, 0, dp(24));
        banner = tv("", 13, 0xFF101418, false);
        banner.setPadding(dp(12), dp(10), dp(12), dp(10));
        GradientDrawable g = new GradientDrawable();
        g.setColor(0xFFC8963C);
        g.setCornerRadius(dp(10));
        banner.setBackground(g);
        l.addView(banner, lp(-1, -2, 0));

        mapView = new MapView(this);
        mapView.ls = this;
        l.addView(mapView, lp(-1, -2, 8));

        HorizontalScrollView h1 = new HorizontalScrollView(this);
        LinearLayout r1 = row();
        walkBtn = btn("Yürüyerek çiz", v -> toggleWalk());
        addBtn(r1, walkBtn);
        String[] tn = {"Duvar", "Sil", "Oda zemini", "Kart yeri"};
        int[] tt = {MapView.T_WALL, MapView.T_ERASE, MapView.T_FLOOR, MapView.T_CARD};
        for (int i = 0; i < tn.length; i++) {
            final int t = tt[i];
            Button b = btn(tn[i], v -> setTool(mapView.tool == t ? MapView.T_NONE : t));
            b.setTag(t);
            toolBtns.add(b);
            addBtn(r1, b);
        }
        h1.addView(r1);
        l.addView(h1, lp(-1, -2, 8));

        HorizontalScrollView h2 = new HorizontalScrollView(this);
        LinearLayout r2 = row();
        roomBtn = btn("Oda: Oda 1", v -> {
            mapView.room = mapView.room % VaneMap.ROOMS + 1;
            updateRoomBtn();
        });
        roomBtn.setOnLongClickListener(v -> {
            renameRoom(mapView.room);
            return true;
        });
        addBtn(r2, roomBtn);
        addBtn(r2, btn("Oda adı", v -> renameRoom(mapView.room)));
        addBtn(r2, btn("Duvarları öner", v -> {
            mapView.pushUndo();
            int n = mapView.map.proposeWalls();
            mapView.invalidate();
            onEdited();
            toast(n > 0 ? n + " kare önerildi: yanlışsa Sil ile kaldır" : "Önerilecek bir şey yok");
        }));
        addBtn(r2, btn("Geri al", v -> {
            if (mapView.undo()) onEdited();
        }));
        h2.addView(r2);
        l.addView(h2, lp(-1, -2, 8));

        HorizontalScrollView h3 = new HorizontalScrollView(this);
        LinearLayout r3 = row();
        Button send = btn("Onayla ve karta gönder", v -> sendMap());
        setBtnColor(send, 0xFF2E5A44);
        addBtn(r3, send);
        addBtn(r3, btn("Oda öğret", v -> calibrateDialog()));
        addBtn(r3, btn("Temizle", v -> new AlertDialog.Builder(this)
                .setTitle("Harita silinsin mi?")
                .setMessage("Telefondaki çizim silinir. Kartta kayıtlı harita yenisi gönderilene dek kalır.")
                .setPositiveButton("Sil", (d, w) -> {
                    mapView.pushUndo();
                    mapView.map.clear();
                    mapView.wx = mapView.wy = -1;
                    approved = false;
                    onEdited();
                    mapView.invalidate();
                })
                .setNegativeButton("Vazgeç", null)
                .show()));
        h3.addView(r3);
        l.addView(h3, lp(-1, -2, 8));
        calInfo = tv("", 13, ACC, false);
        l.addView(calInfo, lp(-1, -2, 8));
        mapHelp = tv("Nasıl çizilir:\n"
                + "1. Telefonu önünde tut, kartın yanında dur, \"Yürüyerek çiz\"e bas. Yüzün haritada yukarı sayılır.\n"
                + "2. Odayı seç (Oda: …), o odada duvar diplerinden yürü. Odadan çıkınca sıradaki odayı seç.\n"
                + "3. Bitince \"Duvarları öner\": yürüdüğün yerin çevresi duvar olur.\n"
                + "4. Kontrol et: duvar olmayan yerdeki duvarı Sil ile kaldır, eksik duvarı Duvar ile çiz. \"Kart yeri\" ile kartı koy.\n"
                + "5. \"Onayla ve karta gönder\". Sonra her odada dururken \"Oda öğret\": kart, cihazların hangi odada olduğunu bununla tahmin eder.\n"
                + "Parmakla da çizebilirsin: araç seçip haritaya sürükle. Bir kare 50 cm.", 12, TEXT3, false);
        l.addView(mapHelp, lp(-1, -2, 12));
        mapPage.addView(l);
        updateRoomBtn();
        updateBanner();
    }

    private void setTool(int t) {
        mapView.tool = t;
        for (Button b : toolBtns) setBtnColor(b, ((Integer) b.getTag()) == t ? 0xFF2E3E4C : 0xFF20262E);
    }

    private void updateRoomBtn() {
        int r = mapView.room;
        roomBtn.setText("Oda: " + mapView.map.roomName(r));
        setBtnColor(roomBtn, blend(0xFF20262E, MapView.ROOM_COLOR[r - 1], 0.45f));
    }

    private static int blend(int a, int b, float t) {
        return Color.rgb((int) (Color.red(a) + (Color.red(b) - Color.red(a)) * t), (int) (Color.green(a) + (Color.green(b) - Color.green(a)) * t),
                (int) (Color.blue(a) + (Color.blue(b) - Color.blue(a)) * t));
    }

    private void updateBanner() {
        VaneMap m = mapView.map;
        if (m.empty()) {
            banner.setText("Harita henüz yok. Aşağıdaki adımlarla çiz; kart ekranında Radar → Harita'da görünür.");
            banner.setVisibility(View.VISIBLE);
        } else if (!approved || dirty) {
            banner.setText(approved ? "Değişiklik var: kontrol edip \"Onayla ve karta gönder\"." :
                    "İlk harita: lütfen kontrol et. Duvar olmayan yerde duvar varsa Sil ile kaldır, duvar olan yer boş kaldıysa Duvar ile ekle. Sonra \"Onayla ve karta gönder\".");
            banner.setVisibility(View.VISIBLE);
        } else banner.setVisibility(View.GONE);
    }

    private void renameRoom(int r) {
        EditText e = new EditText(this);
        e.setText(mapView.map.name[r - 1]);
        e.setHint("ör. Salon");
        new AlertDialog.Builder(this)
                .setTitle("Oda " + r + " adı")
                .setView(e)
                .setPositiveButton("Kaydet", (d, w) -> {
                    mapView.map.name[r - 1] = e.getText().toString().trim();
                    updateRoomBtn();
                    onEdited();
                    mapView.invalidate();
                })
                .setNegativeButton("Vazgeç", null)
                .show();
    }

    private void toggleWalk() {
        mapView.walking = !mapView.walking;
        if (mapView.walking) {
            setTool(MapView.T_NONE);
            if (mapView.wx < 0) {
                VaneMap m = mapView.map;
                mapView.wx = m.cardX >= 0 ? m.cardX + 0.5f : VaneMap.W / 2f;
                mapView.wy = m.cardY >= 0 ? m.cardY + 0.5f : VaneMap.H / 2f;
            }
            head0 = azimuth;
            mapView.pushUndo();
            mapView.walkMark();
            toast(haveAz ? "Yürü: adımların haritaya işleniyor" : "Pusula yok: yön hep yukarı sayılır");
        } else onEdited();
        walkBtn.setText(mapView.walking ? "Yürümeyi bitir" : "Yürüyerek çiz");
        setBtnColor(walkBtn, mapView.walking ? 0xFF6A5420 : 0xFF20262E);
        mapView.invalidate();
    }

    @Override
    public void onSensorChanged(SensorEvent e) {
        if (e.sensor.getType() == Sensor.TYPE_ROTATION_VECTOR) {
            SensorManager.getRotationMatrixFromVector(rot, e.values);
            SensorManager.getOrientation(rot, ori);
            azimuth = (float) Math.toDegrees(ori[0]);
            haveAz = true;
            if (mapView.walking) {
                mapView.wHead = azimuth - head0;
                mapView.invalidate();
            }
            return;
        }
        if (e.sensor.getType() != Sensor.TYPE_ACCELEROMETER || !mapView.walking) return;
        float m = (float) Math.sqrt(e.values[0] * e.values[0] + e.values[1] * e.values[1] + e.values[2] * e.values[2]);
        accF += (m - accF) * 0.25f;
        long now = SystemClock.elapsedRealtime();
        if (below && accF > 11.0f && now - lastStep > 330) {  // adım: ivme tepesi
            below = false;
            lastStep = now;
            double a = Math.toRadians(azimuth - head0);
            float step = 1.4f;  // ~70 cm
            mapView.wx = Math.max(0.5f, Math.min(VaneMap.W - 0.5f, mapView.wx + (float) Math.sin(a) * step));
            mapView.wy = Math.max(0.5f, Math.min(VaneMap.H - 0.5f, mapView.wy - (float) Math.cos(a) * step));
            mapView.walkMark();
        } else if (accF < 9.6f) below = true;
    }

    @Override
    public void onAccuracyChanged(Sensor s, int a) {
    }

    @Override
    public void onEdited() {
        dirty = true;
        updateBanner();
        saveMap();
    }

    @Override
    public void onRoomTapped(int room) {
        if (room <= 0) return;
        StringBuilder sb = new StringBuilder();
        for (Proto.Dev d : devs)
            if (!d.self() && !d.away() && Math.abs(d.room) == room) sb.append(sb.length() > 0 ? ", " : "").append(d.title).append(d.room < 0 ? "?" : "");
        mapView.room = room;
        updateRoomBtn();
        toast(mapView.map.roomName(room) + ": " + (sb.length() > 0 ? sb : "cihaz yok"));
    }

    private void sendMap() {
        if (!link.connected) {
            toast("Önce karta bağlan (aynı Wi-Fi)");
            return;
        }
        VaneMap m = mapView.map;
        if (m.empty()) {
            toast("Harita boş");
            return;
        }
        if (m.cardX < 0) toast("İpucu: \"Kart yeri\" ile kartı haritaya koy");
        m.ver = Math.max(m.ver, link.cardMapVer) + 1;
        link.sendMap(m);
        calInfo.setText("Harita gönderiliyor…");
    }

    @Override
    public void onMapSent(boolean ok) {
        if (ok) {
            approved = true;
            dirty = false;
            prefs.edit().putBoolean("onayli", true).apply();
            link.cardMapVer = mapView.map.ver;
            saveMap();
            calInfo.setText("Harita karta gönderildi (sürüm " + mapView.map.ver + "). Kartta Radar → Harita.");
            toast("Harita karta gönderildi");
        } else calInfo.setText("Harita gönderilemedi: kart yanıt vermedi ya da SD kart yok. Tekrar dene.");
        updateBanner();
    }

    @Override
    public void onMapFromCard(VaneMap m) {
        if (dirty && !mapView.map.empty()) return;
        mapView.map = m;
        approved = true;
        prefs.edit().putBoolean("onayli", true).apply();
        saveMap();
        updateRoomBtn();
        updateBanner();
        mapView.invalidate();
        toast("Kartın haritası alındı");
    }

    private void calibrateDialog() {
        if (!link.connected) {
            toast("Önce karta bağlan");
            return;
        }
        List<String> names = new ArrayList<>();
        List<Integer> ids = new ArrayList<>();
        for (int r = 1; r <= VaneMap.ROOMS; r++)
            if (mapView.map.hasRoom(r)) {
                int fp = mapView.map.fp[r - 1];
                names.add(mapView.map.roomName(r) + (fp != 0 ? "  (öğrenildi: " + fp + " dBm)" : ""));
                ids.add(r);
            }
        if (ids.isEmpty()) {
            toast("Önce odaları çiz ve gönder");
            return;
        }
        if (dirty || !approved) {
            toast("Önce haritayı onaylayıp gönder");
            return;
        }
        new AlertDialog.Builder(this)
                .setTitle("Şu an hangi odadasın?")
                .setItems(names.toArray(new String[0]), (d, w) -> {
                    int r = ids.get(w);
                    link.calibrate(r);
                    calUntil = SystemClock.elapsedRealtime() + 9000;
                    calInfo.setText(mapView.map.roomName(r) + ": 8 sn burada, telefon elinde bekle…");
                })
                .show();
    }

    @Override
    public void onCalibrated(int room, int rssi, boolean ok) {
        if (ok && room >= 1 && room <= VaneMap.ROOMS) {
            mapView.map.fp[room - 1] = rssi;
            saveMap();
            calInfo.setText(mapView.map.roomName(room) + " öğrenildi: kart seni " + rssi + " dBm duyuyor. Sıradaki odaya geç.");
        } else
            calInfo.setText("Telefonun sinyali duyulamadı. Radar'da telefonun görünmesi için \"Tara\"ya bas, sonra tekrar dene.");
    }

    // ---------------------------------------------------------------- kayıt
    private File mapFile() {
        return new File(getFilesDir(), "harita.bin");
    }

    private void saveMap() {
        if (mapView == null) return;
        try (FileOutputStream o = new FileOutputStream(mapFile())) {
            o.write(mapView.map.encode());
        } catch (Exception ignored) {
        }
        prefs.edit().putBoolean("degisti", dirty).apply();
    }

    private void loadMap() {
        dirty = prefs.getBoolean("degisti", false);
        File f = mapFile();
        if (f.exists() && f.length() == VaneMap.BYTES) {
            byte[] b = new byte[VaneMap.BYTES];
            try (FileInputStream in = new FileInputStream(f)) {
                int n = 0;
                while (n < b.length) {
                    int k = in.read(b, n, b.length - n);
                    if (k <= 0) break;
                    n += k;
                }
                VaneMap m = VaneMap.decode(b, n);
                if (m != null) mapView.map = m;
            } catch (Exception ignored) {
            }
        }
        updateRoomBtn();
        updateBanner();
    }

    /** Son 10 sn nöbetçi puanı (1 çizgisinin üstü hareket) */
    static final class ScoreView extends View {
        private int[] g = new int[0];
        private final Paint p = new Paint(Paint.ANTI_ALIAS_FLAG);

        ScoreView(Context c) {
            super(c);
        }

        void set(int[] v) {
            g = v;
            invalidate();
        }

        @Override
        protected void onDraw(Canvas c) {
            float w = getWidth(), h = getHeight();
            float max = 60;  // puan 3 (×20)
            p.setColor(0xFF20262E);
            c.drawRect(0, 0, w, h, p);
            float ty = h - 20 / max * h;
            p.setColor(0xFF6A3A38);
            p.setStrokeWidth(2);
            c.drawLine(0, ty, w, ty, p);
            if (g.length < 2) return;
            p.setStrokeWidth(4);
            for (int i = 1; i < g.length; i++) {
                float x0 = (i - 1) * w / 39f, x1 = i * w / 39f;
                float y0 = h - Math.min(max, g[i - 1]) / max * h, y1 = h - Math.min(max, g[i]) / max * h;
                p.setColor(g[i] >= 20 ? RED : ACC);
                c.drawLine(x0, y0, x1, y1, p);
            }
        }
    }
}
