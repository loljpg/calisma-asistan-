package tr.daxen.golgekilici;

import android.content.Context;
import android.graphics.Canvas;
import android.graphics.Paint;
import android.graphics.Path;
import android.graphics.RectF;
import android.graphics.Typeface;
import android.os.SystemClock;
import android.text.Layout;
import android.text.StaticLayout;
import android.text.TextPaint;
import android.view.MotionEvent;
import android.view.View;

/**
 * Telefonun tek ekranı. CYD'nin evresine göre: bağlanma, menü, kalibrasyon yönergesi, oyun göstergesi,
 * güçlendirme kartları (seçim burada), duraklama, oyun sonu. Oyun sürerken dokunuşlar yok sayılır
 * (telefon elde savrulur).
 */
final class GameView extends View {
    interface Host {
        Link link();
        Sfx sfx();
        void askIp();
        void openUpdate();
        String updateText();
    }

    static final int BG = 0xFF0B0A0E, SURF = 0xFF17141C, LINE = 0xFF5A4628, GOLD = 0xFFFFCE40, TEXT = 0xFFE2DCD2,
            DIM = 0xFF8C8794, RED = 0xFFEB463C, GREEN = 0xFF64D282, BLUE = 0xFF5AA0FF;

    private final Host host;
    private final Paint p = new Paint(Paint.ANTI_ALIAS_FLAG);
    private final TextPaint tp = new TextPaint(Paint.ANTI_ALIAS_FLAG);
    private final RectF r = new RectF();
    private final RectF[] cardR = {new RectF(), new RectF(), new RectF()};
    private final RectF ipR = new RectF(), sndR = new RectF(), vibR = new RectF(), updR = new RectF();
    private float u;  // ölçü birimi (ekran genişliğinin 1/100'ü)

