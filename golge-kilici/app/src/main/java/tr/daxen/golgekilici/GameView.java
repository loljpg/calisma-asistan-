package tr.daxen.golgekilici;

import android.content.Context;
import android.graphics.Bitmap;
import android.graphics.Canvas;
import android.graphics.Paint;
import android.graphics.Path;
import android.graphics.RadialGradient;
import android.graphics.RectF;
import android.graphics.Shader;
import android.graphics.Typeface;
import android.os.SystemClock;
import android.text.Layout;
import android.text.StaticLayout;
import android.text.TextPaint;
import android.view.MotionEvent;
import android.view.View;

/**
 * Telefonun tek ekranı. CYD'nin evresine göre: bağlanma, menü, kalibrasyon yönergesi, oyun göstergesi,
 * güçlendirme sandıkları (seçim burada: dokunulan sandık açılır), demirci (alışveriş burada), duraklama, oyun sonu. Oyun sürerken
 * dokunuşlar yok sayılır (telefon elde savrulur).
 */
final class GameView extends View {
    interface Host {
        Link link();
        Sfx sfx();
        void askIp();
        void openUpdate();
        String updateText();
        void refreshMusic();
        void musicMenu();
        String musicName();
    }

    static final int BG = 0xFF0B0A0E, SURF = 0xFF17141C, LINE = 0xFF5A4628, GOLD = 0xFFFFCE40, TEXT = 0xFFE2DCD2,
            DIM = 0xFF8C8794, RED = 0xFFEB463C, GREEN = 0xFF64D282, BLUE = 0xFF5AA0FF;

    private final Host host;
    private final Paint p = new Paint(Paint.ANTI_ALIAS_FLAG);
    private final TextPaint tp = new TextPaint(Paint.ANTI_ALIAS_FLAG);
    private final RectF r = new RectF();
    private final RectF[] cardR = {new RectF(), new RectF(), new RectF()};
    private final RectF[] shopR = new RectF[Proto.SH_N];
    private final RectF doneR = new RectF();
    private long buyFlashAt;
    private int buyFlash = -1;
    private final RectF ipR = new RectF(), sndR = new RectF(), vibR = new RectF(), updR = new RectF(), musR = new RectF();
    private final Paint px = new Paint();  // piksel sanat: filtresiz büyütme
    private final RectF dst = new RectF();
    private float u;  // ölçü birimi (ekran genişliğinin 1/100'ü)
    // açılan sandık: seçimden sonra kısa bir gösteri (CYD bu arada sıradaki dalgaya geçebilir)
    private static final long OPEN_MS = 1500;
    private long openAt;
    private int openKind = -1;

    GameView(Context c, Host h) {
        super(c);
        host = h;
        tp.setTypeface(Typeface.create(Typeface.DEFAULT, Typeface.NORMAL));
        px.setFilterBitmap(false);
        px.setAntiAlias(false);
        px.setDither(false);
        setKeepScreenOn(true);
        for (int i = 0; i < shopR.length; i++) shopR[i] = new RectF();
    }

    // ---------------------------------------------------------------- yardımcılar
    private void text(Canvas c, String s, float x, float y, float size, int col, boolean bold, Paint.Align al) {
        tp.setTextSize(size);
        tp.setColor(col);
        tp.setFakeBoldText(bold);
        tp.setTextAlign(al);
        c.drawText(s, x, y, tp);
    }

    private float para(Canvas c, String s, float x, float y, float w, float size, int col) {
        tp.setTextSize(size);
        tp.setColor(col);
        tp.setFakeBoldText(false);
        tp.setTextAlign(Paint.Align.LEFT);
        StaticLayout sl = StaticLayout.Builder.obtain(s, 0, s.length(), tp, (int) w)
                .setAlignment(Layout.Alignment.ALIGN_CENTER).build();
        c.save();
        c.translate(x, y);
        sl.draw(c);
        c.restore();
        return sl.getHeight();
    }

    private void panel(Canvas c, RectF rr, int fill, int stroke) {
        p.setStyle(Paint.Style.FILL);
        p.setColor(fill);
        c.drawRoundRect(rr, 3 * u, 3 * u, p);
        p.setStyle(Paint.Style.STROKE);
        p.setStrokeWidth(0.5f * u);
        p.setColor(stroke);
        c.drawRoundRect(rr, 3 * u, 3 * u, p);
        p.setStyle(Paint.Style.FILL);
    }

