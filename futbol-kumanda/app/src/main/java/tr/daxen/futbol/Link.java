package tr.daxen.futbol;

import android.content.Context;
import android.net.DhcpInfo;
import android.net.wifi.WifiManager;
import android.os.Build;
import android.os.SystemClock;

import java.net.DatagramPacket;
import java.net.DatagramSocket;
import java.net.InetAddress;
import java.net.SocketTimeoutException;

/**
 * CYD bağlantısı (UDP). Kumanda durumu saniyede 60 kez gider (kol, basılı tuşlar). Bağlanana dek yerel
 * ağa ve kartın kendi Wi-Fi'sine (192.168.4.1) "merhaba" yayılır; CYD "hoş geldin" deyince adresi bellidir.
 * CYD'nin durum paketleri (skor, dakika, ekran, titreşim olayı) dinlenir.
 */
final class Link {
    interface Listener {
        void onVibe(int kind);   // alıcı görevinden
        void onState();          // ekran yenilensin
        void onNames();          // takım listesi ya da kadro adları geldi (alıcı görevinden)
        void onSound(int kind, int param, int us);  // ses olayı ('S'), alıcı görevinden
    }

    // ad düzenleme (CYD'den 'L' ve 'G'): firmware/src/apps/games/futbol/fb_proto.h
    static final class Team {
        String name;
        int col;
    }

    static final class Player {
        int idx, num, pos;
        boolean changed;
        String name;
    }

    volatile Team[] teams = new Team[0];
    volatile int squadTeam = -1, squadResult = -1;
    volatile String squadName = "";
    volatile Player[] squad = new Player[0];
    private final java.util.concurrent.ExecutorService out = java.util.concurrent.Executors.newSingleThreadExecutor();

    private final Context ctx;
    private final Listener ls;
    private DatagramSocket sock;
    private Thread rx, tx;
    private WifiManager.WifiLock wifiLock;
    private volatile boolean running;
    private volatile InetAddress target;

    // kumanda (arayüz görevi yazar)
    volatile float jx, jy;     // −1 … 1 (jy + aşağı)
    private volatile int held;  // gerçekten basılı tuşlar

    // durum (CYD'den)
    volatile boolean connected;
    volatile long lastRx;
    volatile int slot = -1, screen = -1, side = 255, sa, sb, minute, num, fw;
    volatile boolean ball, play;  // play: maçta top oyunda (savunma tuşları)
    volatile int hype;            // 0 … 255: tribün heyecanı (top kaleye yakın)
    volatile boolean atk;         // top bizde ya da rakip yarıda
    volatile int col = 0xFF2A7A3A, opp = 0xFF888888;
    volatile String abA = "", abB = "";
    private int lastEvSeq = -1;

    Link(Context ctx, Listener ls) {
        this.ctx = ctx.getApplicationContext();
        this.ls = ls;
    }

    void press(int bit) {
        held |= bit;
        sendLeft[Integer.numberOfTrailingZeros(bit)] = 3;
    }

    void release(int bit) {
        held &= ~bit;
    }

    private final int[] sendLeft = new int[8];

    void start() {
        if (running) return;
        running = true;
        try {
            sock = new DatagramSocket();
            sock.setBroadcast(true);
            sock.setSoTimeout(200);
        } catch (Exception e) {
            running = false;
            return;
        }
        WifiManager wm = (WifiManager) ctx.getSystemService(Context.WIFI_SERVICE);
        if (wm != null) {
            int mode = Build.VERSION.SDK_INT >= 29 ? WifiManager.WIFI_MODE_FULL_LOW_LATENCY : WifiManager.WIFI_MODE_FULL_HIGH_PERF;
            wifiLock = wm.createWifiLock(mode, "pfe13");
            wifiLock.setReferenceCounted(false);
            wifiLock.acquire();
        }
        rx = new Thread(this::rxLoop, "fb-al");
        rx.start();
        tx = new Thread(this::txLoop, "fb-yolla");
        tx.setPriority(Thread.MAX_PRIORITY);
        tx.start();
    }

