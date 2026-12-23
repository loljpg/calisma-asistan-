package tr.daxen.muzik;

/**
 * Sesin karta gidişi: örnekler 256'lık çerçevelere, çerçeveler paketlere dönüşür. Kart halkasında yer oldukça paket
 * gider; kartın eksik dediği yeniden yollanır. Ağ yetişmiyorsa kalite kendiliğinden düşer, düzelince artar.
 * Tek kilitle korunur; Android'siz (firmware/test/host/AkisKopru.java bilgisayarda kartın koduna karşı dener).
 */
final class Sender {
    interface Out {
        void send(byte[] b, int n);
    }

    /** Çerçeve başına en çok sözcük: ~138, 172, 213, 255 kbps */
    static final int[] STEPS = {26, 32, 40, 48};
    static final int QUEUE = 160;  // kartın halkasının dışında telefonda bekleyen paket (~8 sn)

    private static final class Pkt {
        byte[] b;
        int n, frames;
        long sentAt;
        int tries;
        boolean acked;
    }

    private final Out out;
    private final Encoder enc = new Encoder();
    private final java.util.ArrayDeque<Pkt> queue = new java.util.ArrayDeque<>();
    private final Pkt[] window = new Pkt[Wire.MAX_SLOTS];
    private int key, epoch = new java.util.Random().nextInt(0x10000), gen;
    private long nextSeq, base;           // sıradaki numara; kartın beklediği
    private int slots = 8;
    private boolean cardOnEpoch;
    // doldurulan paket
    private byte[] cur;
    private int curFrames, curWords, curMs;
    private final int[] frameLen = new int[64];
    private final int[] words = new int[Wire.PAYW];
    // ayar
    private int step = 2, lastUnder = -1, lastSkip = -1;
    private long calmAt, rttMs = 60, statusAt, lastNew, moveAt;
    int queuedFrames;
    // sayaçlar (tanı)
    long sent, resent;
    int under, skipped, cardLevel;

    Sender(Out out) {
        this.out = out;
    }

    synchronized void setKey(int k) {
        key = k;
    }

    int kbps() {
        return STEPS[step] * 32 * 44100 / 256 / 1000;
    }

    synchronized int epoch() {
        return epoch;
    }

    /** Yeni akış: kartın halkası boşalır (şarkı atlama, sarma, başka kaynak) */
    synchronized void restart(int gen) {
        epoch = (epoch + 1) & 0xFFFF;
        this.gen = gen;
        queue.clear();
        java.util.Arrays.fill(window, null);
        nextSeq = base = 0;
        cur = null;
        curFrames = curWords = 0;
        queuedFrames = 0;
        cardOnEpoch = false;
        enc.reset();
    }

    /** Akış sürerken şarkı değişti (kendiliğinden sıradaki): halka boşalmaz, paketler yeni numarayı taşır */
    synchronized void track(int gen) {
        if (gen == this.gen) return;
        flush(false);
        this.gen = gen;
    }

    /** Telefonda bekleyen ses, ms */
    synchronized int queuedMs() {
        return queuedFrames * 256 * 10 / 441;
    }

    /** Kartta ve telefonda bekleyen bütün ses, ms */
    synchronized int bufferedMs() {
        int f = queuedFrames + curFrames;
        for (long q = base; q < nextSeq; q++) if (at(q) != null) f += at(q).frames;
        return f * 256 * 10 / 441;
    }

    /** Kartın halkası dolunca tuttuğu ses, ms (şimdiki kalitede) */
    synchronized int capacityMs() {
        int perPacket = Math.min(14, Wire.PAYW * 4 / (STEPS[step] * 4 + 1));
        return slots * perPacket * 256 * 10 / 441;
    }

    synchronized boolean full() {
        return queue.size() >= QUEUE;
    }

    /** 256 stereo örnek; ms: bu örneklerin şarkıdaki yeri. false: kuyruk dolu, atıldı */
    synchronized boolean frame(short[] pcm, int off, long ms) {
        if (queue.size() >= QUEUE) return false;
        int n = enc.frame(pcm, off, STEPS[step]);
        if (curFrames == 64 || (curFrames + 4) / 4 + curWords + n > Wire.PAYW) flush(false);
        if (curFrames == 0) curMs = (int) ms;
        System.arraycopy(enc.out, 0, words, curWords, n);
        curWords += n;
        frameLen[curFrames++] = n;
        if (curFrames >= 14) flush(false);  // en çok ~81 ms: yalın müzikte paket gecikmesin
        return true;
    }

