package tr.daxen.muzik;

import android.app.Activity;
import android.app.Notification;
import android.app.NotificationChannel;
import android.app.NotificationManager;
import android.app.PendingIntent;
import android.app.Service;
import android.content.Context;
import android.content.Intent;
import android.content.pm.ServiceInfo;
import android.media.projection.MediaProjection;
import android.media.projection.MediaProjectionManager;
import android.os.Handler;
import android.os.IBinder;
import android.os.Looper;

/** Köprü açıkken çalışan servis: ekran kapalıyken de sürer, bildiriminden durdurulur */
public final class KopruService extends Service {
    static final String START = "tr.daxen.muzik.BASLAT", STOP = "tr.daxen.muzik.DURDUR";
    private static final int ID = 1;

    private Engine engine;
    private final Handler ui = new Handler(Looper.getMainLooper());
    private String shown = "";

    /** consent: ses paylaşımı izninin yanıtı; null: yalnız radyo ve telefondaki müzikler */
    static void start(Context c, Intent consent) {
        Intent i = new Intent(c, KopruService.class).setAction(START);
        if (consent != null) i.putExtra("izin", consent);
        c.startForegroundService(i);
    }

    static void stop(Context c) {
        c.stopService(new Intent(c, KopruService.class));
    }

    @Override
    public IBinder onBind(Intent i) {
        return null;
    }

    @Override
    public void onCreate() {
        super.onCreate();
        NotificationChannel ch = new NotificationChannel("kopru", "Köprü çalışırken", NotificationManager.IMPORTANCE_LOW);
        ch.setShowBadge(false);
        getSystemService(NotificationManager.class).createNotificationChannel(ch);
    }

    private Notification notification(String t, String s) {
        PendingIntent open = PendingIntent.getActivity(this, 0, new Intent(this, MainActivity.class), PendingIntent.FLAG_IMMUTABLE);
        PendingIntent stop = PendingIntent.getService(this, 1, new Intent(this, KopruService.class).setAction(STOP), PendingIntent.FLAG_IMMUTABLE);
        return new Notification.Builder(this, "kopru")
                .setSmallIcon(R.drawable.ic_note)
                .setContentTitle(t)
                .setContentText(s)
                .setContentIntent(open)
                .setOngoing(true)
                .setOnlyAlertOnce(true)
                .setShowWhen(false)
                .addAction(new Notification.Action.Builder(null, "Durdur", stop).build())
                .build();
    }

    @Override
    public int onStartCommand(Intent i, int flags, int startId) {
        if (i == null || !START.equals(i.getAction())) {
            stopSelf();
            return START_NOT_STICKY;
        }
        Intent consent = i.getParcelableExtra("izin");
        int type = ServiceInfo.FOREGROUND_SERVICE_TYPE_MEDIA_PLAYBACK;
        if (consent != null || engine != null && engine.sharing()) type |= ServiceInfo.FOREGROUND_SERVICE_TYPE_MEDIA_PROJECTION;
        try {
            startForeground(ID, notification("Müzik Köprüsü", "Kart aranıyor"), type);
        } catch (RuntimeException e) {
            stopSelf();
            return START_NOT_STICKY;
        }
        if (engine == null) {
            engine = new Engine(this, () -> ui.post(this::refresh));
            engine.start();
        }
        if (consent != null) {
            MediaProjection mp = getSystemService(MediaProjectionManager.class).getMediaProjection(Activity.RESULT_OK, consent);
            if (mp != null) engine.projection(mp);
        }
        return START_NOT_STICKY;
    }

    private void refresh() {
        Engine e = engine;
        if (e == null) return;
        String[] s = e.status();
        String k = s[0] + s[1].replaceAll("[\\d.,]+", "");
        if (k.equals(shown)) return;  // sayılar değişti diye bildirim yenilenmez
        shown = k;
        getSystemService(NotificationManager.class).notify(ID, notification(s[0], s[1]));
    }

    @Override
    public void onDestroy() {
        if (engine != null) engine.stop();
        engine = null;
        super.onDestroy();
    }
}
