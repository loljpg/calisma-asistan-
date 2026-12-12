package tr.daxen.golgekilici;

import android.content.Context;
import android.hardware.Sensor;
import android.hardware.SensorEvent;
import android.hardware.SensorEventListener;
import android.hardware.SensorManager;
import android.net.DhcpInfo;
import android.net.wifi.WifiManager;
import android.os.Build;
import android.os.Handler;
import android.os.HandlerThread;
import android.os.SystemClock;

import java.net.DatagramPacket;
import java.net.DatagramSocket;
import java.net.InetAddress;
import java.net.SocketTimeoutException;

/**
 * CYD bağlantısı. Jiroskop ve ivme ~200 Hz okunur; her iki örnekte bir paket gider, içinde son 4 örnek
 * (kayıp paketi sonraki doldurur). CYD'nin durum paketleri (evre, kalp, skor, olaylar) dinlenir.
 * Bağlanana dek yerel ağa yayın yapılır; CYD "hoş geldin" deyince adresi bellidir.
 */
final class Link implements SensorEventListener {
    interface Listener {
        void onEvent(int code, int val);   // ses ve titreşim (alıcı görevinden)
        void onState();                    // ekran yenilensin
        void onWhoosh(float speed);        // telefonun kendi savurma algısı: ses beklemesin
    }

    private final Context ctx;
    private final Listener ls;
    private final Object sendLock = new Object();
    private DatagramSocket sock;
    private Thread rx;
    private HandlerThread sensorThread;
    private SensorManager sm;
    private WifiManager.WifiLock wifiLock;
    private volatile boolean running;
    private volatile InetAddress target;
    private volatile InetAddress manual;

    // Durum (CYD'den)
    volatile boolean connected;
    volatile long lastRx;
    volatile int phase = -1, hearts, maxHearts = 3, mult = 1, wave, calStep = Proto.C_DONE, calRep, flags, offerId = -1, fw;
    volatile int gold, souls, diff = 1, region, ringCd = 255, slamCd = 255;  // bekleme: 1/10 sn, 0 hazır, 255 yok
    final int[] shop = new int[Proto.SH_N];
    volatile int otherVer = 0;  // başka sürümde bir CYD yanıt verdi (güncelleme gerekli)
    volatile long score, best;
    final int[] offer = new int[3];
    volatile int chosenOffer = -1, chosenIdx = -1;
    volatile int rateHz;
    private int lastEv = -1;
    private boolean evInit;
    // Demirci: alımlar sırayla gider; her biri birkaç kez yinelenir (CYD alım sırasıyla tekrarları eler)
    private final java.util.ArrayDeque<int[]> buys = new java.util.ArrayDeque<>();
    private int buySeq, buySends;
    private long nextBuy;
    volatile int doneOffer = -1;

    // Sensör
    private final float[] acc = {0, 9.81f, 0};
    private int seq;
    private static final int HIST = 4;
    private final short[][] hist = new short[HIST][8];
    private int histN, sinceSend;
    private long lastWhoosh;
    private boolean above;
    private int sentCount;
    private long rateAt;

    Link(Context ctx, Listener ls) {
        this.ctx = ctx.getApplicationContext();
        this.ls = ls;
    }

    void setManual(InetAddress a) {
        manual = a;
        target = null;
        connected = false;
    }

    void start() {
        if (running) return;
        running = true;
        try {
            sock = new DatagramSocket();
            sock.setBroadcast(true);
            sock.setSoTimeout(50);  // demirci alımları ve seçimler beklemeden yinelensin
        } catch (Exception e) {
            running = false;
            return;
        }
        WifiManager wm = (WifiManager) ctx.getSystemService(Context.WIFI_SERVICE);
        if (wm != null) {
            int mode = Build.VERSION.SDK_INT >= 29 ? WifiManager.WIFI_MODE_FULL_LOW_LATENCY : WifiManager.WIFI_MODE_FULL_HIGH_PERF;
            wifiLock = wm.createWifiLock(mode, "golgekilici");
            wifiLock.setReferenceCounted(false);
            wifiLock.acquire();
        }
        rx = new Thread(this::rxLoop, "gk-ag");
        rx.start();
        sensorThread = new HandlerThread("gk-sensor", android.os.Process.THREAD_PRIORITY_URGENT_DISPLAY);
        sensorThread.start();
        Handler h = new Handler(sensorThread.getLooper());
        sm = (SensorManager) ctx.getSystemService(Context.SENSOR_SERVICE);
        if (sm != null) {
            Sensor g = sm.getDefaultSensor(Sensor.TYPE_GYROSCOPE);
            Sensor a = sm.getDefaultSensor(Sensor.TYPE_ACCELEROMETER);
            // 200 Hz (5 ms) istenir; telefon izin verdiği en yakın hızda verir
            if (a != null) sm.registerListener(this, a, 5000, 0, h);
            if (g != null) sm.registerListener(this, g, 5000, 0, h);
        }
    }

