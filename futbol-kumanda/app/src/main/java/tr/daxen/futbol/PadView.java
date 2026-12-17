package tr.daxen.futbol;

import android.content.Context;
import android.graphics.Canvas;
import android.graphics.Color;
import android.graphics.LinearGradient;
import android.graphics.Paint;
import android.graphics.Path;
import android.graphics.RadialGradient;
import android.graphics.RectF;
import android.graphics.Shader;
import android.graphics.Typeface;
import android.view.HapticFeedbackConstants;
import android.view.MotionEvent;
import android.view.View;

/**
 * PFE 13 kumandası (yatay), mobil futbol oyunlarındaki gibi omuz tuşsuz: solda SABİT çubuk (yuvası yerinden
 * oynamaz; sol yarıda nereye dokunulursa yön yuvanın merkezine göre okunur), sağ alt köşede başparmağın
 * altında beş büyük tuş. Tuşlar duruma göre değişir:
 * <pre>
 *   top bizde / duran top / menü :  ŞUT   PAS    ARA PAS  ORTA    KOŞ
 *   top rakipte (oyun akarken)   :  KAY   BASKI  DEĞİŞ    KALECİ  KOŞ
 * </pre>
 * Basılı tuş, basıldığı andaki anlamını bırakılana dek korur. Üstte İSİMLER, skor ekranı ve DURAKLAT.
 */
final class PadView extends View {
    interface Host {
        void openNames();
    }

    private final Link link;
    private final Host host;
    boolean vibeOn = true, soundOn = true;

    /** Bir tuş yeri: iki anlamı (hücum / savunma). */
    private static final class Btn {
        final int atkBit, defBit;
        final String atk, def, atkHint, defHint;
        final int col;
        float cx, cy, r;
        int pointer = -1, sentBit;
        boolean sentDef;  // basıldığında savunma anlamı mıydı

        Btn(int atkBit, String atk, String atkHint, int defBit, String def, String defHint, int col) {
            this.atkBit = atkBit;
            this.atk = atk;
            this.atkHint = atkHint;
            this.defBit = defBit;
            this.def = def;
            this.defHint = defHint;
            this.col = col;
        }
    }

    private final Btn bShot = new Btn(Proto.B_SHOT, "ŞUT", "basılı: güç", Proto.B_SLIDE, "KAY", "kayarak", Color.rgb(232, 70, 58));
    private final Btn bPass = new Btn(Proto.B_PASS, "PAS", "basılı: uzağa", Proto.B_PASS, "BASKI", "basılı tut", Color.rgb(64, 200, 104));
    private final Btn bThru = new Btn(Proto.B_THRU, "ARA PAS", "koşu yoluna", Proto.B_SWITCH, "DEĞİŞ", "oyuncu", Color.rgb(64, 140, 240));
    private final Btn bLob = new Btn(Proto.B_LOB, "ORTA", "havadan", Proto.B_LOB, "KALECİ", "basılı: çık", Color.rgb(244, 196, 48));
    private final Btn bRun = new Btn(Proto.B_RUN, "KOŞ", "depar", Proto.B_RUN, "KOŞ", "depar", Color.rgb(200, 206, 210));
    private final Btn[] btns = {bShot, bPass, bThru, bLob, bRun};

    private final RectF pauseR = new RectF(), namesR = new RectF(), lcdR = new RectF(), vibeR = new RectF(), soundR = new RectF();
    private int pausePtr = -1, namesPtr = -1, joyPtr = -1;
    private float joyCx, joyCy, joyR, joyX, joyY, u, top;
    private final Paint p = new Paint(Paint.ANTI_ALIAS_FLAG);
    private final Paint t = new Paint(Paint.ANTI_ALIAS_FLAG);
    private Shader bg;

    PadView(Context c, Link link, Host host) {
        super(c);
        this.link = link;
        this.host = host;
        t.setTypeface(Typeface.create(Typeface.DEFAULT, Typeface.BOLD));
        t.setTextAlign(Paint.Align.CENTER);
    }

