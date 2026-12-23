package tr.daxen.muzik;

import static org.junit.Assert.assertEquals;
import static org.junit.Assert.assertFalse;
import static org.junit.Assert.assertTrue;
import static org.robolectric.Shadows.shadowOf;

import android.app.Application;
import android.app.NotificationManager;
import android.content.ComponentName;
import android.content.Context;
import android.graphics.Bitmap;
import android.graphics.Canvas;
import android.graphics.Color;
import android.media.MediaMetadata;
import android.media.session.MediaController;
import android.media.session.MediaSession;
import android.media.session.MediaSessionManager;
import android.media.session.PlaybackState;
import android.os.SystemClock;
import android.view.View;

import org.junit.After;
import org.junit.Before;
import org.junit.Test;
import org.junit.runner.RunWith;
import org.robolectric.Robolectric;
import org.robolectric.RobolectricTestRunner;
import org.robolectric.RuntimeEnvironment;
import org.robolectric.android.controller.ActivityController;
import org.robolectric.annotation.Config;
import org.robolectric.annotation.GraphicsMode;
import org.robolectric.fakes.RoboCursor;
import org.robolectric.shadows.ShadowMediaController;
import org.robolectric.shadows.ShadowSystemClock;

import java.io.File;
import java.io.FileOutputStream;
import java.io.OutputStream;
import java.lang.reflect.Constructor;
import java.lang.reflect.Proxy;
import java.net.ServerSocket;
import java.net.Socket;
import java.time.Duration;
import java.util.ArrayList;
import java.util.Collections;
import java.util.List;
import java.util.concurrent.Callable;

/** Uygulamanın kendisi, sahte kart ve sahte müzik uygulamasıyla */
@RunWith(RobolectricTestRunner.class)
@Config(sdk = 34, qualifiers = "w400dp-h1500dp-xhdpi")
@GraphicsMode(GraphicsMode.Mode.NATIVE)
public class KopruTest {
    private static final String YT = "com.google.android.apps.youtube.music";
    private Application app;
    private volatile boolean stop;
    private FakeCard card;
    private Engine engine;
    private final List<String> asked = Collections.synchronizedList(new ArrayList<>());
    private MediaController mc;

    @Before
    public void setup() {
        app = RuntimeEnvironment.getApplication();
        Thread clock = new Thread(() -> {  // Robolectric'te saat kendi yürümez
            while (!stop) {
                try {
                    Thread.sleep(5);
                } catch (InterruptedException ignored) {
                }
                ShadowSystemClock.advanceBy(Duration.ofMillis(5));
            }
        });
        clock.setDaemon(true);
        clock.start();
    }

    @After
    public void close() {
        if (engine != null) engine.stop();
        if (card != null) card.stop = true;
        stop = true;
    }

    private static void until(String what, int ms, Callable<Boolean> c) throws Exception {
        long t = System.nanoTime();
        while (!c.call()) {
            if (System.nanoTime() - t > ms * 1000000L) throw new AssertionError("olmadı: " + what);
            Thread.sleep(10);
        }
    }

    private MediaController controller(String pkg) throws Exception {
        Class<?> ic = Class.forName("android.media.session.ISessionController");
        Object b = Proxy.newProxyInstance(ic.getClassLoader(), new Class<?>[]{ic}, (p, m, a) -> {
            if (m.getName().equals("playFromSearch")) asked.add("ara:" + a[a.length - 2]);
            else asked.add(m.getName());
            Class<?> r = m.getReturnType();
            return r == boolean.class ? (Object) false : r == int.class ? (Object) 0 : r == long.class ? (Object) 0L : null;
        });
        Constructor<?> k = MediaSession.Token.class.getDeclaredConstructor(int.class, ic);
        k.setAccessible(true);
        MediaController c = new MediaController(app, (MediaSession.Token) k.newInstance(1000, b));
        ShadowMediaController s = shadowOf(c);
        s.setPackageName(pkg);
        return c;
    }

