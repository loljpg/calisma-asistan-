package tr.daxen.muzik;

/** İnternet radyosunun MP3 akışını çerçevelere böler (MediaCodec tam çerçeve ister). Araya giren çöp atlanır. */
final class Mp3Frames {
    interface Out {
        void frame(byte[] b, int off, int len);
    }

    private static final int[] V1 = {0, 32, 40, 48, 56, 64, 80, 96, 112, 128, 160, 192, 224, 256, 320, 0};
    private static final int[] V2 = {0, 8, 16, 24, 32, 40, 48, 56, 64, 80, 96, 112, 128, 144, 160, 0};
    private static final int[] HZ = {44100, 48000, 32000, 0};

    private final byte[] buf = new byte[16384];
    private int n;
    int rate, channels, kbps;
    long skipped;

    /** Başlıktan çerçeve boyu; 0: başlık değil */
    static int length(byte[] b, int i) {
        if ((b[i] & 255) != 0xFF || (b[i + 1] & 0xE0) != 0xE0) return 0;
        int ver = b[i + 1] >> 3 & 3, layer = b[i + 1] >> 1 & 3, br = b[i + 2] >> 4 & 15, hz = b[i + 2] >> 2 & 3, pad = b[i + 2] >> 1 & 1;
        if (ver == 1 || layer != 1 || hz == 3 || br == 0 || br == 15) return 0;
        return ver == 3 ? 144000 * V1[br] / HZ[hz] + pad : 72000 * V2[br] / (HZ[hz] >> (ver == 2 ? 1 : 2)) + pad;
    }

    void feed(byte[] d, int off, int len, Out out) {
        while (len > 0) {
            int k = Math.min(len, buf.length - n);
            System.arraycopy(d, off, buf, n, k);
            n += k;
            off += k;
            len -= k;
            int p = 0;
            while (p + 4 <= n) {
                int f = length(buf, p);
                if (f == 0) {
                    p++;
                    skipped++;
                    continue;
                }
                if (p + f + 4 > n) break;  // ardındaki başlık da görülsün: rastgele eşleşme sayılmaz
                if (length(buf, p + f) == 0) {
                    p++;
                    skipped++;
                    continue;
                }
                int ver = buf[p + 1] >> 3 & 3, br = buf[p + 2] >> 4 & 15;
                rate = HZ[buf[p + 2] >> 2 & 3] >> (ver == 3 ? 0 : ver == 2 ? 1 : 2);
                channels = (buf[p + 3] >> 6 & 3) == 3 ? 1 : 2;
                kbps = ver == 3 ? V1[br] : V2[br];
                out.frame(buf, p, f);
                p += f;
            }
            System.arraycopy(buf, p, buf, 0, n - p);
            n -= p;
        }
    }
}