    /** Savunma anlamları: maçta top oyundayken ve top bizde değilken. */
    private boolean defending() {
        return link.connected && link.screen == Proto.S_MATCH && link.play && !link.ball;
    }

    @Override
    protected void onSizeChanged(int w, int h, int ow, int oh) {
        u = h / 10f;
        top = h * 0.13f;
        bg = new LinearGradient(0, 0, 0, h, Color.rgb(16, 30, 22), Color.rgb(8, 14, 11), Shader.TileMode.CLAMP);

        // sabit çubuk: sol alt, başparmağın doğal yeri
        joyR = h * 0.2f;
        joyCx = Math.max(joyR * 1.35f, w * 0.17f);
        joyCy = h * 0.64f;

        // sağ alt köşe: ŞUT en büyük ve köşede; PAS solunda, ORTA üstünde, ARA PAS ikisinin arasında; KOŞ PAS'ın solunda
        float rx = w - h * 0.22f, ry = h - h * 0.24f;
        place(bShot, rx, ry, h * 0.16f);
        place(bPass, rx - h * 0.37f, ry + h * 0.05f, h * 0.135f);
        place(bLob, rx + h * 0.01f, ry - h * 0.37f, h * 0.125f);
        place(bThru, rx - h * 0.33f, ry - h * 0.31f, h * 0.125f);
        place(bRun, rx - h * 0.7f, ry + h * 0.08f, h * 0.12f);

        // üst şerit
        namesR.set(h * 0.04f, h * 0.025f, h * 0.04f + w * 0.13f, top - h * 0.025f);
        pauseR.set(w - h * 0.04f - w * 0.13f, h * 0.025f, w - h * 0.04f, top - h * 0.025f);
        lcdR.set(w * 0.3f, h * 0.015f, w * 0.7f, top);
        vibeR.set(namesR.right + h * 0.04f, h * 0.025f, namesR.right + h * 0.04f + w * 0.1f, top - h * 0.025f);
        soundR.set(pauseR.left - h * 0.04f - w * 0.1f, h * 0.025f, pauseR.left - h * 0.04f, top - h * 0.025f);
    }

    private static void place(Btn b, float x, float y, float r) {
        b.cx = x;
        b.cy = y;
        b.r = r;
    }

    // ---------------------------------------------------------------- dokunuş
    @Override
    public boolean onTouchEvent(MotionEvent e) {
        int a = e.getActionMasked();
        int idx = e.getActionIndex();
        switch (a) {
            case MotionEvent.ACTION_DOWN:
            case MotionEvent.ACTION_POINTER_DOWN:
                down(e.getPointerId(idx), e.getX(idx), e.getY(idx));
                break;
            case MotionEvent.ACTION_MOVE:
                for (int i = 0; i < e.getPointerCount(); i++) move(e.getPointerId(i), e.getX(i), e.getY(i));
                break;
            case MotionEvent.ACTION_UP:
            case MotionEvent.ACTION_POINTER_UP:
                up(e.getPointerId(idx), e.getX(idx), e.getY(idx));
                break;
            case MotionEvent.ACTION_CANCEL:
                for (int i = 0; i < e.getPointerCount(); i++) up(e.getPointerId(i), -1, -1);
                break;
        }
        invalidate();
        return true;
    }

    private static boolean in(RectF r, float s, float x, float y) {
        return x >= r.left - s && x <= r.right + s && y >= r.top - s && y <= r.bottom + s;
    }

