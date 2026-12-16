package tr.daxen.futbol;

import android.content.Context;
import android.graphics.Canvas;
import android.graphics.Color;
import android.graphics.Paint;
import android.graphics.RectF;
import android.graphics.Typeface;
import android.view.MotionEvent;
import android.view.View;

/**
 * Kumanda ekranı (yatay). Sol yarı: kol (parmağın değdiği yer merkez olur). Sağ yarı: dört ana tuş
 * (PAS, ŞUT, ARA PAS, ORTA) elmas dizilişte; üstte KOŞ ve DEĞİŞ, ana tuşların solunda KAY. Üst şerit: skor,
 * dakika, bağlantı ve duraklat. Çoklu dokunuş: kol ve tuşlar aynı anda.
 * Topsuzken: PAS basılı = baskı, ŞUT ya da KAY = kayarak müdahale, DEĞİŞ = oyuncu değiştir.
 */
final class PadView extends View {
    private final Link link;
    boolean vibeOn = true;

    private static final class Btn {
        final int bit;
        final String label, hint;
        float cx, cy, r;
        int pointer = -1;

        Btn(int bit, String label, String hint) {
            this.bit = bit;
            this.label = label;
            this.hint = hint;
        }
    }

    private final Btn[] btns = {
            new Btn(Proto.B_PASS, "PAS", "baskı"),
            new Btn(Proto.B_SHOT, "ŞUT", "kay"),
            new Btn(Proto.B_THRU, "ARA", "pas"),
            new Btn(Proto.B_LOB, "ORTA", "havadan"),
            new Btn(Proto.B_RUN, "KOŞ", ""),
            new Btn(Proto.B_SWITCH, "DEĞİŞ", ""),
            new Btn(Proto.B_SLIDE, "KAY", ""),
    };
    private final RectF pauseR = new RectF(), vibeR = new RectF();
    private int joyPtr = -1;
    private float joyCx, joyCy, joyX, joyY, joyR;
    private final Paint p = new Paint(Paint.ANTI_ALIAS_FLAG);
    private final Paint t = new Paint(Paint.ANTI_ALIAS_FLAG);

    PadView(Context c, Link link) {
        super(c);
        this.link = link;
        t.setTypeface(Typeface.create(Typeface.DEFAULT, Typeface.BOLD));
        t.setTextAlign(Paint.Align.CENTER);
    }

