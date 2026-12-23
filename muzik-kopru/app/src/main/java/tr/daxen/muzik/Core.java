package tr.daxen.muzik;

import java.util.ArrayList;
import java.util.List;

/**
 * Kartla konuşma: bulma, eşleşme, şarkı bilgisi, söz, kapak, liste, komutlar; ses Sender'dan geçer. Android'siz ve
 * ağ yuvasından bağımsız: rx() ve tick() ağ görevinden çağrılır. Bilgisayarda kartın gerçek koduna karşı denenir
 * (firmware/test/host/akis_ui.cpp kopru + AkisKopru.java).
 * Kart ne aldığını durum paketinde söyler (metaVer, lyrVer, cover); söyleyene dek yeniden yollanır.
 */
final class Core {
    interface Host {
        /** to: 0 karta, 1 yerel ağdaki herkese */
        void send(byte[] b, int n, int to);

        void saveKey(int key);

        /** Karttan komut (ağ görevinde): op Wire.OP_*, d yükün tamamı */
        void command(int op, byte[] d);

        void linkChanged();
    }

    static final int NONE = 0, SEARCHING = 1, ASKING = 2, REFUSED = 3, LINKED = 4;

    private final Host host;
    final Sender sender;
    private final int app;
    private final String name;
    private volatile int key;
    volatile int state = SEARCHING;
    volatile Wire.Status st;     // kartın son durumu
    volatile long statusAt;      // son durum paketi
    volatile int cardFw;
    private long helloAt, metaAt, lyrAt, covAt, listAt, askAt;
    private int listTries, lastCmd = -1;
    private long lastCmdAt;
    // içerik
    private int metaVer, lyrVer, covVer, gen, flags, src;
    private String title = "", artist = "", from = "", note = "";
    private long dur, pos, posAt;
    private int[] lyrMs;
    private String[] lyrText;
    private int lyrFrom, lyrCount;
    private byte[] cover, list;

    Core(Host host, int key, int app, String name) {
        this.host = host;
        this.key = key;
        this.app = app;
        this.name = name;
        sender = new Sender((b, n) -> host.send(b, n, 0));
        sender.setKey(key);
    }

    boolean paired() {
        return key != 0;
    }

    boolean linked() {
        return state == LINKED;
    }

    /** Kulaklık bağlı ve kart ses alıyor */
    boolean ready() {
        Wire.Status s = st;
        return state == LINKED && s != null && (s.flags & 1) != 0;
    }

    /** Kartta "çal" seçili */
    boolean wants() {
        Wire.Status s = st;
        return s == null || (s.flags & 4) != 0;
    }

    int gen() {
        return gen;
    }

    synchronized void forget() {
        key = 0;
        sender.setKey(0);
        host.saveKey(0);
        setState(SEARCHING);
    }

    private void setState(int s) {
        if (state == s) return;
        state = s;
        if (s == LINKED) {  // kart yeniden başlamış olabilir: her şey baştan
            metaVer = next(metaVer);
            lyrVer = next(lyrVer);
            covVer = next(covVer);
            metaAt = lyrAt = covAt = 0;
        }
        host.linkChanged();
    }

    private static int next(int v) {
        return v % 255 + 1;
    }

    /** Yeni şarkı numarası (bilgisi hazırlanmadan önce alınabilir; ses paketleri bunu taşır) */
    synchronized int newGen() {
        gen = next(gen);
        lyrMs = null;
        lyrText = null;
        lyrFrom = lyrCount = 0;
        lyrVer = next(lyrVer);
        cover = null;
        return gen;
    }

    synchronized void meta(int flags, int src, String title, String artist, String from, String note, long dur, long pos, long now) {
        flags = flags & 7 | (cover != null ? 8 : 0);
        boolean same = flags == this.flags && src == this.src && title.equals(this.title) && artist.equals(this.artist) && from.equals(this.from)
                && note.equals(this.note) && Math.abs(dur - this.dur) < 1500 && Math.abs(pos - posNow(now)) < 2500 && metaGen == gen;
        this.pos = pos;
        this.posAt = now;
        if (same) return;
        this.flags = flags;
        this.src = src;
        this.title = title;
        this.artist = artist;
        this.from = from;
        this.note = note;
        this.dur = dur;
        metaGen = gen;
        metaVer = next(metaVer);
        metaAt = 0;
    }

    private int metaGen = -1;

    private long posNow(long now) {
        return (flags & 1) != 0 ? pos + (now - posAt) : pos;
    }

    /** Sözler geldi (ms artan). forGen eski şarkınınsa atılır. ms null: söz yok */
    synchronized void lyrics(int forGen, int[] ms, String[] text) {
        if (forGen != gen) return;
        lyrMs = ms;
        lyrText = text;
        lyrFrom = 0;
        lyrCount = 0;
        lyrVer = next(lyrVer);
        lyrAt = 0;
    }

