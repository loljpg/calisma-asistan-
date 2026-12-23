package tr.daxen.muzik;

import java.util.ArrayList;
import java.util.List;
import java.util.Locale;
import java.util.regex.Matcher;
import java.util.regex.Pattern;

/** Şarkı adları ve zamanlı sözler: söz ararken ad sadeleşir, LRC metni satırlara ayrılır */
final class Names {
    private Names() {
    }

    private static final Pattern NOISE = Pattern.compile(
            "[\\(\\[][^\\)\\]]*(official|video|audio|lyric|klip|clip|remaster|canlı|live|hd|4k|sözleri|akustik|acoustic|feat|ft\\.)[^\\)\\]]*[\\)\\]]",
            Pattern.CASE_INSENSITIVE | Pattern.UNICODE_CASE);

    static String clean(String t) {
        String s = NOISE.matcher(t).replaceAll(" ").replaceAll("(?iu)\\s+-\\s+(\\d{4}\\s+)?(remaster|live|canlı|akustik|acoustic|radio edit|single version|official).*$", "").replaceAll("(?iu)\\s+(feat\\.?|ft\\.?)\\s.*$", "").replaceAll("\\s+", " ").trim();
        return s.isEmpty() ? t.trim() : s;
    }

    /** Video adında "Sanatçı - Şarkı" yazıyorsa ayırır; {sanatçı, şarkı} */
    static String[] split(String artist, String title) {
        String a = artist.replaceAll("(?i)\\s*-\\s*topic$", "").replaceAll("(?i)\\s*(vevo|official)$", "").trim(), t = clean(title);
        int i = t.indexOf(" - ");
        if (i < 0) i = t.indexOf(" – ");
        if (i > 0) {
            String left = t.substring(0, i).trim(), right = t.substring(i + 3).trim();
            if (!right.isEmpty() && (a.isEmpty() || !fold(right).equals(fold(a)))) return new String[]{left, right};
            if (!left.isEmpty()) return new String[]{a, left};
        }
        return new String[]{a, t};
    }

    /** Karşılaştırma için: küçük harf, aksansız, yalnız harf ve rakam */
    static String fold(String s) {
        String t = java.text.Normalizer.normalize(s.toLowerCase(new Locale("tr")).replace('ı', 'i'), java.text.Normalizer.Form.NFD);
        return t.replaceAll("[^\\p{L}\\p{Nd}]+", "").replaceAll("\\p{M}+", "");
    }

    static final class Lrc {
        int[] ms;
        String[] text;
    }

    private static final Pattern TAG = Pattern.compile("\\[(\\d{1,3}):(\\d{1,2})(?:[.:](\\d{1,3}))?\\]");

    /** [dk:sn.yy] satırları; sırasız ve çok etiketli satırlar da olur. Zaman yoksa null */
    static Lrc lrc(String src) {
        List<int[]> at = new ArrayList<>();
        List<String> tx = new ArrayList<>();
        for (String line : src.split("\r?\n")) {
            Matcher m = TAG.matcher(line);
            int end = 0;
            List<Integer> t = new ArrayList<>();
            while (m.find() && m.start() == end) {
                String f = m.group(3);
                int ms = f == null ? 0 : Integer.parseInt(f) * (f.length() == 1 ? 100 : f.length() == 2 ? 10 : 1);
                t.add(Integer.parseInt(m.group(1)) * 60000 + Integer.parseInt(m.group(2)) * 1000 + ms);
                end = m.end();
            }
            String s = line.substring(end).replaceAll("<\\d+:\\d+(\\.\\d+)?>", "").trim();
            for (int v : t) {
                at.add(new int[]{v, tx.size()});
                tx.add(s);
            }
        }
        if (at.isEmpty()) return null;
        java.util.Collections.sort(at, (a, b) -> a[0] != b[0] ? Integer.compare(a[0], b[0]) : Integer.compare(a[1], b[1]));
        Lrc r = new Lrc();
        int n = Math.min(at.size(), 600);
        r.ms = new int[n];
        r.text = new String[n];
        for (int i = 0; i < n; i++) {
            r.ms[i] = at.get(i)[0];
            r.text[i] = tx.get(at.get(i)[1]);
        }
        return r;
    }

    /** 64×64 ARGB kapak → kartın biçimi: parlaklık 4 bit, 16×16 renk (firmware/src/music/scenes.h svCover) */
    static byte[] cover(int[] px) {
        byte[] o = new byte[Wire.COVER];
        for (int i = 0; i < 4096; i++) {
            int c = px[i], y = ((c >> 16 & 255) * 77 + (c >> 8 & 255) * 150 + (c & 255) * 29) >> 8;
            int q = Math.min(15, (y + 8) / 17);
            o[i >> 1] |= (byte) ((i & 1) != 0 ? q : q << 4);
        }
        for (int j = 0; j < 256; j++) {
            int r = 0, g = 0, b = 0, u = (j & 15) * 4, v = (j >> 4) * 4;
            for (int k = 0; k < 16; k++) {
                int c = px[(v + (k >> 2)) * 64 + u + (k & 3)];
                r += c >> 16 & 255;
                g += c >> 8 & 255;
                b += c & 255;
            }
            double y = (0.299 * r + 0.587 * g + 0.114 * b) / 16;
            o[2048 + j] = (byte) Math.max(0, Math.min(255, Math.round(128 + (b / 16.0 - y) * 0.564)));
            o[2304 + j] = (byte) Math.max(0, Math.min(255, Math.round(128 + (r / 16.0 - y) * 0.713)));
        }
        return o;
    }
}