    private void playing(String title, String artist, long pos, boolean on, Bitmap art) {
        ShadowMediaController s = shadowOf(mc);
        MediaMetadata.Builder m = new MediaMetadata.Builder().putString(MediaMetadata.METADATA_KEY_TITLE, title).putString(MediaMetadata.METADATA_KEY_ARTIST, artist)
                .putLong(MediaMetadata.METADATA_KEY_DURATION, 200000);
        if (art != null) m.putBitmap(MediaMetadata.METADATA_KEY_ALBUM_ART, art);
        s.setMetadata(m.build());
        s.setPlaybackState(new PlaybackState.Builder().setState(on ? PlaybackState.STATE_PLAYING : PlaybackState.STATE_PAUSED, pos, 1, SystemClock.elapsedRealtime())
                .setActions(PlaybackState.ACTION_SEEK_TO).build());
        for (MediaController.Callback c : s.getCallbacks()) c.onMetadataChanged(m.build());
    }

    private void sound(int ms, double hz) throws Exception {
        short[] b = new short[2 * 882];
        for (int i = 0; i < ms / 20; i++) {
            for (int k = 0; k < 882; k++) b[2 * k] = b[2 * k + 1] = (short) (hz == 0 ? 0 : 8000 * Math.sin((i * 882 + k) * 2 * Math.PI * hz / 44100));
            engine.captured(b, 882);
            Thread.sleep(20);
        }
    }

