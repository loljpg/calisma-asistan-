package tr.daxen.muzik;

/**
 * Herhangi bir hızdaki sesi 44,1 kHz'e çevirir (Hermite ara değeri) ve 256'lık çerçevelerle verir. Yakalamada ve
 * canlı radyoda telefonun saatiyle kulaklığınki tam eş değildir; bekleyen ses hedefin üstüne çıkınca on binde birkaç
 * hızlanır, altına inince yavaşlar: saatler boyu ne birikir ne boşalır (en çok ‰2, kulak ayırmaz).
 */
final class Pace {
    interface Out {
        /** 256 stereo örnek; false: yer yok (çerçeve atılır) */
        boolean frame(short[] pcm, long srcPos);
    }

    private double step = 1, base = 1, at = 0;  // at: h[1] ile h[2] arasında
    private final float[] l = new float[4], r = new float[4];
    private final short[] buf = new short[512];
    private int n;
    private long in;  // giren örnek

    void rate(int hz) {
        base = hz / 44100.0;
        step = base;
    }

    void reset() {
        java.util.Arrays.fill(l, 0);
        java.util.Arrays.fill(r, 0);
        n = 0;
        at = 0;
        in = 0;
    }

    /** waiting, target: bekleyen ve istenen ses (ms) */
    void trim(double waiting, double target) {
        double e = (waiting - target) / Math.max(200, target);
        e = Math.max(-1, Math.min(1, e));
        double want = base * (1 + e * 0.002);
        step += (want - step) * 0.05;
    }

    double ratio() {
        return step / base;
    }

    private static float mix(float[] h, float t) {
        float c0 = h[1], c1 = 0.5f * (h[2] - h[0]), c2 = h[0] - 2.5f * h[1] + 2 * h[2] - 0.5f * h[3], c3 = 0.5f * (h[3] - h[0]) + 1.5f * (h[1] - h[2]);
        return ((c3 * t + c2) * t + c1) * t + c0;
    }

    private static short clip(float v) {
        int i = Math.round(v);
        return (short) (i > 32767 ? 32767 : i < -32768 ? -32768 : i);
    }

    /** ch: 1 ya da 2 (fazlası atılır), count: örnek çifti sayısı */
    void feed(short[] pcm, int off, int count, int ch, Out out) {
        for (int i = 0; i < count; i++, off += ch) {
            l[0] = l[1];
            l[1] = l[2];
            l[2] = l[3];
            l[3] = pcm[off];
            r[0] = r[1];
            r[1] = r[2];
            r[2] = r[3];
            r[3] = ch > 1 ? pcm[off + 1] : pcm[off];
            in++;
            while (at < 1) {
                if (step == 1 && at == 0) {
                    buf[2 * n] = clip(l[1]);
                    buf[2 * n + 1] = clip(r[1]);
                } else {
                    buf[2 * n] = clip(mix(l, (float) at));
                    buf[2 * n + 1] = clip(mix(r, (float) at));
                }
                at += step;
                if (++n == 256) {
                    n = 0;
                    out.frame(buf, in);
                }
            }
            at -= 1;
        }
    }
}
