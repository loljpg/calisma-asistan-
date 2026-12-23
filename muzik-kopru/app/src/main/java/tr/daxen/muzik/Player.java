package tr.daxen.muzik;

import android.content.Context;
import android.media.MediaExtractor;
import android.media.MediaFormat;

import java.io.IOException;
import java.util.List;

/** Telefondaki müzik dosyalarını sırayla çözer, karta yollar (telefonun hoparlöründen çalmaz) */
final class Player extends Thread {
    interface Events {
        /** Yeni şarkının ilk sesi yollanmak üzere; dönen: şarkı numarası. jump: önceki kesildi */
        void track(Finder.Song s, boolean jump);

        void failed(String why);
    }

    private final Context ctx;
    private final List<Finder.Song> list;
    private final Engine.Feed feed;
    private final Events ev;
    private int at;
    private volatile int go;           // istenen atlama (±1)
    private volatile long seek = -1;
    private volatile boolean stop, paused;
    volatile long posMs;

    Player(Context ctx, List<Finder.Song> list, Engine.Feed feed, Events ev) {
        super("calar");
        this.ctx = ctx;
        this.list = list;
        this.feed = feed;
        this.ev = ev;
    }

    void end() {
        stop = true;
        interrupt();
    }

    void pause(boolean p) {
        paused = p;
    }

    boolean paused() {
        return paused;
    }

    void skip(int d) {
        go = d < 0 && posMs > 5000 ? 2 : d;  // 2: baştan
        paused = false;
    }

    void seek(long ms) {
        seek = ms;
    }

    private boolean gate(short[] pcm, long ms) throws InterruptedException {
        while (paused && !stop && go == 0 && seek < 0) Thread.sleep(30);
        if (stop || go != 0 || seek >= 0) return false;
        posMs = ms;
        return feed.frame(this, pcm, ms, 1500);
    }

    @Override
    public void run() {
        android.os.Process.setThreadPriority(android.os.Process.THREAD_PRIORITY_AUDIO);
        Pace pace = new Pace();
        boolean jump = true;
        int bad = 0;
        while (!stop) {
            Finder.Song s = list.get(at);
            ev.track(s, jump);
            posMs = 0;
            try {
                play(s, pace);
                bad = 0;
            } catch (InterruptedException e) {
                return;
            } catch (IOException | RuntimeException e) {
                ev.failed(s.title + " çalınamadı");
                if (++bad >= Math.min(5, list.size())) return;
            }
            int g = go;
            go = 0;
            jump = g != 0;
            if (g != 2) at = (at + (g < 0 ? list.size() - 1 : 1)) % list.size();
        }
    }

    private void play(Finder.Song s, Pace pace) throws IOException, InterruptedException {
        MediaExtractor x = new MediaExtractor();
        Pcm dec = null;
        try {
            x.setDataSource(ctx, s.uri(), null);
            MediaFormat f = null;
            for (int i = 0; i < x.getTrackCount() && f == null; i++) {
                MediaFormat k = x.getTrackFormat(i);
                if (String.valueOf(k.getString(MediaFormat.KEY_MIME)).startsWith("audio/")) {
                    f = k;
                    x.selectTrack(i);
                }
            }
            if (f == null) throw new IOException("ses yok");
            while (!stop && go == 0) {
                if (dec == null) dec = new Pcm(f, pace, this::gate);
                boolean done = dec.feed(new Pcm.Fill() {
                    @Override
                    public int fill(java.nio.ByteBuffer b) {
                        int n = x.readSampleData(b, 0);
                        us = Math.max(0, x.getSampleTime());
                        if (n >= 0) x.advance();
                        return n;
                    }

                    private long us;

                    @Override
                    public long us() {
                        return us;
                    }
                }, false);
                if (done) break;  // sonuna geldi
                long t = seek;
                if (t < 0) continue;
                seek = -1;
                x.seekTo(t * 1000, MediaExtractor.SEEK_TO_CLOSEST_SYNC);
                dec.close();  // durdurulan çözücü yeniden kurulur
                dec = null;
                feed.restart(this);
            }
        } finally {
            if (dec != null) dec.close();
            x.release();
        }
    }
}
