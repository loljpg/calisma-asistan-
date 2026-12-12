package tr.daxen.gozcu;

import java.nio.charset.StandardCharsets;
import java.util.Arrays;

/**
 * Ev haritası: 40 × 28 kare (bir kare 50 cm). Her kare dışarı, zemin ya da duvar; zemin bir odaya (1..7)
 * ait olabilir. Kartın yeri ve her odanın sinyal parmak izi (kartın o odadaki telefonu duyduğu güç) de
 * burada. Dosya biçimi kartla aynıdır (firmware/src/core/mapcalc.h):
 * "VM1" | sürüm u16 | W | H | kartX | kartY | W×H kare | 7 × 16 bayt oda adı | 7 × i8 parmak izi
 */
final class VaneMap {
    static final int W = 40, H = 28, ROOMS = 7, NAME = 16;
    static final int OUT = 0, FLOOR = 1, WALL = 2;
    static final int BYTES = 3 + 2 + 4 + W * H + ROOMS * NAME + ROOMS;

    int ver;
    int cardX = -1, cardY = -1;
    final byte[] cell = new byte[W * H];  // bit 0-1 tür, bit 4-6 oda
    final String[] name = new String[ROOMS];
    final int[] fp = new int[ROOMS];  // dBm; 0: öğretilmedi

    VaneMap() {
        for (int i = 0; i < ROOMS; i++) name[i] = "";
    }

    VaneMap copy() {
        VaneMap m = new VaneMap();
        m.ver = ver;
        m.cardX = cardX;
        m.cardY = cardY;
        System.arraycopy(cell, 0, m.cell, 0, cell.length);
        System.arraycopy(name, 0, m.name, 0, ROOMS);
        System.arraycopy(fp, 0, m.fp, 0, ROOMS);
        return m;
    }

    boolean in(int x, int y) {
        return x >= 0 && y >= 0 && x < W && y < H;
    }

    int kind(int x, int y) {
        return in(x, y) ? cell[y * W + x] & 3 : OUT;
    }

    int room(int x, int y) {
        return in(x, y) ? (cell[y * W + x] >> 4) & 7 : 0;
    }

    void set(int x, int y, int kind, int room) {
        if (!in(x, y)) return;
        cell[y * W + x] = (byte) ((kind & 3) | (kind == FLOOR ? (room & 7) << 4 : 0));
    }

    boolean empty() {
        for (byte c : cell)
            if (c != 0) return false;
        return true;
    }

    void clear() {
        Arrays.fill(cell, (byte) 0);
        cardX = cardY = -1;
        Arrays.fill(fp, 0);
    }

    String roomName(int r) {
        if (r < 1 || r > ROOMS) return "";
        String n = name[r - 1];
        return n == null || n.isEmpty() ? "Oda " + r : n;
    }

    /** İçinde en az bir kare olan oda numaraları */
    boolean hasRoom(int r) {
        for (byte c : cell)
            if (((c >> 4) & 7) == r && (c & 3) == FLOOR) return true;
        return false;
    }

    /** Odanın ortası (kare biriminde); oda yoksa null */
    float[] roomCenter(int r) {
        long sx = 0, sy = 0, n = 0;
        for (int y = 0; y < H; y++)
            for (int x = 0; x < W; x++)
                if (room(x, y) == r && kind(x, y) == FLOOR) {
                    sx += x;
                    sy += y;
                    n++;
                }
        if (n == 0) return null;
        return new float[] {(float) sx / n + 0.5f, (float) sy / n + 0.5f};
    }

