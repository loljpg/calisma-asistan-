package tr.daxen.gozcu;

import android.annotation.SuppressLint;
import android.bluetooth.BluetoothAdapter;
import android.bluetooth.BluetoothManager;
import android.bluetooth.le.BluetoothLeScanner;
import android.bluetooth.le.ScanCallback;
import android.bluetooth.le.ScanRecord;
import android.bluetooth.le.ScanResult;
import android.bluetooth.le.ScanSettings;
import android.content.Context;
import android.os.SystemClock;

import java.util.ArrayList;
import java.util.HashMap;
import java.util.List;
import java.util.Map;

/**
 * Telefonun Bluetooth (BLE) taraması. Her adres için iki ortalama tutulur: hızlı (ema, ~2 sn) ve yavaş
 * (slow, ~20 sn). Hızlı olan yavaşı 4 dB'den çok geçip sinyal -70 dBm'den güçlüyse cihaz "yaklaşıyor"
 * sayılır: telefonu, saati ya da kulaklığı olan biri telefona doğru geliyordur. Bluetooth yön vermez,
 * yalnız telefona göre yakınlık verir. 30 sn duyulmayan cihaz listeden düşer.
 */
final class Ble {
    static final class Seen {
        byte[] addr = new byte[6];
        String key, name = "";
        float ema, slow;
        int n;
        long lastMs, nearSince;

        boolean approaching() {
            return n >= 4 && ema > -70 && ema - slow > 4;
        }

        int rssi() {
            return Math.round(ema);
        }
    }

    private final Context ctx;
    private final Map<String, Seen> seen = new HashMap<>();
    private BluetoothLeScanner sc;
    private boolean on;

    Ble(Context c) {
        ctx = c.getApplicationContext();
    }

    boolean running() {
        return on;
    }

    /** false: Bluetooth kapalı ya da yok */
    @SuppressLint("MissingPermission")
    boolean start() {
        if (on) return true;
        BluetoothManager bm = (BluetoothManager) ctx.getSystemService(Context.BLUETOOTH_SERVICE);
        BluetoothAdapter ad = bm == null ? null : bm.getAdapter();
        if (ad == null || !ad.isEnabled()) return false;
        sc = ad.getBluetoothLeScanner();
        if (sc == null) return false;
        ScanSettings s = new ScanSettings.Builder()
                .setScanMode(ScanSettings.SCAN_MODE_LOW_LATENCY)
                .setReportDelay(0)
                .build();
        try {
            sc.startScan(null, s, cb);
        } catch (SecurityException e) {
            return false;
        }
        on = true;
        return true;
    }

    @SuppressLint("MissingPermission")
    void stop() {
        if (!on) return;
        on = false;
        try {
            if (sc != null) sc.stopScan(cb);
        } catch (Exception ignored) {
        }
    }

    private final ScanCallback cb = new ScanCallback() {
        @Override
        public void onScanResult(int type, ScanResult r) {
            add(r);
        }

        @Override
        public void onBatchScanResults(List<ScanResult> rs) {
            for (ScanResult r : rs) add(r);
        }
    };

    @SuppressLint("MissingPermission")
    private void add(ScanResult r) {
        if (r == null || r.getDevice() == null) return;
        String key = r.getDevice().getAddress();
        if (key == null) return;
        long now = SystemClock.elapsedRealtime();
        synchronized (seen) {
            Seen e = seen.get(key);
            if (e == null) {
                e = new Seen();
                e.key = key;
                String[] h = key.split(":");
                for (int i = 0; i < 6 && i < h.length; i++) {
                    try {
                        e.addr[i] = (byte) Integer.parseInt(h[i], 16);
                    } catch (NumberFormatException ignored) {
                    }
                }
                e.ema = e.slow = r.getRssi();
                seen.put(key, e);
            }
            float rs = r.getRssi();
            e.ema += (rs - e.ema) * 0.3f;
            e.slow += (rs - e.slow) * 0.04f;
            e.n++;
            e.lastMs = now;
            ScanRecord rec = r.getScanRecord();
            String nm = rec != null ? rec.getDeviceName() : null;
            if (nm == null) {
                try {
                    nm = r.getDevice().getName();
                } catch (SecurityException ignored) {
                }
            }
            if (nm != null && !nm.isEmpty()) e.name = nm;
            if (e.approaching()) {
                if (e.nearSince == 0) e.nearSince = now;
            } else e.nearSince = 0;
        }
    }

    /** Güçlüden zayıfa, son 30 sn'de duyulanlar */
    List<Seen> list() {
        long now = SystemClock.elapsedRealtime();
        List<Seen> o = new ArrayList<>();
        synchronized (seen) {
            seen.values().removeIf(e -> now - e.lastMs > 30000);
            for (Seen e : seen.values()) {
                // 3 sn'dir duyulmayanın hızlı ortalaması yavaşa yaklaşır (yaklaşma uyarısı takılı kalmasın)
                if (now - e.lastMs > 3000) e.ema += (e.slow - e.ema) * 0.5f;
                o.add(e);
            }
        }
        o.sort((a, b) -> Float.compare(b.ema, a.ema));
        return o;
    }
}