    void stop() {
        if (!running) return;
        running = false;
        if (sm != null) sm.unregisterListener(this);
        Thread q = new Thread(() -> sendSimple('Q'));  // ana görevde ağ yasak
        q.start();
        try {
            q.join(300);
        } catch (InterruptedException ignored) {
        }
        if (sensorThread != null) sensorThread.quitSafely();
        if (sock != null) sock.close();
        if (rx != null) {
            try {
                rx.join(500);
            } catch (InterruptedException ignored) {
            }
        }
        if (wifiLock != null && wifiLock.isHeld()) wifiLock.release();
        connected = false;
        target = null;
    }

    boolean hasGyro() {
        SensorManager m = (SensorManager) ctx.getSystemService(Context.SENSOR_SERVICE);
        return m != null && m.getDefaultSensor(Sensor.TYPE_GYROSCOPE) != null;
    }

    InetAddress targetAddr() {
        return target;
    }

    /** Kart seçimi: ağ görevi CYD evreyi değiştirene dek 150 ms'de bir gönderir (ana görevde ağ yasak). */
    void choose(int idx) {
        chosenIdx = idx;
        chosenOffer = offerId;
    }

    /** Demircide bir eşya al (ağ görevi gönderir). */
    void buy(int item) {
        synchronized (buys) {
            if (buys.size() < 8) buys.add(new int[] {offerId, item});
        }
    }

    /** Demirci bitti: CYD sıradaki dalgaya geçene dek yinelenir. */
    void shopDone() {
        doneOffer = offerId;
    }

    /** Eşya şimdi alınabilir mi (CYD'nin kuralının kopyası; son söz CYD'nin) */
    boolean canBuy(int item) {
        if (phase != Proto.P_SHOP || item < 0 || item >= Proto.SH_N || pathLocked(item)) return false;
        int lv = shop[item];
        if (item == Proto.SH_POTION) return hearts < maxHearts && gold >= Proto.SHOP_GOLD[item][0];
        if (lv >= 3) return false;
        if (item == Proto.SH_ARMOR && maxHearts >= Proto.MAX_HEART) return false;
        return gold >= Proto.SHOP_GOLD[item][lv] && souls >= Proto.SHOP_SOUL[item][lv];
    }

    boolean pathLocked(int item) {
        if (item < Proto.SH_FIRE || item > Proto.SH_BOLT) return false;
        for (int k = Proto.SH_FIRE; k <= Proto.SH_BOLT; k++)
            if (k != item && shop[k] > 0) return true;
        return false;
    }

    // ---------------------------------------------------------------- gönderim
    private void send(byte[] b, int n, InetAddress to) {
        if (to == null || sock == null) return;
        synchronized (sendLock) {
            try {
                sock.send(new DatagramPacket(b, n, to, Proto.PORT));
            } catch (Exception ignored) {
            }
        }
    }

    private void sendSimple(char type) {
        byte[] b = {'G', 'K', (byte) Proto.VER, (byte) type};
        send(b, 4, target);
    }

    private void sendChoice() {
        if (chosenOffer < 0) return;
        byte[] b = {'G', 'K', (byte) Proto.VER, 'C', (byte) chosenOffer, (byte) chosenIdx};
        send(b, 6, target);
    }

    private void pumpShop(long now) {
        if (now < nextBuy) return;
        int[] b;
        synchronized (buys) {
            b = buys.peek();
            if (b != null && (b[0] != offerId || phase != Proto.P_SHOP)) {  // eski demirci: at
                buys.poll();
                buySends = 0;
                return;
            }
        }
        if (b != null) {
            if (buySends == 0) buySeq = (buySeq + 1) & 0xFF;
            byte[] p = {'G', 'K', (byte) Proto.VER, 'B', (byte) b[0], (byte) buySeq, (byte) b[1]};
            send(p, 7, target);
            nextBuy = now + 60;
            if (++buySends >= 4) {
                buySends = 0;
                synchronized (buys) {
                    buys.poll();
                }
            }
            return;
        }
        if (phase == Proto.P_SHOP && doneOffer == offerId && doneOffer >= 0) {
            byte[] p = {'G', 'K', (byte) Proto.VER, 'D', (byte) doneOffer};
            send(p, 5, target);
            nextBuy = now + 150;
        }
    }

    private int helloN = 0;