    private void down(int id, float x, float y) {
        float slack = u * 0.25f;
        if (in(pauseR, slack, x, y)) {
            pausePtr = id;
            link.press(Proto.B_PAUSE);
            link.release(Proto.B_PAUSE);
            performHapticFeedback(HapticFeedbackConstants.VIRTUAL_KEY);
            return;
        }
        if (in(namesR, slack, x, y)) {
            namesPtr = id;  // bırakınca açılır
            return;
        }
        if (in(vibeR, 0, x, y)) {
            vibeOn = !vibeOn;
            return;
        }
        if (in(soundR, 0, x, y)) {
            soundOn = !soundOn;
            invalidate();
            return;
        }
        // tuşlar: en yakın tuş (dokunma alanı tuşun 1,3 katı)
        Btn best = null;
        float bd = 1.3f;
        for (Btn b : btns) {
            float d = (float) Math.hypot(x - b.cx, y - b.cy) / b.r;
            if (d < bd) {
                bd = d;
                best = b;
            }
        }
        if (best != null) {
            if (best.pointer < 0) {
                best.pointer = id;
                best.sentDef = defending();
                best.sentBit = best.sentDef ? best.defBit : best.atkBit;
                link.press(best.sentBit);
                performHapticFeedback(HapticFeedbackConstants.VIRTUAL_KEY);
            }
            return;
        }
        if (x < getWidth() * 0.5f && y > top && joyPtr < 0) {
            joyPtr = id;
            joyX = x;
            joyY = y;
            updJoy();
        }
    }

    private void move(int id, float x, float y) {
        if (id == joyPtr) {
            joyX = x;
            joyY = y;
            updJoy();
        }
    }

    private void up(int id, float x, float y) {
        if (id == joyPtr) {
            joyPtr = -1;
            link.jx = 0;
            link.jy = 0;
        }
        if (id == pausePtr) pausePtr = -1;
        if (id == namesPtr) {
            namesPtr = -1;
            if (in(namesR, u * 0.6f, x, y)) host.openNames();
        }
        for (Btn b : btns)
            if (b.pointer == id) {
                b.pointer = -1;
                link.release(b.sentBit);
            }
    }

    /** Sabit çubuk: yön, yuvanın merkezine göre (parmak yuvadan taşsa da merkez yerinde kalır). */
    private void updJoy() {
        float dx = (joyX - joyCx) / joyR, dy = (joyY - joyCy) / joyR;
        float d = (float) Math.hypot(dx, dy);
        if (d < 0.12f) dx = dy = 0;  // ölü bölge
        else {
            float k = Math.min(1f, (d - 0.12f) / 0.88f) / d;
            dx *= k;
            dy *= k;
        }
        link.jx = dx;
        link.jy = dy;
    }

    void releaseAll() {
        up(joyPtr, -1, -1);
        for (Btn b : btns)
            if (b.pointer >= 0) {
                link.release(b.sentBit);
                b.pointer = -1;
            }
        pausePtr = namesPtr = -1;
        invalidate();
    }

    // ---------------------------------------------------------------- çizim
    @Override
    protected void onDraw(Canvas c) {
        int w = getWidth(), h = getHeight();
        int team = link.col;
        p.setShader(bg);
        p.setStyle(Paint.Style.FILL);
        c.drawRect(0, 0, w, h, p);
        p.setShader(null);
        // silik saha çizgileri (orta çizgi ve daire)
        p.setStyle(Paint.Style.STROKE);
        p.setStrokeWidth(u * 0.05f);
        p.setColor(Color.argb(22, 255, 255, 255));
        c.drawLine(w / 2f, top, w / 2f, h, p);
        c.drawCircle(w / 2f, h * 0.6f, h * 0.2f, p);
        p.setStyle(Paint.Style.FILL);

        // üst şerit
        p.setColor(Color.rgb(6, 10, 8));
        c.drawRect(0, 0, w, top + h * 0.01f, p);
        p.setColor(team);
        c.drawRect(0, top + h * 0.01f, w, top + h * 0.018f, p);
        drawTopBtn(c, namesR, "İSİMLER", namesPtr >= 0);
        drawTopBtn(c, pauseR, "❚❚ DURAKLAT", pausePtr >= 0);
        t.setTextSize(u * 0.36f);
        t.setColor(Color.argb(150, 255, 255, 255));
        c.drawText(vibeOn ? "titreşim açık" : "titreşim kapalı", vibeR.centerX(), vibeR.centerY() + u * 0.13f, t);
        c.drawText(soundOn ? "ses açık" : "ses kapalı", soundR.centerX(), soundR.centerY() + u * 0.13f, t);
        drawLcd(c);

        boolean def = defending();
        // mod yazısı (tuşların üstünde)
        t.setTextSize(u * 0.42f);
        t.setColor(def ? Color.rgb(255, 150, 120) : Color.rgb(150, 230, 170));
        String mode = !link.connected || link.screen != Proto.S_MATCH ? "" : def ? "SAVUNMA" : link.ball ? "TOP SENDE" : link.play ? "" : "DURAN TOP";
        c.drawText(mode, bThru.cx + (bLob.cx - bThru.cx) / 2, bLob.cy - bLob.r - u * 0.5f, t);

        drawStick(c, team);
        for (Btn b : btns) drawBtn(c, b, def);

        if (link.connected && link.num > 0 && link.screen == Proto.S_MATCH) {
            t.setTextSize(u * 0.45f);
            t.setColor(Color.argb(170, 255, 255, 255));
            c.drawText("Oyuncun: " + link.num, joyCx, joyCy - joyR * 1.25f, t);
        }
    }

