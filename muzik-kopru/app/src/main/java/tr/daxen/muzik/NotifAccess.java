package tr.daxen.muzik;

import android.service.notification.NotificationListenerService;

/**
 * Yalnız izin için: Android, çalan şarkının adını okumayı ve müzik uygulamasına komut vermeyi "bildirim erişimi" olan
 * uygulamalara açar (Sessions). Bildirimlerin kendisi okunmaz.
 */
public final class NotifAccess extends NotificationListenerService {
    @Override
    public void onListenerConnected() {
        Engine e = Engine.now;
        if (e != null) e.wakeSessions();
    }
}