    GameView(Context c, Host h) {
        super(c);
        host = h;
        tp.setTypeface(Typeface.create(Typeface.DEFAULT, Typeface.NORMAL));
        setKeepScreenOn(true);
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
            case Proto.P_TEST: drawCentered(c, w, h, "Hareket testi", "Savur ya da daire çiz: CYD tanıdığı yönü gösterir. Dik tut: kalkan.", GOLD); break;
            case Proto.P_READY: drawPlay(c, w, h, L, (L.flags & Proto.F_BOSS) != 0 ? "Şövalye geliyor" : "Dalga " + L.wave); break;
            case Proto.P_PLAY: drawPlay(c, w, h, L, null); break;
            case Proto.P_CARDS: drawCards(c, w, h, L); break;
            case Proto.P_PAUSE: drawCentered(c, w, h, "Duraklatıldı", "Devam etmek için CYD'ye dokun", GOLD); break;
            case Proto.P_OVER: drawOver(c, w, h, L); break;
            default: drawMenu(c, w, h, L); break;
        }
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
        text(c, "Rekor", w / 2f, h * 0.62f, 4.4f * u, DIM, false, Paint.Align.CENTER);
        text(c, fmt(L.best), w / 2f, h * 0.62f + 11 * u, 10 * u, GOLD, true, Paint.Align.CENTER);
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
        para(c, Proto.calHelp(s), 8 * u, h * 0.30f, 84 * u, 4.6f * u, TEXT);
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
        // kalpler
        float hs = 6 * u, y0 = h * 0.24f;
        for (int i = 0; i < 3; i++) heart(c, w / 2f + (i - 1) * 16 * u, y0, hs, i < L.hearts);
        if ((L.flags & Proto.F_SOUL) != 0) {
            p.setColor(0xFF96F0FF);
            c.drawCircle(w / 2f + 30 * u, y0, 3 * u, p);
        }
        text(c, fmt(L.score), w / 2f, h * 0.45f, 16 * u, TEXT, true, Paint.Align.CENTER);
        if (L.mult > 1) text(c, "x" + L.mult, w / 2f, h * 0.53f, 9 * u, GOLD, true, Paint.Align.CENTER);
        String sub = banner != null ? banner : ((L.flags & Proto.F_BOSS) != 0 ? "Şövalye · " : "Dalga ") + L.wave;
        text(c, sub, w / 2f, h * 0.65f, 6 * u, banner != null ? GOLD : DIM, banner != null, Paint.Align.CENTER);
        String eff = (L.flags & Proto.F_FLAME) != 0 ? "Alevli kılıç" : (L.flags & Proto.F_TIME) != 0 ? "Zaman büyüsü"
                : (L.flags & Proto.F_BLOOD) != 0 ? "Kan bağı" : (L.flags & Proto.F_POTION) != 0 ? "Can iksiri" : null;
        if (eff != null) text(c, eff, w / 2f, h * 0.71f, 4.2f * u, DIM, false, Paint.Align.CENTER);
        if ((L.flags & Proto.F_SHIELD) != 0) {
            r.set(25 * u, h * 0.78f, 75 * u, h * 0.78f + 12 * u);
            panel(c, r, 0xFF1C2C48, BLUE);
            text(c, "Kalkan", r.centerX(), r.centerY() + 1.8f * u, 5 * u, BLUE, true, Paint.Align.CENTER);
        }
    }

    private void drawCards(Canvas c, int w, int h, Link L) {
        text(c, "Güçlendirme geldi", w / 2f, 31 * u, 7 * u, GOLD, true, Paint.Align.CENTER);
        text(c, "Birini seç", w / 2f, 38 * u, 4.2f * u, DIM, false, Paint.Align.CENTER);
        float top = 44 * u, ch = Math.min((h - top - 6 * u) / 3f - 3 * u, 46 * u);
        for (int i = 0; i < 3; i++) {
            int k = L.offer[i];
            if (k < 0 || k >= Proto.CARD_NAME.length) continue;
            RectF cr = cardR[i];
            cr.set(5 * u, top + i * (ch + 3 * u), w - 5 * u, top + i * (ch + 3 * u) + ch);
            boolean sel = L.chosenOffer == L.offerId && L.chosenIdx == i;
            panel(c, cr, sel ? 0xFF3C2E12 : SURF, sel ? GOLD : LINE);
            p.setColor(Proto.CARD_COLOR[k]);
            c.drawCircle(cr.left + 8 * u, cr.top + 9 * u, 3 * u, p);
            text(c, Proto.CARD_NAME[k], cr.left + 14 * u, cr.top + 11 * u, 6 * u, GOLD, true, Paint.Align.LEFT);
            float y = cr.top + 15 * u;
            y += para(c, "+ " + Proto.CARD_PLUS[k], cr.left + 4 * u, y, cr.width() - 8 * u, 4.2f * u, GREEN) + u;
            para(c, "− " + Proto.CARD_MINUS[k], cr.left + 4 * u, y, cr.width() - 8 * u, 4.2f * u, 0xFFF06E64);
        }
    }

    private void drawOver(Canvas c, int w, int h, Link L) {
        text(c, "Oyun bitti", w / 2f, h * 0.30f, 9 * u, RED, true, Paint.Align.CENTER);
        text(c, fmt(L.score), w / 2f, h * 0.45f, 15 * u, L.score >= L.best && L.score > 0 ? GOLD : TEXT, true,
                Paint.Align.CENTER);
        text(c, "Dalga " + L.wave, w / 2f, h * 0.52f, 5 * u, DIM, false, Paint.Align.CENTER);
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
            S.ambient(S.sound);
            MainActivity.savePrefs(getContext(), S);
        } else if (vibR.contains(x, y)) {
            S.vibrate = !S.vibrate;
            S.buzz(30, 150);
            MainActivity.savePrefs(getContext(), S);
        } else if (!updR.isEmpty() && updR.contains(x, y)) {
            host.openUpdate();
        } else if (!L.connected) {
            if (ipR.contains(x, y)) host.askIp();
        } else if (L.phase == Proto.P_CARDS) {
            for (int i = 0; i < 3; i++)
                if (cardR[i].contains(x, y)) {
                    L.choose(i);
                    S.play("pick");
                    S.buzz(20, 140);
                }
        }
        invalidate();
        return true;
    }
}