    @Test
    public void kopru() throws Exception {
        card = new FakeCard();
        Engine.prefs(app).edit().putString("kart", FakeCard.IP).putString("uygulama", YT).commit();
        shadowOf(app.getSystemService(NotificationManager.class)).setNotificationListenerAccessGranted(new ComponentName(app, NotifAccess.class), true);
        mc = controller(YT);
        shadowOf((MediaSessionManager) app.getSystemService(Context.MEDIA_SESSION_SERVICE)).addController(mc);
        android.content.pm.ResolveInfo ri = new android.content.pm.ResolveInfo();
        ri.serviceInfo = new android.content.pm.ServiceInfo();
        ri.serviceInfo.packageName = YT;
        ri.serviceInfo.name = "Servis";
        shadowOf(app.getPackageManager()).addResolveInfoForIntent(new android.content.Intent("android.media.browse.MediaBrowserService"), ri);

        engine = new Engine(app, () -> {
        });
        engine.start();
        until("onay bekleniyor", 3000, () -> engine.core.state == Core.ASKING);
        until("bağlandı", 6000, () -> engine.core.linked());
        assertEquals(77, Engine.prefs(app).getInt("anahtar", 0));

        // Telefonda şarkı çalıyor
        Bitmap art = Bitmap.createBitmap(300, 200, Bitmap.Config.ARGB_8888);
        new Canvas(art).drawColor(Color.RED);
        playing("Gülpembe", "Barış Manço", 30000, true, art);
        until("şarkı adı kartta", 4000, () -> card.title.equals("Gülpembe") && card.artist.equals("Barış Manço") && (card.flags & 3) == 3);
        until("kapak kartta", 4000, () -> card.covVer > 0 && (card.flags & 8) != 0);
        sound(600, 440);
        until("ses kartta", 2000, () -> card.audio > 3 && card.audioGen == card.gen);

        // Kendiliğinden sıradaki şarkı: numara değişir, akış kesilmez
        int g = card.gen;
        playing("Dönence", "Barış Manço", 0, true, null);
        until("sıradaki şarkı", 4000, () -> card.title.equals("Dönence") && card.gen != g && (card.flags & 8) == 0);
        sound(400, 330);
        until("ses yeni numarayla", 2000, () -> card.audioGen == card.gen);

        // Karttan komutlar
        card.command(Wire.OP_PAUSE);
        until("duraklat", 2000, () -> asked.contains("pause"));
        card.command(Wire.OP_NEXT);
        until("sıradaki", 2000, () -> asked.contains("next"));
        byte[] ms = new byte[4];
        Wire.p32(ms, 0, 90000);
        card.command(Wire.OP_SEEK, ms);
        until("sar", 2000, () -> asked.contains("seekTo"));

        // Karttan arama (internet yoksa yalnız "aynen ara" satırları gelir), sonra seçme
        card.find(5, Wire.SONG, "kuzu kuzu");
        until("arama yanıtı", 60000, () -> card.listReq == 5 && card.listStatus > 0);
        assertEquals(1, card.listStatus);
        synchronized (card.lists) {
            assertTrue(card.lists.get(5).get(0), card.lists.get(5).get(0).startsWith("“kuzu kuzu”"));
        }
        card.command(Wire.OP_PICK, 5, 0);
        until("uygulamada ara", 3000, () -> asked.contains("ara:kuzu kuzu"));
        playing("Kuzu Kuzu", "Tarkan", 0, true, null);
        until("istenen açıldı", 4000, () -> card.title.equals("Kuzu Kuzu"));
        card.command(Wire.OP_MARK, 0, 5, 0);
        until("ayır", 2000, () -> !Engine.prefs(app).getString("ayrilan0", "").isEmpty());
        asked.clear();
        card.command(Wire.OP_GO, 0);
        until("ayrılanı çal", 3000, () -> asked.contains("ara:kuzu kuzu"));
        card.command(Wire.OP_PICK, 99, 0);
        until("eski liste", 3000, () -> card.note.startsWith("Liste eskimiş"));

        // Radyo: son dinlenenlerden biri açılır, yayının içindeki ad ve ses karta gelir (çözücü sahte: ne verilirse o çıkar)
        ServerSocket web = new ServerSocket(0, 5, java.net.InetAddress.getByName("127.0.0.1"));
        Thread srv = new Thread(() -> station(web));
        srv.setDaemon(true);
        srv.start();
        Engine.prefs(app).edit().putString("radyolar", new Item(Wire.RADIO, "Deneme Radyosu", "128 kbps", "http://127.0.0.1:" + web.getLocalPort() + "/yayin", false).save()).commit();
        card.command(Wire.OP_LIST, 6, Wire.RADIO);
        until("radyo listesi", 90000, () -> card.listReq == 6 && card.listStatus == 1);
        int had = card.audio;
        card.command(Wire.OP_PICK, 6, 0);
        until("radyo adı", 8000, () -> card.src == Wire.RADIO && card.title.equals("Biri - Şarkısı") && card.artist.equals("Deneme Radyosu") && (card.flags & 5) == 5);
        until("radyo sesi", 5000, () -> card.audio > had + 5 && card.audioGen == card.gen);
        card.command(Wire.OP_PAUSE);
        until("radyo durdu", 3000, () -> (card.flags & 1) == 0);
        card.command(Wire.OP_PLAY);
        until("radyo sürdü", 8000, () -> (card.flags & 1) == 1);

        // Telefondaki dosyalar
        shadowOf(app).grantPermissions("android.permission.READ_MEDIA_AUDIO");
        songs();
        card.command(Wire.OP_LIST, 7, Wire.LOCAL);
        until("telefon listesi", 5000, () -> card.listReq == 7 && card.listStatus == 1);
        synchronized (card.lists) {
            assertEquals("Odak|Klasör: 3 şarkı, karışık", card.lists.get(7).get(0));
            assertEquals("Parça 1|Sanatçı 1", card.lists.get(7).get(1));
        }
        int had2 = card.audio;
        card.command(Wire.OP_PICK, 7, 1);
        until("dosya çalıyor", 8000, () -> card.src == Wire.LOCAL && card.title.equals("Parça 1") && card.audio > had2 + 5);
        card.command(Wire.OP_NEXT);
        until("sıradaki dosya", 8000, () -> card.title.equals("Parça 2") && card.audioGen == card.gen);
        card.command(Wire.OP_SEEK, ms);
        Thread.sleep(300);
        card.command(Wire.OP_PAUSE);
        until("dosya durdu", 3000, () -> (card.flags & 1) == 0);

        // Telefonda elle bir şarkı açılınca söz yeniden uygulamaya geçer
        Thread.sleep(2000);
        playing("Dönence", "Barış Manço", 0, false, null);
        playing("Dönence", "Barış Manço", 0, true, null);
        until("uygulamaya dönüş", 5000, () -> card.src == Wire.SONG && card.title.equals("Dönence"));

        // Sesini vermeyen uygulama: şarkı çalıyor görünüyor ama gelen hep sessizlik
        until("paylaşım kapalı uyarısı", 3000, () -> card.note.contains("ses paylaşımı kapalı"));
        engine.capOn = true;
        sound(9500, 0);
        until("sessiz uygulama uyarısı", 3000, () -> card.note.contains("sesini paylaşmıyor"));
        sound(100, 440);
        until("ses gelince uyarı kalkar", 3000, () -> card.note.isEmpty());

        System.out.println(engine.report());
        assertFalse(engine.report().isEmpty());
        card.command(Wire.OP_UNPAIR);
        until("eşleşme silindi", 3000, () -> Engine.prefs(app).getInt("anahtar", 1) == 0);
    }

