package tr.daxen.muzik;

import java.io.ByteArrayOutputStream;
import java.io.IOException;
import java.io.InputStream;
import java.net.HttpURLConnection;
import java.net.URL;
import java.net.URLEncoder;

/** İnternetten okuma. Kendini yalnız genel bir adla tanıtır. */
final class Net {
    static final String AGENT = "muzik-koprusu/1";

    private Net() {
    }

    static String enc(String s) {
        try {
            return URLEncoder.encode(s, "UTF-8");
        } catch (java.io.UnsupportedEncodingException e) {
            return "";
        }
    }

    /** Bağlanır; http ↔ https yönlendirmesini de izler */
    static HttpURLConnection open(String url, String... head) throws IOException {
        for (int i = 0; ; i++) {
            HttpURLConnection c = (HttpURLConnection) new URL(url).openConnection();
            c.setConnectTimeout(8000);
            c.setReadTimeout(12000);
            c.setInstanceFollowRedirects(false);
            c.setRequestProperty("User-Agent", AGENT);
            for (int k = 0; k + 1 < head.length; k += 2) c.setRequestProperty(head[k], head[k + 1]);
            int code = c.getResponseCode();
            String to = c.getHeaderField("Location");
            if (code / 100 != 3 || to == null || i == 5) return c;
            url = new URL(new URL(url), to).toString();
            if (!url.startsWith("http")) throw new IOException("bilinmeyen adres");
            c.disconnect();
        }
    }

    static byte[] bytes(String url, int max) throws IOException {
        HttpURLConnection c = open(url);
        try {
            if (c.getResponseCode() != 200) throw new IOException("sunucu " + c.getResponseCode());
            ByteArrayOutputStream o = new ByteArrayOutputStream();
            try (InputStream in = c.getInputStream()) {
                byte[] b = new byte[8192];
                for (int n; (n = in.read(b)) > 0; ) {
                    o.write(b, 0, n);
                    if (o.size() > max) throw new IOException("yanıt çok büyük");
                }
            }
            return o.toByteArray();
        } finally {
            c.disconnect();
        }
    }

    static String text(String url) throws IOException {
        return new String(bytes(url, 3 << 20), java.nio.charset.StandardCharsets.UTF_8);
    }
}