    /**
     * Duvar önerisi: zeminin hemen dışındaki boş kareler duvar olur; dört yanından en az üçü zemin olan
     * boş kare (yürürken atlanmış) zemine katılır. Kaç kare değiştiğini döndürür.
     */
    int proposeWalls() {
        int changed = 0;
        for (int pass = 0; pass < 2; pass++) {
            for (int y = 0; y < H; y++)
                for (int x = 0; x < W; x++) {
                    if (kind(x, y) != OUT) continue;
                    int f = 0, room = 0;
                    int[][] d4 = {{1, 0}, {-1, 0}, {0, 1}, {0, -1}};
                    for (int[] d : d4)
                        if (kind(x + d[0], y + d[1]) == FLOOR) {
                            f++;
                            room = room == 0 ? room(x + d[0], y + d[1]) : room;
                        }
                    if (f >= 3) {
                        set(x, y, FLOOR, room);
                        changed++;
                    }
                }
        }
        byte[] snap = cell.clone();
        for (int y = 0; y < H; y++)
            for (int x = 0; x < W; x++) {
                if ((snap[y * W + x] & 3) != OUT) continue;
                boolean near = false;
                for (int dy = -1; dy <= 1 && !near; dy++)
                    for (int dx = -1; dx <= 1; dx++) {
                        int nx = x + dx, ny = y + dy;
                        if (in(nx, ny) && (snap[ny * W + nx] & 3) == FLOOR) {
                            near = true;
                            break;
                        }
                    }
                if (near) {
                    set(x, y, WALL, 0);
                    changed++;
                }
            }
        return changed;
    }

    /** Sinyalden oda: en yakın parmak izi (8 dB içinde); ikinci en yakın 3 dB'den yakınsa eksi (belirsiz). */
    int roomFor(int rssi) {
        if (rssi >= 0) return 0;
        int best = 0, bd = 999, second = 999;
        for (int r = 1; r <= ROOMS; r++) {
            if (fp[r - 1] == 0) continue;
            int d = Math.abs(rssi - fp[r - 1]);
            if (d < bd) {
                second = bd;
                bd = d;
                best = r;
            } else if (d < second) second = d;
        }
        if (best == 0 || bd > 8) return 0;
        return second - bd < 3 ? -best : best;
    }

    byte[] encode() {
        byte[] o = new byte[BYTES];
        int p = 0;
        o[p++] = 'V';
        o[p++] = 'M';
        o[p++] = '1';
        o[p++] = (byte) ver;
        o[p++] = (byte) (ver >> 8);
        o[p++] = (byte) W;
        o[p++] = (byte) H;
        o[p++] = (byte) cardX;
        o[p++] = (byte) cardY;
        System.arraycopy(cell, 0, o, p, cell.length);
        p += cell.length;
        for (int i = 0; i < ROOMS; i++) {
            byte[] b = trimUtf8(name[i] == null ? "" : name[i], NAME - 1);
            System.arraycopy(b, 0, o, p, b.length);
            p += NAME;
        }
        for (int i = 0; i < ROOMS; i++) o[p++] = (byte) fp[i];
        return o;
    }

    static VaneMap decode(byte[] b, int n) {
        if (b == null || n != BYTES || b[0] != 'V' || b[1] != 'M' || b[2] != '1' || b[5] != W || b[6] != H) return null;
        VaneMap m = new VaneMap();
        m.ver = (b[3] & 0xFF) | (b[4] & 0xFF) << 8;
        m.cardX = b[7];
        m.cardY = b[8];
        if (m.cardX >= W || m.cardY >= H || m.cardX < 0 || m.cardY < 0) m.cardX = m.cardY = -1;
        int p = 9;
        for (int i = 0; i < W * H; i++) {
            int c = b[p + i] & 0x73;
            if ((c & 3) == 3) c &= 0x70;
            m.cell[i] = (byte) c;
        }
        p += W * H;
        for (int i = 0; i < ROOMS; i++) {
            int len = 0;
            while (len < NAME - 1 && b[p + len] != 0) len++;
            m.name[i] = new String(b, p, len, StandardCharsets.UTF_8);
            p += NAME;
        }
        for (int i = 0; i < ROOMS; i++) {
            int v = b[p + i];
            m.fp[i] = v > -20 || v < -100 ? 0 : v;
        }
        return m;
    }

    /** UTF-8'de en çok max bayt; harfin ortasından bölmez */
    static byte[] trimUtf8(String s, int max) {
        byte[] b = s.getBytes(StandardCharsets.UTF_8);
        if (b.length <= max) return b;
        int c = max;
        while (c > 0 && (b[c] & 0xC0) == 0x80) c--;
        return Arrays.copyOf(b, c);
    }
}
