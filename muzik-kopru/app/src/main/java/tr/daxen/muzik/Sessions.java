package tr.daxen.muzik;

import android.app.SearchManager;
import android.content.ComponentName;
import android.content.Context;
import android.content.Intent;
import android.graphics.Bitmap;
import android.media.AudioManager;
import android.media.MediaMetadata;
import android.media.session.MediaController;
import android.media.session.MediaSessionManager;
import android.media.session.PlaybackState;
import android.os.Bundle;
import android.os.Handler;
import android.os.SystemClock;
import android.provider.MediaStore;
import android.provider.Settings;
import android.view.KeyEvent;

import java.util.ArrayList;
import java.util.List;

/** Telefondaki müzik uygulaması: ne çalıyor, oynat/duraklat, arayıp açma. Bildirim erişimi ister. Hepsi Engine'in görevinde. */
final class Sessions {
    private final Context ctx;
    private final Handler h;
    private final Runnable changed;
    private final MediaSessionManager msm;
    private final ComponentName me;
    private final List<MediaController> all = new ArrayList<>();
    private MediaController cur;
    private volatile PlaybackState st;  // cur'un son durumu ve bilgisi
    private volatile MediaMetadata md;
    private boolean on;
    long playingSince;
    private boolean wasPlaying;

    private final MediaController.Callback cb = new MediaController.Callback() {
        @Override
        public void onPlaybackStateChanged(PlaybackState s) {
            choose();
        }

        @Override
        public void onMetadataChanged(MediaMetadata m) {
            choose();
        }

        @Override
        public void onSessionDestroyed() {
            refresh();
        }
    };
    private final MediaSessionManager.OnActiveSessionsChangedListener listener = this::set;

    Sessions(Context ctx, Handler h, Runnable changed) {
        this.ctx = ctx;
        this.h = h;
        this.changed = changed;
        msm = (MediaSessionManager) ctx.getSystemService(Context.MEDIA_SESSION_SERVICE);
        me = new ComponentName(ctx, NotifAccess.class);
    }

    static boolean allowed(Context c) {
        return c.getSystemService(android.app.NotificationManager.class).isNotificationListenerAccessGranted(new ComponentName(c, NotifAccess.class));
    }

    boolean on() {
        return on;
    }

    /** İzin verilmişse dinlemeye başlar; verilmemişse sonra yeniden denenir */
    void start() {
        if (on || !allowed(ctx)) return;
        try {
            msm.addOnActiveSessionsChangedListener(listener, me, h);
            on = true;
            refresh();
        } catch (SecurityException ignored) {
        }
    }

    void stop() {
        if (on) msm.removeOnActiveSessionsChangedListener(listener);
        on = false;
        for (MediaController c : all) c.unregisterCallback(cb);
        all.clear();
        cur = null;
    }

    private void refresh() {
        try {
            set(msm.getActiveSessions(me));
        } catch (SecurityException e) {
            on = false;
        }
    }

    private void set(List<MediaController> l) {
        for (MediaController c : all) c.unregisterCallback(cb);
        all.clear();
        if (l != null)
            for (MediaController c : l) {
                if (c.getPackageName().equals(ctx.getPackageName())) continue;
                all.add(c);
                c.registerCallback(cb, h);
            }
        choose();
    }

    private static boolean playing(PlaybackState s) {
        return s != null && (s.getState() == PlaybackState.STATE_PLAYING || s.getState() == PlaybackState.STATE_BUFFERING);
    }

    private void choose() {
        MediaController b = null;
        for (MediaController c : all) if (playing(c.getPlaybackState()) && (b == null || same(c, cur))) b = c;
        if (b == null) for (MediaController c : all) if (same(c, cur)) b = c;
        if (b == null && !all.isEmpty()) b = all.get(0);
        cur = b;
        st = b == null ? null : b.getPlaybackState();
        md = b == null ? null : b.getMetadata();
        if (playing() && !wasPlaying) playingSince = SystemClock.elapsedRealtime();
        wasPlaying = playing();
        changed.run();
    }

    private static boolean same(MediaController a, MediaController b) {
        return a != null && b != null && a.getSessionToken().equals(b.getSessionToken());
    }

    // ---------------------------------------------------------------- ne çalıyor
    boolean any() {
        return cur != null;
    }

    boolean playing() {
        return playing(st);
    }

    String pkg() {
        return cur == null ? "" : cur.getPackageName();
    }

    private String meta(String... keys) {
        MediaMetadata m = md;
        if (m != null)
            for (String k : keys) {
                CharSequence s = m.getText(k);
                if (s != null && s.length() > 0) return s.toString();
            }
        return "";
    }

