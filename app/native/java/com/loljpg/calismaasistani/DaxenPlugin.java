package com.loljpg.calismaasistani;

import android.Manifest;
import android.content.Context;
import android.content.Intent;
import android.content.SharedPreferences;
import com.getcapacitor.JSObject;
import com.getcapacitor.PermissionState;
import com.getcapacitor.Plugin;
import com.getcapacitor.PluginCall;
import com.getcapacitor.PluginMethod;
import com.getcapacitor.annotation.CapacitorPlugin;
import com.getcapacitor.annotation.Permission;
import com.getcapacitor.annotation.PermissionCallback;
import java.util.concurrent.ExecutorService;
import java.util.concurrent.Executors;

/** Web tarafının (www/js/native.js) takvim ve paylaşma kapısı. */
@CapacitorPlugin(
    name = "Daxen",
    permissions = @Permission(alias = "takvim", strings = {Manifest.permission.READ_CALENDAR, Manifest.permission.WRITE_CALENDAR})
)
public class DaxenPlugin extends Plugin {
    private final ExecutorService is = Executors.newSingleThreadExecutor();

    @PluginMethod
    public void durum(PluginCall call) {
        is.execute(() -> call.resolve(durumu()));
    }

    /** İzni ister, paylaşımı açar, ilk turu yapar. */
    @PluginMethod
    public void ac(PluginCall call) {
        if (getPermissionState("takvim") != PermissionState.GRANTED) {
            requestPermissionForAlias("takvim", call, "izinGeldi");
            return;
        }
        baslat(call);
    }

    @PermissionCallback
    private void izinGeldi(PluginCall call) {
        if (getPermissionState("takvim") == PermissionState.GRANTED) baslat(call);
        else call.reject("Takvim izni verilmedi. Telefonun Ayarlar → Uygulamalar bölümünden açılabilir.");
    }

    private void baslat(PluginCall call) {
        is.execute(() -> {
            if (!kimlikAl(call)) {
                call.reject("Önce buluta giriş yap.");
                return;
            }
            Context c = getContext().getApplicationContext();
            Esitle.ac(c);
            Esitle.calis(c);
            call.resolve(durumu());
        });
    }

    private boolean kimlikAl(PluginCall call) {
        String db = call.getString("dbUrl", ""), anahtar = call.getString("apiKey", ""), yenileme = call.getString("refreshToken", ""), uid = call.getString("uid", "");
        if (db.isEmpty() || anahtar.isEmpty() || yenileme.isEmpty() || !uid.matches("[A-Za-z0-9_-]{1,128}")) return false;
        Esitle.kimlik(getContext().getApplicationContext(), db, anahtar, yenileme, uid);
        return true;
    }

    /** Uygulama açılınca: oturum bilgisi tazelenir, bir tur yapılır. Paylaşım kapalıysa bir şey yapmaz. */
    @PluginMethod
    public void esitle(PluginCall call) {
        is.execute(() -> {
            Context c = getContext().getApplicationContext();
            if (Esitle.acik(c)) {
                kimlikAl(call);
                Esitle.kur(c);
                Esitle.calis(c);
            }
            call.resolve(durumu());
        });
    }

    @PluginMethod
    public void kapat(PluginCall call) {
        is.execute(() -> {
            Esitle.kapat(getContext().getApplicationContext());
            call.resolve(durumu());
        });
    }

    /** Düz metni telefonun paylaşma penceresiyle verir (kart raporu). */
    @PluginMethod
    public void paylas(PluginCall call) {
        String metin = call.getString("metin", "");
        if (metin.isEmpty()) {
            call.reject("Paylaşılacak metin yok.");
            return;
        }
        Intent i = new Intent(Intent.ACTION_SEND).setType("text/plain").putExtra(Intent.EXTRA_TEXT, metin);
        i.putExtra(Intent.EXTRA_SUBJECT, call.getString("baslik", ""));
        getActivity().startActivity(Intent.createChooser(i, call.getString("baslik", "")));
        call.resolve();
    }

    private JSObject durumu() {
        Context c = getContext().getApplicationContext();
        SharedPreferences a = Esitle.ayar(c);
        JSObject o = new JSObject();
        boolean izin = Takvim.izin(c);
        o.put("acik", a.getBoolean("acik", false));
        o.put("izin", izin);
        o.put("son", a.getLong("son", 0));
        o.put("sayi", a.getInt("sayi", 0));
        o.put("hata", a.getString("hata", ""));
        String[] t = null;
        try {
            if (izin) t = new Takvim(c).yazilacak();
        } catch (RuntimeException e) {
            // takvim sağlayıcısı yok
        }
        o.put("takvim", t == null || t[1] == null ? "" : t[1]);
        return o;
    }
}