    /** Sahte yayın: her 4096 baytta bir ad; 128 kbps çerçeveler */
    private void station(ServerSocket web) {
        while (!stop) {
            try (Socket s = web.accept()) {
                s.getInputStream().read(new byte[2000]);
                OutputStream o = s.getOutputStream();
                o.write("HTTP/1.1 200 OK\r\nContent-Type: audio/mpeg\r\nicy-metaint: 4096\r\nConnection: close\r\n\r\n".getBytes());
                byte[] f = new byte[417];
                for (int i = 4; i < 417; i++) f[i] = (byte) (i * 7);
                f[0] = (byte) 0xFF;
                f[1] = (byte) 0xFB;
                f[2] = (byte) 0x90;
                f[3] = 0x40;
                byte[] t = new byte[1 + 48], w = "StreamTitle='Biri - Şarkısı';".getBytes(java.nio.charset.StandardCharsets.UTF_8);
                t[0] = 3;
                System.arraycopy(w, 0, t, 1, w.length);
                for (long n = 0; !stop; n++) {
                    o.write(f[(int) (n % 417)] & 255);
                    if (n % 4096 == 4095) o.write(n == 4095 ? t : new byte[1]);
                    if (n % 4096 == 0) o.flush();
                }
            } catch (java.io.IOException ignored) {
            }
        }
    }

    private void songs() throws Exception {
        RoboCursor c = new RoboCursor();
        c.setColumnNames(java.util.Arrays.asList("_id", "title", "artist", "duration", "bucket_id", "bucket_display_name"));
        c.setResults(new Object[][]{{1L, "Parça 1", "Sanatçı 1", 200000L, 9L, "Odak"}, {2L, "Parça 2", "Sanatçı 2", 200000L, 9L, "Odak"}, {3L, "Parça 3", "<unknown>", 200000L, 9L, "Odak"}});
        android.net.Uri u = android.provider.MediaStore.Audio.Media.EXTERNAL_CONTENT_URI;
        shadowOf(app.getContentResolver()).setCursor(u, c);
        android.media.MediaFormat f = android.media.MediaFormat.createAudioFormat("audio/mpeg", 44100, 2);
        byte[] data = new byte[6000000];
        for (int i = 0; i < data.length; i++) data[i] = (byte) (i * 13);
        for (int i = 1; i <= 3; i++)
            org.robolectric.shadows.ShadowMediaExtractor.addTrack(org.robolectric.shadows.util.DataSource.toDataSource(app, android.content.ContentUris.withAppendedId(u, i), null), f, data);
    }

    @Test
    public void ekran() throws Exception {
        ActivityController<MainActivity> c = Robolectric.buildActivity(MainActivity.class).setup();
        shot(c.get(), "kapali");
        engine = new Engine(app, () -> {
        });
        engine.start();
        shadowOf(android.os.Looper.getMainLooper()).idleFor(Duration.ofSeconds(1));
        shot(c.get(), "acik");
        c.pause().stop().destroy();
    }

    private static void shot(MainActivity a, String name) throws Exception {
        View v = a.getWindow().getDecorView();
        v.measure(View.MeasureSpec.makeMeasureSpec(800, View.MeasureSpec.EXACTLY), View.MeasureSpec.makeMeasureSpec(3000, View.MeasureSpec.EXACTLY));
        v.layout(0, 0, 800, 3000);
        Bitmap b = Bitmap.createBitmap(800, 3000, Bitmap.Config.ARGB_8888);
        v.draw(new Canvas(b));
        File d = new File(System.getProperty("ekran.klasoru", "build/ekran"));
        d.mkdirs();
        try (FileOutputStream o = new FileOutputStream(new File(d, name + ".png"))) {
            b.compress(Bitmap.CompressFormat.PNG, 100, o);
        }
    }
}
