package tr.daxen.muzik;

import android.media.MediaFormat;

import java.io.BufferedReader;
import java.io.IOException;
import java.io.InputStream;
import java.io.InputStreamReader;
import java.net.HttpURLConnection;
import java.util.Locale;

/** İnternet radyosu: MP3 yayını okur, çözer, karta yollar. Koparsa yeniden bağlanır. Telefonun hoparlöründen çalmaz. */
final class Radio extends Thread {
    interface Events {
        void radioTitle(String t);

        /** ses akıyor ya da neden akmadığı */
        void radioState(boolean on, String why);
    }

    private final Item st;
    private final Engine.Feed feed;
    private final Events ev;
    private volatile boolean stop;
    private volatile HttpURLConnection conn;

    Radio(Item st, Engine.Feed feed, Events ev) {
        super("radyo");
        this.st = st;
        this.feed = feed;
        this.ev = ev;
    }

    void end() {
        stop = true;
        interrupt();
        HttpURLConnection c = conn;
        if (c != null) new Thread(c::disconnect, "radyo-kapat").start();
    }

    @Override
    public void run() {
        android.os.Process.setThreadPriority(android.os.Process.THREAD_PRIORITY_AUDIO);
        for (int fails = 0; !stop; fails++) {
            String why;
            boolean played = false;
            try {
                played = session(st.ref, 0);
                why = "Radyo koptu, yeniden bağlanıyor";
            } catch (IOException | RuntimeException e) {
                why = "Radyoya bağlanılamadı: " + (e.getMessage() == null ? e.getClass().getSimpleName() : e.getMessage());
            } catch (InterruptedException e) {
                return;
            }
            if (stop) return;
            if (played) fails = 0;
            ev.radioState(false, why);
            try {
                Thread.sleep(Math.min(15000, 1000L << Math.min(4, fails)));
            } catch (InterruptedException e) {
                return;
            }
        }
    }

    private boolean session(String url, int depth) throws IOException, InterruptedException {
        HttpURLConnection c = conn = Net.open(url, "Icy-MetaData", "1");
        Pcm[] dec = {null};
        boolean[] on = {false};
        Pace pace = new Pace();
        try {
            if (c.getResponseCode() != 200) throw new IOException("sunucu " + c.getResponseCode());
            String type = String.valueOf(c.getContentType()).toLowerCase(Locale.ROOT);
            if (type.contains("mpegurl") || type.contains("scpls") || type.startsWith("text/")) {  // liste dosyası: ilk adres
                if (depth > 1) throw new IOException("yayın adresi bulunamadı");
                try (BufferedReader r = new BufferedReader(new InputStreamReader(c.getInputStream()))) {
                    String l;
                    for (int i = 0; i < 60 && (l = r.readLine()) != null; i++) {
                        l = l.replaceFirst("(?i)^File\\d+=", "").trim();
                        if (l.startsWith("http")) return session(l, depth + 1);
                    }
                }
                throw new IOException("yayın adresi bulunamadı");
            }
            Icy icy = new Icy(c.getHeaderFieldInt("icy-metaint", 0));
            Mp3Frames mp3 = new Mp3Frames();
            boolean[] fail = {false};
            InputStream in = c.getInputStream();
            byte[] b = new byte[4096];
            for (int n; !stop && (n = in.read(b)) > 0; ) {
                icy.feed(b, n, new Icy.Out() {
                    @Override
                    public void audio(byte[] a, int off, int len) {
                        mp3.feed(a, off, len, (f, o, k) -> {
                            if (stop || fail[0]) return;
                            try {
                                if (dec[0] == null) {
                                    dec[0] = new Pcm(MediaFormat.createAudioFormat("audio/mpeg", mp3.rate, mp3.channels), pace, (pcm, ms) -> {
                                        if (!on[0]) {
                                            on[0] = true;
                                            ev.radioState(true, "");
                                        }
                                        return feed.frame(Radio.this, pcm, 0, 8000);
                                    });
                                }
                                dec[0].feed(new Pcm.Fill() {
                                    @Override
                                    public int fill(java.nio.ByteBuffer q) {
                                        q.put(f, o, k);
                                        return k;
                                    }

                                    @Override
                                    public long us() {
                                        return 0;
                                    }
                                }, true);
                            } catch (IOException | RuntimeException e) {
                                fail[0] = true;
                            } catch (InterruptedException e) {
                                stop = true;
                            }
                        });
                    }

                    @Override
                    public void title(String s) {
                        ev.radioTitle(s);
                    }
                });
                if (fail[0]) throw new IOException("yayın çözülemedi");
                if (!on[0] && mp3.skipped > 200000) throw new IOException("MP3 yayını değil");
            }
        } catch (IOException e) {
            if (!on[0]) throw e;
        } finally {
            if (dec[0] != null) dec[0].close();
            c.disconnect();
        }
        return on[0];
    }
}
