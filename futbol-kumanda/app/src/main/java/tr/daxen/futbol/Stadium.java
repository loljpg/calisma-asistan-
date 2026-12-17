package tr.daxen.futbol;

import android.media.AudioAttributes;
import android.media.AudioFormat;
import android.media.AudioTrack;

import java.util.ArrayList;
import java.util.Random;

/**
 * Stadyum sesi: hiçbir ses dosyası yok, hepsi burada üretilir. Sürekli tribün uğultusu (biçimlendirilmiş gürültü,
 * yavaş dalgalanma; yüksekliği CYD'nin "heyecan" baytına göre), üstüne olay sesleri: vuruş (güce göre tok
 * ses), düdük, direk çınlaması, file hışırtısı, "ooo" (kıl payı), gol coşkusu, yuhalama.
 * Ses görevi kendi iş parçacığında 22 kHz akış olarak yazar; olaylar kuyruğa eklenir.
 */
final class Stadium {
    private static final int SR = 22050;
    private static final float TAU = (float) (Math.PI * 2);

    private volatile boolean running;
    private Thread th;
    volatile float hype;          // 0 … 1, CYD'den (top kaleye yakın, şut havada)
    volatile boolean attacking;   // top bizde ya da rakip yarıda: tribün biraz daha canlı
    volatile boolean active;      // maçta mı (değilse uğultu kısılır)
    volatile boolean on = true;

    private final ArrayList<Voice> pending = new ArrayList<>();
    private final ArrayList<Voice> voices = new ArrayList<>();
    private final Random rnd = new Random();

    // --- sesler ---
    private abstract static class Voice {
        int t, len;
        abstract float next();  // −1 … 1 civarı
        boolean done() { return t >= len; }
    }

    /** İki kutuplu bant geçiren süzgeç (gürültüden "insan sesi" rengi çıkarmak için). */
    private static final class Bp {
        float a1, a2, b0, z1, z2;
        void set(float f, float q) {
            float w = TAU * f / SR, al = (float) Math.sin(w) / (2 * q), c = (float) Math.cos(w), a0 = 1 + al;
            b0 = al / a0;
            a1 = -2 * c / a0;
            a2 = (1 - al) / a0;
        }
        float run(float x) {  // b1 = 0, b2 = −b0 (tepe kazancı 1)
            float y = b0 * (x - x2) - a1 * z1 - a2 * z2;
            x2 = x1;
            x1 = x;
            z2 = z1;
            z1 = y;
            return y;
        }
        float x1, x2;
    }

    private float noise() { return rnd.nextFloat() * 2 - 1; }

    /** Vuruş: düşen perdeli kısa sinüs (tok "küt") + kısa tık. */
    private final class Kick extends Voice {
        final float amp, f0;
        float ph;
        Kick(float pow) {
            amp = 0.35f + 0.65f * pow;
            f0 = 150 + 60 * pow;
            len = (int) (SR * (0.09f + 0.06f * pow));
        }
        float next() {
            float k = (float) t / len, env = (1 - k) * (1 - k);
            float f = f0 * (1 - 0.6f * k);
            ph += TAU * f / SR;
            float click = t < SR / 400 ? noise() * (1 - t / (SR / 400f)) * 0.6f : 0;
            t++;
            return amp * (env * (float) Math.sin(ph) + click);
        }
    }

    /** Düdük: ~2,9 kHz, hızlı titreşimli (bilyeli düdük) parçalar. */
    private final class Whistle extends Voice {
        final int[] segs;  // başla, bitir (örnek) çiftleri
        float ph, vph;
        Whistle(float... secs) {  // süre, ara, süre, …
            segs = new int[secs.length + 1];
            int p = 0;
            for (int i = 0; i < secs.length; i++) {
                segs[i] = p;
                p += (int) (secs[i] * SR);
            }
            segs[secs.length] = p;
            len = p;
        }
        float next() {
            int s = 0;
            while (s + 1 < segs.length && t >= segs[s + 1]) s++;
            boolean sound = (s & 1) == 0;
            float env = 0;
            if (sound) {
                int a = t - segs[s], b = segs[s + 1] - t;
                env = Math.min(1, Math.min(a, b) / (SR * 0.012f));
            }
            vph += TAU * 34 / SR;
            float f = 2900 + 260 * (float) Math.sin(vph);
            ph += TAU * f / SR;
            t++;
            return 0.32f * env * ((float) Math.sin(ph) + 0.25f * noise() * env);
        }
    }

