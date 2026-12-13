package tr.daxen.gozcu;

import java.util.ArrayList;
import java.util.HashMap;
import java.util.List;
import java.util.Map;

/**
 * Kartla aynı paket biçimi (firmware/src/core/linkcalc.h). Port 47810; her paket "DV" | sürüm | tür;
 * sayılar küçük uçlu.
 */
final class Proto {
    static final int PORT = 47810;
    static final int VER = 1;
    static final int CHUNK = 480;
    static final int APP_VER = 3;

    // Nöbetçi kipleri ve kaynakları (core/sentrycalc.h)
    static final int SM_IDLE = 0, SM_ARMING = 1, SM_LEARN = 2, SM_WATCH = 3;
    static final int SRC_NONE = 0, SRC_CSI = 1, SRC_RSSI = 2;
    static final int SE_MOTION = 0, SE_LIGHT = 1;
    static final int SS_HIGH = 0, SS_MID = 1, SS_LOW = 2;
    static final String[] SENS = {"Yüksek", "Orta", "Düşük"};

    // Cihaz bayrakları
    static final int F_SELF = 1, F_GW = 2, F_NEW = 4, F_AWAY = 8, F_HEARD = 16, F_BLE = 32, F_NEAR = 64;
    // Yön bul işlemleri (core/sysapi.h HtOp)
    static final int HT_OFF = 0, HT_TURN = 1, HT_PHONE = 2, HT_HOT = 3;
    // Cihaz türleri (core/radarcalc.h RadKind)
    static final String[] KIND = {"Cihaz", "Modem", "Telefon", "Bilgisayar", "Televizyon", "Yazıcı", "Akıllı ev",
            "Oyun konsolu", "Kamera", "Hoparlör"};
    static final int[] KIND_COLOR = {0xFF858B91, 0xFFC8963C, 0xFF7892A5, 0xFF78B082, 0xFFB082D0, 0xFFA0A4A8,
            0xFF50B4AA, 0xFFD278A0, 0xFFD05550, 0xFF648CDC};

    static byte[] head(char t, int extra) {
        byte[] b = new byte[4 + extra];
        b[0] = 'D';
        b[1] = 'V';
        b[2] = (byte) VER;
        b[3] = (byte) t;
        return b;
    }

    static char type(byte[] b, int n) {
        if (n < 4 || b[0] != 'D' || b[1] != 'V' || b[2] != VER) return 0;
        return (char) (b[3] & 0xFF);
    }

    /** Okuyucu */
    static final class R {
        final byte[] b;
        final int n;
        int p;
        boolean bad;

        R(byte[] b, int off, int n) {
            this.b = b;
            this.p = off;
            this.n = n;
        }

        int u8() {
            if (p >= n) {
                bad = true;
                return 0;
            }
            return b[p++] & 0xFF;
        }

        int i8() {
            return (byte) u8();
        }

        int u16() {
            int a = u8();
            return a | u8() << 8;
        }

        int i16() {
            return (short) u16();
        }

        long u32() {
            long a = u16();
            return a | (long) u16() << 16;
        }

        byte[] take(int len) {
            if (len < 0 || p + len > n) {
                bad = true;
                return new byte[0];
            }
            byte[] o = new byte[len];
            System.arraycopy(b, p, o, 0, len);
            p += len;
            return o;
        }
    }

    /** Nöbetçi durumu ('n') */
    static final class State {
        int mode, armed, src, motion, score100, learnPct, sens, armLeft, evN, unseen, desk;
        long[] evT = new long[0];
        int[] evSecs = new int[0], evKind = new int[0], evVal = new int[0];
        int[] graph = new int[0];  // puan × 20

