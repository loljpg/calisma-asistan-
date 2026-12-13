package tr.daxen.gozcu;

/**
 * Bir Bluetooth cihazının sinyali için iki durumlu Kalman süzgeci: düzey (dBm) ve değişim hızı (dB/sn).
 * BLE RSSI paketten pakete 4–8 dB oynar (yansıma, gövde gölgesi, reklam kanalı 37/38/39 farkı); basit
 * ortalama ya gecikir ya titrer. Kalman her ölçümü beklenen gürültüsüyle tartar, paket arası süreyi
 * hesaba katar ve hızı doğrudan kestirir: "biri yaklaşıyor" = sinyal düzenli olarak güçleniyor.
 * Yalın Java: Android'siz derlenip sınanabilir.
 */
final class RssiKf {
    /** ölçüm gürültüsü (dB²): ~4 dB std */
    static final float R = 16f;
    /** hız değişimi (dB²/sn³): insan yürüyüşünde sinyal hızı saniyede birkaç dB değişebilir */
    static final float Q = 0.5f;
    /** yaklaşma: hız en az bu kadar (dB/sn) … */
    static final float RATE = 1.5f;
    /** … en az bu kadar süredir (ms) */
    static final long HOLD_MS = 1500;

    float x, v;          // düzey, hız
    float p00 = R, p01 = 0, p11 = 4;  // kovaryans
    float slow;          // yavaş taban (~20 sn)
    int n;
    long lastMs, rateSince;
    boolean init;

    void feed(float z, long ms) {
        if (!init) {
            x = slow = z;
            v = 0;
            p00 = R; p01 = 0; p11 = 4;
            init = true;
            lastMs = ms;
            n = 1;
            return;
        }
        float dt = Math.max(0.02f, Math.min(3f, (ms - lastMs) / 1000f));
        lastMs = ms;
        // tahmin
        x += v * dt;
        float q00 = Q * dt * dt * dt / 3, q01 = Q * dt * dt / 2, q11 = Q * dt;
        float n00 = p00 + 2 * dt * p01 + dt * dt * p11 + q00;
        float n01 = p01 + dt * p11 + q01;
        float n11 = p11 + q11;
        // güncelleme
        float s = n00 + R, k0 = n00 / s, k1 = n01 / s, e = z - x;
        x += k0 * e;
        v += k1 * e;
        p00 = (1 - k0) * n00;
        p01 = (1 - k0) * n01;
        p11 = n11 - k1 * n01;
        slow += (x - slow) * Math.min(1f, dt / 20f);
        n++;
        if (v >= RATE) {
            if (rateSince == 0) rateSince = ms;
        } else rateSince = 0;
    }

    /** Uzun süre duyulmayan cihaz: hız sıfıra, düzey tabana döner (uyarı takılı kalmasın). */
    void quiet() {
        v *= 0.5f;
        x += (slow - x) * 0.5f;
        rateSince = 0;
    }

    boolean approaching(long ms) {
        return n >= 6 && x > -75 && x - slow > 4 && rateSince != 0 && ms - rateSince >= HOLD_MS;
    }
}