    /** Direk: uyumsuz kısmi tonlar, uzun sönüm (metal çınlaması). */
    private final class Clang extends Voice {
        final float[] f = {520, 1235, 1880, 2655, 3420}, ph = new float[5], dec = {2.5f, 4, 5.5f, 7, 9};
        Clang() { len = SR; }
        float next() {
            float s = 0, sec = (float) t / SR;
            for (int i = 0; i < f.length; i++) {
                ph[i] += TAU * f[i] / SR;
                s += (float) Math.sin(ph[i]) * (float) Math.exp(-dec[i] * sec) / (i + 1.3f);
            }
            t++;
            return 0.55f * s;
        }
    }

    /** Süzülmüş gürültü patlaması: file hışırtısı, müdahale, kurtarış. */
    private final class Burst extends Voice {
        final Bp bp = new Bp();
        final float amp, atk;
        Burst(float f, float q, float secs, float amp, float atk) {
            bp.set(f, q);
            this.amp = amp;
            this.atk = atk;
            len = (int) (secs * SR);
        }
        float next() {
            float k = (float) t / len, a = Math.min(1, k / atk);
            float env = a * (1 - k) * (1 - k);
            t++;
            return amp * env * bp.run(noise()) * 6;
        }
    }

    /**
     * Tribün dalgası: kalabalık sesi (biçimlendirici bantlardan geçen gürültü), perdesi kayan. Gol coşkusu
     * (yükselip uzun süren), "ooo" (yükselip düşen, perde iner), yuhalama (alçak, homurtulu).
     */
    private final class Crowd extends Voice {
        final Bp f1 = new Bp(), f2 = new Bp(), f3 = new Bp();
        final float amp, fa, fb, rise;
        final boolean boo;
        float lfo;
        Crowd(float secs, float amp, float fa, float fb, float rise, boolean boo) {
            len = (int) (secs * SR);
            this.amp = amp;
            this.fa = fa;
            this.fb = fb;
            this.rise = rise;
            this.boo = boo;
        }
        float next() {
            float k = (float) t / len;
            if ((t & 63) == 0) {
                float f = fa + (fb - fa) * k;
                f1.set(f, boo ? 3 : 2.2f);
                f2.set(f * 2.4f, 3.5f);
                f3.set(f * 4.1f, 4);
            }
            float env = Math.min(1, k / rise) * (k < 0.6f ? 1 : (1 - k) / 0.4f);
            lfo += TAU * (boo ? 5.5f : 3.1f) / SR;
            float wob = 1 + (boo ? 0.35f : 0.15f) * (float) Math.sin(lfo);
            float n = noise();
            t++;
            return amp * env * wob * (f1.run(n) * 5 + f2.run(n) * 3 + (boo ? 0 : f3.run(n) * 1.5f));
        }
    }

    // --- tribün uğultusu (sürekli) ---
    private final Bp bed1 = new Bp(), bed2 = new Bp(), bed3 = new Bp();
    private float bedLvl, bedLfo, bedLfo2, lp;

    private float bed() {
        float target = active ? 0.10f + 0.42f * hype + (attacking ? 0.05f : 0) : 0.035f;
        bedLvl += (target - bedLvl) * 0.00012f;
        bedLfo += TAU * 0.13f / SR;
        bedLfo2 += TAU * 0.71f / SR;
        float sw = 1 + 0.18f * (float) Math.sin(bedLfo) + 0.07f * (float) Math.sin(bedLfo2);
        float n = noise();
        lp += (n - lp) * 0.08f;  // alçak geçiren: uzaktaki kalabalık
        float s = bed1.run(n) * 3.5f + bed2.run(n) * 2.2f + bed3.run(n) * 1.2f + lp * 0.9f;
        return bedLvl * sw * s;
    }

    // --- dışarıdan ---
    private void add(Voice v) {
        synchronized (pending) {
            if (pending.size() < 16) pending.add(v);
        }
    }