    private void heart(Canvas c, float cx, float cy, float s, boolean full) {
        Path h = new Path();
        h.moveTo(cx, cy + s * 0.9f);
        h.cubicTo(cx - s * 1.6f, cy - s * 0.2f, cx - s * 0.9f, cy - s * 1.3f, cx, cy - s * 0.45f);
        h.cubicTo(cx + s * 0.9f, cy - s * 1.3f, cx + s * 1.6f, cy - s * 0.2f, cx, cy + s * 0.9f);
        p.setColor(full ? RED : 0xFF3A3440);
        c.drawPath(h, p);
    }

    private static final int[] DIR_DEG = {90, -90, 0, 180, 45, -45, 135, -135};

    /** Yön oku: 0 sağ, 1 sol, 2 yukarı, 3 aşağı, 4-7 çaprazlar (sağ üst, sol üst, sağ alt, sol alt), 8-9 daire */
    private void arrow(Canvas c, float cx, float cy, float s, int dir, int col) {
        if (dir == Proto.D_CW || dir == Proto.D_CCW) {
            circleArrow(c, cx, cy, s, dir == Proto.D_CW, col);
            return;
        }
        c.save();
        c.translate(cx, cy);
        c.rotate(dir >= 0 && dir < 8 ? DIR_DEG[dir] : 0);
        Path a = new Path();
        a.moveTo(0, -s);
        a.lineTo(s * 0.9f, 0);
        a.lineTo(s * 0.35f, 0);
        a.lineTo(s * 0.35f, s);
        a.lineTo(-s * 0.35f, s);
        a.lineTo(-s * 0.35f, 0);
        a.lineTo(-s * 0.9f, 0);
        a.close();
        p.setColor(col);
        c.drawPath(a, p);
        c.restore();
    }

    /** Dairesel ok: halka ve ucunda ok başı (saat yönü ya da tersi) */
    private void circleArrow(Canvas c, float cx, float cy, float s, boolean cw, int col) {
        float R = s * 0.75f;
        c.save();
        c.translate(cx, cy);
        if (!cw) c.scale(-1, 1);
        p.setStyle(Paint.Style.STROKE);
        p.setStrokeWidth(s * 0.28f);
        p.setStrokeCap(Paint.Cap.ROUND);
        p.setColor(col);
        r.set(-R, -R, R, R);
        c.drawArc(r, -50, 290, false, p);  // tepeden 40° sonra başlar
        p.setStyle(Paint.Style.FILL);
        // ok başı: yayın sonunda (açı 240°, tuval açısı), saat yönüne bakar
        double a = Math.toRadians(240);
        float hx = (float) (Math.cos(a) * R), hy = (float) (Math.sin(a) * R);
        float tx = (float) -Math.sin(a), ty = (float) Math.cos(a);  // teğet (saat yönü)
        float nx = (float) Math.cos(a), ny = (float) Math.sin(a);
        Path h = new Path();
        h.moveTo(hx + tx * s * 0.55f, hy + ty * s * 0.55f);
        h.lineTo(hx + nx * s * 0.42f, hy + ny * s * 0.42f);
        h.lineTo(hx - nx * s * 0.42f, hy - ny * s * 0.42f);
        h.close();
        c.drawPath(h, p);
        c.restore();
    }

    private static String fmt(long v) {
        String s = Long.toString(v);
        StringBuilder o = new StringBuilder();
        for (int i = 0; i < s.length(); i++) {
            o.append(s.charAt(i));
            int left = s.length() - 1 - i;
            if (left > 0 && left % 3 == 0) o.append(' ');
        }
        return o.toString();
    }