    /** Kapak: Cover.pack'ten 2560 bayt */
    synchronized void cover(int forGen, byte[] art) {
        if (forGen != gen || art == null) return;
        cover = art;
        covVer = next(covVer);
        covAt = 0;
        flags |= 8;
        metaVer = next(metaVer);
        metaAt = 0;
    }

    synchronized void list(int req, int status, List<Wire.Row> rows) {
        list = Wire.list(key, req, status, rows);
        listTries = 0;
        listAt = 0;
    }

    void error(int req, String msg) {
        List<Wire.Row> r = new ArrayList<>();
        r.add(new Wire.Row(0, msg, ""));
        list(req, 3, r);
    }

    /** true: bizim karttan (adresi saklanır) */
    boolean rx(byte[] b, int n, long now) {
        char t = Wire.type(b, n);
        if (t == 0) return false;
        int k = Wire.u32(b, 4);
        if (t == 'w') {
            if (n < 16) return false;
            int s = b[8];
            cardFw = Wire.u16(b, 10);
            int got = Wire.u32(b, 12);
            if (s == 4) {  // "buradayım" yayını: merhaba artık doğrudan ona da gider
                helloAt = Math.min(helloAt, now - 900);
                return state != LINKED;
            }
            if (s == 1) {
                if (got == 0) return false;
                if (got != key) {
                    if (state == LINKED) return false;
                    key = got;
                    sender.setKey(got);
                    host.saveKey(got);
                }
                statusAt = now;
                setState(LINKED);
                return true;
            }
            if (state != LINKED) {
                askAt = now;
                setState(s == 2 ? ASKING : REFUSED);
            }
            return state != LINKED;
        }
        if (key == 0 || k != key) return false;
        if (t == 'f') {
            Wire.Status s = Wire.Status.parse(b, n);
            if (s == null) return false;
            st = s;
            cardFw = s.fw;
            statusAt = now;
            setState(LINKED);
            sender.status(s, now);
            return true;
        }
        if (t == 'c' && n >= 12 && n >= 12 + Wire.u8(b, 10)) {
            int id = Wire.u8(b, 8);
            byte[] a = Wire.ack(key, id);
            host.send(a, a.length, 0);
            if (id != lastCmd || now - lastCmdAt > 4000) {  // kart yanıt alana dek aynı komutu ~3,6 sn yineler
                lastCmd = id;
                lastCmdAt = now;
                host.command(Wire.u8(b, 9), java.util.Arrays.copyOfRange(b, 12, 12 + Wire.u8(b, 10)));
            }
            return true;
        }
        return false;
    }

    /** ~5 ms'de bir */
    void tick(long now) {
        if (state == LINKED && now - statusAt > 5000) {
            setState(SEARCHING);
        }
        if ((state == ASKING || state == REFUSED) && now - askAt > 6000) setState(SEARCHING);
        if (now - helloAt >= 1000) {
            helloAt = now;
            byte[] h = Wire.hello(key, app, name);
            if (state != LINKED) host.send(h, h.length, 1);
            host.send(h, h.length, 0);
        }
        if (state != LINKED) return;
        if (ready()) sender.pump(now);
        Wire.Status s = st;
        if (s == null) return;
        byte[] out = null, out2 = null;
        synchronized (this) {
            if (metaGen == gen && s.metaVer != metaVer && now - metaAt > 150) {
                metaAt = now;
                out = Wire.meta(key, metaVer, flags, gen, src, dur, posNow(now), title, artist, from, note);
            } else if (cover != null && s.cover != covVer && now - covAt > 200) {
                covAt = now;
                out = Wire.cover(key, covVer, gen, 0, cover);
                out2 = Wire.cover(key, covVer, gen, 1, cover);
            } else if (now - lyrAt > 150) {
                slide(now);
                if (s.lyrVer != lyrVer) {
                    lyrAt = now;
                    out = Wire.lyrics(key, gen, lyrVer, lyrMs, lyrText, lyrFrom);
                    lyrCount = Wire.u8(out, 14);
                }
            }
            if (out == null && list != null && listTries < 5 && now - listAt > 60L << listTries) {
                listAt = now;
                listTries++;
                Wire.p32(list, 4, key);
                out = list;
            }
        }
        if (out != null) host.send(out, out.length, 0);
        if (out2 != null) host.send(out2, out2.length, 0);
    }

    /** Çalınan satır penceresinin sonuna yaklaştıysa (ya da dışındaysa) yeni pencere */
    private void slide(long now) {
        if (lyrMs == null || lyrCount == 0) return;
        long p = posNow(now) + 200;
        int i = 0;
        while (i < lyrMs.length && lyrMs[i] <= p) i++;
        i--;  // söylenen satır
        int end = lyrFrom + lyrCount;
        if (i >= lyrFrom - 1 && (i < end - 3 || end >= lyrMs.length)) return;
        int f = Math.max(0, i - 2);
        if (f == lyrFrom) return;
        lyrFrom = f;
        lyrVer = next(lyrVer);
    }
}