    /** Doldurulan paketi kapatır; last: akış burada biter (kart kalanı beklemeden çalar) */
    synchronized void flush(boolean last) {
        if (curFrames == 0) return;
        int tab = (curFrames + 3) / 4, total = tab + curWords;
        byte[] b = Wire.head('A', 0, Wire.AHDR + total * 4);
        Wire.p16(b, 12, epoch);
        b[14] = (byte) curFrames;
        b[15] = (byte) (last ? 1 : 0);
        Wire.p32(b, 16, curMs);
        Wire.p16(b, 20, total);
        b[22] = (byte) gen;
        for (int i = 0; i < curFrames; i++) b[Wire.AHDR + i] = (byte) frameLen[i];
        for (int i = 0, p = Wire.AHDR + tab * 4; i < curWords; i++, p += 4) Wire.p32(b, p, words[i]);
        Pkt k = new Pkt();
        k.b = b;
        k.n = b.length;
        k.frames = curFrames;
        queue.add(k);
        queuedFrames += curFrames;
        curFrames = curWords = 0;
    }

    /** Kartın durumu geldi */
    synchronized void status(Wire.Status s, long now) {
        slots = Math.max(1, Math.min(Wire.MAX_SLOTS, s.slots));
        statusAt = now;
        cardLevel = s.level;
        int ahead = (short) (s.epoch - epoch);
        if (s.open && ahead > 0) {  // uygulama yeniden başlamış, kart eski akışın numarasında: onun ötesinden sürülür
            epoch = s.epoch;
            restart(gen);
            return;
        }
        if (!s.open || ahead != 0) {
            if (cardOnEpoch) restart(gen);  // kart yeniden başlamış
            return;
        }
        cardOnEpoch = true;
        // Yolluyoruz ama kartta ses yok. Kartın yeri bizimkinden gerideyse yeniden başlayıp yoldaki eski paketle
        // açılmıştır: pencereler hiç buluşmaz
        if (s.base > base || s.level > 0 || nextSeq == base) moveAt = now;
        else if (now - moveAt > (s.base < base ? 400 : 2500)) {
            moveAt = now;
            restart(gen);
            return;
        }
        if (s.base > base) base = Math.min(s.base, nextSeq);
        for (int i = 0; i < slots; i++) {
            Pkt p = i < 32 && (s.bitmap >>> i & 1) != 0 ? at(s.base + i) : null;
            if (p != null && !p.acked) {
                p.acked = true;
                if (p.tries == 1) rttMs = (rttMs * 7 + Math.max(5, Math.min(600, now - p.sentAt))) / 8;
            }
        }
        // Kalite: ses kesildiyse ya da paket atlandıysa hemen bir basamak iner; 40 sn sorunsuzsa çıkar
        if (lastUnder >= 0 && (s.under != lastUnder || s.skipped != lastSkip)) {
            under += (s.under - lastUnder) & 0xFFFF;
            skipped += (s.skipped - lastSkip) & 0xFFFF;
            if (step > 0 && now - calmAt > 3000) step--;
            calmAt = now;
        } else if (now - calmAt > 40000) {
            if (step < STEPS.length - 1 && queuedMs() < 400) step++;
            calmAt = now;
        }
        lastUnder = s.under;
        lastSkip = s.skipped;
    }

    private Pkt at(long seq) {
        return seq >= base && seq < nextSeq ? window[(int) (seq % window.length)] : null;
    }

    private void emit(Pkt p, long now) {
        Wire.p32(p.b, 4, key);
        p.sentAt = now;
        p.tries++;
        out.send(p.b, p.n);
        sent++;
    }

    /** Gönderilecek varsa yollar (~5 ms'de bir çağrılır). Tek seferde en çok 3 paket: kartın alım tamponu küçük */
    synchronized void pump(long now) {
        int budget = 3;
        if (now - statusAt > 1500) {  // kart susmuş: birkaç paketle yoklanır
            if (now - lastNew < 300) return;
            budget = 1;
        }
        long rto = Math.max(70, rttMs * 2), top = -1;
        for (long q = nextSeq - 1; q >= base; q--)
            if (at(q) != null && at(q).acked) {
                top = q;
                break;
            }
        for (long q = base; q < nextSeq && budget > 0; q++) {
            Pkt p = at(q);
            if (p == null || p.acked) continue;
            long age = now - p.sentAt;
            if (age > (q < top ? Math.max(40, rttMs) : rto + 60)) {  // ardından gelen vardıysa kaybolmuştur
                emit(p, now);
                resent++;
                budget--;
            }
        }
        while (budget > 0 && !queue.isEmpty() && nextSeq < base + slots) {
            Pkt p = queue.poll();
            queuedFrames -= p.frames;
            Wire.p32(p.b, 8, (int) nextSeq);
            window[(int) (nextSeq % window.length)] = p;
            nextSeq++;
            emit(p, now);
            lastNew = now;
            budget--;
        }
    }
}
