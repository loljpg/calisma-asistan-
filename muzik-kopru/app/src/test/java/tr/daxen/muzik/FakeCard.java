package tr.daxen.muzik;

import java.net.DatagramPacket;
import java.net.DatagramSocket;
import java.net.InetAddress;
import java.net.InetSocketAddress;
import java.util.ArrayList;
import java.util.HashMap;
import java.util.List;
import java.util.Map;
import java.util.TreeSet;

/** Kartın ağdaki yüzü, en yalın haliyle (gerçek kart koduyla sınama firmware/test/host'ta) */
final class FakeCard extends Thread {
    static final String IP = "127.0.0.2";
    private final DatagramSocket s;
    private InetAddress phone;
    private int port;
    private final TreeSet<Long> have = new TreeSet<>();
    private long base;
    private int epoch = -1;
    private long asked;
    private int cmdId;
    private byte[] cmd;
    volatile boolean stop, headphones = true;
    volatile int want = 4;
    // görülenler
    volatile String title = "", artist = "", app = "", note = "";
    volatile int flags, src, gen, audioGen, audio, metaVer, lyrVer, covVer, lyrics;
    volatile byte[] cover;
    private int covParts;
    final Map<Integer, List<String>> lists = new HashMap<>();
    volatile int listReq = -1, listStatus = -1;

    FakeCard() throws Exception {
        super("kart");
        s = new DatagramSocket(null);
        s.setReuseAddress(true);
        s.bind(new InetSocketAddress(InetAddress.getByName(IP), Wire.PORT));
        s.setSoTimeout(10);
        start();
    }

    private void tx(byte[] b) throws Exception {
        if (phone != null) s.send(new DatagramPacket(b, b.length, phone, port));
    }

    private static String str(byte[] b, int[] at) {
        int n = b[at[0]] & 255;
        String r = new String(b, at[0] + 1, n, java.nio.charset.StandardCharsets.UTF_8);
        at[0] += n + 1;
        return r;
    }

    synchronized void command(int op, int... d) {
        byte[] b = new byte[d.length];
        for (int i = 0; i < d.length; i++) b[i] = (byte) d[i];
        command(op, b);
    }

    synchronized void command(int op, byte[] d) {
        byte[] b = Wire.head('c', 77, 12 + d.length);
        cmdId = cmdId % 255 + 1;
        b[8] = (byte) cmdId;
        b[9] = (byte) op;
        b[10] = (byte) d.length;
        System.arraycopy(d, 0, b, 12, d.length);
        cmd = b;
    }

    void find(int req, int kind, String q) {
        byte[] t = q.getBytes(java.nio.charset.StandardCharsets.UTF_8), b = new byte[2 + t.length];
        b[0] = (byte) req;
        b[1] = (byte) kind;
        System.arraycopy(t, 0, b, 2, t.length);
        command(Wire.OP_FIND, b);
    }

    boolean busy() {
        return cmd != null;
    }

    @Override
    public void run() {
        byte[] b = new byte[2048];
        long stat = 0;
        while (!stop) {
            try {
                DatagramPacket p = new DatagramPacket(b, b.length);
                try {
                    s.receive(p);
                    rx(b, p);
                } catch (java.net.SocketTimeoutException ignored) {
                }
                long now = System.nanoTime() / 1000000;
                if (phone == null || now - stat < 40) continue;
                stat = now;
                byte[] f = Wire.head('f', 77, 36);
                Wire.p32(f, 8, (int) base);
                Wire.p16(f, 12, epoch);
                f[14] = 14;
                f[15] = (byte) ((headphones ? 1 : 0) | 2 | want);
                f[28] = (byte) metaVer;
                f[29] = (byte) lyrVer;
                f[30] = (byte) covVer;
                Wire.p32(f, 20, 60);
                f[34] = (byte) (epoch >= 0 ? 1 : 0);
                tx(f);
                synchronized (this) {
                    if (cmd != null) tx(cmd);
                }
            } catch (Exception e) {
                if (!stop) throw new RuntimeException(e);
            }
        }
        s.close();
    }

    private void rx(byte[] b, DatagramPacket p) throws Exception {
        int n = p.getLength();
        char t = Wire.type(b, n);
        if (t == 'H') {
            phone = p.getAddress();
            port = p.getPort();
            if (asked == 0) asked = System.nanoTime();
            boolean yes = Wire.u32(b, 4) == 77 || System.nanoTime() - asked > 1500000000L;
            byte[] w = Wire.head('w', 0, 16);
            w[8] = (byte) (yes ? 1 : 2);
            w[9] = 14;
            Wire.p16(w, 10, 200);
            Wire.p32(w, 12, yes ? 77 : 0);
            tx(w);
            if (!yes) phone = null;
            return;
        }
        if (Wire.u32(b, 4) != 77) return;
        if (t == 'A') {
            int ep = Wire.u16(b, 12);
            if (ep != epoch) {
                epoch = ep;
                base = 0;
                have.clear();
            }
            long seq = Wire.u32(b, 8);
            if (seq >= base) have.add(seq);
            while (have.remove(base)) base++;
            audio++;
            audioGen = b[22] & 255;
        } else if (t == 'M') {
            int[] at = {20};
            title = str(b, at);
            artist = str(b, at);
            app = str(b, at);
            note = str(b, at);
            flags = b[9];
            gen = b[10] & 255;
            src = b[11];
            metaVer = b[8] & 255;
        } else if (t == 'L') {
            lyrVer = b[9] & 255;
            lyrics = Wire.u16(b, 12);
        } else if (t == 'C') {
            covParts |= 1 << b[9];
            if (covParts == 3) {
                covParts = 0;
                covVer = b[8] & 255;
            }
        } else if (t == 'S') {
            List<String> r = new ArrayList<>();
            int[] at = {12};
            for (int i = 0; i < b[10]; i++) {
                at[0]++;
                r.add(str(b, at) + "|" + str(b, at));
            }
            synchronized (lists) {
                lists.put(b[8] & 255, r);
            }
            listStatus = b[9];
            listReq = b[8] & 255;
        } else if (t == 'K') {
            synchronized (this) {
                if (cmd != null && cmd[8] == b[8]) cmd = null;
            }
        }
    }
}
