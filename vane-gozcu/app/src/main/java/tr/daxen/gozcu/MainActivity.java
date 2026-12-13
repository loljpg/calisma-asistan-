package tr.daxen.gozcu;

import android.app.Activity;
import android.app.AlertDialog;
import android.Manifest;
import android.content.Context;
import android.content.SharedPreferences;
import android.content.pm.PackageManager;
import android.graphics.Canvas;
import android.graphics.Color;
import android.graphics.Paint;
import android.graphics.Typeface;
import android.graphics.drawable.GradientDrawable;
import android.hardware.Sensor;
import android.hardware.SensorEvent;
import android.hardware.SensorEventListener;
import android.hardware.SensorManager;
import android.os.Build;
import android.os.Bundle;
import android.os.Handler;
import android.os.Looper;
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
import java.util.HashMap;
import java.util.List;
import java.util.Locale;
import java.util.Map;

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
    // masa modu, Bluetooth, yön bulma, düğümler
    private Ble ble;
    private final Handler tick = new Handler(Looper.getMainLooper());
    private TextView deskState, deskInfo, huntText, bleHead, bleText;
    private Button deskBtn, bleBtn;
    private LinearLayout huntCard;
    private HuntView huntView;
    private Proto.Hunt hunt;
    private long huntAt, lastBleSend, lastNearAlert, lastMotionBuzz;
    private int lastMotion;
    private String nearName = "";
    private long nearAt;
    private Proto.Nodes nodes;
    private String ringKey;  // mesafe halkası gösterilen cihaz
    private float pendingBearing = Float.NaN;  // haritaya eklenecek yön (pusula)
    private int pendingNode = -1;  // yerleştirilecek düğüm
    private static final int REQ_BLE = 7;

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
        ble = new Ble(this);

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
        tick.post(ticker);
        if (prefs.getBoolean("bt", false) && haveBlePerm()) bleStart(false);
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
        tick.removeCallbacks(ticker);
        ble.stop();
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

        // Masa modu: masada otururken arkadan gelen var mı
        LinearLayout dk = card();
        dk.addView(tv("Masa modu · arkamı kolla", 13, TEXT2, false));
        deskState = tv("Kapalı", 26, TEXT2, true);
        dk.addView(deskState, lp(-1, -2, 4));
        deskInfo = tv("Açınca kart arkandaki hareketi izler; telefon titrer, kartın ışığı kırmızı yanıp söner.", 13, TEXT2, false);
        dk.addView(deskInfo, lp(-1, -2, 2));
        LinearLayout dr = row();
        deskBtn = btn("Masa modunu aç", v -> deskToggle());
        addBtn(dr, deskBtn);
        bleBtn = btn("Bluetooth taraması", v -> bleToggle());
        addBtn(dr, bleBtn);
        HorizontalScrollView dhs = new HorizontalScrollView(this);
        dhs.addView(dr);
        dk.addView(dhs, lp(-1, -2, 10));
        l.addView(dk, lp(-1, -2, 0));

        // Yön bul (yalnız sürerken görünür)
        huntCard = card();
        huntCard.addView(tv("Yön bul", 13, TEXT2, false));
        huntView = new HuntView(this);
        huntCard.addView(huntView, lp(-1, dp(220), 6));
        huntText = tv("", 14, TEXT, false);
        huntCard.addView(huntText, lp(-1, -2, 6));
        LinearLayout hr0 = row();
        addBtn(hr0, btn("Bitir", v -> {
            if (hunt != null) link.hunt(Proto.HT_OFF, hunt.mac);
            hunt = null;
            updateHunt();
        }));
        addBtn(hr0, btn("Yönü haritaya ekle", v -> addBearing()));
        huntCard.addView(hr0, lp(-1, -2, 8));
        huntCard.setVisibility(View.GONE);
        l.addView(huntCard, lp(-1, -2, 12));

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
        l.addView(nb, lp(-1, -2, 12));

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

        LinearLayout bt = card();
        bleHead = tv("Bluetooth · kapalı", 16, TEXT, true);
        bt.addView(bleHead);
        bt.addView(tv("Telefonun duyduğu saat, kulaklık, telefon gibi cihazlar. Uzaklık telefona göredir, yön vermez. "
                + "Hızla güçlenen sinyal \"yaklaşıyor\" olur; masa modu açıkken telefon titrer.", 12, TEXT3, false), lp(-1, -2, 6));
        bleText = tv("", 13, TEXT2, false);
        bt.addView(bleText, lp(-1, -2, 6));
        l.addView(bt, lp(-1, -2, 12));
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
        updateDesk(s);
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
        for (Proto.Dev d : list) total += d.self() || d.ble() ? 0 : 1;
        devHead.setText("Cihazlar · " + online + " açık" + (total > online ? " · " + (total - online) + " uykuda" : ""));
        List<Proto.Dev> sorted = new ArrayList<>(list);
        sorted.sort((a, b) -> {
            int ra = a.self() ? 0 : a.away() ? 2 : 1, rb = b.self() ? 0 : b.away() ? 2 : 1;
            if (ra != rb) return ra - rb;
            int sa = a.rssi != 0 ? a.rssi : -127, sb = b.rssi != 0 ? b.rssi : -127;
            return sb - sa;
        });
        devList.removeAllViews();
        for (Proto.Dev d : sorted) if (!d.ble()) devList.addView(devRow(d));
        updateRing();
        checkNear();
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
            else {
                int z = Proto.htZone(d.rssi, cardRoomFp());
                if (z > 0) sub.append(Proto.ZONE[z]).append(" · ");
            }
            if (d.near()) sub.append("YAKLAŞIYOR · ");
            if (d.rssi != 0) sub.append(d.rssi).append(" dBm · ").append(Proto.meters(d.rssi));
            else sub.append("sinyali henüz duyulmadı");
            String mv = Proto.moveText(d.trend, d.spread);
            if (!mv.isEmpty()) sub.append(" · ").append(mv);
        }
        String ip = d.ipText();
        if (!d.self()) sub.append(ip.isEmpty() ? "" : " · " + ip);
        tx.addView(tv(sub.toString(), 12, TEXT2, false));
        r.addView(tx, new LinearLayout.LayoutParams(0, -2, 1));
        if (!d.self()) r.setOnClickListener(v -> devMenu(d));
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
        addBtn(r3, btn("Düğüm yerleştir", v -> nodeDialog()));
        addBtn(r3, btn("Yön çizgilerini sil", v -> {
            mapView.bearings.clear();
            mapView.cross = null;
            mapView.invalidate();
        }));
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
                + "Parmakla da çizebilirsin: araç seçip haritaya sürükle. Bir kare 50 cm.\n\n"
                + "Haritada ayrıca: Canlı'da bir cihaza dokunup \"Mesafe halkası\" seçersen kartın çevresinde o cihazın tahmini uzaklığı sarı halka olur. "
                + "\"Yön bul (telefonla)\" sonucu \"Yönü haritaya ekle\" ile çizgi olur; iki ayrı yerden ölçülen iki çizginin kesiştiği yer cihazın tahmini yeridir. "
                + "Ek ESP32 düğümün varsa \"Düğüm yerleştir\" ile yerini göster: iki düğüm ve kart, cihazları pembe elmas olarak haritaya koyar.", 12, TEXT3, false);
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
            if (haveAz) prefs.edit().putFloat("harita_kuzey", head0).putBoolean("kuzey_var", true).apply();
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

    // ---------------------------------------------------------------- masa modu
    private void deskToggle() {
        if (!link.connected) {
            toast("Önce karta bağlan (aynı Wi-Fi)");
            return;
        }
        boolean on = st == null || st.desk == 0;
        if (on && !prefs.getBoolean("masa_ipucu", false)) {
            prefs.edit().putBoolean("masa_ipucu", true).apply();
            new AlertDialog.Builder(this)
                    .setTitle("Masa modu en iyi nasıl çalışır")
                    .setMessage("Kart, modemle arasındaki Wi-Fi yolunu kesen hareketi görür.\n\n"
                            + "• Kartı, modemle kart arasındaki çizgi sandalyenin arkasından geçecek yere koy (ör. masanın arka köşesi, modem karşı duvarda).\n"
                            + "• Modem 3–8 m uzakta olsun, kart yerden 1–1,5 m yüksekte.\n"
                            + "• Açınca birkaç saniye her zamanki gibi otur: kendi küçük hareketlerini (klavye, sandalye) temel olarak öğrenir.\n"
                            + "• Kartta kaynak satırı \"Wi-Fi CSI\" demeli; \"RSSI (yedek)\" diyorsa daha kaba çalışır.\n"
                            + "• Bluetooth taramasını da aç: telefonu ya da saati olan biri yaklaşınca ayrıca uyarır.")
                    .setPositiveButton("Aç", (d, w) -> link.desk(true))
                    .setNegativeButton("Vazgeç", null)
                    .show();
            return;
        }
        link.desk(on);
        toast(on ? "Masa modu açılıyor: birkaç saniye her zamanki gibi otur" : "Masa modu kapandı");
    }

    private void updateDesk(Proto.State s) {
        boolean on = s.desk == 1;
        deskBtn.setText(on ? "Masa modunu kapat" : "Masa modunu aç");
        setBtnColor(deskBtn, on ? 0xFF2E5A44 : 0xFF20262E);
        long now = SystemClock.elapsedRealtime();
        boolean moving = s.motion == 1 && s.mode == Proto.SM_WATCH;
        String near = now - nearAt < 8000 ? nearName : "";
        if (!on) {
            deskState.setText("Kapalı");
            deskState.setTextColor(TEXT2);
            deskInfo.setText("Açınca kart arkandaki hareketi izler; telefon titrer, kartın ışığı kırmızı yanıp söner.");
        } else if (s.mode == Proto.SM_LEARN || s.mode == Proto.SM_ARMING) {
            deskState.setText("Öğreniyor %" + s.learnPct);
            deskState.setTextColor(AMBER);
            deskInfo.setText("Her zamanki gibi otur; arkandan kimse geçmesin.");
        } else {
            deskState.setText(moving ? "ARKANDA HAREKET" : near.isEmpty() ? "TEMİZ" : "YAKLAŞAN CİHAZ");
            deskState.setTextColor(moving ? RED : near.isEmpty() ? GREEN : AMBER);
            String src = s.src == Proto.SRC_CSI ? "Wi-Fi CSI (ince)" : s.src == Proto.SRC_RSSI ? "sinyal gücü (kaba)" : "kaynak yok";
            deskInfo.setText((near.isEmpty() ? "" : "Yaklaşan: " + near + "\n") + "Kaynak: " + src
                    + String.format(Locale.US, " · puan %.1f / 1", s.score100 / 100f));
        }
        if (on && moving && lastMotion == 0 && now - lastMotionBuzz > 3000) {
            lastMotionBuzz = now;
            buzz(new long[] {0, 300, 150, 300});
        }
        lastMotion = moving ? 1 : 0;
    }

    private void buzz(long[] w) {
        Vibrator vb = (Vibrator) getSystemService(Context.VIBRATOR_SERVICE);
        if (vb != null) vb.vibrate(VibrationEffect.createWaveform(w, -1));
    }

    /** Yaklaşan cihaz: telefonun Bluetooth'u ya da kartın Wi-Fi'de gördüğü */
    private void checkNear() {
        String name = "";
        for (Ble.Seen e : ble.running() ? ble.list() : new ArrayList<Ble.Seen>())
            if (e.nearSince > 0 && SystemClock.elapsedRealtime() - e.nearSince > 800) {
                name = (e.name.isEmpty() ? "Bluetooth cihazı" : e.name) + " (" + String.format(Locale.US, "~%.0f m", Proto.htMeters(e.kf.x)) + ")";
                break;
            }
        if (name.isEmpty())
            for (Proto.Dev d : devs)
                if (d.near() && !d.self() && !d.ble()) {
                    name = d.title;
                    break;
                }
        if (name.isEmpty()) return;
        long now = SystemClock.elapsedRealtime();
        nearName = name;
        nearAt = now;
        if (st != null && st.desk == 1 && now - lastNearAlert > 20000) {
            lastNearAlert = now;
            buzz(new long[] {0, 120, 80, 120, 80, 120});
            toast("Yaklaşıyor: " + name);
        }
    }

    // ---------------------------------------------------------------- Bluetooth
    private boolean haveBlePerm() {
        if (Build.VERSION.SDK_INT >= 31)
            return checkSelfPermission(Manifest.permission.BLUETOOTH_SCAN) == PackageManager.PERMISSION_GRANTED
                    && checkSelfPermission(Manifest.permission.BLUETOOTH_CONNECT) == PackageManager.PERMISSION_GRANTED;
        return checkSelfPermission(Manifest.permission.ACCESS_FINE_LOCATION) == PackageManager.PERMISSION_GRANTED;
    }

    private void bleToggle() {
        if (ble.running()) {
            ble.stop();
            prefs.edit().putBoolean("bt", false).apply();
            updateBle();
            return;
        }
        if (!haveBlePerm()) {
            if (Build.VERSION.SDK_INT >= 31)
                requestPermissions(new String[] {Manifest.permission.BLUETOOTH_SCAN, Manifest.permission.BLUETOOTH_CONNECT}, REQ_BLE);
            else requestPermissions(new String[] {Manifest.permission.ACCESS_FINE_LOCATION}, REQ_BLE);
            return;
        }
        bleStart(true);
    }

    private void bleStart(boolean say) {
        if (ble.start()) {
            prefs.edit().putBoolean("bt", true).apply();
            if (say) toast("Bluetooth taranıyor");
        } else if (say) toast("Bluetooth kapalı: ayarlardan aç, sonra tekrar dene");
        updateBle();
    }

    @Override
    public void onRequestPermissionsResult(int code, String[] perms, int[] res) {
        super.onRequestPermissionsResult(code, perms, res);
        if (code != REQ_BLE) return;
        if (haveBlePerm()) bleStart(true);
        else toast("İzin verilmedi: Bluetooth taraması kapalı kalır");
    }

    private void updateBle() {
        bleBtn.setText(ble.running() ? "Bluetooth'u durdur" : "Bluetooth taraması");
        setBtnColor(bleBtn, ble.running() ? 0xFF2E3E4C : 0xFF20262E);
        if (!ble.running()) {
            bleHead.setText("Bluetooth · kapalı");
            bleText.setText("");
            return;
        }
        List<Ble.Seen> l = ble.list();
        bleHead.setText("Bluetooth · " + l.size() + " cihaz");
        StringBuilder sb = new StringBuilder();
        int k = 0;
        for (Ble.Seen e : l) {
            if (k++ >= 10) break;
            if (sb.length() > 0) sb.append('\n');
            sb.append(e.name.isEmpty() ? "Adsız (" + e.key.substring(Math.max(0, e.key.length() - 5)) + ")" : e.name)
                    .append(" · ").append(e.rssi()).append(" dBm · ").append(String.format(Locale.US, "~%.1f m", Proto.htMeters(e.kf.x)));
            if (e.approaching()) sb.append(" · YAKLAŞIYOR");
        }
        bleText.setText(sb.length() > 0 ? sb : "Henüz cihaz duyulmadı");
    }

    /** Saniyede 10: pusula (yön bulurken), saniyede 1: Bluetooth listesi */
    private final Runnable ticker = new Runnable() {
        @Override
        public void run() {
            long now = SystemClock.elapsedRealtime();
            if (hunt != null && now - huntAt > 3000) {
                hunt = null;
                updateHunt();
            }
            if (hunt != null && hunt.op == Proto.HT_PHONE && haveAz && link.connected) link.compass(Math.round(azimuth));
            if (now - lastBleSend >= 1000) {
                lastBleSend = now;
                if (ble.running()) {
                    List<Ble.Seen> l = ble.list();
                    if (link.connected && !l.isEmpty()) link.ble(l);
                    updateBle();
                    checkNear();
                }
                if (hunt != null) huntView.invalidate();
            }
            tick.postDelayed(this, 100);
        }
    };

    // ---------------------------------------------------------------- cihaz menüsü, yön bul
    private void devMenu(Proto.Dev d) {
        List<String> items = new ArrayList<>();
        List<Runnable> acts = new ArrayList<>();
        items.add("Adlandır");
        acts.add(() -> renameDialog(d));
        if (!d.ble() && !d.away()) {
            items.add("Yön bul (telefonla dönerek)");
            acts.add(() -> startHunt(d, Proto.HT_PHONE));
            items.add("Yön bul (sıcak-soğuk)");
            acts.add(() -> startHunt(d, Proto.HT_HOT));
        }
        boolean shown = d.key().equals(ringKey);
        items.add(shown ? "Mesafe halkasını kaldır" : "Haritada mesafe halkası");
        acts.add(() -> {
            ringKey = shown ? null : d.key();
            updateRing();
            if (!shown) toast("Harita sekmesinde sarı halka: kartın çevresinde tahmini uzaklık");
        });
        new AlertDialog.Builder(this)
                .setTitle(d.title)
                .setItems(items.toArray(new String[0]), (dl, w) -> acts.get(w).run())
                .show();
    }

    private void startHunt(Proto.Dev d, int op) {
        if (!link.connected) {
            toast("Önce karta bağlan");
            return;
        }
        if (op == Proto.HT_PHONE && !haveAz) {
            toast("Bu telefonda pusula yok: sıcak-soğuk kullan");
            return;
        }
        link.hunt(op, d.mac);
        String msg = op == Proto.HT_PHONE
                ? "Kartı göğsüne tut, telefonu kartın üstünde aynı yöne bakacak şekilde tut. Yavaşça kendi etrafında bir tur dön (~15 sn). Vücudun sinyali gölgeler; en güçlü yön hedefin yönüdür."
                : "Kartı elinde tutup evde gez. Kartın ışığı hızlandıkça hedefe yaklaşıyorsun; kırmızı yakın, mavi uzak.";
        new AlertDialog.Builder(this).setTitle("Yön bul: " + d.title).setMessage(msg).setPositiveButton("Tamam", null).show();
    }

    @Override
    public void onHunt(Proto.Hunt h) {
        hunt = h.op == Proto.HT_OFF ? null : h;
        huntAt = SystemClock.elapsedRealtime();
        updateHunt();
    }

    private String devTitle(byte[] mac) {
        String k = Proto.macText(mac);
        for (Proto.Dev d : devs) if (d.key().equals(k)) return d.title;
        return k;
    }

    private void updateHunt() {
        huntCard.setVisibility(hunt == null ? View.GONE : View.VISIBLE);
        huntView.h = hunt;
        huntView.invalidate();
        if (hunt == null) return;
        StringBuilder sb = new StringBuilder();
        sb.append(devTitle(hunt.mac)).append('\n');
        if (hunt.rssi != 0) sb.append(hunt.rssi).append(" dBm · ").append(String.format(Locale.US, "~%.1f m", Proto.htMeters(hunt.rssi)));
        else sb.append("sinyal duyulmuyor");
        if (hunt.trend > 0) sb.append(" · ısınıyor");
        else if (hunt.trend < 0) sb.append(" · soğuyor");
        sb.append('\n');
        if (hunt.op == Proto.HT_PHONE || hunt.op == Proto.HT_TURN) {
            int filled = 0;
            for (int b : hunt.bins) if (b != 0) filled++;
            if (hunt.bearing < 0) sb.append(filled).append("/8 yön dolu · yavaşça dönmeye devam et");
            else {
                int q = hunt.quality();
                String rel = hunt.op == Proto.HT_PHONE && haveAz ? Proto.dirWord(Math.round(hunt.bearing - azimuth)) : "";
                sb.append(q == 0 ? "Sonuç belirsiz: yansıma çok" : "Hedef " + (rel.isEmpty() ? hunt.bearing + "°" : rel))
                        .append(q == 2 ? " · güven iyi" : q == 1 ? " · güven zayıf" : "")
                        .append(" (fark ").append(hunt.depth).append(" dB)");
            }
        } else sb.append("Kartın ışığı hızlandıkça yaklaşıyorsun");
        sb.append(" · ").append(hunt.pkts).append(" paket");
        huntText.setText(sb);
    }

    /** Ölçülen yönü haritaya çizgi olarak ekle: önce bulunduğun yere dokun */
    private void addBearing() {
        if (hunt == null || hunt.op != Proto.HT_PHONE || hunt.bearing < 0) {
            toast("Önce telefonla dönerek bir yön bul");
            return;
        }
        if (mapView.map.empty()) {
            toast("Önce haritayı çiz");
            return;
        }
        if (!prefs.getBoolean("kuzey_var", false))
            toast("Harita yönü bilinmiyor: yürüyerek çizimde baktığın yön yukarı sayılır. Şimdilik kuzey yukarı.");
        pendingBearing = hunt.bearing;
        pendingNode = -1;
        mapView.tool = MapView.T_PICK;
        showTab(1);
        toast("Haritada şu an durduğun yere dokun");
    }

    @Override
    public void onPointPicked(float x, float y) {
        mapView.tool = MapView.T_NONE;
        if (pendingNode >= 0 && nodes != null && pendingNode < nodes.macs.size()) {
            prefs.edit().putString("dugum_" + nodes.macs.get(pendingNode), x + "," + y).apply();
            toast(nodes.names.get(pendingNode) + " yerleştirildi");
            pendingNode = -1;
            onNodes(nodes);
            return;
        }
        if (!Float.isNaN(pendingBearing)) {
            float b = pendingBearing - prefs.getFloat("harita_kuzey", 0);
            mapView.bearings.add(new float[] {x, y, ((b % 360) + 360) % 360});
            while (mapView.bearings.size() > 2) mapView.bearings.remove(0);
            mapView.cross = null;
            if (mapView.bearings.size() == 2) {
                float[] a = mapView.bearings.get(0), c = mapView.bearings.get(1);
                mapView.cross = Proto.htCross(a[0], a[1], a[2], c[0], c[1], c[2]);
                toast(mapView.cross != null ? "İki çizginin kesiştiği yer: tahmini konum" : "Çizgiler kesişmiyor: başka bir yerden tekrar ölç");
            } else toast("İlk çizgi eklendi. Başka bir yere geçip tekrar ölç, kesişim konumu verir.");
            pendingBearing = Float.NaN;
        }
        mapView.invalidate();
    }

    // ---------------------------------------------------------------- mesafe halkası, bölgeler
    /** Kartın odasında öğretilen sinyal (0: yok) */
    private int cardRoomFp() {
        VaneMap m = mapView.map;
        if (m.cardX < 0) return 0;
        int r = m.room(m.cardX, m.cardY);
        return r >= 1 && r <= VaneMap.ROOMS ? m.fp[r - 1] : 0;
    }

    private void updateRing() {
        mapView.ringCells = 0;
        if (ringKey != null)
            for (Proto.Dev d : devs)
                if (d.key().equals(ringKey) && d.rssi != 0 && !d.ble()) {
                    float m = Proto.htMeters(d.rssi);
                    mapView.ringCells = m * 2;
                    int z = Proto.htZone(d.rssi, cardRoomFp());
                    mapView.ringLabel = d.title + String.format(Locale.US, " ~%.1f m", m) + (z > 0 ? " · " + Proto.ZONE[z] : "");
                }
        mapView.invalidate();
    }

    // ---------------------------------------------------------------- düğümler
    @Override
    public void onNodes(Proto.Nodes n) {
        nodes = n;
        mapView.nodePos.clear();
        mapView.nodeNames.clear();
        float[] nx = new float[n.macs.size() + 1], ny = new float[n.macs.size() + 1];
        for (int i = 0; i < n.macs.size(); i++) {
            String v = prefs.getString("dugum_" + n.macs.get(i), null);
            nx[i] = ny[i] = Float.NaN;
            if (v == null) continue;
            String[] xy = v.split(",");
            try {
                nx[i] = Float.parseFloat(xy[0]);
                ny[i] = Float.parseFloat(xy[1]);
                mapView.nodePos.add(new float[] {nx[i], ny[i]});
                mapView.nodeNames.add(n.names.get(i));
            } catch (Exception ignored) {
            }
        }
        // kartın kendisi de bir ölçüm noktası
        VaneMap m = mapView.map;
        int k = n.macs.size();
        nx[k] = m.cardX >= 0 ? m.cardX + 0.5f : Float.NaN;
        ny[k] = m.cardY >= 0 ? m.cardY + 0.5f : Float.NaN;
        mapView.located.clear();
        mapView.locatedNames.clear();
        Map<String, Proto.Dev> byKey = new HashMap<>();
        for (Proto.Dev d : devs) byKey.put(d.key(), d);
        for (Map.Entry<String, int[]> e : n.heard.entrySet()) {
            Proto.Dev d = byKey.get(e.getKey());
            int[] r = new int[k + 1];
            System.arraycopy(e.getValue(), 0, r, 0, Math.min(k, e.getValue().length));
            r[k] = d != null && !d.ble() ? d.rssi : 0;
            float[] at = Proto.htCentroid(nx, ny, r);
            if (at == null) continue;
            mapView.located.add(at);
            mapView.locatedNames.add(d != null ? d.title : e.getKey());
        }
        mapView.invalidate();
    }

    private void nodeDialog() {
        if (nodes == null || nodes.macs.isEmpty()) {
            new AlertDialog.Builder(this)
                    .setTitle("Ek düğüm yok")
                    .setMessage("Düğüm, kartın yanına koyduğun ikinci (ve üçüncü) bir ESP32'dir: çevresindeki Wi-Fi ve Bluetooth cihazlarını dinleyip karta yollar. "
                            + "Kart ile en az iki düğüm, cihazları haritada yerine yakın gösterir. Kurulum: yazılım sürümünün notlarındaki dugum-esp32.bin dosyası.")
                    .setPositiveButton("Tamam", null)
                    .show();
            return;
        }
        String[] names = new String[nodes.macs.size()];
        for (int i = 0; i < names.length; i++) names[i] = nodes.names.get(i) + " · " + Proto.ago(nodes.ago.get(i));
        new AlertDialog.Builder(this)
                .setTitle("Hangi düğüm?")
                .setItems(names, (d, w) -> {
                    pendingNode = w;
                    pendingBearing = Float.NaN;
                    mapView.tool = MapView.T_PICK;
                    toast("Haritada düğümün durduğu yere dokun");
                })
                .show();
    }

    /** Yön bulma kadranı: 8 dilim (güçlü dilim parlak), ok hedefi gösterir. Telefonla dönerken telefonun önü yukarıdadır. */
    final class HuntView extends View {
        Proto.Hunt h;
        private final Paint p = new Paint(Paint.ANTI_ALIAS_FLAG);
        private final android.graphics.RectF rf = new android.graphics.RectF();

        HuntView(Context c) {
            super(c);
        }

        @Override
        protected void onDraw(Canvas c) {
            if (h == null) return;
            float w = getWidth(), hh = getHeight(), cx = w / 2, cy = hh / 2, R = Math.min(w, hh) / 2 - dp(8);
            boolean rel = h.op == Proto.HT_PHONE && haveAz;
            float rot = rel ? -azimuth : 0;  // pusula dilimlerini telefonun önüne göre çevir
            int hi = -127, mn = 0;
            for (int b : h.bins)
                if (b != 0) {
                    hi = Math.max(hi, b);
                    mn = mn == 0 ? b : Math.min(mn, b);
                }
            for (int i = 0; i < 8; i++) {
                int b = h.bins[i];
                float t = b == 0 || hi == mn ? 0 : (b - mn) / (float) (hi - mn);
                p.setStyle(Paint.Style.FILL);
                p.setColor(b == 0 ? 0xFF1C2229 : blend(0xFF20323C, 0xFF50C8A0, t));
                rf.set(cx - R, cy - R, cx + R, cy + R);
                c.drawArc(rf, i * 45 - 90 - 22.5f + rot, 44, true, p);
            }
            p.setColor(SURF);
            c.drawCircle(cx, cy, R * 0.35f, p);
            p.setColor(TEXT);
            p.setTextAlign(Paint.Align.CENTER);
            p.setTextSize(dp(15));
            c.drawText(h.rssi != 0 ? h.rssi + " dBm" : "—", cx, cy + dp(5), p);
            if (h.bearing >= 0 && h.quality() > 0) {
                double a = Math.toRadians(h.bearing + rot);
                p.setColor(h.quality() == 2 ? 0xFFFFCE40 : AMBER);
                p.setStrokeWidth(dp(5));
                float x0 = cx + (float) Math.sin(a) * R * 0.38f, y0 = cy - (float) Math.cos(a) * R * 0.38f;
                float x1 = cx + (float) Math.sin(a) * R * 0.98f, y1 = cy - (float) Math.cos(a) * R * 0.98f;
                c.drawLine(x0, y0, x1, y1, p);
                c.drawCircle(x1, y1, dp(7), p);
            }
            p.setColor(TEXT3);
            p.setTextSize(dp(11));
            c.drawText(rel ? "telefonun önü ↑" : "başladığın yön ↑", cx, dp(12), p);
        }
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
