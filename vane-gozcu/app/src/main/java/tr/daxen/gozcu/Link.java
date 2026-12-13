package tr.daxen.gozcu;

import android.content.Context;
import android.net.DhcpInfo;
import android.net.wifi.WifiManager;
import android.os.Handler;
import android.os.Looper;
import android.os.SystemClock;

import java.net.DatagramPacket;
import java.net.DatagramSocket;
import java.net.InetAddress;
import java.nio.charset.StandardCharsets;
import java.util.ArrayList;
import java.util.List;

/**
 * Kart bağlantısı. Sn'de bir "merhaba" gider (kart bulunana dek yerel ağa yayın, sonra karta); kart
 * yarım sn'de bir nöbetçi durumunu, sn'de bir cihaz listesini yollar. 4 sn ses gelmezse bağlantı
 * kopmuş sayılır. Dinleyici ana görevde çağrılır.
 */
final class Link {
    interface Listener {
        void onLink(boolean connected);
        void onState(Proto.State s);
        void onDevices(List<Proto.Dev> devs, int online);
        void onMapFromCard(VaneMap m);
        void onMapSent(boolean ok);
        void onCalibrated(int room, int rssi, boolean ok);
        void onHunt(Proto.Hunt h);
        void onNodes(Proto.Nodes n);
    }

    private final Context ctx;
    private final Listener ls;
    private final Handler ui = new Handler(Looper.getMainLooper());
    private final Object sendLock = new Object();
    private DatagramSocket sock;
    private Thread rx, tx;
    private WifiManager.WifiLock wifiLock;
    private volatile boolean running;
    private volatile InetAddress target;
    volatile boolean connected;
    volatile long lastRx;
    volatile int fwBuild, cardMapVer;

    // cihaz sayfaları birleştirilir
    private final List<Proto.Dev> pageBuf = new ArrayList<>();
    private int pageTotal = -1;
    // harita gönderimi
    private volatile byte[] mapOut;
    private volatile int mapOutVer;
    private volatile boolean[] mapAcked;
    private volatile int mapTries;
    // haritayı karttan alma
    private byte[] mapIn;
    private int mapInVer = -1, mapInCnt, mapInGot;

