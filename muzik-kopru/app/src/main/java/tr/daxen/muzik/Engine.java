package tr.daxen.muzik;

import android.content.Context;
import android.content.SharedPreferences;
import android.graphics.Bitmap;
import android.graphics.BitmapFactory;
import android.media.AudioManager;
import android.media.MediaMetadataRetriever;
import android.media.projection.MediaProjection;
import android.net.ConnectivityManager;
import android.net.LinkAddress;
import android.net.LinkProperties;
import android.net.Network;
import android.net.NetworkCapabilities;
import android.net.NetworkRequest;
import android.net.wifi.WifiManager;
import android.os.Build;
import android.os.Handler;
import android.os.HandlerThread;
import android.os.PowerManager;
import android.os.SystemClock;

import java.io.IOException;
import java.net.DatagramPacket;
import java.net.DatagramSocket;
import java.net.Inet4Address;
import java.net.InetAddress;
import java.net.InetSocketAddress;
import java.net.SocketTimeoutException;
import java.text.SimpleDateFormat;
import java.util.ArrayDeque;
import java.util.ArrayList;
import java.util.Date;
import java.util.List;
import java.util.Locale;
import java.util.concurrent.ExecutorService;
import java.util.concurrent.Executors;

/**
 * Köprünün işleyişi. Üç kaynak: telefonda çalan uygulamanın sesi (Capture), internet radyosu (Radio), telefondaki
 * dosyalar (Player). Hangisi etkinse onun sesi Sender'dan karta gider. Kart komut verir (Core.Host.command).
 * Görevler: ağ (netLoop), kararlar (h), indirme (bg); ses kendi görevlerinde üretilir.
 */
final class Engine implements Core.Host, Capture.Out, Radio.Events, Player.Events {
    static volatile Engine now;

    interface Feed {
        /** 256 örnek; extra: kartın halkasının dışında telefonda bekletilecek ses. Yer yoksa bekler. false: bu kaynak bırakıldı */
        boolean frame(Object who, short[] pcm, long ms, int extra) throws InterruptedException;

        void restart(Object who);
    }

    private final Context ctx;
    final SharedPreferences prefs;
    final Core core;
    private final Sender snd;
    private final Finder finder;
    private final Lyrics lyrics;
    private final Sessions ses;
    private final HandlerThread ht = new HandlerThread("kopru");
    private final Handler h;
    private final ExecutorService bg = Executors.newFixedThreadPool(2);
    private Thread net;
    private volatile boolean running;
    private PowerManager.WakeLock wake;
    private WifiManager.WifiLock wifi;
    private WifiManager.MulticastLock multi;
    private final Runnable onChange;

    // ağ
    private volatile Network wifiNet;
    private volatile List<InetAddress> bcast = new ArrayList<>();
    private volatile boolean reopen;
    private DatagramSocket sock;
    private volatile InetAddress card;
    volatile String netError = "";

    // kaynak
    private volatile int src = Wire.SONG;
    private volatile Object live;       // etkin Radio ya da Player
    private Radio radio;
    private Player player;
    private Item station;
    private boolean stationOn;
    private String stationSong = "", sourceNote = "";
    private List<Item> stations = new ArrayList<>();
    private Finder.Song song;
    private MediaProjection mp;
    private Capture cap;
    volatile boolean capOn;             // ses paylaşımı açık
    private long sourceAt;

    // yakalanan ses (yakalama görevi)
    private final Pace pace = new Pace();
    private boolean idle = true, lost = true;
    private long zeros, posMs;
    private volatile long heardAt, muteUntil, wantsOffAt;

    // çalan şarkı
    private String trackId = "";
    private volatile int gen;
    private boolean artDone;
    private String flash = "";
    private long flashUntil;

    // karttan gelen arama
    private volatile int req;
    private List<Item> rows = new ArrayList<>();
    private int rowsReq = -1;
    private Item asked;                 // uygulamada açtırılan arama
    private long askedAt, askedPlay;
    private int askStep;
    private String askedFrom = "";

    private int savedVol = -1;
    private final ArrayDeque<String> log = new ArrayDeque<>();