    // ---------------------------------------------------------------- çizim
    @Override
    protected void onDraw(Canvas c) {
        int w = getWidth(), h = getHeight();
        u = w / 100f;
        c.drawColor(BG);
        Link L = host.link();
        Sfx S = host.sfx();
        // üst şerit: ad, ses ve titreşim düğmeleri
        text(c, "Gölge Kılıcı", 6 * u, 10 * u, 6 * u, GOLD, true, Paint.Align.LEFT);
        sndR.set(w - 34 * u, 3 * u, w - 19 * u, 13 * u);
        vibR.set(w - 17 * u, 3 * u, w - 2 * u, 13 * u);
        panel(c, sndR, S.sound ? 0xFF2A2214 : SURF, S.sound ? LINE : 0xFF2A2830);
        panel(c, vibR, S.vibrate ? 0xFF2A2214 : SURF, S.vibrate ? LINE : 0xFF2A2830);
        text(c, "Ses", sndR.centerX(), sndR.centerY() + 1.4f * u, 3.6f * u, S.sound ? GOLD : DIM, false, Paint.Align.CENTER);
        text(c, "Titreşim", vibR.centerX(), vibR.centerY() + 1.4f * u, 3.0f * u, S.vibrate ? GOLD : DIM, false, Paint.Align.CENTER);
        // müzik seçimi: oyun sürerken kapalı (dosya seçici açılırsa oyun duraklar)
        musR.set(w - 51 * u, 3 * u, w - 36 * u, 13 * u);
        boolean musOk = musicAllowed(L);
        panel(c, musR, SURF, musOk ? LINE : 0xFF2A2830);
        text(c, "Müzik", musR.centerX(), musR.centerY() + 1.4f * u, 3.4f * u, musOk ? GOLD : 0xFF4A4650, false,
                Paint.Align.CENTER);

        long now = SystemClock.uptimeMillis();
        if (openKind >= 0 && now - openAt < OPEN_MS) {
            drawOpening(c, w, h, now - openAt);
            postInvalidateOnAnimation();
            return;
        }
        openKind = -1;

        String upd = host.updateText();
        updR.setEmpty();
        if (upd != null) {
            updR.set(6 * u, 15 * u, w - 6 * u, 23 * u);
            panel(c, updR, 0xFF1C2A1C, 0xFF3C6A3C);
            text(c, upd, updR.centerX(), updR.centerY() + 1.3f * u, 3.6f * u, GREEN, false, Paint.Align.CENTER);
        }

        if (!L.connected) {
            drawSearching(c, w, h, L);
            postInvalidateDelayed(400);
            return;
        }
        switch (L.phase) {
            case Proto.P_CAL: drawCal(c, w, h, L); break;
            case Proto.P_TEST: drawCentered(c, w, h, "Hareket testi", "Savur ya da daire çiz: CYD tanıdığı yönü gösterir. Dik tut: kalkan. Alev halkası için daire, yer sarsıntısı için art arda iki kez aşağı.", GOLD); break;
            case Proto.P_READY: drawPlay(c, w, h, L, (L.flags & Proto.F_BOSS) != 0 ? knightName(L) + " geliyor" : "Dalga " + L.wave); break;
            case Proto.P_SHOP: drawShop(c, w, h, L); break;
            case Proto.P_PLAY: drawPlay(c, w, h, L, null); break;
            case Proto.P_CARDS: drawCards(c, w, h, L); break;
            case Proto.P_PAUSE: drawCentered(c, w, h, "Duraklatıldı", "Devam etmek için CYD'ye dokun", GOLD); break;
            case Proto.P_OVER: drawOver(c, w, h, L); break;
            default: drawMenu(c, w, h, L); break;
        }
    }

    private static String knightName(Link L) {
        return Proto.KNIGHT_NAME[L.region % Proto.KNIGHT_NAME.length];
    }

    private static String regionName(Link L) {
        return Proto.REGION_NAME[L.region % Proto.REGION_NAME.length];
    }

    private static int regionColor(Link L) {
        return Proto.REGION_COLOR[L.region % Proto.REGION_COLOR.length];
    }

    private static boolean musicAllowed(Link L) {
        int ph = L.phase;
        return !L.connected || !(ph == Proto.P_PLAY || ph == Proto.P_READY || ph == Proto.P_CAL || ph == Proto.P_TEST);
    }

    private void drawSearching(Canvas c, int w, int h, Link L) {
        int dots = (int) (SystemClock.uptimeMillis() / 400 % 4);
        String s = "DAXEN aranıyor" + "....".substring(0, dots);
        text(c, s, w / 2f, h * 0.36f, 6.5f * u, TEXT, true, Paint.Align.CENTER);
        para(c, "CYD'de Oyunlar → Gölge Kılıcı'nı aç. Telefon ve CYD aynı Wi-Fi'de olmalı.", 10 * u, h * 0.41f, 80 * u,
                4.2f * u, DIM);
        if (!L.hasGyro()) para(c, "Bu telefonda jiroskop yok: hareket algılanamaz.", 10 * u, h * 0.55f, 80 * u, 4.2f * u, RED);
        else if (L.otherVer > 0)
            para(c, L.otherVer < Proto.VER ? "CYD'nin yazılımı eski: DAXEN VANE güncellenince bağlanır (Ayarlar → Güncelleme)."
                    : "CYD'nin yazılımı daha yeni: bu uygulamayı güncelle.", 10 * u, h * 0.55f, 80 * u, 4.2f * u, RED);
        ipR.set(20 * u, h * 0.66f, 80 * u, h * 0.66f + 13 * u);
        panel(c, ipR, SURF, LINE);
        text(c, "IP ile bağlan", ipR.centerX(), ipR.centerY() + 1.7f * u, 4.6f * u, GOLD, false, Paint.Align.CENTER);
        para(c, "Bulamazsa CYD menüsündeki adresi yaz.", 10 * u, ipR.bottom + 3 * u, 80 * u, 3.6f * u, DIM);
    }