    void stop() {
        if (!running) return;
        running = false;
        try {
            if (tx != null) tx.join(300);
        } catch (InterruptedException ignored) {
        }
        Thread q = new Thread(() -> {
            InetAddress t = target;
            if (t != null) send(new byte[]{'F', 'B', (byte) Proto.VER, 'Q'}, 4, t);
        });
        q.start();
        try {
            q.join(300);
        } catch (InterruptedException ignored) {
        }
        if (sock != null) sock.close();
        try {
            if (rx != null) rx.join(500);
        } catch (InterruptedException ignored) {
        }
        if (wifiLock != null && wifiLock.isHeld()) wifiLock.release();
        connected = false;
        target = null;
    }

    /** Takım listesi (team = 255) ya da bir takımın kadro adları istenir. */
    void askNames(int team) {
        InetAddress t = target;
        if (t == null || sock == null) return;
        out.execute(() -> send(new byte[]{'F', 'B', (byte) Proto.VER, 'N', (byte) team}, 5, t));
    }

    /** Ad değiştir: idx 0 … 17 oyuncu, 255 takım adı; boş ad varsayılana döndürür. */
    void editName(int team, int idx, String name) {
        InetAddress t = target;
        if (t == null || sock == null) return;
        byte[] nm = name.getBytes(java.nio.charset.StandardCharsets.UTF_8);
        int l = Math.min(nm.length, 19);
        byte[] b = new byte[7 + l];
        b[0] = 'F';
        b[1] = 'B';
        b[2] = (byte) Proto.VER;
        b[3] = 'E';
        b[4] = (byte) team;
        b[5] = (byte) idx;
        b[6] = (byte) l;
        System.arraycopy(nm, 0, b, 7, l);
        out.execute(() -> send(b, b.length, t));
    }

    private static String str(byte[] b, int i, int l) {
        return new String(b, i, l, java.nio.charset.StandardCharsets.UTF_8);
    }

    private void parseTeams(byte[] b, int n) {
        int k = 4, cnt = b[k++] & 0xFF;
        Team[] ts = new Team[cnt];
        for (int i = 0; i < cnt; i++) {
            if (k >= n) return;
            int l = b[k++] & 0xFF;
            if (k + l + 3 > n) return;
            Team t = new Team();
            t.name = str(b, k, l);
            k += l;
            t.col = rgb(b, k);
            k += 3;
            ts[i] = t;
        }
        teams = ts;
        ls.onNames();
    }

    private void parseSquad(byte[] b, int n) {
        int k = 4;
        if (n < 8) return;
        int team = b[k++] & 0xFF, res = b[k++] & 0xFF, l = b[k++] & 0xFF;
        if (k + l + 1 > n) return;
        String tn = str(b, k, l);
        k += l;
        int cnt = b[k++] & 0xFF;
        Player[] ps = new Player[cnt];
        for (int i = 0; i < cnt; i++) {
            if (k + 5 > n) return;
            Player p = new Player();
            p.idx = b[k++] & 0xFF;
            p.num = b[k++] & 0xFF;
            p.pos = b[k++] & 0xFF;
            p.changed = b[k++] != 0;
            int pl = b[k++] & 0xFF;
            if (k + pl > n) return;
            p.name = str(b, k, pl);
            k += pl;
            ps[i] = p;
        }
        squadName = tn;
        squad = ps;
        squadResult = res;
        squadTeam = team;
        ls.onNames();
    }

    private void send(byte[] b, int n, InetAddress to) {
        try {
            sock.send(new DatagramPacket(b, n, to, Proto.PORT));
        } catch (Exception ignored) {
        }
    }

    // ---------------------------------------------------------------- yollama
    private void txLoop() {
        int seq = 0;
        long next = SystemClock.uptimeMillis(), helloAt = 0;
        byte[] b = new byte[9];
        while (running) {
            long now = SystemClock.uptimeMillis();
            if (connected && now - lastRx > 3000) {
                connected = false;
                target = null;
                ls.onState();
            }
            if (now - helloAt > (connected ? 1000 : 500)) {
                helloAt = now;
                sendHello();
            }
            InetAddress t = target;
            if (t != null) {
                // kısa dokunuş en az 3 paket (CYD basış ve bırakışı ayrı ayrı görsün)
                int h = held;
                for (int k = 0; k < 8; k++) {
                    if (sendLeft[k] > 0) {
                        h |= 1 << k;
                        sendLeft[k]--;
                    }
                }
                seq = (seq + 1) & 0xFFFF;
                b[0] = 'F';
                b[1] = 'B';
                b[2] = (byte) Proto.VER;
                b[3] = 'I';
                b[4] = (byte) seq;
                b[5] = (byte) (seq >> 8);
                b[6] = (byte) Math.round(clamp(jx) * 100);
                b[7] = (byte) Math.round(clamp(jy) * 100);
                b[8] = (byte) h;
                send(b, 9, t);
            }
            next += 16;
            long sl = next - SystemClock.uptimeMillis();
            if (sl < -100) next = SystemClock.uptimeMillis();
            if (sl > 0) SystemClock.sleep(sl);
        }
    }