    Engine(Context c, Runnable onChange) {
        ctx = c.getApplicationContext();
        this.onChange = onChange;
        prefs = prefs(ctx);
        core = new Core(this, prefs.getInt("anahtar", 0), version(ctx), Build.MANUFACTURER + " " + Build.MODEL);
        snd = core.sender;
        finder = new Finder(ctx, prefs);
        lyrics = new Lyrics(ctx);
        ht.start();
        h = new Handler(ht.getLooper());
        ses = new Sessions(ctx, h, this::publish);
    }

    static SharedPreferences prefs(Context c) {
        return c.getSharedPreferences("kopru", Context.MODE_PRIVATE);
    }

    static int version(Context c) {
        try {
            return (int) c.getPackageManager().getPackageInfo(c.getPackageName(), 0).getLongVersionCode();
        } catch (android.content.pm.PackageManager.NameNotFoundException e) {
            return 0;
        }
    }

    // ============================================================================ açma, kapama
    private final ConnectivityManager.NetworkCallback netCb = new ConnectivityManager.NetworkCallback() {
        @Override
        public void onLinkPropertiesChanged(Network n, LinkProperties lp) {
            List<InetAddress> b = new ArrayList<>();
            for (LinkAddress a : lp.getLinkAddresses())
                if (a.getAddress() instanceof Inet4Address) {
                    byte[] ip = a.getAddress().getAddress();
                    int len = a.getPrefixLength();
                    for (int i = 0; i < 4; i++) {
                        int bits = Math.max(0, Math.min(8, len - 8 * i));
                        ip[i] |= (byte) (255 >> bits);
                    }
                    try {
                        b.add(InetAddress.getByAddress(ip));
                    } catch (java.net.UnknownHostException ignored) {
                    }
                }
            bcast = b;
            if (!n.equals(wifiNet)) reopen = true;
            wifiNet = n;
        }

        @Override
        public void onLost(Network n) {
            if (!n.equals(wifiNet)) return;
            wifiNet = null;
            bcast = new ArrayList<>();
            reopen = true;
        }
    };

    void start() {
        if (running) return;
        running = true;
        now = this;
        PowerManager pm = (PowerManager) ctx.getSystemService(Context.POWER_SERVICE);
        wake = pm.newWakeLock(PowerManager.PARTIAL_WAKE_LOCK, "muzikkoprusu:ses");
        wake.setReferenceCounted(false);
        wake.acquire();
        WifiManager wm = (WifiManager) ctx.getSystemService(Context.WIFI_SERVICE);
        wifi = wm.createWifiLock(WifiManager.WIFI_MODE_FULL_HIGH_PERF, "muzikkoprusu");
        wifi.setReferenceCounted(false);
        wifi.acquire();
        multi = wm.createMulticastLock("muzikkoprusu");
        multi.setReferenceCounted(false);
        multi.acquire();
        try {
            card = prefs.contains("kart") ? InetAddress.getByName(prefs.getString("kart", "")) : null;
        } catch (IOException ignored) {
        }
        ((ConnectivityManager) ctx.getSystemService(Context.CONNECTIVITY_SERVICE)).registerNetworkCallback(
                new NetworkRequest.Builder().addTransportType(NetworkCapabilities.TRANSPORT_WIFI).build(), netCb);
        net = new Thread(this::netLoop, "ag");
        net.start();
        h.post(this::tick);
        note("başladı, sürüm " + version(ctx) + ", Android " + Build.VERSION.SDK_INT + ", " + Build.MODEL);
    }

    void stop() {
        if (!running) return;
        running = false;
        now = null;
        try {
            ((ConnectivityManager) ctx.getSystemService(Context.CONNECTIVITY_SERVICE)).unregisterNetworkCallback(netCb);
        } catch (IllegalArgumentException ignored) {
        }
        h.post(() -> {
            stopSource();
            ses.stop();
            quiet(false);
            if (cap != null) cap.end();
            cap = null;
            if (mp != null) mp.stop();
            mp = null;
            wake.release();
            wifi.release();
            multi.release();
            bg.shutdownNow();
            ht.quitSafely();
        });
    }

    void wakeSessions() {
        h.post(ses::start);
    }