    private void drawMenu(Canvas c, int w, int h, Link L) {
        text(c, "Bağlandı", w / 2f, h * 0.32f, 8 * u, GREEN, true, Paint.Align.CENTER);
        para(c, "CYD'de Başla'ya dokun. Oynarken telefonu kılıç gibi tut: savurarak kes, dik tutup bekleyerek kalkan kaldır.",
                10 * u, h * 0.37f, 80 * u, 4.2f * u, TEXT);
        text(c, "Zorluk: " + Proto.DIFF_NAME[Math.min(2, L.diff)] + " (CYD'de seçilir)", w / 2f, h * 0.55f, 4 * u, DIM,
                false, Paint.Align.CENTER);
        text(c, "Rekor", w / 2f, h * 0.62f, 4.4f * u, DIM, false, Paint.Align.CENTER);
        text(c, fmt(L.best), w / 2f, h * 0.62f + 11 * u, 10 * u, GOLD, true, Paint.Align.CENTER);
        String mn = host.musicName();
        text(c, "♪ " + (mn != null ? mn : "Yerleşik ortam sesi") + "  ·  Müzik'ten değiştir", w / 2f, h * 0.86f, 3.4f * u,
                DIM, false, Paint.Align.CENTER);
        text(c, L.rateHz + " örnek/sn gönderiliyor", w / 2f, h * 0.92f, 3.4f * u, DIM, false, Paint.Align.CENTER);
        postInvalidateDelayed(1000);
    }

    private void drawCentered(Canvas c, int w, int h, String title, String sub, int col) {
        text(c, title, w / 2f, h * 0.42f, 8 * u, col, true, Paint.Align.CENTER);
        para(c, sub, 10 * u, h * 0.46f, 80 * u, 4.4f * u, TEXT);
    }

    private void drawCal(Canvas c, int w, int h, Link L) {
        int s = L.calStep;
        boolean done = s >= Proto.C_DONE, ret = !done && (L.flags & Proto.F_CALRET) != 0;
        String step = done ? "Hazır!" : (s + 1) + "/12 · " + Proto.calTitle(s);
        if (!done && s >= Proto.C_RIGHT && s <= Proto.C_DL) step += L.calRep > 0 ? " (2/2)" : " (1/2)";
        text(c, step, w / 2f, h * 0.26f, 6.4f * u, done ? GREEN : GOLD, true, Paint.Align.CENTER);
        if (ret) {  // savurmadan sonra: kolu geri getirmek sıradaki yön sanılmasın
            text(c, "Ortaya getir ve bekle", w / 2f, h * 0.36f, 7 * u, TEXT, true, Paint.Align.CENTER);
            para(c, "Kılıcı hazır duruşa (ucu CYD'ye) getir ve kıpırdatma. Sonra sıradaki yön istenir.", 8 * u, h * 0.40f,
                    84 * u, 4.4f * u, DIM);
            p.setColor(SURF);
            c.drawCircle(w / 2f, h * 0.64f, 22 * u, p);
            p.setStyle(Paint.Style.STROKE);
            p.setStrokeWidth(u);
            p.setColor(GREEN);
            c.drawCircle(w / 2f, h * 0.64f, 7 * u, p);
            p.setStyle(Paint.Style.FILL);
            c.drawCircle(w / 2f, h * 0.64f, 2.4f * u, p);
            return;
        }
        para(c, Proto.calHelp(s, L.calRep), 8 * u, h * 0.30f, 84 * u, 4.6f * u, TEXT);
        if (s >= Proto.C_RIGHT && s <= Proto.C_CCW) {
            p.setColor(SURF);
            c.drawCircle(w / 2f, h * 0.62f, 22 * u, p);
            arrow(c, w / 2f, h * 0.62f, 14 * u, s - Proto.C_RIGHT, GOLD);
        } else if (s == Proto.C_SHIELD) {
            p.setColor(SURF);
            c.drawCircle(w / 2f, h * 0.62f, 22 * u, p);
            r.set(w / 2f - 5 * u, h * 0.62f - 16 * u, w / 2f + 5 * u, h * 0.62f + 16 * u);
            panel(c, r, 0xFF243A60, BLUE);
        }
    }