    private void drawStick(Canvas c, int team) {
        p.setShader(new RadialGradient(joyCx, joyCy, joyR * 1.15f, Color.argb(150, 0, 0, 0), Color.argb(60, 0, 0, 0), Shader.TileMode.CLAMP));
        c.drawCircle(joyCx, joyCy, joyR * 1.1f, p);
        p.setShader(null);
        p.setStyle(Paint.Style.STROKE);
        p.setStrokeWidth(u * 0.08f);
        p.setColor(Color.argb(110, 255, 255, 255));
        c.drawCircle(joyCx, joyCy, joyR * 1.1f, p);
        p.setStrokeWidth(u * 0.04f);
        p.setColor(Color.argb(50, 255, 255, 255));
        c.drawCircle(joyCx, joyCy, joyR * 0.55f, p);
        p.setStyle(Paint.Style.FILL);
        // yön işaretleri
        p.setColor(Color.argb(90, 255, 255, 255));
        for (int k = 0; k < 4; k++) {
            double a = k * Math.PI / 2;
            float ox = (float) Math.cos(a), oy = (float) Math.sin(a);
            float tx = joyCx + ox * joyR * 0.95f, ty = joyCy + oy * joyR * 0.95f, s = u * 0.2f;
            Path tri = new Path();
            tri.moveTo(tx + ox * s, ty + oy * s);
            tri.lineTo(tx - oy * s, ty + ox * s);
            tri.lineTo(tx + oy * s, ty - ox * s);
            tri.close();
            c.drawPath(tri, p);
        }
        float kx = joyCx + link.jx * joyR * 0.7f, ky = joyCy + link.jy * joyR * 0.7f, kr = joyR * 0.45f;
        boolean on = joyPtr >= 0;
        p.setColor(Color.argb(110, 0, 0, 0));
        c.drawCircle(kx, ky + u * 0.12f, kr, p);
        p.setShader(new RadialGradient(kx - kr * 0.3f, ky - kr * 0.35f, kr * 1.3f, on ? Color.rgb(250, 250, 250) : Color.rgb(200, 204, 206),
                on ? Color.rgb(150, 156, 160) : Color.rgb(96, 100, 104), Shader.TileMode.CLAMP));
        c.drawCircle(kx, ky, kr, p);
        p.setShader(null);
        if (on) {
            p.setStyle(Paint.Style.STROKE);
            p.setStrokeWidth(u * 0.08f);
            p.setColor(team);
            c.drawCircle(kx, ky, kr, p);
            p.setStyle(Paint.Style.FILL);
        }
    }