    private static float clamp(float v) {
        return v < -1 ? -1 : Math.min(v, 1);
    }

    private void sendHello() {
        int ver = MainActivity.versionCode(ctx);
        byte[] b = {'F', 'B', (byte) Proto.VER, 'H', (byte) ver, (byte) (ver >> 8)};
        InetAddress t = target;
        if (t != null && connected) {
            send(b, b.length, t);
            return;
        }
        try {
            send(b, b.length, InetAddress.getByName("255.255.255.255"));
            InetAddress sub = subnetBroadcast();
            if (sub != null) send(b, b.length, sub);
            send(b, b.length, InetAddress.getByName("192.168.4.1"));  // kartın kendi Wi-Fi'si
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
    private static int rgb(byte[] b, int i) {
        return 0xFF000000 | (b[i] & 0xFF) << 16 | (b[i + 1] & 0xFF) << 8 | (b[i + 2] & 0xFF);
    }

    private void rxLoop() {
        byte[] buf = new byte[1500];
        DatagramPacket p = new DatagramPacket(buf, buf.length);
        while (running) {
            try {
                sock.receive(p);
            } catch (SocketTimeoutException e) {
                continue;
            } catch (Exception e) {
                if (!running) return;
                SystemClock.sleep(50);
                continue;
            }
            int n = p.getLength();
            if (n < 4 || buf[0] != 'F' || buf[1] != 'B' || buf[2] != Proto.VER) continue;
            InetAddress from = p.getAddress();
            if (target == null || !target.equals(from)) {
                target = from;
                lastEvSeq = -1;
            }
            lastRx = SystemClock.uptimeMillis();
            boolean was = connected;
            connected = true;
            if (buf[3] == 'W' && n >= 7) {
                slot = buf[4] & 0xFF;
                fw = (buf[5] & 0xFF) | (buf[6] & 0xFF) << 8;
                ls.onState();
            } else if (buf[3] == 'T' && n >= Proto.T_LEN) {
                slot = buf[Proto.T_SLOT] & 0xFF;
                screen = buf[Proto.T_SCREEN] & 0xFF;
                side = buf[Proto.T_SIDE] & 0xFF;
                sa = buf[Proto.T_SA] & 0xFF;
                sb = buf[Proto.T_SB] & 0xFF;
                minute = buf[Proto.T_MIN] & 0xFF;
                ball = buf[Proto.T_BALL] != 0;
                col = rgb(buf, Proto.T_COL);
                opp = rgb(buf, Proto.T_OPP);
                abA = new String(buf, Proto.T_ABA, 3).trim();
                abB = new String(buf, Proto.T_ABB, 3).trim();
                num = buf[Proto.T_NUM] & 0xFF;
                play = n > Proto.T_PLAY ? buf[Proto.T_PLAY] != 0 : screen == Proto.S_MATCH;
                hype = n > Proto.T_HYPE ? buf[Proto.T_HYPE] & 0xFF : 40;
                atk = n > Proto.T_ATK && buf[Proto.T_ATK] != 0;
                int es = buf[Proto.T_EVSEQ] & 0xFF;
                if (lastEvSeq >= 0 && es != lastEvSeq) ls.onVibe(buf[Proto.T_EV] & 0xFF);
                lastEvSeq = es;
                ls.onState();
            } else if (buf[3] == 'S' && n >= 7) {
                ls.onSound(buf[4] & 0xFF, buf[5] & 0xFF, buf[6] & 0xFF);
            } else if (buf[3] == 'L' && n >= 5) {
                parseTeams(buf, n);
            } else if (buf[3] == 'G') {
                parseSquad(buf, n);
            } else if (!was) {
                ls.onState();
            }
        }
    }
}