    private void drawPlay(Canvas c, int w, int h, Link L, String banner) {
        // bölge
        text(c, regionName(L), w / 2f, h * 0.17f, 4.2f * u, regionColor(L), false, Paint.Align.CENTER);
        // kalpler (zırhla 6'ya dek)
        int mh = Math.max(3, Math.min(Proto.MAX_HEART, L.maxHearts));
        float hs = (mh > 4 ? 4.6f : 6) * u, step = (mh > 4 ? 12.5f : 16) * u, y0 = h * 0.24f;
        for (int i = 0; i < mh; i++) heart(c, w / 2f + (i - (mh - 1) / 2f) * step, y0, hs, i < L.hearts);
        if ((L.flags & Proto.F_SOUL) != 0) {
            p.setColor(0xFF96F0FF);
            c.drawCircle(w / 2f + ((mh + 1) / 2f) * step + 2 * u, y0, 3 * u, p);
        }
        // altın ve ruh taşı
        text(c, L.gold + " altın", w / 2f - 3 * u, h * 0.31f, 4.4f * u, GOLD, true, Paint.Align.RIGHT);
        text(c, L.souls + " ruh taşı", w / 2f + 3 * u, h * 0.31f, 4.4f * u, 0xFFB48CFF, true, Paint.Align.LEFT);
        text(c, fmt(L.score), w / 2f, h * 0.45f, 16 * u, TEXT, true, Paint.Align.CENTER);
        if (L.mult > 1) text(c, "x" + L.mult, w / 2f, h * 0.53f, 9 * u, GOLD, true, Paint.Align.CENTER);
        String sub = banner != null ? banner : ((L.flags & Proto.F_BOSS) != 0 ? knightName(L) + " · " : "Dalga ") + L.wave;
        text(c, sub, w / 2f, h * 0.62f, 6 * u, banner != null ? GOLD : DIM, banner != null, Paint.Align.CENTER);
        StringBuilder eff = new StringBuilder();
        int[] fl = {Proto.F_FLAME, Proto.F_TIME, Proto.F_BLOOD, Proto.F_POTION, Proto.F_HASTE, Proto.F_HOLY, Proto.F_SHADOW};
        int[] card = {0, 2, 4, 1, 8, 9, 10};
        for (int i = 0; i < fl.length; i++)
            if ((L.flags & fl[i]) != 0) eff.append(eff.length() > 0 ? " · " : "").append(Proto.CARD_NAME[card[i]]);
        if (eff.length() > 0) text(c, eff.toString(), w / 2f, h * 0.67f, 3.8f * u, DIM, false, Paint.Align.CENTER);
        // büyüler: bekleme süresi
        float by = h * 0.71f;
        spell(c, 6 * u, by, 42 * u, "Alev halkası", "daire", L.ringCd, 0xFFFF8C28);
        spell(c, 52 * u, by, 42 * u, "Yer sarsıntısı", "2× aşağı", L.slamCd, 0xFFC8A064);
        if ((L.flags & Proto.F_SHIELD) != 0) {
            r.set(25 * u, h * 0.84f, 75 * u, h * 0.84f + 11 * u);
            panel(c, r, 0xFF1C2C48, BLUE);
            text(c, "Kalkan", r.centerX(), r.centerY() + 1.8f * u, 5 * u, BLUE, true, Paint.Align.CENTER);
        }
        if (L.ringCd > 0 && L.ringCd < 255 || L.slamCd > 0 && L.slamCd < 255) postInvalidateDelayed(100);
    }

    /** Büyü kutusu: yoksa sönük "demirciden", beklerken dolan çubuk, hazırsa parlak */
    private void spell(Canvas c, float x, float y, float bw, String name, String how, int cd, int col) {
        boolean none = cd == 255, ready = cd == 0;
        r.set(x, y, x + bw, y + 11 * u);
        panel(c, r, ready ? 0xFF2A2214 : SURF, ready ? col : 0xFF2A2830);
        if (!none && !ready) {  // dolan çubuk (bekleme en çok ~16 sn)
            float f = Math.max(0, 1 - cd / 160f);
            p.setColor(0x40000000 | (col & 0xFFFFFF));
            c.drawRect(r.left + 0.5f * u, r.bottom - 1.6f * u, r.left + 0.5f * u + (r.width() - u) * f, r.bottom - 0.6f * u, p);
        }
        text(c, name, r.centerX(), r.top + 4.6f * u, 3.4f * u, none ? 0xFF4A4650 : ready ? col : DIM, ready, Paint.Align.CENTER);
        String st = none ? "demirciden" : ready ? "hazır · " + how : String.format(java.util.Locale.ROOT, "%.1f sn", cd / 10f);
        text(c, st, r.centerX(), r.top + 8.8f * u, 3 * u, none ? 0xFF4A4650 : DIM, false, Paint.Align.CENTER);
    }

