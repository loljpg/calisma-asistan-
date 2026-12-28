package com.loljpg.calismaasistani;

import android.Manifest;
import android.content.ContentResolver;
import android.content.ContentUris;
import android.content.ContentValues;
import android.content.Context;
import android.content.pm.PackageManager;
import android.database.Cursor;
import android.net.Uri;
import android.provider.CalendarContract.Calendars;
import android.provider.CalendarContract.Events;
import android.provider.CalendarContract.Instances;
import java.util.ArrayList;
import java.util.Calendar;
import java.util.List;
import java.util.TimeZone;

/** Telefonun takvimi: gelecek 7 gün okunur; kartta eklenen plan yazılır ve yalnız o silinir. */
final class Takvim implements Esle.Takvim {
    static final int EN_COK = 40;  // core/ajanda.h AJ_TAKVIM

    /** Kartın göreceği satır. */
    static final class Satir {
        long id;
        long t;
        String a;
        boolean butunGun;
        boolean tekrarli;
    }

    private final ContentResolver cr;

    Takvim(Context c) {
        cr = c.getContentResolver();
    }

    static boolean izin(Context c) {
        return c.checkSelfPermission(Manifest.permission.READ_CALENDAR) == PackageManager.PERMISSION_GRANTED
            && c.checkSelfPermission(Manifest.permission.WRITE_CALENDAR) == PackageManager.PERMISSION_GRANTED;
    }

    /** Bütün gün etkinlikleri takvimde UTC gece yarısıyla durur; kart yerel gece yarısını bekler. */
    static long yerel(long utc) {
        Calendar u = Calendar.getInstance(TimeZone.getTimeZone("UTC"));
        u.setTimeInMillis(utc);
        Calendar y = Calendar.getInstance();
        y.clear();
        y.set(u.get(Calendar.YEAR), u.get(Calendar.MONTH), u.get(Calendar.DAY_OF_MONTH));
        return y.getTimeInMillis();
    }

    private static long bugun() {
        Calendar y = Calendar.getInstance();
        y.set(Calendar.HOUR_OF_DAY, 0);
        y.set(Calendar.MINUTE, 0);
        y.set(Calendar.SECOND, 0);
        y.set(Calendar.MILLISECOND, 0);
        return y.getTimeInMillis();
    }

    /** Görünür takvimlerin gelecek 7 günü, zamana göre; reddedilen ve iptal edilenler yok. */
    List<Satir> yediGun(long simdi) {
        List<Satir> v = new ArrayList<>();
        Uri.Builder u = Instances.CONTENT_URI.buildUpon();
        ContentUris.appendId(u, simdi - Esle.GUN);  // bütün günler UTC ile durur: kenardakiler kaçmasın
        ContentUris.appendId(u, simdi + 7 * Esle.GUN);
        String[] alan = {Instances.EVENT_ID, Instances.BEGIN, Instances.END, Instances.TITLE, Instances.ALL_DAY, Instances.RRULE};
        String kosul = Calendars.VISIBLE + "=1 AND (" + Events.STATUS + " IS NULL OR " + Events.STATUS + "!=" + Events.STATUS_CANCELED + ")"
            + " AND (" + Events.SELF_ATTENDEE_STATUS + " IS NULL OR " + Events.SELF_ATTENDEE_STATUS + "!=2)";  // 2: reddedildi
        try (Cursor c = cr.query(u.build(), alan, kosul, null, Instances.BEGIN + " ASC")) {
            while (c != null && c.moveToNext()) {
                Satir s = new Satir();
                s.id = c.getLong(0);
                s.butunGun = c.getInt(4) == 1;
                s.t = s.butunGun ? yerel(c.getLong(1)) : c.getLong(1);
                s.a = Esle.kisalt(c.getString(3));
                s.tekrarli = c.getString(5) != null;
                if (s.butunGun) {
                    if (yerel(c.getLong(2)) <= simdi) continue;
                    s.t = Math.max(s.t, bugun());  // günlerdir süren etkinlik bugünde görünür
                } else if (s.t <= simdi) {
                    continue;
                }
                if (s.a.isEmpty()) s.a = "Adsız etkinlik";
                v.add(s);
            }
        }
        v.sort((x, y) -> Long.compare(x.t, y.t));
        return v;
    }

    /** Planların yazılacağı takvim: {kimlik, ad}; asıl Google takvimi, yoksa yazılabilen ilk görünür takvim. */
    String[] yazilacak() {
        String[] alan = {Calendars._ID, Calendars.CALENDAR_DISPLAY_NAME, Calendars.IS_PRIMARY, Calendars.ACCOUNT_TYPE};
        String kosul = Calendars.VISIBLE + "=1 AND " + Calendars.CALENDAR_ACCESS_LEVEL + ">=" + Calendars.CAL_ACCESS_CONTRIBUTOR;
        String[] iyi = null;
        int puan = -1;
        try (Cursor c = cr.query(Calendars.CONTENT_URI, alan, kosul, null, Calendars._ID + " ASC")) {
            while (c != null && c.moveToNext()) {
                int p = (c.getInt(2) == 1 ? 2 : 0) + ("com.google".equals(c.getString(3)) ? 1 : 0);
                if (p <= puan) continue;
                puan = p;
                iyi = new String[] {c.getString(0), c.getString(1)};
            }
        }
        return iyi;
    }

    @Override
    public Esle.Etkinlik bul(long id) {
        String[] alan = {Events.DTSTART, Events.TITLE, Events.ALL_DAY, Events.RRULE, Events.DELETED};
        try (Cursor c = cr.query(ContentUris.withAppendedId(Events.CONTENT_URI, id), alan, null, null, null)) {
            if (c == null || !c.moveToFirst() || c.getInt(4) == 1) return null;
            boolean g = c.getInt(2) == 1;
            return new Esle.Etkinlik(g ? yerel(c.getLong(0)) : c.getLong(0), Esle.kisalt(c.getString(1)), g, c.getString(3) != null);
        }
    }

    @Override
    public long ekle(long t, String a) {
        String[] takvim = yazilacak();
        if (takvim == null) return -1;
        ContentValues v = new ContentValues();
        v.put(Events.CALENDAR_ID, Long.parseLong(takvim[0]));
        v.put(Events.TITLE, a);
        v.put(Events.DTSTART, t);
        v.put(Events.DTEND, t + 30 * 60000L);
        v.put(Events.EVENT_TIMEZONE, TimeZone.getDefault().getID());
        v.put(Events.DESCRIPTION, "Masadaki karttan eklendi");
        Uri u = cr.insert(Events.CONTENT_URI, v);
        return u == null ? -1 : ContentUris.parseId(u);
    }

    @Override
    public void sil(long id) {
        cr.delete(ContentUris.withAppendedId(Events.CONTENT_URI, id), null, null);
    }
}