    /** Ses paylaşımı izni alındı */
    void projection(MediaProjection p) {
        h.post(() -> {
            if (cap != null) cap.end();
            mp = p;
            p.registerCallback(new MediaProjection.Callback() {
                @Override
                public void onStop() {
                    if (mp != p) return;
                    mp = null;
                    if (cap != null) cap.end();
                    cap = null;
                    capOn = false;
                    note("ses paylaşımı durdu");
                    publish();
                }
            }, h);
            cap = new Capture(p, this);
            heardAt = SystemClock.elapsedRealtime();
            capOn = true;
            cap.start();
            note("ses paylaşımı açık");
            publish();
        });
    }

    boolean sharing() {
        return capOn;
    }

    // ============================================================================ ağ
    private void netLoop() {
        android.os.Process.setThreadPriority(android.os.Process.THREAD_PRIORITY_URGENT_AUDIO);
        byte[] buf = new byte[2048];
        DatagramPacket p = new DatagramPacket(buf, buf.length);
        int timeout = -1;
        while (running) {
            try {
                if (sock == null || reopen) open();
                core.tick(SystemClock.elapsedRealtime());
                int t = !core.linked() ? 100 : snd.bufferedMs() > 0 ? 4 : 20;
                if (t != timeout) sock.setSoTimeout(timeout = t);
                p.setLength(buf.length);
                sock.receive(p);
                if (core.rx(buf, p.getLength(), SystemClock.elapsedRealtime()) && !p.getAddress().equals(card)) {
                    card = p.getAddress();
                    prefs.edit().putString("kart", card.getHostAddress()).apply();
                }
            } catch (SocketTimeoutException ignored) {
            } catch (IOException | RuntimeException e) {
                netError = String.valueOf(e.getMessage());
                note("ağ: " + netError);
                close();
                timeout = -1;
                SystemClock.sleep(700);
            }
        }
        close();
    }

    private void open() throws IOException {
        close();
        reopen = false;
        DatagramSocket s = new DatagramSocket(null);
        s.setReuseAddress(true);
        s.setBroadcast(true);
        Network n = wifiNet;
        if (n != null) n.bindSocket(s);  // mobil veri ya da VPN açıkken de ev ağından
        s.bind(new InetSocketAddress(Wire.PORT));
        s.setReceiveBufferSize(65536);
        s.setSoTimeout(100);
        sock = s;
        netError = "";
    }

    private void close() {
        if (sock != null) sock.close();
        sock = null;
    }

    @Override
    public void send(byte[] b, int n, int to) {
        DatagramSocket s = sock;
        if (s == null) return;
        if (to == 1) {
            for (InetAddress a : bcast) send(s, b, n, a);
        } else if (card != null) send(s, b, n, card);
    }

    private void send(DatagramSocket s, byte[] b, int n, InetAddress a) {
        try {
            s.send(new DatagramPacket(b, n, a, Wire.PORT));
        } catch (IOException e) {
            netError = String.valueOf(e.getMessage());
        }
    }

    @Override
    public void saveKey(int key) {
        prefs.edit().putInt("anahtar", key).apply();
    }

    @Override
    public void linkChanged() {
        note(new String[]{"", "kart aranıyor", "kartta onay bekleniyor", "kart reddetti", "kart bağlandı"}[core.state]);
        if (core.linked()) multi.release();
        else if (running) multi.acquire();
        h.post(() -> {
            quiet(core.linked());
            publish();
        });
        onChange.run();
    }

    // ============================================================================ sesin yolu
    final Feed feed = new Feed() {
        @Override
        public boolean frame(Object who, short[] pcm, long ms, int extra) throws InterruptedException {
            while (live == who && (snd.full() || snd.bufferedMs() > snd.capacityMs() + extra || !core.ready() && snd.bufferedMs() > 600)) Thread.sleep(15);
            if (live != who) return false;
            snd.frame(pcm, 0, ms);
            return true;
        }

        @Override
        public void restart(Object who) {
            if (live == who) snd.restart(gen);
        }
    };