    /** Demirci: altın ve ruh taşıyla eşya al (CYD onaylar), sonra devam */
    private void drawShop(Canvas c, int w, int h, Link L) {
        text(c, "Demirci", w / 2f, 29 * u, 7 * u, GOLD, true, Paint.Align.CENTER);
        text(c, L.gold + " altın   ·   " + L.souls + " ruh taşı", w / 2f, 36 * u, 4.4f * u, TEXT, false, Paint.Align.CENTER);
        float top = 40 * u, rh = Math.min((h - top - 22 * u) / Proto.SH_N - 1.5f * u, 15 * u);
        long now = SystemClock.uptimeMillis();
        for (int i = 0; i < Proto.SH_N; i++) {
            RectF rr = shopR[i];
            rr.set(4 * u, top + i * (rh + 1.5f * u), w - 4 * u, top + i * (rh + 1.5f * u) + rh);
            boolean locked = L.pathLocked(i), ok = L.canBuy(i);
            int lv = L.shop[i];
            boolean maxed = i != Proto.SH_POTION && (lv >= 3 || i == Proto.SH_ARMOR && L.maxHearts >= Proto.MAX_HEART);
            boolean flash = buyFlash == i && now - buyFlashAt < 400;
            panel(c, rr, flash ? 0xFF3C2E12 : SURF, ok ? LINE : 0xFF2A2830);
            int nameCol = locked ? 0xFF4A4650 : ok ? GOLD : DIM;
            text(c, Proto.SHOP_NAME[i], rr.left + 3 * u, rr.top + rh * 0.42f, 4.4f * u, nameCol, true, Paint.Align.LEFT);
            text(c, locked ? "başka bir yol seçildi" : Proto.SHOP_DESC[i], rr.left + 3 * u, rr.top + rh * 0.42f + 4.6f * u,
                    3.3f * u, locked ? 0xFF4A4650 : DIM, false, Paint.Align.LEFT);
            // düzey noktaları
            if (i != Proto.SH_POTION)
                for (int k = 0; k < 3; k++) {
                    p.setColor(k < lv ? GOLD : 0xFF3A3440);
                    c.drawCircle(rr.left + 46 * u + k * 3.4f * u, rr.top + rh * 0.42f - 1.3f * u, 1.1f * u, p);
                }
            String price;
            if (maxed) price = "tam";
            else {
                int g = Proto.SHOP_GOLD[i][i == Proto.SH_POTION ? 0 : lv], so = Proto.SHOP_SOUL[i][i == Proto.SH_POTION ? 0 : lv];
                price = g + " altın" + (so > 0 ? " + " + so + " taş" : "");
            }
            text(c, price, rr.right - 3 * u, rr.centerY() + 1.4f * u, 3.8f * u, ok ? GOLD : 0xFF5A5660, ok, Paint.Align.RIGHT);
        }
        boolean waiting = L.doneOffer == L.offerId;
        doneR.set(25 * u, h - 17 * u, 75 * u, h - 5 * u);
        panel(c, doneR, waiting ? SURF : 0xFF1C2A1C, waiting ? 0xFF2A2830 : 0xFF3C6A3C);
        text(c, waiting ? "Bekleniyor…" : "Devam", doneR.centerX(), doneR.centerY() + 1.8f * u, 5 * u, waiting ? DIM : GREEN,
                true, Paint.Align.CENTER);
        if (buyFlash >= 0 && now - buyFlashAt < 400) postInvalidateDelayed(50);
    }

    /** Sandığı (sol üst x,y; genişlik sw) basar; renkli bir hale ile */
    private void chest(Canvas c, float x, float y, float sw, boolean open, int col, int rar, float halo) {
        float sh = sw * Chest.H / Chest.W;
        if (halo > 0) {
            float cx = x + sw / 2, cy = y + sh * 0.45f, R = sw * 0.85f;
            p.setShader(new RadialGradient(cx, cy, R, (Math.min(255, (int) (halo * 255)) << 24) | (col & 0xFFFFFF),
                    col & 0xFFFFFF, Shader.TileMode.CLAMP));
            c.drawCircle(cx, cy, R, p);
            p.setShader(null);
        }
        Bitmap b = Chest.get(open, col, rar);
        dst.set(x, y, x + sw, y + sh);
        c.drawBitmap(b, null, dst, px);
    }