    @Override
    protected void onSizeChanged(int w, int h, int ow, int oh) {
        float u = Math.min(w / 2f, h) / 10f;  // birim
        joyR = u * 2.6f;
        float bx = w - u * 4.2f, by = h * 0.6f, d = u * 2.3f, r = u * 1.35f;
        place(btns[0], bx, by + d, r);        // PAS aşağıda
        place(btns[1], bx, by - d, r);        // ŞUT yukarıda
        place(btns[2], bx + d, by, r);        // ARA PAS sağda
        place(btns[3], bx - d, by, r);        // ORTA solda
        place(btns[4], w - u * 2.2f, u * 2.6f, u * 1.05f);   // KOŞ (sağ üst, işaret parmağı)
        place(btns[5], w - u * 5.0f, u * 2.6f, u * 1.0f);    // DEĞİŞ
        place(btns[6], bx - d * 2.05f, by + d * 0.9f, u * 1.0f);  // KAY
        float top = u * 1.2f;
        pauseR.set(w / 2f - u * 1.4f, 0, w / 2f + u * 1.4f, top);
        vibeR.set(0, 0, u * 3.2f, top);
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
                up(e.getPointerId(idx));
                break;
            case MotionEvent.ACTION_CANCEL:
                for (int i = 0; i < e.getPointerCount(); i++) up(e.getPointerId(i));
                break;
        }
        invalidate();
        return true;
    }

    private void down(int id, float x, float y) {
        if (pauseR.contains(x, y)) {
            link.press(Proto.B_PAUSE);
            link.release(Proto.B_PAUSE);
            return;
        }
        if (vibeR.contains(x, y)) {
            vibeOn = !vibeOn;
            return;
        }
        if (x < getWidth() * 0.45f) {
            if (joyPtr < 0) {
                joyPtr = id;
                joyCx = x;
                joyCy = y;
                joyX = x;
                joyY = y;
                updJoy();
            }
            return;
        }
        Btn best = null;
        float bd = Float.MAX_VALUE;
        for (Btn b : btns) {
            float d = (float) Math.hypot(x - b.cx, y - b.cy) / b.r;
            if (d < 1.35f && d < bd) {
                bd = d;
                best = b;
            }
        }
        if (best != null && best.pointer < 0) {
            best.pointer = id;
            link.press(best.bit);
            performHapticFeedback(android.view.HapticFeedbackConstants.VIRTUAL_KEY);
        }
    }

    private void move(int id, float x, float y) {
        if (id == joyPtr) {
            joyX = x;
            joyY = y;
            // parmak halkadan çok uzaklaşırsa merkez peşinden gelir (kol hep elin altında)
            float dx = joyX - joyCx, dy = joyY - joyCy, d = (float) Math.hypot(dx, dy);
            if (d > joyR * 1.4f) {
                joyCx = joyX - dx / d * joyR * 1.4f;
                joyCy = joyY - dy / d * joyR * 1.4f;
            }
            updJoy();
        }
    }

    private void up(int id) {
        if (id == joyPtr) {
            joyPtr = -1;
            link.jx = 0;
            link.jy = 0;
        }
        for (Btn b : btns)
            if (b.pointer == id) {
                b.pointer = -1;
                link.release(b.bit);
            }
    }

    private void updJoy() {
        float dx = (joyX - joyCx) / joyR, dy = (joyY - joyCy) / joyR;
        float d = (float) Math.hypot(dx, dy);
        if (d < 0.12f) dx = dy = 0;  // ölü bölge
        else if (d > 1) {
            dx /= d;
            dy /= d;
        }
        link.jx = dx;
        link.jy = dy;
    }

    // ---------------------------------------------------------------- çizim
    @Override
    protected void onDraw(Canvas c) {
        int w = getWidth(), h = getHeight();
        float u = Math.min(w / 2f, h) / 10f;
        int team = link.col;
        c.drawColor(Color.rgb(14, 22, 18));
        // takım rengi hafif zemin
        p.setColor(team);
        p.setAlpha(36);
        c.drawRect(0, 0, w, h, p);
        p.setAlpha(255);
        // üst şerit
        float top = u * 1.2f;
        p.setColor(Color.rgb(6, 10, 8));
        c.drawRect(0, 0, w, top, p);
        t.setTextSize(u * 0.6f);
        t.setColor(Color.rgb(150, 172, 156));
        t.setTextAlign(Paint.Align.LEFT);
        c.drawText(vibeOn ? "Titreşim açık" : "Titreşim kapalı", u * 0.3f, top * 0.68f, t);
        t.setTextAlign(Paint.Align.CENTER);
        p.setColor(Color.rgb(40, 60, 48));
        c.drawRoundRect(pauseR, u * 0.3f, u * 0.3f, p);
        t.setColor(Color.WHITE);
        c.drawText("❚❚ Duraklat", pauseR.centerX(), top * 0.68f, t);
        t.setTextAlign(Paint.Align.RIGHT);
        String st;
        if (!link.connected) {
            t.setColor(Color.rgb(250, 200, 40));
            st = "Kart aranıyor… (aynı Wi-Fi ya da DAXEN-Futbol)";
        } else if (link.screen == Proto.S_MENU || link.screen < 0) {
            t.setColor(Color.rgb(90, 210, 120));
            st = "Bağlı · Telefon " + (link.slot + 1) + (link.slot == 0 ? " · PAS: maça başla" : "");
        } else {
            t.setColor(Color.WHITE);
            st = link.abA + " " + link.sa + " - " + link.sb + " " + link.abB + "   " + link.minute + "'";
        }
        c.drawText(st, w - u * 0.3f, top * 0.68f, t);
        t.setTextAlign(Paint.Align.CENTER);

        // kol
        float cx = joyPtr >= 0 ? joyCx : w * 0.2f, cy = joyPtr >= 0 ? joyCy : h * 0.62f;
        p.setStyle(Paint.Style.STROKE);
        p.setStrokeWidth(u * 0.12f);
        p.setColor(Color.argb(120, 255, 255, 255));
        c.drawCircle(cx, cy, joyR, p);
        p.setStyle(Paint.Style.FILL);
        p.setColor(Color.argb(joyPtr >= 0 ? 230 : 120, 255, 255, 255));
        c.drawCircle(cx + link.jx * joyR, cy + link.jy * joyR, joyR * 0.42f, p);
        if (joyPtr < 0) {
            t.setTextSize(u * 0.5f);
            t.setColor(Color.argb(140, 255, 255, 255));
            c.drawText("sol yarıda bir yere dokun", cx, cy + joyR + u * 0.9f, t);
        }

        // tuşlar
        for (Btn b : btns) {
            boolean on = b.pointer >= 0;
            p.setColor(on ? team : Color.rgb(34, 50, 42));
            c.drawCircle(b.cx, b.cy, b.r, p);
            p.setStyle(Paint.Style.STROKE);
            p.setStrokeWidth(u * 0.1f);
            p.setColor(on ? Color.WHITE : (b.bit == Proto.B_SHOT && link.ball ? team : Color.rgb(80, 110, 92)));
            c.drawCircle(b.cx, b.cy, b.r, p);
            p.setStyle(Paint.Style.FILL);
            t.setColor(on && luma(team) > 150 ? Color.BLACK : Color.WHITE);
            t.setTextSize(b.r * (b.label.length() > 4 ? 0.42f : 0.55f));
            c.drawText(b.label, b.cx, b.cy + b.r * (b.hint.isEmpty() ? 0.18f : 0.08f), t);
            if (!b.hint.isEmpty()) {
                t.setTextSize(b.r * 0.3f);
                t.setColor(Color.argb(150, 255, 255, 255));
                c.drawText(b.hint, b.cx, b.cy + b.r * 0.5f, t);
            }
        }
        // alt bilgi: kontrol edilen oyuncu
        if (link.connected && link.num > 0) {
            t.setTextSize(u * 0.55f);
            t.setColor(Color.argb(170, 255, 255, 255));
            c.drawText("Oyuncun: " + link.num + (link.ball ? " · top sende" : ""), w * 0.5f, h - u * 0.4f, t);
        }
    }

    private static int luma(int c) {
        return (Color.red(c) * 3 + Color.green(c) * 6 + Color.blue(c)) / 10;
    }
}