    @Override
    public void captured(short[] b, int frames) {
        long t = SystemClock.elapsedRealtime();
        boolean z = true;
        for (int i = 0; i < 2 * frames && z; i++) z = b[i] <= 2 && b[i] >= -2;
        if (z) zeros += frames;
        else {
            zeros = 0;
            heardAt = t;
        }
        if (core.wants()) wantsOffAt = 0;
        else if (wantsOffAt == 0) wantsOffAt = t;
        if (src != Wire.SONG || !core.ready() || t < muteUntil || wantsOffAt != 0 && t - wantsOffAt > 1500) {
            lost = true;
            idle = true;
            return;
        }
        if (idle && z) return;
        idle = false;
        if (lost) {  // arada ses atıldı: kart eskisini bırakıp yeniden doldursun
            snd.restart(gen);
            pace.reset();
            lost = false;
        }
        if (zeros > 3 * 44100) {  // çalan yok: kart kalanı bitirip bekler
            snd.flush(true);
            pace.reset();
            idle = true;
            return;
        }
        long p = ses.position();
        if (Math.abs(p - posMs) > 400) posMs = p;
        else posMs += (p - posMs) / 40;
        pace.trim(snd.bufferedMs(), snd.capacityMs() + 120);
        pace.feed(b, 0, frames, 2, (pcm, at) -> snd.frame(pcm, 0, posMs));
        posMs += frames * 10L / 441;
    }

    @Override
    public void captureFailed(String why) {
        h.post(() -> {
            capOn = false;
            note("ses alınamadı: " + why);
            publish();
        });
    }

    /** Çalan kaynak bırakılır; ses uygulamadan (yakalama) gelir */
    private void stopSource() {
        live = null;
        if (radio != null) radio.end();
        if (player != null) player.end();
        radio = null;
        player = null;
        stationSong = sourceNote = "";
        src = Wire.SONG;
    }

    private void begin(int kind, Object who) {
        src = kind;
        trackId = "";
        live = who;
        lost = true;
        snd.restart(gen);
        if (ses.playing()) ses.pause();  // ikisi birden çalmasın
        sourceAt = SystemClock.elapsedRealtime();
    }

    // ============================================================================ ne çalıyor
    private void track(String title, String artist, long dur, boolean jump, int key) {
        String id = src + "|" + key + "|" + title + "|" + artist;
        if (id.equals(trackId)) return;
        trackId = id;
        artDone = false;
        int g = gen = core.newGen();
        if (jump) {
            snd.restart(g);
            lost = true;
        } else snd.track(g);
        muteUntil = 0;
        if (title.isEmpty() || src == Wire.RADIO) return;
        Item a = asked;
        if (a != null && ses.playing()) asked = null;  // istenen açıldı
        bg.execute(() -> {
            for (int i = 0; i < 3 && g == gen && running; i++) {
                try {
                    Names.Lrc l = lyrics.find(title, artist, dur);
                    if (l != null) core.lyrics(g, l.ms, l.text);
                    return;
                } catch (IOException e) {
                    try {
                        Thread.sleep(3000L << i);
                    } catch (InterruptedException x) {
                        return;
                    }
                }
            }
        });
    }

    private void art(int g, java.util.concurrent.Callable<Bitmap> from) {
        artDone = true;
        bg.execute(() -> {
            try {
                Bitmap b = from.call();
                if (b == null) return;
                if (b.getConfig() == Bitmap.Config.HARDWARE) b = b.copy(Bitmap.Config.ARGB_8888, false);
                int s = Math.min(b.getWidth(), b.getHeight());
                Bitmap q = Bitmap.createScaledBitmap(Bitmap.createBitmap(b, (b.getWidth() - s) / 2, (b.getHeight() - s) / 2, s, s), 64, 64, true);
                int[] px = new int[4096];
                q.getPixels(px, 0, 64, 0, 0, 64, 64);
                core.cover(g, Names.cover(px));
            } catch (Exception | OutOfMemoryError e) {
                note("kapak: " + e.getMessage());
            }
        });
    }

    private Bitmap load(String uri) throws IOException {
        if (uri.startsWith("http")) {
            byte[] b = Net.bytes(uri, 4 << 20);
            BitmapFactory.Options o = new BitmapFactory.Options();
            o.inSampleSize = b.length > 400000 ? 4 : 1;
            return BitmapFactory.decodeByteArray(b, 0, b.length, o);
        }
        try (java.io.InputStream in = ctx.getContentResolver().openInputStream(android.net.Uri.parse(uri))) {
            return BitmapFactory.decodeStream(in);
        }
    }

