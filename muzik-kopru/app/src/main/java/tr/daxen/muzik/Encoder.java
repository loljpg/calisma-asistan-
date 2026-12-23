package tr.daxen.muzik;

/**
 * Karta giden sesin kodlayıcısı. Kartın çözücüsünün (firmware/src/akis/codec.h) eşi: bantlar, eğim ve niceleme
 * hesabı iki yerde aynı olmalı (firmware/test/host/akis_host.cpp ikisini birlikte dener).
 * 44,1 kHz stereo, 256 örneklik çerçeveler. Her çerçeve en çok maxWords sözcük (32 bit) tutar; sessiz ya da yalın
 * yerler kendiliğinden kısalır.
 */
final class Encoder {
    static final int N = 256, BANDS = 21, H = N / 2, LAM_MIN = 18;
    static final int[] EDGE = {0, 2, 4, 6, 8, 10, 12, 15, 18, 22, 27, 33, 40, 48, 58, 70, 85, 103, 125, 152, 185, 212};
    static final int[] TILT = {2, 1, 0, 0, 0, 0, 0, 0, 0, 0, 1, 1, 1, 2, 2, 3, 3, 4, 5, 6, 8};

    private final float[] win = new float[N], twC = new float[H], twS = new float[H], fC = new float[64], fS = new float[64];
    private final float[][] prev = new float[2][N];
    private final float[][] x = new float[2][N], y = new float[2][N];
    private final float[] t = new float[N];
    private final int[][] e = new int[2][BANDS];
    private final float[] pow = new float[256];
    /** Son çerçevenin sözcükleri */
    final int[] out = new int[64];
    private int bit;

    Encoder() {
        for (int i = 0; i < N; i++) win[i] = (float) Math.sin(Math.PI / (2 * N) * (i + 0.5));
        for (int n = 0; n < H; n++) {
            double a = Math.PI * (4 * n + 1) / (4 * N);
            twC[n] = (float) Math.cos(a);
            twS[n] = (float) Math.sin(a);
        }
        for (int k = 0; k < 64; k++) {
            double a = 2 * Math.PI * k / 128;
            fC[k] = (float) Math.cos(a);
            fS[k] = (float) Math.sin(a);
        }
        for (int q = 0; q < 256; q++) pow[q] = (float) Math.pow(2, (q - 128) / 4.0);
    }

    void reset() {
        for (float[] p : prev) java.util.Arrays.fill(p, 0);
    }

    private void fft(float[] a) {
        for (int i = 1, j = 0; i < 128; i++) {
            int m = 64;
            for (; (j & m) != 0; m >>= 1) j ^= m;
            j |= m;
            if (i < j) {
                float p = a[2 * i], q = a[2 * i + 1];
                a[2 * i] = a[2 * j];
                a[2 * i + 1] = a[2 * j + 1];
                a[2 * j] = p;
                a[2 * j + 1] = q;
            }
        }
        for (int len = 2; len <= 128; len <<= 1) {
            int half = len >> 1, st = 128 / len;
            for (int k = 0; k < half; k++) {
                float wr = fC[k * st], wi = fS[k * st];
                for (int i = k; i < 128; i += len) {
                    int p = 2 * i, q = p + len;
                    float r = a[q] * wr + a[q + 1] * wi, s = a[q + 1] * wr - a[q] * wi;
                    a[q] = a[p] - r;
                    a[q + 1] = a[p + 1] - s;
                    a[p] += r;
                    a[p + 1] += s;
                }
            }
        }
    }

    private void dct4(float[] v) {
        for (int n = 0; n < H; n++) {
            float a = v[2 * n], b = v[N - 1 - 2 * n], c = twC[n], s = twS[n];
            t[2 * n] = a * c + b * s;
            t[2 * n + 1] = b * c - a * s;
        }
        fft(t);
        final float g = (float) Math.sqrt(2.0 / N);
        for (int n = 0; n < H; n++) {
            float a = t[2 * n] * g, b = t[2 * n + 1] * g, c = twC[n], s = twS[n];
            v[2 * n] = a * c + b * s;
            v[N - 1 - 2 * n] = a * s - b * c;
        }
    }

    // --- bit yazma (write=false: yalnız say) ---
    private boolean write;

    private void put(int v, int n) {
        if (write) {
            for (int i = n - 1; i >= 0; i--, bit++)
                if ((v >> i & 1) != 0) out[bit >> 5] |= 1 << (31 - (bit & 31));
        } else bit += n;
    }

    private void zeros(int z) {  // z sıfır, bir 1
        if (write) bit += z;
        else bit += z;
        put(1, 1);
    }

    private void rice(int m, int k) {
        int q = m >> k;
        if (q >= 24) {
            zeros(24);
            put(Math.min(m, 65535), 16);
            return;
        }
        zeros(q);
        if (k > 0) put(m & ((1 << k) - 1), k);
    }

    static int step(int lam, int e, int b) {
        return lam - 40 + TILT[b] + e;
    }