    /** CYD'nin 'S' paketi: tür (Proto.SN_*), değer, biz mi (1 biz, 0 rakip, 255 tarafsız). */
    void event(int kind, int param, int us) {
        if (!on) return;
        boolean mine = us == 1, theirs = us == 0;
        switch (kind) {
            case Proto.SN_KICK: add(new Kick(param / 255f)); break;
            case Proto.SN_WHISTLE: add(param == 1 ? new Whistle(0.5f) : new Whistle(0.22f)); break;
            case Proto.SN_WHISTLE_LONG:
                add(param == 1 ? new Whistle(0.3f, 0.12f, 0.3f, 0.12f, 0.9f) : new Whistle(0.25f, 0.12f, 0.7f));
                if (param == 1) add(new Crowd(4.5f, 0.10f, 380, 300, 0.15f, false));
                break;
            case Proto.SN_POST:
                add(new Clang());
                add(new Crowd(1.8f, 0.13f, 520, 330, 0.2f, false));  // "ooo"
                break;
            case Proto.SN_NET: add(new Burst(3200, 0.7f, 0.35f, 0.35f, 0.05f)); break;
            case Proto.SN_SAVE:
                add(new Burst(900, 1.2f, 0.12f, 0.45f, 0.03f));
                add(new Crowd(1.6f, 0.10f, 480, 360, 0.25f, false));  // alkış yerine "ohh"
                break;
            case Proto.SN_BLOCK:
            case Proto.SN_TACKLE: add(new Burst(320, 1.0f, 0.13f, 0.5f, 0.05f)); break;
            case Proto.SN_MISS: add(new Crowd(1.9f, 0.16f, 540, 320, 0.18f, false)); break;
            case Proto.SN_CARD: add(new Crowd(2.2f, 0.10f, 170, 150, 0.2f, true)); break;
            case Proto.SN_GOAL:
                if (theirs) {  // bizim tribün iner, rakip köşede bağırır
                    add(new Crowd(2.5f, 0.10f, 170, 140, 0.15f, true));
                    add(new Crowd(3.5f, 0.07f, 430, 380, 0.05f, false));
                } else {  // coşku: hızlı yükselen, uzun süren kalabalık
                    add(new Crowd(5.5f, mine ? 0.30f : 0.2f, 430, 520, 0.04f, false));
                    add(new Crowd(4.5f, mine ? 0.16f : 0.1f, 260, 300, 0.06f, false));
                }
                break;
            default: break;
        }
    }

    void start() {
        if (running) return;
        running = true;
        init();
        th = new Thread(this::loop, "stadyum");
        th.setPriority(Thread.MAX_PRIORITY);
        th.start();
    }

    void stop() {
        running = false;
        Thread t = th;
        if (t != null) {
            try {
                t.join(500);
            } catch (InterruptedException ignored) {
            }
        }
        th = null;
        synchronized (pending) {
            pending.clear();
        }
        voices.clear();
    }

    private float gain;

    /** Bir blok örnek üretir (ses görevi; sınamada doğrudan çağrılır). */
    void render(short[] buf) {
        synchronized (pending) {
            voices.addAll(pending);
            pending.clear();
        }
        float g = on ? 1 : 0;
        for (int i = 0; i < buf.length; i++) {
            gain += (g - gain) * 0.002f;
            float s = bed();
            for (int v = 0; v < voices.size(); v++) s += voices.get(v).next();
            s *= gain;
            s = s / (1 + Math.abs(s) * 0.6f);  // yumuşak sınırlama (patlamasın)
            buf[i] = (short) (Math.max(-1, Math.min(1, s)) * 30000);
        }
        for (int v = voices.size() - 1; v >= 0; v--)
            if (voices.get(v).done()) voices.remove(v);
    }

    /** Süzgeçlerin ayarı (start ve sınama). */
    void init() {
        bed1.set(420, 1.4f);
        bed2.set(950, 1.8f);
        bed3.set(2200, 2.5f);
    }

    private void loop() {
        int min = AudioTrack.getMinBufferSize(SR, AudioFormat.CHANNEL_OUT_MONO, AudioFormat.ENCODING_PCM_16BIT);
        AudioTrack at;
        try {
            at = new AudioTrack.Builder()
                    .setAudioAttributes(new AudioAttributes.Builder().setUsage(AudioAttributes.USAGE_GAME)
                            .setContentType(AudioAttributes.CONTENT_TYPE_SONIFICATION).build())
                    .setAudioFormat(new AudioFormat.Builder().setSampleRate(SR).setEncoding(AudioFormat.ENCODING_PCM_16BIT)
                            .setChannelMask(AudioFormat.CHANNEL_OUT_MONO).build())
                    .setBufferSizeInBytes(Math.max(min, 4096))
                    .setTransferMode(AudioTrack.MODE_STREAM)
                    .setPerformanceMode(AudioTrack.PERFORMANCE_MODE_LOW_LATENCY)
                    .build();
            at.play();
        } catch (Exception e) {
            running = false;
            return;
        }
        short[] buf = new short[256];
        while (running) {
            render(buf);
            at.write(buf, 0, buf.length);
        }
        try {
            at.stop();
        } catch (Exception ignored) {
        }
        at.release();
    }
}