    static String appName(Context c, String pkg) {
        try {
            android.content.pm.PackageManager pm = c.getPackageManager();
            return pm.getApplicationLabel(pm.getApplicationInfo(pkg, 0)).toString();
        } catch (android.content.pm.PackageManager.NameNotFoundException e) {
            return pkg.isEmpty() ? "Telefon" : pkg;
        }
    }

    /** Müzik uygulaması: seçilen, yoksa bilinenlerden kurulu olan */
    static String app(Context c) {
        String p = prefs(c).getString("uygulama", "");
        List<String> have = MainActivity.players(c);
        if (have.contains(p)) return p;
        for (String s : new String[]{"com.google.android.apps.youtube.music", "deezer.android.app", "com.spotify.music"}) if (have.contains(s)) return s;
        return have.isEmpty() ? "" : have.get(0);
    }

    private String problem(long t) {
        if (t < flashUntil) return flash;
        if (src != Wire.SONG) return sourceNote;
        if (!capOn) return ses.playing() ? "Telefonda uygulamayı açıp Başlat'a dokun (ses paylaşımı kapalı)" : "";
        if (ses.playing() && t - heardAt > 8000 && t - ses.playingSince > 8000)
            return appName(ctx, ses.pkg()) + " sesini paylaşmıyor. " + (ses.pkg().contains("spotify") ? "Spotify buna izin vermiyor; şarkıyı başka uygulamadan aç" : "Başka bir müzik uygulaması dene");
        return "";
    }

    private void say(String s, int ms) {
        flash = s;
        flashUntil = SystemClock.elapsedRealtime() + ms;
        if (!s.isEmpty()) note(s);
    }

    /** Karttaki şarkı bilgisi (h görevinde) */
    private void publish() {
        if (!running) return;
        long t = SystemClock.elapsedRealtime();
        if (src != Wire.SONG && ses.playing() && ses.playingSince > sourceAt + 1500) stopSource();  // telefonda bir şey açıldı: söz onun
        String pr = problem(t);
        if (src == Wire.RADIO) {
            track(station.title, "", 0, false, 0);
            core.meta((stationOn && radio != null ? 1 : 0) | 4, src, stationSong.isEmpty() ? station.title : stationSong, stationSong.isEmpty() ? station.sub : station.title, "Radyo", pr, 0, 0, t);
        } else if (src == Wire.LOCAL) {
            Player p = player;
            if (song == null || p == null) return;
            core.meta((p.paused() ? 0 : 1) | 2, src, song.title, song.artist, "Telefon", pr, song.dur, p.posMs, t);
        } else {
            String title = ses.title(), artist = ses.artist();
            if (title.isEmpty()) title = ses.on() ? "" : heardAt > 0 && t - heardAt < 3000 ? "Telefondan gelen ses" : "";
            track(title, artist, ses.duration(), muteUntil > t, 0);
            if (!artDone && !title.isEmpty()) {
                Bitmap b = ses.art();
                String u = ses.artUri();
                if (b != null) art(gen, () -> b);
                else if (!u.isEmpty()) art(gen, () -> load(u));
            }
            boolean on = ses.on() ? ses.playing() : t - heardAt < 1500;
            core.meta((on ? 1 : 0) | (ses.canSeek() ? 2 : 0), src, title, artist, ses.any() ? appName(ctx, ses.pkg()) : "", pr, ses.duration(), ses.position(), t);
        }
        onChange.run();
    }

    @Override
    public void track(Finder.Song s, boolean jump) {
        Player from = (Player) Thread.currentThread();
        java.util.concurrent.CountDownLatch done = new java.util.concurrent.CountDownLatch(1);
        h.post(() -> {  // ilk sesten önce numara değişmiş olmalı: çalar bekler
            if (player == from) {
                song = s;
                sourceNote = "";
                track(s.title, s.artist, s.dur, jump, (int) s.id);
                art(gen, () -> {
                    try (MediaMetadataRetriever m = new MediaMetadataRetriever()) {
                        m.setDataSource(ctx, s.uri());
                        byte[] b = m.getEmbeddedPicture();
                        return b == null ? null : BitmapFactory.decodeByteArray(b, 0, b.length);
                    }
                });
                publish();
            }
            done.countDown();
        });
        try {
            done.await(2, java.util.concurrent.TimeUnit.SECONDS);
        } catch (InterruptedException e) {
            from.interrupt();
        }
    }