    Link(Context ctx, Listener ls) {
        this.ctx = ctx.getApplicationContext();
        this.ls = ls;
    }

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
            wifiLock = wm.createWifiLock(WifiManager.WIFI_MODE_FULL_HIGH_PERF, "gozcu");
            wifiLock.setReferenceCounted(false);
            wifiLock.acquire();
        }
        rx = new Thread(this::rxLoop, "gozcu-al");
        rx.start();
        tx = new Thread(this::txLoop, "gozcu-yolla");
        tx.start();
    }

    void stop() {
        if (!running) return;
        running = false;
        if (sock != null) sock.close();
        try {
            if (rx != null) rx.join(500);
            if (tx != null) tx.join(500);
        } catch (InterruptedException ignored) {
        }
        if (wifiLock != null && wifiLock.isHeld()) wifiLock.release();
        setConnected(false);
        target = null;
    }

    // ---------------------------------------------------------------- komutlar (her görevden)
    void arm(boolean on) {
        byte[] b = Proto.head('A', 1);
        b[4] = (byte) (on ? 1 : 0);
        sendAsync(b);
    }

    void relearn() {
        sendAsync(Proto.head('L', 0));
    }

    void sens(int s) {
        byte[] b = Proto.head('T', 1);
        b[4] = (byte) s;
        sendAsync(b);
    }

    void scan() {
        sendAsync(Proto.head('S', 0));
    }

    void requestMap() {
        mapInVer = -1;
        sendAsync(Proto.head('R', 0));
    }

    void calibrate(int room) {
        byte[] b = Proto.head('C', 1);
        b[4] = (byte) room;
        sendAsync(b);
    }

    void rename(byte[] mac, String name) {
        byte[] nb = VaneMap.trimUtf8(name, 40);
        byte[] b = Proto.head('N', 7 + nb.length);
        System.arraycopy(mac, 0, b, 4, 6);
        b[10] = (byte) nb.length;
        System.arraycopy(nb, 0, b, 11, nb.length);
        sendAsync(b);
    }

    /** Masa modu ('D') */
    void desk(boolean on) {
        byte[] b = Proto.head('D', 1);
        b[4] = (byte) (on ? 1 : 0);
        sendAsync(b);
    }

    /** Yön bul ('U'): op 0 bitir, 1 dönerek, 2 telefon pusulasıyla, 3 sıcak-soğuk */
    void hunt(int op, byte[] mac) {
        byte[] b = Proto.head('U', 7);
        b[4] = (byte) op;
        System.arraycopy(mac, 0, b, 5, 6);
        sendAsync(b);
    }

    /** Pusula ('Y'): 0 kuzey, saat yönü */
    void compass(int deg) {
        deg = ((deg % 360) + 360) % 360;
        byte[] b = Proto.head('Y', 2);
        b[4] = (byte) deg;
        b[5] = (byte) (deg >> 8);
        sendAsync(b);
    }

    /** Telefonun duyduğu Bluetooth cihazları ('B'), en çok 16 */
    void ble(List<Ble.Seen> list) {
        int k = Math.min(16, list.size());
        int len = 1;
        byte[][] names = new byte[k][];
        for (int i = 0; i < k; i++) {
            names[i] = VaneMap.trimUtf8(list.get(i).name == null ? "" : list.get(i).name, 20);
            len += 9 + names[i].length;
        }
        byte[] b = Proto.head('B', len);
        int p = 4;
        b[p++] = (byte) k;
        for (int i = 0; i < k; i++) {
            Ble.Seen e = list.get(i);
            System.arraycopy(e.addr, 0, b, p, 6);
            p += 6;
            b[p++] = (byte) Math.round(e.kf.x);
            b[p++] = (byte) (e.approaching() ? 1 : 0);
            b[p++] = (byte) names[i].length;
            System.arraycopy(names[i], 0, b, p, names[i].length);
            p += names[i].length;
        }
        sendAsync(b);
    }

    /** Haritayı parça parça yollar; kart her parçayı onaylar, onaylanmayan yinelenir */
    void sendMap(VaneMap m) {
        byte[] data = m.encode();
        int cnt = (data.length + Proto.CHUNK - 1) / Proto.CHUNK;
        mapAcked = new boolean[cnt];
        mapOutVer = m.ver;
        mapTries = 0;
        mapOut = data;
    }

    private void sendAsync(byte[] b) {
        new Thread(() -> send(b, b.length, target)).start();  // ana görevde ağ yasak
    }

    private void send(byte[] b, int n, InetAddress to) {
        if (to == null || sock == null) return;
        synchronized (sendLock) {
            try {
                sock.send(new DatagramPacket(b, n, to, Proto.PORT));
            } catch (Exception ignored) {
            }
        }
    }

    private InetAddress subnetBroadcast() {
        try {
            WifiManager wm = (WifiManager) ctx.getSystemService(Context.WIFI_SERVICE);
            if (wm == null) return null;
            DhcpInfo d = wm.getDhcpInfo();
            if (d == null || d.ipAddress == 0) return null;
            int mask = d.netmask != 0 ? d.netmask : 0x00FFFFFF;
            int bc = (d.ipAddress & mask) | ~mask;
            byte[] q = {(byte) bc, (byte) (bc >> 8), (byte) (bc >> 16), (byte) (bc >> 24)};
            return InetAddress.getByAddress(q);
        } catch (Exception e) {
            return null;
        }
    }

    private byte[] chunk(byte[] data, int ver, int idx) {
        int cnt = (data.length + Proto.CHUNK - 1) / Proto.CHUNK;
        int off = idx * Proto.CHUNK, len = Math.min(Proto.CHUNK, data.length - off);
        byte[] b = Proto.head('M', 6 + len);
        b[4] = (byte) ver;
        b[5] = (byte) (ver >> 8);
        b[6] = (byte) idx;
        b[7] = (byte) cnt;
        b[8] = (byte) len;
        b[9] = (byte) (len >> 8);
        System.arraycopy(data, off, b, 10, len);
        return b;
    }

    // ---------------------------------------------------------------- gönderim görevi
    private void txLoop() {
        long helloAt = 0;
        while (running) {
            long now = SystemClock.elapsedRealtime();
            if (now - helloAt >= 1000) {
                helloAt = now;
                byte[] h = Proto.head('H', 2);
                h[4] = (byte) Proto.APP_VER;
                h[5] = (byte) (Proto.APP_VER >> 8);
                if (target != null) send(h, h.length, target);
                else {
                    try {
                        send(h, h.length, InetAddress.getByName("255.255.255.255"));
                    } catch (Exception ignored) {
                    }
                    InetAddress sb = subnetBroadcast();
                    if (sb != null) send(h, h.length, sb);
                }
                if (connected && now - lastRx > 4000) {
                    setConnected(false);
                    target = null;
                }
            }
            byte[] mo = mapOut;
            boolean[] ack = mapAcked;
            if (mo != null && ack != null && target != null) {
                boolean all = true;
                for (int i = 0; i < ack.length; i++)
                    if (!ack[i]) {
                        all = false;
                        byte[] c = chunk(mo, mapOutVer, i);
                        send(c, c.length, target);
                    }
                if (all) {  // parçalar alındı, "kaydedildi" onayı bekleniyor: son parça yinelenir
                    byte[] c = chunk(mo, mapOutVer, ack.length - 1);
                    send(c, c.length, target);
                }
                if (++mapTries > 25) {
                    mapOut = null;
                    mapAcked = null;
                    ui.post(() -> ls.onMapSent(false));
                }
            }
            SystemClock.sleep(mo != null ? 250 : 100);
        }
    }

    private void setConnected(boolean c) {
        if (connected == c) return;
        connected = c;
        ui.post(() -> ls.onLink(c));
    }

    // ---------------------------------------------------------------- alım
    private void rxLoop() {
        byte[] buf = new byte[2048];
        DatagramPacket p = new DatagramPacket(buf, buf.length);
        while (running) {
            try {
                p.setLength(buf.length);
                sock.receive(p);
            } catch (Exception e) {
                continue;
            }
            int n = p.getLength();
            char t = Proto.type(buf, n);
            if (t == 0) continue;
            if (t == 'W') {
                target = p.getAddress();
                Proto.R r = new Proto.R(buf, 4, n);
                fwBuild = r.u16();
                cardMapVer = r.u16();
            } else if (target == null || !target.equals(p.getAddress())) continue;
            lastRx = SystemClock.elapsedRealtime();
            setConnected(true);
            handle(t, buf, n);
        }
    }

    private void handle(char t, byte[] b, int n) {
        Proto.R r = new Proto.R(b, 4, n);
        switch (t) {
            case 'n': {
                Proto.State s = Proto.State.parse(b, n);
                if (s != null) ui.post(() -> ls.onState(s));
                break;
            }
            case 'd': {
                int total = r.u8(), online = r.u8(), start = r.u8(), cnt = r.u8();
                if (r.bad) break;
                if (start == 0) {
                    pageBuf.clear();
                    pageTotal = total;
                }
                if (start != pageBuf.size() || total != pageTotal) break;
                for (int i = 0; i < cnt; i++) {
                    Proto.Dev d = Proto.parseDev(r);
                    if (d == null) break;
                    pageBuf.add(d);
                }
                if (pageBuf.size() >= total) {
                    List<Proto.Dev> out = new ArrayList<>(pageBuf);
                    ui.post(() -> ls.onDevices(out, online));
                }
                break;
            }
            case 'k': {
                int ver = r.u16(), idx = r.u8(), st = r.u8();
                boolean[] ack = mapAcked;
                if (r.bad || ver != mapOutVer || ack == null) break;
                if (st == 0) {
                    mapOut = null;
                    mapAcked = null;
                    ui.post(() -> ls.onMapSent(false));
                } else if (st == 2) {
                    mapOut = null;
                    mapAcked = null;
                    ui.post(() -> ls.onMapSent(true));
                } else if (idx < ack.length) ack[idx] = true;
                break;
            }
            case 'm': {
                int ver = r.u16(), idx = r.u8(), cnt = r.u8(), len = r.u16();
                if (r.bad || cnt < 1 || cnt > 16 || idx >= cnt || len > Proto.CHUNK) break;
                if (ver != mapInVer || mapIn == null || cnt != mapInCnt) {
                    mapInVer = ver;
                    mapInCnt = cnt;
                    mapInGot = 0;
                    mapIn = new byte[cnt * Proto.CHUNK];
                }
                byte[] d = r.take(len);
                System.arraycopy(d, 0, mapIn, idx * Proto.CHUNK, d.length);
                mapInGot |= 1 << idx;
                if (mapInGot == (1 << cnt) - 1) {
                    VaneMap m = VaneMap.decode(mapIn, VaneMap.BYTES);
                    mapIn = null;
                    if (m != null) ui.post(() -> ls.onMapFromCard(m));
                }
                break;
            }
            case 'y': {
                Proto.Hunt h = Proto.Hunt.parse(r);
                if (h != null) ui.post(() -> ls.onHunt(h));
                break;
            }
            case 'e': {
                Proto.Nodes o = Proto.Nodes.parse(r);
                if (o != null) ui.post(() -> ls.onNodes(o));
                break;
            }
            case 'c': {
                int room = r.u8(), rssi = r.i8(), st = r.u8();
                if (!r.bad) ui.post(() -> ls.onCalibrated(room, rssi, st == 1));
                break;
            }
            default:
                break;
        }
    }

    static String text(byte[] b) {
        return new String(b, StandardCharsets.UTF_8);
    }
}