    private void drawCards(Canvas c, int w, int h, Link L) {
        text(c, "Güçlendirme geldi", w / 2f, 31 * u, 7 * u, GOLD, true, Paint.Align.CENTER);
        text(c, "Bir sandık aç", w / 2f, 38 * u, 4.2f * u, DIM, false, Paint.Align.CENTER);
        float top = 44 * u, ch = Math.min((h - top - 6 * u) / 3f - 3 * u, 46 * u);
        long now = SystemClock.uptimeMillis();
        boolean chosen = L.chosenOffer == L.offerId;
        for (int i = 0; i < 3; i++) {
            int k = L.offer[i];
            if (k < 0 || k >= Proto.K_N) continue;
            int rar = Proto.CARD_RAR[k];
            RectF cr = cardR[i];
            cr.set(5 * u, top + i * (ch + 3 * u), w - 5 * u, top + i * (ch + 3 * u) + ch);
            boolean sel = chosen && L.chosenIdx == i;
            panel(c, cr, sel ? 0xFF3C2E12 : SURF, sel ? GOLD : Proto.RAR_COLOR[rar]);
            // sandık: hafifçe nefes alır (seçilene kadar); seçilen açık durur
            float sw = Math.min(30 * u, (ch - 6 * u) * Chest.W / Chest.H);
            float bob = chosen ? 0 : (float) Math.sin(now / 420.0 + i * 2.1) * 0.8f * u;
            float halo = chosen ? (sel ? 0.55f : 0) : 0.28f + 0.1f * (float) Math.sin(now / 300.0 + i);
            chest(c, cr.left + 3 * u, cr.centerY() - sw * Chest.H / Chest.W / 2 + bob, sw, sel, Proto.CARD_COLOR[k], rar,
                    halo + (chosen ? 0 : rar * 0.06f));
            float tx = cr.left + sw + 7 * u, tw = cr.right - 3 * u - tx;
            text(c, Proto.CARD_NAME[k], tx, cr.top + 9 * u, 5.4f * u, chosen && !sel ? DIM : GOLD, true, Paint.Align.LEFT);
            text(c, Proto.RAR_NAME[rar], cr.right - 3 * u, cr.top + 9 * u, 3.6f * u, chosen && !sel ? DIM : Proto.RAR_COLOR[rar],
                    false, Paint.Align.RIGHT);
            float y = cr.top + 12.5f * u;
            y += paraL(c, "+ " + Proto.CARD_PLUS[k], tx, y, tw, 3.8f * u, chosen && !sel ? DIM : GREEN) + 0.6f * u;
            paraL(c, "− " + Proto.CARD_MINUS[k], tx, y, tw, 3.8f * u, chosen && !sel ? DIM : 0xFFF06E64);
        }
        if (!chosen) postInvalidateOnAnimation();
    }

    private float paraL(Canvas c, String s, float x, float y, float w, float size, int col) {
        tp.setTextSize(size);
        tp.setColor(col);
        tp.setFakeBoldText(false);
        tp.setTextAlign(Paint.Align.LEFT);
        StaticLayout sl = StaticLayout.Builder.obtain(s, 0, s.length(), tp, (int) w)
                .setAlignment(Layout.Alignment.ALIGN_NORMAL).build();
        c.save();
        c.translate(x, y);
        sl.draw(c);
        c.restore();
        return sl.getHeight();
    }

    /** Seçilen sandık ortada açılır: sarsılır, kapak kalkar, içinden güçlendirmenin rengiyle ışık ve kıvılcım */
    private void drawOpening(Canvas c, int w, int h, long t) {
        int k = openKind, col = Proto.CARD_COLOR[k], rar = Proto.CARD_RAR[k];
        float sw = 62 * u, sh = sw * Chest.H / Chest.W, x = (w - sw) / 2, y = h * 0.40f - sh / 2;
        boolean open = t >= 260;
        float shake = open ? 0 : (float) Math.sin(t / 18.0) * 1.2f * u * (t / 260f);
        if (open) {
            float e = Math.min(1f, (t - 260) / 300f);
            // ışık hüzmeleri: ağızdan yukarı yelpaze, yavaş döner
            c.save();
            float ox = w / 2f, oy = y + sh * 0.32f;
            c.translate(ox, oy);
            c.rotate((t - 260) / 40f);
            p.setColor((((int) (e * 90)) << 24) | (col & 0xFFFFFF));
            Path ray = new Path();
            for (int i = 0; i < 10; i++) {
                double a0 = Math.toRadians(i * 36), a1 = Math.toRadians(i * 36 + 14);
                float R = 70 * u;
                ray.moveTo(0, 0);
                ray.lineTo((float) Math.cos(a0) * R, (float) Math.sin(a0) * R);
                ray.lineTo((float) Math.cos(a1) * R, (float) Math.sin(a1) * R);
                ray.close();
            }
            c.drawPath(ray, p);
            c.restore();
        }
        chest(c, x + shake, y, sw, open, col, rar, open ? 0.7f + rar * 0.08f : 0.25f);
        if (open) {
            // kıvılcımlar: ağızdan saçılıp süzülür (her biri sabit bir yol izler)
            float tt = (t - 260) / 1000f;
            for (int i = 0; i < 26; i++) {
                double a = -Math.PI / 2 + ((i * 0.618) % 1 - 0.5) * 1.9;
                float sp = (18 + (i * 37 % 23)) * u, life = 0.55f + (i * 13 % 7) / 14f;
                if (tt > life) continue;
                float sx = w / 2f + (float) Math.cos(a) * sp * tt, sy = y + sh * 0.3f + (float) Math.sin(a) * sp * tt + 30 * u * tt * tt;
                int al = (int) (255 * (1 - tt / life));
                p.setColor((al << 24) | ((i % 3 == 0 ? 0xFFFFFF : col) & 0xFFFFFF));
                float s = (i % 4 == 0 ? 1.4f : 0.9f) * u;
                c.drawRect(sx - s, sy - s, sx + s, sy + s, p);
            }
            float e = Math.min(1f, (t - 260) / 250f);
            int a = (int) (255 * e) << 24;
            text(c, Proto.CARD_NAME[k], w / 2f, y + sh + 14 * u, 8 * u, a | (GOLD & 0xFFFFFF), true, Paint.Align.CENTER);
            text(c, Proto.RAR_NAME[rar], w / 2f, y + sh + 4 * u, 4 * u, a | (Proto.RAR_COLOR[rar] & 0xFFFFFF), false,
                    Paint.Align.CENTER);
            para(c, "+ " + Proto.CARD_PLUS[k], 10 * u, y + sh + 18 * u, 80 * u, 4.4f * u, a | (GREEN & 0xFFFFFF));
            para(c, "− " + Proto.CARD_MINUS[k], 10 * u, y + sh + 29 * u, 80 * u, 4.4f * u, a | 0xF06E64);
        }
    }