    @Override
    public void failed(String why) {
        h.post(() -> {
            say(why, 5000);
            publish();
        });
    }

    @Override
    public void radioTitle(String s) {
        h.post(() -> {
            stationSong = s;
            publish();
        });
    }

    @Override
    public void radioState(boolean on, String why) {
        h.post(() -> {
            stationOn = on;
            sourceNote = why;
            if (!why.isEmpty()) note(why);
            publish();
        });
    }

    // ============================================================================ her saniye
    private void tick() {
        if (!running) return;
        ses.start();
        ask();
        quiet(core.linked());
        publish();
        h.postDelayed(this::tick, 700);
    }

    /** Kart çalarken telefonun kendi hoparlörü kısılır (en alt basamak: sıfırda bazı uygulamalar durur) */
    private void quiet(boolean on) {
        AudioManager am = (AudioManager) ctx.getSystemService(Context.AUDIO_SERVICE);
        on = on && src == Wire.SONG && capOn && core.ready() && prefs.getBoolean("kis", true);
        int v = am.getStreamVolume(AudioManager.STREAM_MUSIC);
        try {
            if (on && savedVol < 0 && v > 1) {
                savedVol = v;
                am.setStreamVolume(AudioManager.STREAM_MUSIC, 1, 0);
            } else if (!on && savedVol >= 0) {
                if (v <= 1) am.setStreamVolume(AudioManager.STREAM_MUSIC, savedVol, 0);
                savedVol = -1;
            }
        } catch (SecurityException ignored) {  // rahatsız etme kipi
        }
    }

    // ============================================================================ karttan komutlar
    @Override
    public void command(int op, byte[] d) {
        h.post(() -> {
            try {
                run(op, d);
            } catch (RuntimeException e) {
                note("komut " + op + ": " + e);
            }
            publish();
        });
    }

    private void run(int op, byte[] d) {
        long t = SystemClock.elapsedRealtime();
        switch (op) {
            case Wire.OP_PLAY:
                if (src == Wire.RADIO) {
                    if (radio == null) tune(station);
                } else if (src == Wire.LOCAL && player != null) player.pause(false);
                else ses.play();
                break;
            case Wire.OP_PAUSE:
                if (src == Wire.RADIO) {
                    live = null;
                    if (radio != null) radio.end();
                    radio = null;
                    stationOn = false;
                    snd.restart(gen);
                } else if (src == Wire.LOCAL && player != null) player.pause(true);
                else ses.pause();
                break;
            case Wire.OP_NEXT:
            case Wire.OP_PREV: {
                int w = op == Wire.OP_NEXT ? 1 : -1;
                if (src == Wire.RADIO) {
                    int i = 0;
                    for (int k = 0; k < stations.size(); k++) if (stations.get(k).ref.equals(station.ref)) i = k;
                    if (stations.size() > 1) tune(stations.get((i + w + stations.size()) % stations.size()));
                } else if (src == Wire.LOCAL && player != null) player.skip(w);
                else {
                    if (ses.any()) cut(2500);
                    ses.skip(w);
                    if (ses.any() && !ses.playing()) ses.play();
                }
                break;
            }
            case Wire.OP_SEEK: {
                if (d.length < 4) return;
                long ms = Wire.u32(d, 0) & 0xFFFFFFFFL;
                if (src == Wire.LOCAL && player != null) player.seek(ms);
                else if (src == Wire.SONG && ses.canSeek()) {
                    cut(350);
                    ses.seek(ms);
                }
                break;
            }
            case Wire.OP_FIND:
                if (d.length > 2) find(d[0] & 255, d[1], new String(d, 2, d.length - 2, java.nio.charset.StandardCharsets.UTF_8).trim());
                break;
            case Wire.OP_LIST:
                if (d.length > 1) find(d[0] & 255, d[1], "");
                break;
            case Wire.OP_PICK: {
                Item i = d.length > 1 ? row(d[0] & 255, d[1] & 255) : null;
                if (i == null) say("Liste eskimiş, yeniden ara", 5000);
                else play(i, rows);
                break;
            }
            case Wire.OP_MARK: {
                Item i = d.length > 2 ? row(d[1] & 255, d[2] & 255) : null;
                if (i != null) prefs.edit().putString("ayrilan" + (d[0] & 1), i.save()).apply();
                break;
            }
            case Wire.OP_GO: {
                Item i = d.length > 0 ? Item.load(prefs.getString("ayrilan" + (d[0] & 1), null)) : null;
                if (i == null) say("Bu bölüme ayrılan müzik telefonda yok, yeniden ayır", 8000);
                else play(i, null);
                break;
            }
            case Wire.OP_UNPAIR:
                core.forget();
                break;
            default:
                note("bilinmeyen komut " + op);
        }
    }

