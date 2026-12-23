package tr.daxen.muzik;

import java.nio.charset.StandardCharsets;

/** Kartla konuşmanın biçimi; kart tarafı firmware/src/akis/proto.h (aynı sayılar). Android'siz: bilgisayarda da denenir. */
final class Wire {
    static final int PORT = 47833, VER = 1, PAYW = 352, AHDR = 24, MAX_SLOTS = 24;
    static final int OP_PLAY = 1, OP_PAUSE = 2, OP_NEXT = 3, OP_PREV = 4, OP_SEEK = 5, OP_FIND = 6, OP_PICK = 7, OP_LIST = 8, OP_UNPAIR = 9,
            OP_MARK = 10, OP_GO = 11;
    static final int SONG = 0, RADIO = 1, LOCAL = 2;
    static final int LYR = 1016, LIST = 1000, COVER = 2560;

    private Wire() {
    }

    static byte[] head(char type, int key, int len) {
        byte[] b = new byte[len];
        b[0] = 'D';
        b[1] = 'M';
        b[2] = (byte) type;
        b[3] = VER;
        p32(b, 4, key);
        return b;
    }

    static char type(byte[] b, int n) {
        return n >= 8 && b[0] == 'D' && b[1] == 'M' && b[3] == VER ? (char) b[2] : 0;
    }

    static void p16(byte[] b, int i, int v) {
        b[i] = (byte) v;
        b[i + 1] = (byte) (v >> 8);
    }

    static void p32(byte[] b, int i, int v) {
        p16(b, i, v);
        p16(b, i + 2, v >> 16);
    }

    static int u8(byte[] b, int i) {
        return b[i] & 255;
    }

    static int u16(byte[] b, int i) {
        return u8(b, i) | u8(b, i + 1) << 8;
    }

    static int u32(byte[] b, int i) {
        return u16(b, i) | u16(b, i + 2) << 16;
    }

    /** En çok max baytlık UTF-8; karakterin ortasında kesmez */
    static byte[] utf(String s, int max) {
        byte[] b = (s == null ? "" : s).getBytes(StandardCharsets.UTF_8);
        if (b.length <= max) return b;
        int n = max;
        while (n > 0 && (b[n] & 0xC0) == 0x80) n--;
        return java.util.Arrays.copyOf(b, n);
    }

    static int put(byte[] b, int i, byte[] s) {
        b[i++] = (byte) s.length;
        System.arraycopy(s, 0, b, i, s.length);
        return i + s.length;
    }

    static byte[] hello(int key, int app, String name) {
        byte[] nm = utf(name, 40);
        byte[] b = head('H', key, 11 + nm.length);
        p16(b, 8, app);
        put(b, 10, nm);
        return b;
    }

    /** Şarkı bilgisi. flags: 1 çalıyor, 2 yer değiştirilebilir, 4 canlı yayın, 8 kapağı var */
    static byte[] meta(int key, int ver, int flags, int gen, int src, long dur, long pos, String title, String artist, String app, String note) {
        byte[] t = utf(title, 90), a = utf(artist, 62), p = utf(app, 26), n = utf(note, 110);
        byte[] b = head('M', key, 24 + t.length + a.length + p.length + n.length);
        b[8] = (byte) ver;
        b[9] = (byte) flags;
        b[10] = (byte) gen;
        b[11] = (byte) src;
        p32(b, 12, (int) Math.max(0, dur));
        p32(b, 16, (int) Math.max(0, pos));
        put(b, put(b, put(b, put(b, 20, t), a), p), n);
        return b;
    }

    /** Söz penceresi: from satırından başlayarak sığdığı kadar. Dönen paketin [14] baytı satır sayısı */
    static byte[] lyrics(int key, int gen, int ver, int[] ms, String[] text, int from) {
        byte[] b = head('L', key, 16 + LYR);
        int total = ms == null ? 0 : ms.length, i = from, p = 16;
        for (; i < total && i - from < 40; i++) {
            byte[] s = utf(text[i], 160);
            if (p + 5 + s.length > b.length) break;
            p32(b, p, ms[i]);
            p = put(b, p + 4, s);
        }
        b[8] = (byte) gen;
        b[9] = (byte) ver;
        p16(b, 10, from);
        p16(b, 12, total);
        b[14] = (byte) (i - from);
        return java.util.Arrays.copyOf(b, p);
    }

    /** Kapağın yarısı (part 0/1); art: COVER bayt */
    static byte[] cover(int key, int ver, int gen, int part, byte[] art) {
        byte[] b = head('C', key, 12 + COVER / 2);
        b[8] = (byte) ver;
        b[9] = (byte) part;
        b[10] = (byte) gen;
        System.arraycopy(art, part * COVER / 2, b, 12, COVER / 2);
        return b;
    }

    /** Komut alındı */
    static byte[] ack(int key, int id) {
        byte[] b = head('K', key, 9);
        b[8] = (byte) id;
        return b;
    }

    /** Listenin bir satırı */
    static final class Row {
        final int kind;
        final String title, sub;

        Row(int kind, String title, String sub) {
            this.kind = kind;
            this.title = title;
            this.sub = sub;
        }
    }

    /** status: 0 aranıyor, 1 tamam, 2 yok, 3 hata (hata yazısı rows[0].title) */
    static byte[] list(int key, int req, int status, java.util.List<Row> rows) {
        byte[] b = head('S', key, 12 + LIST);
        int p = 12, n = 0;
        for (Row r : rows) {
            byte[] t = utf(r.title, 80), s = utf(r.sub, 60);
            if (p + 3 + t.length + s.length > b.length || n == 20) break;
            b[p++] = (byte) r.kind;
            p = put(b, put(b, p, t), s);
            n++;
        }
        b[8] = (byte) req;
        b[9] = (byte) status;
        b[10] = (byte) n;
        return java.util.Arrays.copyOf(b, p);
    }

    /** Kartın durumu ('f') */
    static final class Status {
        long base;
        int epoch, slots, flags, bitmap, level, under, skipped, rssi, vol, metaVer, lyrVer, cover, heapKb, fw;
        boolean open;

        static Status parse(byte[] b, int n) {
            if (n < 36) return null;
            Status s = new Status();
            s.base = u32(b, 8) & 0xFFFFFFFFL;
            s.epoch = u16(b, 12);
            s.slots = u8(b, 14);
            s.flags = u8(b, 15);
            s.bitmap = u32(b, 16);
            s.level = u16(b, 20);
            s.under = u16(b, 22);
            s.skipped = u16(b, 24);
            s.rssi = b[26];
            s.vol = u8(b, 27);
            s.metaVer = u8(b, 28);
            s.lyrVer = u8(b, 29);
            s.cover = u8(b, 30);
            s.heapKb = u8(b, 31);
            s.fw = u16(b, 32);
            s.open = b[34] != 0;
            return s;
        }
    }
}