    String title() {
        return meta(MediaMetadata.METADATA_KEY_TITLE, MediaMetadata.METADATA_KEY_DISPLAY_TITLE);
    }

    String artist() {
        return meta(MediaMetadata.METADATA_KEY_ARTIST, MediaMetadata.METADATA_KEY_ALBUM_ARTIST, MediaMetadata.METADATA_KEY_DISPLAY_SUBTITLE);
    }

    long duration() {
        MediaMetadata m = md;
        return m == null ? 0 : Math.max(0, m.getLong(MediaMetadata.METADATA_KEY_DURATION));
    }

    Bitmap art() {
        MediaMetadata m = md;
        if (m == null) return null;
        for (String k : new String[]{MediaMetadata.METADATA_KEY_ALBUM_ART, MediaMetadata.METADATA_KEY_ART, MediaMetadata.METADATA_KEY_DISPLAY_ICON}) {
            Bitmap b = m.getBitmap(k);
            if (b != null && !b.isRecycled()) return b;
        }
        return null;
    }

    String artUri() {
        return meta(MediaMetadata.METADATA_KEY_ALBUM_ART_URI, MediaMetadata.METADATA_KEY_ART_URI, MediaMetadata.METADATA_KEY_DISPLAY_ICON_URI);
    }

    long position() {
        PlaybackState s = st;
        if (s == null || s.getPosition() < 0) return 0;
        long p = s.getPosition();
        if (s.getState() == PlaybackState.STATE_PLAYING) p += (long) ((SystemClock.elapsedRealtime() - s.getLastPositionUpdateTime()) * s.getPlaybackSpeed());
        return Math.max(0, p);
    }

    boolean canSeek() {
        PlaybackState s = st;
        return s != null && (s.getActions() & PlaybackState.ACTION_SEEK_TO) != 0 && duration() > 0;
    }

    // ---------------------------------------------------------------- komutlar
    void play() {
        if (cur != null) cur.getTransportControls().play();
        else wake();
    }

    void pause() {
        if (cur != null) cur.getTransportControls().pause();
        else key(KeyEvent.KEYCODE_MEDIA_PAUSE);
    }

    void skip(int d) {
        if (cur == null) key(d > 0 ? KeyEvent.KEYCODE_MEDIA_NEXT : KeyEvent.KEYCODE_MEDIA_PREVIOUS);
        else if (d > 0) cur.getTransportControls().skipToNext();
        else cur.getTransportControls().skipToPrevious();
    }

    void seek(long ms) {
        if (cur != null) cur.getTransportControls().seekTo(ms);
    }

    /** Son kullanılan müzik uygulamasını uyandırır (kulaklığın oynat tuşuna basılmış gibi) */
    void wake() {
        key(KeyEvent.KEYCODE_MEDIA_PLAY);
    }

    private void key(int code) {
        AudioManager am = (AudioManager) ctx.getSystemService(Context.AUDIO_SERVICE);
        am.dispatchMediaKeyEvent(new KeyEvent(KeyEvent.ACTION_DOWN, code));
        am.dispatchMediaKeyEvent(new KeyEvent(KeyEvent.ACTION_UP, code));
    }

    static Bundle searchExtras(Item it) {
        Bundle b = new Bundle();
        b.putString(SearchManager.QUERY, it.ref);
        b.putString(MediaStore.EXTRA_MEDIA_FOCUS, it.playlist ? MediaStore.Audio.Playlists.ENTRY_CONTENT_TYPE : "vnd.android.cursor.item/*");
        if (it.playlist) b.putString(MediaStore.EXTRA_MEDIA_PLAYLIST, it.ref);
        return b;
    }

    /** Uygulamanın açık oturumuna "ara ve çal" der. false: oturumu yok */
    boolean search(String pkg, Item it) {
        for (MediaController c : all)
            if (c.getPackageName().equals(pkg)) {
                cur = c;
                c.getTransportControls().playFromSearch(it.ref, searchExtras(it));
                return true;
            }
        return false;
    }

    /** Uygulamayı ekrana getirerek arat (yalnız "üstte göster" izniyle arka plandan açılabilir) */
    boolean searchByScreen(String pkg, Item it) {
        if (!Settings.canDrawOverlays(ctx)) return false;
        Intent i = new Intent(MediaStore.INTENT_ACTION_MEDIA_PLAY_FROM_SEARCH).setPackage(pkg).putExtras(searchExtras(it)).addFlags(Intent.FLAG_ACTIVITY_NEW_TASK);
        try {
            ctx.startActivity(i);
            return true;
        } catch (RuntimeException e) {
            return false;
        }
    }
}