        static State parse(byte[] b, int n) {
            R r = new R(b, 4, n);
            State s = new State();
            s.mode = r.u8();
            s.armed = r.u8();
            s.src = r.u8();
            s.motion = r.u8();
            s.score100 = r.i16();
            s.learnPct = r.u8();
            s.sens = r.u8();
            s.armLeft = r.u8();
            s.evN = r.u8();
            s.unseen = r.u8();
            int k = r.u8();
            s.evT = new long[k];
            s.evSecs = new int[k];
            s.evKind = new int[k];
            s.evVal = new int[k];
            for (int i = 0; i < k; i++) {
                s.evT[i] = r.u32();
                s.evSecs[i] = r.u16();
                s.evKind[i] = r.u8();
                s.evVal[i] = r.i8();
            }
            int g = r.u8();
            s.graph = new int[g];
            for (int i = 0; i < g; i++) s.graph[i] = r.u8();
            if (r.bad) return null;
            s.desk = r.p < r.n ? r.u8() : 0;  // fw-v146'dan
            return r.bad ? null : s;
        }
    }

    /** Cihaz kaydı ('d' sayfasında) */
    static final class Dev {
        byte[] mac, ip;
        int rssi, flags, kind, room, trend, spread, ago;
        String title;

        String macText() {
            StringBuilder sb = new StringBuilder();
            for (int i = 0; i < 6; i++) {
                if (i > 0) sb.append(':');
                sb.append(String.format("%02X", mac[i] & 0xFF));
            }
            return sb.toString();
        }

        String ipText() {
            if ((ip[0] & 0xFF) == 0) return "";
            return (ip[0] & 0xFF) + "." + (ip[1] & 0xFF) + "." + (ip[2] & 0xFF) + "." + (ip[3] & 0xFF);
        }

        boolean away() {
            return (flags & F_AWAY) != 0;
        }

        boolean self() {
            return (flags & F_SELF) != 0;
        }

        boolean ble() {
            return (flags & F_BLE) != 0;
        }

        boolean near() {
            return (flags & F_NEAR) != 0;
        }

        String key() {
            return macText();
        }
    }

    static Dev parseDev(R r) {
        Dev d = new Dev();
        d.mac = r.take(6);
        d.ip = r.take(4);
        d.rssi = r.i8();
        d.flags = r.u8();
        d.kind = r.u8();
        d.room = r.i8();
        d.trend = r.i8();
        d.spread = r.u8();
        d.ago = r.u16();
        int l = r.u8();
        d.title = new String(r.take(l), java.nio.charset.StandardCharsets.UTF_8);
        return r.bad ? null : d;
    }

    /** Sinyalden kaba uzaklık (kartla aynı formül): 1 m'de -42 dBm, üs 2,7 */
    static String meters(int rssi) {
        if (rssi >= 0) return "";
        double m = Math.pow(10, (-42.0 - rssi) / 27.0);
        if (m < 1.5) return "~1 m";
        if (m < 10) return "~" + Math.round(m) + " m";
        return "10 m+";
    }

    static String ago(int s) {
        if (s < 20) return "az önce";
        if (s < 60) return s + " sn önce";
        if (s < 3600) return (s / 60) + " dk önce";
        return (s / 3600) + " sa önce";
    }

    static String moveText(int trend, int spread) {
        if (trend >= 5) return "yaklaşıyor";
        if (trend <= -5) return "uzaklaşıyor";
        if (spread >= 4) return "hareket ediyor";
        return "";
    }

    /** Yön bul durumu ('y') */
    static final class Hunt {
        byte[] mac;
        int op, step, rssi, trend, bearing, depth, pkts;
        int[] bins = new int[8];

        static Hunt parse(R r) {
            Hunt h = new Hunt();
            h.mac = r.take(6);
            h.op = r.u8();
            h.step = r.u8();
            h.rssi = r.i8();
            h.trend = r.i8();
            for (int i = 0; i < 8; i++) h.bins[i] = r.i8();
            int b = r.u16();
            h.bearing = b == 0xFFFF ? -1 : b;
            h.depth = r.u8();
            h.pkts = r.u16();
            return r.bad ? null : h;
        }

        /** 0 yok, 1 zayıf, 2 iyi (kartla aynı: 3 ve 6 dB) */
        int quality() {
            return bearing < 0 ? 0 : depth >= 6 ? 2 : depth >= 3 ? 1 : 0;
        }
    }