    private void heights(float[] v, int[] eo) {
        for (int b = 0; b < BANDS; b++) {
            double s = 0;
            for (int i = EDGE[b]; i < EDGE[b + 1]; i++) s += (double) v[i] * v[i];
            double rms = Math.sqrt(s / (EDGE[b + 1] - EDGE[b]));
            eo[b] = rms < 0.5 ? 0 : (int) Math.max(0, Math.min(63, Math.round(2 * Math.log(rms) / Math.log(2))));
        }
        for (int b = 1; b < BANDS; b++) eo[b] = Math.max(eo[b], eo[b - 1] - 24);  // fark kodunun sınırı
        for (int b = BANDS - 2; b >= 0; b--) eo[b] = Math.max(eo[b], eo[b + 1] - 24);
    }

    private void channel(float[] v, int[] eh, int lam) {
        put(eh[0], 6);
        for (int b = 1; b < BANDS; b++) {
            int d = eh[b] - eh[b - 1];
            zeros(Math.abs(d));
            if (d != 0) put(d < 0 ? 1 : 0, 1);
        }
        int[] q4 = new int[4];
        for (int b = 0; b < BANDS; b++) {
            if (eh[b] == 0) continue;
            int q = step(lam, eh[b], b), d = 2 * eh[b] - q;
            if (d <= -4) continue;
            float inv = 1 / pow[Math.max(0, Math.min(255, q + 128))];
            int k = d >= 6 ? (d - 2) >> 2 : 0;
            for (int i = EDGE[b]; i < EDGE[b + 1]; ) {
                int n = Math.min(4, EDGE[b + 1] - i), any = 0;
                for (int j = 0; j < n; j++) any |= q4[j] = (int) (Math.abs(v[i + j]) * inv + 0.42f);
                if (d <= 2) {
                    put(any != 0 ? 1 : 0, 1);
                    if (any == 0) {
                        i += n;
                        continue;
                    }
                }
                for (int j = 0; j < n; j++) {
                    rice(q4[j], k);
                    if (q4[j] != 0) put(v[i + j] < 0 ? 1 : 0, 1);
                }
                i += n;
            }
        }
    }

    private int size(int lam, float[] a, int[] ea, float[] b, int[] eb) {
        write = false;
        bit = 8;
        channel(a, ea, lam);
        channel(b, eb, lam);
        return bit;
    }

    /** pcm[off..]: 256 stereo örnek (sol, sağ). Dönen: sözcük sayısı; veri out'ta. */
    int frame(short[] pcm, int off, int maxWords) {
        for (int c = 0; c < 2; c++) {
            float[] p = prev[c], v = x[c];
            // Katlama: önceki 256 (a, b) ve yeni 256 (c, d) → (-c ters - d, a - b ters)
            for (int i = 0; i < H; i++) {
                float cr = pcm[off + 2 * (H - 1 - i) + c] * win[N - 1 - (H - 1 - i)], d = pcm[off + 2 * (H + i) + c] * win[H - 1 - i];
                float a = p[i] * win[i], br = p[N - 1 - i] * win[N - 1 - i];
                v[i] = -cr - d;
                v[H + i] = a - br;
            }
            for (int i = 0; i < N; i++) p[i] = pcm[off + 2 * i + c];
            dct4(v);
        }
        // Orta/yan: iki kanalın ortak sesi büyükse daha az bit tutar
        double l = 1, r = 1, m = 1, s = 1;
        for (int i = 0; i < EDGE[BANDS]; i++) {
            float a = x[0][i], b = x[1][i], mi = (a + b) * 0.5f, si = (a - b) * 0.5f;
            y[0][i] = mi;
            y[1][i] = si;
            l += Math.abs(a);
            r += Math.abs(b);
            m += Math.abs(mi);
            s += Math.abs(si);
        }
        boolean ms = Math.log(m) + Math.log(s) + 2 * Math.log(1.41421356) < Math.log(l) + Math.log(r);
        float[][] v = ms ? y : x;
        heights(v[0], e[0]);
        heights(v[1], e[1]);
        int lo = LAM_MIN, hi = 127, cap = maxWords * 32;
        while (lo < hi) {
            int mid = (lo + hi) >> 1;
            if (size(mid, v[0], e[0], v[1], e[1]) <= cap) hi = mid;
            else lo = mid + 1;
        }
        java.util.Arrays.fill(out, 0);
        write = true;
        bit = 0;
        put(lo, 7);
        put(ms ? 1 : 0, 1);
        if (size0(lo, v) > cap) {  // sığmaz (olmamalı): sessiz çerçeve
            java.util.Arrays.fill(out, 0);
            return 2;
        }
        return Math.max(1, (bit + 31) >> 5);
    }

    private int size0(int lam, float[][] v) {
        if (size(lam, v[0], e[0], v[1], e[1]) > out.length * 32) return Integer.MAX_VALUE;
        write = true;
        bit = 8;
        channel(v[0], e[0], lam);
        channel(v[1], e[1], lam);
        return bit;
    }
}
