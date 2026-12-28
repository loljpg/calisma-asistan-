package com.loljpg.calismaasistani;

import java.nio.charset.StandardCharsets;
import java.util.ArrayList;
import java.util.List;

/**
 * Kartta eklenen planları telefonun takvimindeki etkinliklerle eşler (docs/firebase.md "device/plan").
 * Android'siz: native/test/EsleTest.java ile bilgisayarda sınanır.
 */
final class Esle {
    /** Karttan gelen: k numara, t zaman (ms), a ad, silindi: kartta silindi. */
    static final class Plan {
        final int k;
        final long t;
        final String a;
        final boolean silindi;

        Plan(int k, long t, String a, boolean silindi) {
            this.k = k;
            this.t = t;
            this.a = a;
            this.silindi = silindi;
        }
    }

    /** Takvime yazılmış plan: kartın gönderdiği haliyle, açılan etkinliğin kimliğiyle. */
    static final class Kayit {
        final int k;
        final long t;
        final String a;
        final long etkinlik;

        Kayit(int k, long t, String a, long etkinlik) {
            this.k = k;
            this.t = t;
            this.a = a;
            this.etkinlik = etkinlik;
        }
    }

    /** Etkinliğin takvimdeki şimdiki hali. */
    static final class Etkinlik {
        final long t;
        final String a;
        final boolean butunGun;
        final boolean tekrarli;

        Etkinlik(long t, String a, boolean butunGun, boolean tekrarli) {
            this.t = t;
            this.a = a;
            this.butunGun = butunGun;
            this.tekrarli = tekrarli;
        }
    }

    interface Takvim {
        /** Yoksa ya da silinmişse null. */
        Etkinlik bul(long etkinlik);

        /** Açılan etkinliğin kimliği; yazılamadıysa -1. */
        long ekle(long t, String a);

        void sil(long etkinlik);
    }

    static final long GUN = 86400000L;

    private Esle() {}

    /**
     * Planları takvime işler, yeni eşleme listesini döndürür. Yalnız burada açılmış, tekrarı olmayan ve vakti
     * geçmemiş etkinlik silinir; takvimden silinmiş bir plan yeniden açılmaz.
     */
    static List<Kayit> isle(List<Plan> planlar, List<Kayit> kayitlar, Takvim takvim, long simdi) {
        List<Kayit> son = new ArrayList<>(kayitlar);
        for (Plan p : planlar) {
            int i = 0;
            while (i < son.size() && son.get(i).k != p.k) i++;
            Kayit var = i < son.size() ? son.get(i) : null;
            Etkinlik e = var == null ? null : takvim.bul(var.etkinlik);
            boolean ayni = var != null && ((var.t == p.t && var.a.equals(p.a)) || (e != null && e.t == p.t));
            if (p.silindi) {
                if (!ayni) continue;
                if (e != null && !e.tekrarli && e.t + (e.butunGun ? GUN : 0) > simdi) takvim.sil(var.etkinlik);
                son.remove(i);
                continue;
            }
            if (ayni || p.t <= simdi || p.a.isEmpty()) continue;
            long id = takvim.ekle(p.t, p.a);
            if (id < 0) continue;
            if (var != null) son.remove(i);  // kart sıfırlanmış: aynı numara başka plan, eski etkinlik takvimde kalır
            son.add(new Kayit(p.k, p.t, p.a, id));
        }
        for (int i = son.size() - 1; i >= 0; i--) {  // vakti geçen eşleme bırakılır (takvime dokunulmaz)
            Kayit k = son.get(i);
            Etkinlik e = takvim.bul(k.etkinlik);
            if (Math.max(k.t, e == null ? 0 : e.t) + GUN < simdi) son.remove(i);
        }
        return son;
    }

    /** Kartın ad kuralı (core/ajanda.h ajAd): tek satır, '|' yok, en çok 60 bayt, harf ortadan bölünmez. */
    static String kisalt(String s) {
        String a = (s == null ? "" : s).replace('\n', ' ').replace('\r', ' ').replace('\t', ' ').replace('|', '/').trim();
        while (a.getBytes(StandardCharsets.UTF_8).length > 60) a = a.substring(0, a.offsetByCodePoints(a.length(), -1));
        return a;
    }
}
