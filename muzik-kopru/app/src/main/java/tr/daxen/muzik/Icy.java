package tr.daxen.muzik;

import java.nio.ByteBuffer;
import java.nio.charset.CharacterCodingException;
import java.nio.charset.Charset;
import java.nio.charset.StandardCharsets;

/** Radyo akışının içindeki şarkı adları (Icy-MetaData): her metaint baytta bir uzunluk baytı ve metin */
final class Icy {
    interface Out {
        void audio(byte[] b, int off, int n);

        void title(String s);
    }

    private final int every;
    private int left, need = -1, got;
    private byte[] text = new byte[0];

    Icy(int every) {
        this.every = every;
        left = every;
    }

    void feed(byte[] b, int n, Out out) {
        int i = 0;
        while (i < n) {
            if (every <= 0) {
                out.audio(b, i, n - i);
                return;
            }
            if (left > 0) {
                int k = Math.min(left, n - i);
                out.audio(b, i, k);
                i += k;
                left -= k;
            } else if (need < 0) {
                need = (b[i++] & 255) * 16;
                got = 0;
                text = new byte[need];
                if (need == 0) done(null);
            } else {
                int k = Math.min(need - got, n - i);
                System.arraycopy(b, i, text, got, k);
                got += k;
                i += k;
                if (got == need) done(out);
            }
        }
    }

    private void done(Out out) {
        if (out != null) {
            String t = parse(text);
            if (t != null) out.title(t);
        }
        need = -1;
        left = every;
    }

    /** StreamTitle='…'; adın içinde kesme işareti olabilir */
    static String parse(byte[] raw) {
        int n = raw.length;
        while (n > 0 && raw[n - 1] == 0) n--;
        String s;
        try {
            s = StandardCharsets.UTF_8.newDecoder().decode(ByteBuffer.wrap(raw, 0, n)).toString();
        } catch (CharacterCodingException e) {
            s = new String(raw, 0, n, Charset.forName("ISO-8859-9"));
        }
        int a = s.indexOf("StreamTitle='");
        if (a < 0) return null;
        a += 13;
        int b = s.indexOf("';", a);
        if (b < 0) b = s.lastIndexOf('\'');
        return b < a ? null : s.substring(a, b).trim();
    }
}