    private Item row(int r, int i) {
        return r == rowsReq && i < rows.size() ? rows.get(i) : null;
    }

    /** Yakalanan ses kesilir: eski şarkının kuyruğu kulaklığa gitmesin */
    private void cut(int ms) {
        muteUntil = SystemClock.elapsedRealtime() + ms;
        snd.restart(gen);
    }

    private void find(int r, int kind, String q) {
        req = r;
        core.list(r, 0, new ArrayList<>());
        bg.execute(() -> {
            List<Item> l;
            try {
                if (kind == Wire.LOCAL && !Finder.allowed(ctx)) throw new IOException("Uygulamada “Telefondaki müzikler” iznini ver");
                l = kind == Wire.RADIO ? finder.radio(q) : kind == Wire.LOCAL ? finder.phone(q) : finder.songs(q, appName(ctx, app(ctx)));
            } catch (IOException | RuntimeException e) {
                note("arama: " + e);
                if (req == r) core.error(r, e.getMessage() != null && e.getMessage().startsWith("Uygulamada") ? e.getMessage() : "Telefonun internetine ulaşılamadı");
                return;
            }
            h.post(() -> {
                if (req != r) return;
                List<Wire.Row> w = new ArrayList<>();
                for (Item i : l) w.add(i.row());
                rows = l;
                rowsReq = r;
                core.list(r, l.isEmpty() ? 2 : 1, w);
            });
        });
    }

    private void play(Item it, List<Item> around) {
        note("aç: " + it.title);
        asked = null;
        if (it.kind == Wire.RADIO) {
            stations = new ArrayList<>();
            for (Item i : around != null ? around : finder.recent()) if (i.kind == Wire.RADIO) stations.add(i);
            tune(it);
        } else if (it.kind == Wire.LOCAL) {
            List<Finder.Song> q = finder.queue(it, around);
            if (q.isEmpty()) {
                say("Telefondaki dosya bulunamadı", 6000);
                return;
            }
            stopSource();
            player = new Player(ctx, q, feed, this);
            begin(Wire.LOCAL, player);
            player.start();
        } else {
            stopSource();
            trackId = "";
            asked = it;
            askStep = 0;
            askedAt = SystemClock.elapsedRealtime();
            ask();
        }
    }

    private void tune(Item st) {
        stopSource();
        station = st;
        stationOn = false;
        sourceNote = "Radyoya bağlanılıyor";
        radio = new Radio(st, feed, this);
        begin(Wire.RADIO, radio);
        radio.start();
        finder.played(st);
    }

    /** İstenen şarkıyı uygulamaya açtırır: oturumu varsa ona sorulur, yoksa uyandırılır, o da olmazsa ekranı açılır */
    private void ask() {
        Item it = asked;
        if (it == null) return;
        long t = SystemClock.elapsedRealtime();
        String pkg = app(ctx), name = appName(ctx, pkg);
        if (!ses.on()) {
            asked = null;
            say("Uygulamada “Bildirim erişimi” iznini ver: şarkı onunla açılıyor", 9000);
            return;
        }
        if (pkg.isEmpty()) {
            asked = null;
            say("Telefonda aranabilen bir müzik uygulaması yok", 9000);
            return;
        }
        switch (askStep) {
            case 0:
            case 1:
                askedFrom = ses.title() + "|" + ses.artist();
                if (ses.search(pkg, it)) {
                    cut(4000);
                    askStep = 2;
                    askedPlay = t;
                } else if (askStep == 0) {
                    note(name + " açık değil, uyandırılıyor");
                    ses.wake();
                    askStep = 1;
                    askedAt = t;
                } else if (t - askedAt > 5000) screen(it, pkg, name, t);
                break;
            case 2:  // şarkı değişti mi?
            case 3:
                if (ses.playing() && pkg.equals(ses.pkg()) && (!askedFrom.equals(ses.title() + "|" + ses.artist()) || ses.position() < t - askedPlay + 1500)) asked = null;
                else if (t - askedPlay > 7000) {
                    if (askStep == 2) screen(it, pkg, name, t);
                    else {
                        asked = null;
                        say(name + " şarkıyı açmadı. Telefonda bir kez açıp yeniden dene", 9000);
                    }
                }
                break;
            default:
        }
    }