    private void drawBtn(Canvas c, Btn b, boolean def) {
        boolean on = b.pointer >= 0;
        boolean d = on ? b.sentDef : def;
        String label = d ? b.def : b.atk, hint = d ? b.defHint : b.atkHint;
        int col = b.col;
        // dolgu: yarı saydam koyu, basılıyken renkli
        p.setColor(on ? col : Color.argb(150, 10, 14, 12));
        c.drawCircle(b.cx, b.cy, b.r, p);
        p.setStyle(Paint.Style.STROKE);
        p.setStrokeWidth(b.r * 0.1f);
        boolean hot = b == bShot && link.ball;
        p.setColor(on ? Color.WHITE : col);
        p.setAlpha(on || hot ? 255 : 210);
        c.drawCircle(b.cx, b.cy, b.r * 0.93f, p);
        p.setAlpha(255);
        p.setStyle(Paint.Style.FILL);
        boolean dark = on && luma(col) > 150;
        t.setColor(on ? (dark ? Color.rgb(10, 12, 10) : Color.WHITE) : col);
        float ts = b.r * 0.44f;
        t.setTextSize(ts);
        float lw = t.measureText(label);
        if (lw > b.r * 1.5f) t.setTextSize(ts * b.r * 1.5f / lw);
        c.drawText(label, b.cx, b.cy + b.r * 0.1f, t);
        t.setTextSize(b.r * 0.24f);
        float hw = t.measureText(hint);
        if (hw > b.r * 1.2f) t.setTextSize(b.r * 0.24f * b.r * 1.2f / hw);
        t.setColor(on ? (dark ? Color.argb(170, 0, 0, 0) : Color.argb(190, 255, 255, 255)) : Color.argb(150, 255, 255, 255));
        c.drawText(hint, b.cx, b.cy + b.r * 0.48f, t);
    }

    private void drawTopBtn(Canvas c, RectF r, String s, boolean on) {
        float rad = r.height() / 2;
        p.setColor(on ? Color.rgb(70, 90, 78) : Color.rgb(30, 42, 36));
        c.drawRoundRect(r, rad, rad, p);
        t.setTextSize(r.height() * 0.42f);
        t.setColor(Color.WHITE);
        float tw = t.measureText(s);
        if (tw > r.width() * 0.86f) t.setTextSize(r.height() * 0.42f * r.width() * 0.86f / tw);
        c.drawText(s, r.centerX(), r.centerY() + r.height() * 0.15f, t);
    }

    private void drawLcd(Canvas c) {
        String a, b;
        int col;
        if (!link.connected) {
            col = Color.rgb(250, 200, 40);
            a = "Kart aranıyor…";
            b = "aynı Wi-Fi ya da DAXEN-Futbol";
        } else if (link.screen == Proto.S_MENU || link.screen < 0) {
            col = Color.rgb(90, 220, 130);
            a = "Bağlı · Telefon " + (link.slot + 1);
            b = link.slot == 0 ? "PAS: maça başla" : "1. telefon maçı başlatır";
        } else if (link.screen == Proto.S_SQUAD) {
            col = Color.rgb(90, 220, 130);
            a = "Kadro";
            b = "çubuk seç · PAS değiştir · ARA PAS diziliş";
        } else {
            col = Color.WHITE;
            a = link.abA + "  " + link.sa + " - " + link.sb + "  " + link.abB;
            b = link.screen == Proto.S_PAUSE ? "duraklatıldı" : link.screen == Proto.S_HALF ? "devre arası"
                    : link.screen == Proto.S_END ? "maç bitti" : link.minute + "'";
        }
        t.setColor(col);
        t.setTextSize(lcdR.height() * 0.42f);
        c.drawText(fit(a, lcdR.width()), lcdR.centerX(), lcdR.top + lcdR.height() * 0.5f, t);
        t.setTextSize(lcdR.height() * 0.3f);
        t.setColor(Color.argb(190, Color.red(col), Color.green(col), Color.blue(col)));
        c.drawText(fit(b, lcdR.width()), lcdR.centerX(), lcdR.top + lcdR.height() * 0.88f, t);
    }

    private String fit(String s, float wmax) {
        if (t.measureText(s) <= wmax) return s;
        while (s.length() > 1 && t.measureText(s + "…") > wmax) s = s.substring(0, s.length() - 1);
        return s + "…";
    }

    private static int luma(int c) {
        return (Color.red(c) * 3 + Color.green(c) * 6 + Color.blue(c)) / 10;
    }
}