    private void sendHello() {
        int ver = MainActivity.versionCode(ctx);
        // bağlanana dek arada bir eski sürümle de: eski CYD yanıt verirse "CYD'yi güncelle" denir
        int pv = !connected && (helloN++ % 4 == 3) ? Proto.OLD_VER : Proto.VER;
        // 7. bayt: bu uygulamanın konuştuğu sürüm (yeni CYD, eski sürümlü yoklamayı "eski uygulama" sanmasın)
        byte[] b = {'G', 'K', (byte) pv, 'H', (byte) ver, (byte) (ver >> 8), (byte) Proto.VER};
        InetAddress t = target;
        if (t != null && connected) {
            send(b, 7, t);
            return;
        }
        if (manual != null) send(b, 7, manual);
        try {
            send(b, 7, InetAddress.getByName("255.255.255.255"));
            InetAddress sub = subnetBroadcast();
            if (sub != null) send(b, 7, sub);
        } catch (Exception ignored) {
        }
    }

    @SuppressWarnings("deprecation")
    private InetAddress subnetBroadcast() {
        try {
            WifiManager wm = (WifiManager) ctx.getSystemService(Context.WIFI_SERVICE);
            if (wm == null) return null;
            DhcpInfo d = wm.getDhcpInfo();
            if (d == null || d.ipAddress == 0) return null;
            int mask = d.netmask != 0 ? d.netmask : 0x00FFFFFF;  // küçük uçlu; bilinmiyorsa /24
            int bc = (d.ipAddress & mask) | ~mask;
            byte[] q = {(byte) bc, (byte) (bc >> 8), (byte) (bc >> 16), (byte) (bc >> 24)};
            return InetAddress.getByAddress(q);
        } catch (Exception e) {
            return null;
        }
    }

    // ---------------------------------------------------------------- alım
    private static int u16(byte[] b, int i) {
        return (b[i] & 0xFF) | (b[i + 1] & 0xFF) << 8;
    }

    private static long u32(byte[] b, int i) {
        return (long) u16(b, i) | (long) u16(b, i + 2) << 16;
    }

    private void rxLoop() {
        byte[] buf = new byte[256];
        DatagramPacket p = new DatagramPacket(buf, buf.length);
        long nextHello = 0, nextChoice = 0;
        while (running) {
            long now = SystemClock.uptimeMillis();
            if (now >= nextHello) {
                sendHello();
                nextHello = now + (connected ? 1000 : 500);
            }
            if (phase == Proto.P_CARDS && chosenOffer == offerId && chosenOffer >= 0 && now >= nextChoice) {
                sendChoice();
                nextChoice = now + 150;
            }
            if (connected) pumpShop(now);
            if (connected && now - lastRx > 3000) {
                connected = false;
                ls.onState();
            }
            try {
                p.setLength(buf.length);
                sock.receive(p);
            } catch (SocketTimeoutException e) {
                continue;
            } catch (Exception e) {
                if (!running) break;
                continue;
            }
            int n = p.getLength();
            if (n < 4 || buf[0] != 'G' || buf[1] != 'K') continue;
            if (buf[2] != Proto.VER) {  // başka sürümde bir CYD: anlaşamayız, kullanıcıya söylenir
                int ov = buf[2] & 0xFF;
                if (!connected && otherVer != ov) {
                    otherVer = ov;
                    ls.onState();
                }
                continue;
            }
            otherVer = 0;
            InetAddress from = p.getAddress();
            char type = (char) buf[3];
            if (type == 'W' && n >= 10) {
                fw = u16(buf, 4);
                best = u32(buf, 6);
                if (target == null || !target.equals(from)) evInit = false;
                target = from;
                boolean was = connected;
                connected = true;
                lastRx = SystemClock.uptimeMillis();
                if (!was) ls.onState();
            } else if (type == 'T' && n >= Proto.T_EV0 && from.equals(target)) {
                lastRx = SystemClock.uptimeMillis();
                if (!connected) connected = true;
                parseState(buf, n);
            }
        }
    }