    private void drawOver(Canvas c, int w, int h, Link L) {
        text(c, "Oyun bitti", w / 2f, h * 0.30f, 9 * u, RED, true, Paint.Align.CENTER);
        text(c, fmt(L.score), w / 2f, h * 0.45f, 15 * u, L.score >= L.best && L.score > 0 ? GOLD : TEXT, true,
                Paint.Align.CENTER);
        text(c, "Dalga " + L.wave + " · " + regionName(L) + " · " + Proto.DIFF_NAME[Math.min(2, L.diff)], w / 2f, h * 0.52f,
                4.4f * u, DIM, false, Paint.Align.CENTER);
        text(c, "Rekor " + fmt(L.best), w / 2f, h * 0.60f, 5 * u, GOLD, false, Paint.Align.CENTER);
        para(c, "Yeniden oynamak için CYD'de Yeni oyun'a dokun", 10 * u, h * 0.68f, 80 * u, 4.2f * u, DIM);
    }

    // ---------------------------------------------------------------- dokunma
    @Override
    public boolean onTouchEvent(MotionEvent e) {
        if (e.getAction() != MotionEvent.ACTION_UP) return true;
        float x = e.getX(), y = e.getY();
        Link L = host.link();
        Sfx S = host.sfx();
        if (sndR.contains(x, y)) {
            S.sound = !S.sound;
            host.refreshMusic();
            MainActivity.savePrefs(getContext(), S);
        } else if (vibR.contains(x, y)) {
            S.vibrate = !S.vibrate;
            S.buzz(30, 150);
            MainActivity.savePrefs(getContext(), S);
        } else if (musR.contains(x, y)) {
            if (musicAllowed(L)) host.musicMenu();
        } else if (!updR.isEmpty() && updR.contains(x, y)) {
            host.openUpdate();
        } else if (!L.connected) {
            if (ipR.contains(x, y)) host.askIp();
        } else if (L.phase == Proto.P_CARDS && L.chosenOffer != L.offerId) {
            for (int i = 0; i < 3; i++)
                if (cardR[i].contains(x, y) && L.offer[i] >= 0 && L.offer[i] < Proto.K_N) {
                    L.choose(i);
                    openKind = L.offer[i];
                    openAt = SystemClock.uptimeMillis();
                    S.chest();
                    S.buzzPattern(new long[] {0, 30, 60, 30, 140, 90}, new int[] {0, 120, 0, 120, 0, 220});
                }
        } else if (L.phase == Proto.P_SHOP && L.doneOffer != L.offerId) {
            if (doneR.contains(x, y)) {
                L.shopDone();
                S.play("tick");
            } else
                for (int i = 0; i < Proto.SH_N; i++)
                    if (shopR[i].contains(x, y)) {
                        if (L.canBuy(i)) {
                            L.buy(i);
                            buyFlash = i;
                            buyFlashAt = SystemClock.uptimeMillis();
                        } else S.play("retry", 0.5f, 1f);
                    }
        }
        invalidate();
        return true;
    }
}