    /** Ek düğümler ('e') */
    static final class Nodes {
        final List<String> names = new ArrayList<>();
        final List<String> macs = new ArrayList<>();
        final List<Integer> ago = new ArrayList<>();
        /** cihaz MAC metni → düğüm başına sinyal (0 duyulmadı) */
        final Map<String, int[]> heard = new HashMap<>();

        static Nodes parse(R r) {
            Nodes o = new Nodes();
            int k = r.u8();
            for (int i = 0; i < k && !r.bad; i++) {
                byte[] m = r.take(6);
                o.macs.add(macText(m));
                o.ago.add(r.u8());
                int l = r.u8();
                o.names.add(new String(r.take(l), java.nio.charset.StandardCharsets.UTF_8));
            }
            int m = r.u8();
            for (int i = 0; i < m && !r.bad; i++) {
                byte[] mac = r.take(6);
                int[] v = new int[k];
                for (int j = 0; j < k; j++) v[j] = r.i8();
                o.heard.put(macText(mac), v);
            }
            return r.bad ? null : o;
        }
    }

    static String macText(byte[] mac) {
        StringBuilder sb = new StringBuilder();
        for (int i = 0; i < mac.length; i++) {
            if (i > 0) sb.append(':');
            sb.append(String.format("%02X", mac[i] & 0xFF));
        }
        return sb.toString();
    }

    /** Kartla aynı (core/huntcalc.h htMeters): 1 m'de -45 dBm, üs 3; 0,3..40 m */
    static float htMeters(float rssi) {
        if (rssi >= 0) return 0;
        float d = (float) Math.pow(10, (-45f - rssi) / 30f);
        return d < 0.3f ? 0.3f : Math.min(d, 40f);
    }

    /** htZone: 0 bilinmiyor, 1 bu oda, 2 yan oda, 3 uzak */
    static int htZone(int rssi, int fpHere) {
        if (rssi >= 0 || fpHere == 0) return 0;
        int d = fpHere - rssi;
        return d <= 6 ? 1 : d <= 15 ? 2 : 3;
    }

    static final String[] ZONE = {"", "bu oda", "yan oda", "uzak"};

    /** htCross: iki yönün kesişimi (y aşağı); null: paralel ya da geride */
    static float[] htCross(float x1, float y1, float b1, float x2, float y2, float b2) {
        double a1 = Math.toRadians(b1), a2 = Math.toRadians(b2);
        double dx1 = Math.sin(a1), dy1 = -Math.cos(a1), dx2 = Math.sin(a2), dy2 = -Math.cos(a2);
        double den = dx1 * dy2 - dy1 * dx2;
        if (Math.abs(den) < 0.17) return null;
        double t = ((x2 - x1) * dy2 - (y2 - y1) * dx2) / den;
        double u = ((x2 - x1) * dy1 - (y2 - y1) * dx1) / den;
        if (t < 0 || u < 0) return null;
        return new float[] {(float) (x1 + t * dx1), (float) (y1 + t * dy1)};
    }

    /** htCentroid: ağırlık 1/uzaklık², en az 2 düğüm */
    static float[] htCentroid(float[] nx, float[] ny, int[] rssi) {
        double sw = 0, sx = 0, sy = 0;
        int k = 0;
        for (int i = 0; i < rssi.length; i++) {
            if (rssi[i] >= 0 || rssi[i] < -100 || Float.isNaN(nx[i])) continue;
            double d = htMeters(rssi[i]), w = 1 / (d * d);
            sw += w;
            sx += w * nx[i];
            sy += w * ny[i];
            k++;
        }
        if (k < 2 || sw <= 0) return null;
        return new float[] {(float) (sx / sw), (float) (sy / sw)};
    }

    static String dirWord(int deg) {
        String[] w = {"önünde", "sağ önünde", "sağında", "sağ arkanda", "arkanda", "sol arkanda", "solunda", "sol önünde"};
        return w[(((deg % 360) + 360 + 22) % 360) / 45];
    }
}