    private void parseState(byte[] b, int n) {
        int oldPhase = phase, oldHearts = hearts, oldStep = calStep, oldRep = calRep, oldOffer = offerId, oldWave = wave,
                oldFlags = flags, oldGold = gold, oldSouls = souls, oldRing = ringCd, oldSlam = slamCd, oldMax = maxHearts,
                oldShop = java.util.Arrays.hashCode(shop), oldRegion = region;
        long oldScore = score;
        phase = b[Proto.T_PHASE] & 0xFF;
        hearts = b[Proto.T_HEARTS] & 0xFF;
        maxHearts = Math.max(1, b[Proto.T_MAXH] & 0xFF);
        score = u32(b, Proto.T_SCORE);
        mult = b[Proto.T_MULT] & 0xFF;
        wave = u16(b, Proto.T_WAVE);
        calStep = b[Proto.T_CAL] & 0xFF;
        calRep = b[Proto.T_CALREP] & 0xFF;
        flags = u16(b, Proto.T_FLAGS);
        offerId = b[Proto.T_OFFER] & 0xFF;
        for (int k = 0; k < 3; k++) offer[k] = b[Proto.T_CARDS + k] & 0xFF;
        gold = u16(b, Proto.T_GOLD);
        souls = b[Proto.T_SOULS] & 0xFF;
        diff = b[Proto.T_DIFF] & 0xFF;
        region = b[Proto.T_REGION] & 0xFF;
        for (int k = 0; k < Proto.SH_N; k++) shop[k] = b[Proto.T_SHOP + k] & 0xFF;
        ringCd = b[Proto.T_RING] & 0xFF;
        slamCd = b[Proto.T_SLAM] & 0xFF;
        if (score > best) best = score;
        int cnt = b[Proto.T_EVN] & 0xFF;
        for (int k = 0; k < cnt && Proto.T_EV0 + k * 6 + 6 <= n; k++) {
            int o = Proto.T_EV0 + k * 6;
            int s = u16(b, o), code = b[o + 2] & 0xFF, val = b[o + 3] & 0xFF, age = u16(b, o + 4);
            if (!evInit) {  // bağlanınca eski olaylar çalınmaz
                lastEv = s;
                continue;
            }
            if ((short) (s - lastEv) <= 0) continue;
            lastEv = s;
            if (age < 400) ls.onEvent(code, val);
        }
        evInit = true;
        if (phase != oldPhase || hearts != oldHearts || calStep != oldStep || calRep != oldRep || offerId != oldOffer
                || wave != oldWave || flags != oldFlags || score != oldScore || gold != oldGold || souls != oldSouls
                || ringCd != oldRing || slamCd != oldSlam || maxHearts != oldMax || region != oldRegion
                || java.util.Arrays.hashCode(shop) != oldShop) {
            if (offerId != oldOffer) chosenOffer = -1;
            ls.onState();
        }
    }

    // ---------------------------------------------------------------- sensör
    @Override
    public void onSensorChanged(SensorEvent e) {
        int type = e.sensor.getType();
        if (type == Sensor.TYPE_ACCELEROMETER) {
            acc[0] = e.values[0];
            acc[1] = e.values[1];
            acc[2] = e.values[2];
            return;
        }
        if (type != Sensor.TYPE_GYROSCOPE) return;
        float gx = e.values[0], gy = e.values[1], gz = e.values[2];
        // telefonun kendi savurma algısı: hız eşiği yukarı geçince (CYD'yi beklemeden ses)
        float w = (float) Math.sqrt(gx * gx + gy * gy + gz * gz);
        long now = SystemClock.uptimeMillis();
        if (w > 4.0f && !above && now - lastWhoosh > 180) {
            above = true;
            lastWhoosh = now;
            ls.onWhoosh(w);
        } else if (w < 2.0f) above = false;

        for (int i = HIST - 1; i > 0; i--) System.arraycopy(hist[i - 1], 0, hist[i], 0, 8);
        short[] s = hist[0];
        s[0] = (short) (seq++);
        s[1] = (short) ((e.timestamp / 1000000L) & 0xFFFF);
        s[2] = clamp(gx * 1000);
        s[3] = clamp(gy * 1000);
        s[4] = clamp(gz * 1000);
        float g = 1000f / 9.80665f;
        s[5] = clamp(acc[0] * g);
        s[6] = clamp(acc[1] * g);
        s[7] = clamp(acc[2] * g);
        if (histN < HIST) histN++;
        InetAddress t = target;
        if (t == null || !connected) return;
        if (++sinceSend < 2) return;  // iki örnekte bir paket (her pakette son 4)
        sinceSend = 0;
        byte[] b = new byte[5 + 16 * HIST];
        b[0] = 'G';
        b[1] = 'K';
        b[2] = (byte) Proto.VER;
        b[3] = 'S';
        b[4] = (byte) histN;
        for (int i = 0; i < histN; i++) {
            int o = 5 + i * 16;
            for (int k = 0; k < 8; k++) {
                b[o + k * 2] = (byte) hist[i][k];
                b[o + k * 2 + 1] = (byte) (hist[i][k] >> 8);
            }
        }
        send(b, 5 + 16 * histN, t);
        sentCount += 2;  // örnek sayısı (paket başına 2 yeni)
        if (now - rateAt >= 1000) {
            rateHz = (int) (sentCount * 1000L / Math.max(1, now - rateAt));
            sentCount = 0;
            rateAt = now;
        }
    }

    private static short clamp(float v) {
        return (short) Math.max(-32767, Math.min(32767, Math.round(v)));
    }

    @Override
    public void onAccuracyChanged(Sensor sensor, int accuracy) {}
}