    private void screen(Item it, String pkg, String name, long t) {
        if (ses.searchByScreen(pkg, it)) {
            askStep = 3;
            askedPlay = t;
        } else {
            asked = null;
            say("Telefonda " + name + " uygulamasını bir kez aç, sonra yeniden dene", 9000);
        }
    }

    // ============================================================================ tanı
    void note(String s) {
        synchronized (log) {
            log.add(new SimpleDateFormat("HH:mm:ss", Locale.ROOT).format(new Date()) + "  " + s);
            while (log.size() > 60) log.poll();
        }
    }

    /** Ana ekrandaki iki satır: durum ve ayrıntısı */
    String[] status() {
        Wire.Status s = core.st;
        if (core.state == Core.ASKING) return new String[]{"Kartta onay bekleniyor", "Kartın ekranındaki soruda “Bağla”ya dokun"};
        if (core.state == Core.REFUSED) return new String[]{"Kart reddetti", "Bir dakika sonra kendiliğinden yeniden sorar"};
        if (!core.linked()) return wifiNet == null ? new String[]{"Wi-Fi kapalı", "Telefonu kartla aynı Wi-Fi'ye bağla"}
                : new String[]{"Kart aranıyor", "Kartta “Telefondan müzik” oturumu açık olmalı, ikisi aynı Wi-Fi'de"};
        if (!core.ready()) return new String[]{"Karta bağlı", "Kartta kulaklık bağlı değil"};
        String pr = problem(SystemClock.elapsedRealtime());
        if (!pr.isEmpty()) return new String[]{"Karta bağlı", pr};
        boolean flow = snd.bufferedMs() > 0 && s != null && (s.flags & 2) != 0;
        return new String[]{flow ? "Karta ses gidiyor" : "Karta bağlı", flow ? snd.kbps() + " kbps, " + String.format(Locale.ROOT, "%.1f", snd.bufferedMs() / 1000f) + " sn hazır" : "Kartta ya da telefonda bir şey çal"};
    }

    String report() {
        StringBuilder b = new StringBuilder();
        Wire.Status s = core.st;
        String[] t = status();
        b.append("Müzik Köprüsü ").append(version(ctx)).append(", Android ").append(Build.VERSION.SDK_INT).append(", ").append(Build.MODEL).append('\n');
        b.append(t[0]).append(": ").append(t[1]).append('\n');
        b.append("kart fw ").append(core.cardFw).append(", ").append(snd.sent).append(" paket, ").append(snd.resent).append(" yeniden, ").append(snd.under).append(" boşalma, ").append(snd.skipped).append(" atlama\n");
        if (s != null) b.append("kart: halka ").append(s.level).append('/').append(s.slots * 14).append(", Wi-Fi ").append(s.rssi).append(" dBm, boş bellek ").append(s.heapKb).append(" KB, bayrak ").append(s.flags).append('\n');
        b.append("ses paylaşımı ").append(capOn ? "açık" : "kapalı").append(", bildirim erişimi ").append(ses.on() ? "açık" : "kapalı").append(", kaynak ").append(src).append(", hız ").append(String.format(Locale.ROOT, "%+.2f‰", (pace.ratio() - 1) * 1000)).append('\n');
        if (!netError.isEmpty()) b.append("ağ hatası: ").append(netError).append('\n');
        synchronized (log) {
            for (String l : log) b.append(l).append('\n');
        }
        return b.toString();
    }
}
