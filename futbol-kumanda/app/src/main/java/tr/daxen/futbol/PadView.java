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
 * PFE 13 kumandası (yatay): klasik oyun kolu görünümü. Gövdenin solunda SABİT analog çubuk (yuvası yerinden
 * oynamaz; sol yarıda nereye dokunulursa dokunulsun yön, yuvanın merkezine göre okunur), sağında elmas
 * dizilişte dört ana tuş (üst ŞUT, alt PAS, sağ ARA PAS, sol ORTA), omuzlarda DEĞİŞ / KOŞ ve KAY, ortada
 * İSİMLER ve BAŞLAT (duraklat). Üstte küçük ekran: skor, dakika, bağlantı. Çoklu dokunuş.
 * Topsuzken: PAS basılı = baskı, ŞUT ya da KAY = kayarak müdahale, DEĞİŞ = oyuncu değiştir.
 */
final class PadView extends View {
    interface Host {
        void openNames();
    }

    private final Link link;
    private final Host host;
    boolean vibeOn = true;

    private static final class Btn {
        final int bit;
        final String label, hint;
        final int rim;
        final boolean shoulder;
        float cx, cy, r;           // yüz tuşu
        final RectF rect = new RectF();  // omuz tuşu
        int pointer = -1;

        Btn(int bit, String label, String hint, int rim, boolean shoulder) {
            this.bit = bit;
            this.label = label;
            this.hint = hint;
            this.rim = rim;
            this.shoulder = shoulder;
        }

        boolean hit(float x, float y, float slack) {
            if (shoulder) {
                return x >= rect.left - slack && x <= rect.right + slack && y >= rect.top - slack && y <= rect.bottom + slack;
            }
            return Math.hypot(x - cx, y - cy) <= r * 1.3f;
        }
    }

    private final Btn bShot = new Btn(Proto.B_SHOT, "ŞUT", "kay", Color.rgb(226, 72, 60), false);
    private final Btn bPass = new Btn(Proto.B_PASS, "PAS", "baskı", Color.rgb(70, 200, 110), false);
    private final Btn bThru = new Btn(Proto.B_THRU, "ARA", "pas", Color.rgb(70, 140, 236), false);
    private final Btn bLob = new Btn(Proto.B_LOB, "ORTA", "havadan", Color.rgb(240, 196, 50), false);
    private final Btn bSwitch = new Btn(Proto.B_SWITCH, "DEĞİŞ", "", Color.rgb(170, 180, 175), true);
    private final Btn bRun = new Btn(Proto.B_RUN, "KOŞ", "", Color.rgb(170, 180, 175), true);
    private final Btn bSlide = new Btn(Proto.B_SLIDE, "KAY", "", Color.rgb(170, 180, 175), true);
    private final Btn[] btns = {bShot, bPass, bThru, bLob, bSwitch, bRun, bSlide};

    private final RectF startR = new RectF(), namesR = new RectF(), vibeR = new RectF(), lcdR = new RectF();
    private final Path body = new Path();
    private int startPtr = -1, namesPtr = -1;
    private int joyPtr = -1;
    private float joyCx, joyCy, joyR, joyX, joyY, u;
    private final Paint p = new Paint(Paint.ANTI_ALIAS_FLAG);
    private final Paint t = new Paint(Paint.ANTI_ALIAS_FLAG);
    private Shader bodyShader, wellShader;

    PadView(Context c, Link link, Host host) {
        super(c);
        this.link = link;
        this.host = host;
        t.setTypeface(Typeface.create(Typeface.DEFAULT, Typeface.BOLD));
        t.setTextAlign(Paint.Align.CENTER);
    }

    @Override
    protected void onSizeChanged(int w, int h, int ow, int oh) {
        u = Math.min(w / 2f, h) / 10f;  // birim
        // gövde: ortada yuvarlatılmış gövde, altta iki tutamak
        float top = h * 0.16f, bot = h * 0.80f, gr = h * 0.32f;
        body.reset();
        body.addRoundRect(new RectF(w * 0.04f, top, w * 0.96f, bot), h * 0.2f, h * 0.2f, Path.Direction.CW);
        body.addCircle(w * 0.2f, h * 0.66f, gr, Path.Direction.CW);
        body.addCircle(w * 0.8f, h * 0.66f, gr, Path.Direction.CW);
        body.setFillType(Path.FillType.WINDING);
        bodyShader = new LinearGradient(0, top, 0, h, Color.rgb(58, 62, 66), Color.rgb(26, 28, 31), Shader.TileMode.CLAMP);

        // sabit çubuk
        joyR = Math.min(u * 2.7f, h * 0.26f);
        joyCx = w * 0.2f;
        joyCy = h * 0.6f;
        wellShader = new RadialGradient(joyCx, joyCy - joyR * 0.2f, joyR * 1.3f, Color.rgb(16, 17, 19), Color.rgb(44, 47, 51),
                Shader.TileMode.CLAMP);

        // yüz tuşları (elmas)
        float bx = w * 0.8f, by = h * 0.58f, d = Math.min(u * 2.25f, h * 0.2f), r = Math.min(u * 1.3f, h * 0.115f);
        place(bShot, bx, by - d, r);
        place(bPass, bx, by + d, r);
        place(bThru, bx + d, by, r);
        place(bLob, bx - d, by, r);

        // omuzlar: solda DEĞİŞ, sağda KOŞ ve onun içinde KAY
        float sh = h * 0.11f, sw = w * 0.17f;
        bSwitch.rect.set(w * 0.07f, top - sh * 0.95f, w * 0.07f + sw, top + sh * 0.2f);
        bRun.rect.set(w * 0.93f - sw, top - sh * 0.95f, w * 0.93f, top + sh * 0.2f);
        bSlide.rect.set(w * 0.93f - sw * 2.1f, top - sh * 0.75f, w * 0.93f - sw * 1.12f, top + sh * 0.2f);

        // orta: küçük ekran, İSİMLER ve BAŞLAT
        lcdR.set(w * 0.34f, top + h * 0.05f, w * 0.66f, top + h * 0.2f);
        float py = top + h * 0.25f, pw = w * 0.085f, ph = h * 0.075f;
        namesR.set(w * 0.5f - pw * 1.25f, py, w * 0.5f - pw * 0.15f, py + ph);
        startR.set(w * 0.5f + pw * 0.15f, py, w * 0.5f + pw * 1.25f, py + ph);
        vibeR.set(w * 0.42f, h * 0.71f, w * 0.58f, h * 0.81f);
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

    private void down(int id, float x, float y) {
        float slack = u * 0.4f;
        if (inflate(startR, slack, x, y)) {
            startPtr = id;
            link.press(Proto.B_PAUSE);
            link.release(Proto.B_PAUSE);
            performHapticFeedback(HapticFeedbackConstants.VIRTUAL_KEY);
            return;
        }
        if (inflate(namesR, slack, x, y)) {
            namesPtr = id;  // bırakınca açılır
            performHapticFeedback(HapticFeedbackConstants.VIRTUAL_KEY);
            return;
        }
        if (vibeR.contains(x, y)) {
            vibeOn = !vibeOn;
            return;
        }
        // önce tuşlar (omuzlar sol yarıya da uzanır)
        Btn best = null;
        float bd = Float.MAX_VALUE;
        for (Btn b : btns) {
            if (!b.hit(x, y, slack)) continue;
            float d = b.shoulder ? 0.5f : (float) Math.hypot(x - b.cx, y - b.cy) / b.r;
            if (d < bd) {
                bd = d;
                best = b;
            }
        }
        if (best != null) {
            if (best.pointer < 0) {
                best.pointer = id;
                link.press(best.bit);
                performHapticFeedback(HapticFeedbackConstants.VIRTUAL_KEY);
            }
            return;
        }
        if (x < getWidth() * 0.47f && joyPtr < 0) {
            joyPtr = id;
            joyX = x;
            joyY = y;
            updJoy();
        }
    }

    private static boolean inflate(RectF r, float s, float x, float y) {
        return x >= r.left - s && x <= r.right + s && y >= r.top - s && y <= r.bottom + s;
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
        if (id == startPtr) startPtr = -1;
        if (id == namesPtr) {
            namesPtr = -1;
            if (inflate(namesR, u * 0.8f, x, y)) host.openNames();
        }
        for (Btn b : btns)
            if (b.pointer == id) {
                b.pointer = -1;
                link.release(b.bit);
            }
    }

    /** Sabit çubuk: yön, yuvanın merkezine göre (parmak yuvadan taşsa da merkez yerinde kalır). */
    private void updJoy() {
        float dx = (joyX - joyCx) / joyR, dy = (joyY - joyCy) / joyR;
        float d = (float) Math.hypot(dx, dy);
        if (d < 0.12f) dx = dy = 0;  // ölü bölge
        else {
            float k = Math.min(1f, (d - 0.12f) / 0.88f) / d;  // ölü bölgeden sonra 0'dan başlar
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
                link.release(b.bit);
                b.pointer = -1;
            }
        startPtr = namesPtr = -1;
        invalidate();
    }

    // ---------------------------------------------------------------- çizim
    @Override
    protected void onDraw(Canvas c) {
        int w = getWidth(), h = getHeight();
        int team = link.col;
        c.drawColor(Color.rgb(12, 16, 14));
        p.setShader(null);
        p.setStyle(Paint.Style.FILL);

        // omuz tuşları (gövdenin arkasında kalır)
        for (Btn b : btns) if (b.shoulder) drawShoulder(c, b, team);

        // gövde ve gölgesi
        c.save();
        c.translate(0, u * 0.25f);
        p.setColor(Color.argb(110, 0, 0, 0));
        c.drawPath(body, p);
        c.restore();
        p.setShader(bodyShader);
        c.drawPath(body, p);
        p.setShader(null);
        // takım rengi şerit
        p.setColor(team);
        p.setAlpha(170);
        c.drawRect(w * 0.3f, h * 0.16f, w * 0.7f, h * 0.16f + u * 0.16f, p);
        p.setAlpha(255);
        p.setStyle(Paint.Style.STROKE);
        p.setStrokeWidth(u * 0.06f);
        p.setColor(Color.argb(60, 255, 255, 255));
        c.drawPath(body, p);
        p.setStyle(Paint.Style.FILL);

        // logo
        drawLogo(c, w * 0.5f, h * 0.6f);

        // küçük ekran
        drawLcd(c);

        // İSİMLER / BAŞLAT
        drawPill(c, namesR, "İSİMLER", namesPtr >= 0);
        drawPill(c, startR, "BAŞLAT", startPtr >= 0);
        t.setTextSize(u * 0.42f);
        t.setColor(Color.argb(150, 255, 255, 255));
        c.drawText(vibeOn ? "titreşim açık" : "titreşim kapalı", vibeR.centerX(), vibeR.centerY() + u * 0.15f, t);

        // sabit çubuk: yuva, yön işaretleri, başlık
        p.setShader(wellShader);
        c.drawCircle(joyCx, joyCy, joyR * 1.12f, p);
        p.setShader(null);
        p.setStyle(Paint.Style.STROKE);
        p.setStrokeWidth(u * 0.08f);
        p.setColor(Color.argb(80, 255, 255, 255));
        c.drawCircle(joyCx, joyCy, joyR * 1.12f, p);
        p.setStyle(Paint.Style.FILL);
        p.setColor(Color.argb(70, 255, 255, 255));
        for (int k = 0; k < 4; k++) {
            double a = k * Math.PI / 2;
            float ox = (float) Math.cos(a), oy = (float) Math.sin(a);
            float tx = joyCx + ox * joyR * 0.98f, ty = joyCy + oy * joyR * 0.98f;
            Path tri = new Path();
            tri.moveTo(tx + ox * u * 0.18f, ty + oy * u * 0.18f);
            tri.lineTo(tx - oy * u * 0.18f, ty + ox * u * 0.18f);
            tri.lineTo(tx + oy * u * 0.18f, ty - ox * u * 0.18f);
            tri.close();
            c.drawPath(tri, p);
        }
        float kx = joyCx + link.jx * joyR * 0.62f, ky = joyCy + link.jy * joyR * 0.62f, kr = joyR * 0.5f;
        p.setColor(Color.argb(120, 0, 0, 0));
        c.drawCircle(kx, ky + u * 0.18f, kr, p);
        p.setShader(new RadialGradient(kx - kr * 0.3f, ky - kr * 0.35f, kr * 1.2f, joyPtr >= 0 ? Color.rgb(96, 102, 108) : Color.rgb(78, 82, 88),
                Color.rgb(30, 32, 35), Shader.TileMode.CLAMP));
        c.drawCircle(kx, ky, kr, p);
        p.setShader(null);
        p.setStyle(Paint.Style.STROKE);
        p.setStrokeWidth(u * 0.07f);
        p.setColor(joyPtr >= 0 ? team : Color.argb(90, 255, 255, 255));
        c.drawCircle(kx, ky, kr * 0.72f, p);
        p.setStyle(Paint.Style.FILL);

        // yüz tuşları
        for (Btn b : btns) if (!b.shoulder) drawFace(c, b, team);

        // kontrol edilen oyuncu
        if (link.connected && link.num > 0) {
            t.setTextSize(u * 0.5f);
            t.setColor(Color.argb(170, 255, 255, 255));
            c.drawText("Oyuncun: " + link.num + (link.ball ? " · top sende" : ""), w * 0.5f, h * 0.94f, t);
        }
    }

    private void drawFace(Canvas c, Btn b, int team) {
        boolean on = b.pointer >= 0;
        float y = b.cy + (on ? u * 0.08f : 0);
        p.setColor(Color.argb(140, 0, 0, 0));
        if (!on) c.drawCircle(b.cx, b.cy + u * 0.16f, b.r, p);
        p.setShader(new RadialGradient(b.cx - b.r * 0.3f, y - b.r * 0.4f, b.r * 1.4f, on ? Color.rgb(64, 68, 72) : Color.rgb(52, 55, 59),
                Color.rgb(20, 21, 23), Shader.TileMode.CLAMP));
        c.drawCircle(b.cx, y, b.r, p);
        p.setShader(null);
        p.setStyle(Paint.Style.STROKE);
        p.setStrokeWidth(b.r * (on ? 0.16f : 0.1f));
        boolean hot = b == bShot && link.ball;
        p.setColor(on ? Color.WHITE : hot ? team : b.rim);
        c.drawCircle(b.cx, y, b.r * 0.9f, p);
        p.setStyle(Paint.Style.FILL);
        t.setColor(on ? Color.WHITE : b.rim);
        t.setTextSize(b.r * (b.label.length() > 3 ? 0.46f : 0.58f));
        c.drawText(b.label, b.cx, y + b.r * 0.1f, t);
        t.setTextSize(b.r * 0.3f);
        float hw = t.measureText(b.hint);
        if (hw > b.r * 1.2f) t.setTextSize(b.r * 0.3f * b.r * 1.2f / hw);
        t.setColor(Color.argb(150, 255, 255, 255));
        c.drawText(b.hint, b.cx, y + b.r * 0.52f, t);
    }

    private void drawShoulder(Canvas c, Btn b, int team) {
        boolean on = b.pointer >= 0;
        RectF r = new RectF(b.rect);
        if (on) r.offset(0, u * 0.1f);
        float rad = r.height() * 0.45f;
        p.setShader(new LinearGradient(0, r.top, 0, r.bottom, on ? Color.rgb(90, 96, 100) : Color.rgb(74, 78, 82), Color.rgb(36, 38, 41),
                Shader.TileMode.CLAMP));
        c.drawRoundRect(r, rad, rad, p);
        p.setShader(null);
        p.setStyle(Paint.Style.STROKE);
        p.setStrokeWidth(u * 0.07f);
        p.setColor(on ? team : Color.argb(90, 255, 255, 255));
        c.drawRoundRect(r, rad, rad, p);
        p.setStyle(Paint.Style.FILL);
        t.setTextSize(Math.min(u * 0.55f, r.height() * 0.42f));
        t.setColor(Color.WHITE);
        // yazı gövdenin üstünde kalan kısma
        c.drawText(b.label, r.centerX(), r.top + r.height() * 0.5f, t);
    }

    private void drawPill(Canvas c, RectF r, String s, boolean on) {
        float rad = r.height() / 2;
        p.setColor(on ? Color.rgb(90, 96, 100) : Color.rgb(20, 22, 24));
        c.drawRoundRect(r, rad, rad, p);
        p.setStyle(Paint.Style.STROKE);
        p.setStrokeWidth(u * 0.05f);
        p.setColor(Color.argb(80, 255, 255, 255));
        c.drawRoundRect(r, rad, rad, p);
        p.setStyle(Paint.Style.FILL);
        t.setTextSize(r.height() * 0.42f);
        t.setColor(Color.rgb(200, 206, 202));
        c.drawText(s, r.centerX(), r.bottom + r.height() * 0.62f, t);
    }

    /** Kendi yazı biçimimiz: eğik kalın "PFE" (turuncu) ve "13" (beyaz), altında eğik hız şeritleri. */
    private void drawLogo(Canvas c, float cx, float cy) {
        float s = u * 0.9f;
        c.save();
        c.translate(cx, cy);
        for (int k = 0; k < 3; k++) {
            p.setColor(k == 1 ? Color.rgb(200, 150, 20) : Color.rgb(242, 120, 36));
            Path sl = new Path();
            float x0 = -s * 1.75f + k * s * 0.35f, y0 = s * 0.62f + k * s * 0.17f, len = s * (3.3f - k * 0.7f);
            sl.moveTo(x0, y0);
            sl.lineTo(x0 + len, y0);
            sl.lineTo(x0 + len + s * 0.1f, y0 - s * 0.1f);
            sl.lineTo(x0 + s * 0.1f, y0 - s * 0.1f);
            sl.close();
            c.drawPath(sl, p);
        }
        t.setTextSize(s * 1.05f);
        t.setTextSkewX(-0.22f);
        t.setTextAlign(Paint.Align.RIGHT);
        t.setColor(Color.rgb(242, 120, 36));
        c.drawText("PFE", s * 0.35f, s * 0.4f, t);
        t.setTextAlign(Paint.Align.LEFT);
        t.setColor(Color.WHITE);
        c.drawText("13", s * 0.55f, s * 0.4f, t);
        t.setTextSkewX(0);
        t.setTextAlign(Paint.Align.CENTER);
        c.restore();
    }

    private void drawLcd(Canvas c) {
        float rad = u * 0.25f;
        p.setColor(Color.rgb(8, 22, 14));
        c.drawRoundRect(lcdR, rad, rad, p);
        p.setStyle(Paint.Style.STROKE);
        p.setStrokeWidth(u * 0.06f);
        p.setColor(Color.rgb(16, 16, 18));
        c.drawRoundRect(lcdR, rad, rad, p);
        p.setStyle(Paint.Style.FILL);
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
            b = "çubuk seç · PAS değiştir · ARA diziliş";
        } else {
            col = Color.WHITE;
            a = link.abA + " " + link.sa + " - " + link.sb + " " + link.abB;
            b = link.screen == Proto.S_PAUSE ? "duraklatıldı" : link.screen == Proto.S_HALF ? "devre arası"
                    : link.screen == Proto.S_END ? "maç bitti" : link.minute + "'";
        }
        t.setColor(col);
        t.setTextSize(lcdR.height() * 0.36f);
        c.drawText(fit(a, lcdR.width() * 0.92f), lcdR.centerX(), lcdR.top + lcdR.height() * 0.44f, t);
        t.setTextSize(lcdR.height() * 0.26f);
        t.setColor(Color.argb(190, Color.red(col), Color.green(col), Color.blue(col)));
        c.drawText(fit(b, lcdR.width() * 0.92f), lcdR.centerX(), lcdR.top + lcdR.height() * 0.82f, t);
    }

    private String fit(String s, float wmax) {
        if (t.measureText(s) <= wmax) return s;
        while (s.length() > 1 && t.measureText(s + "…") > wmax) s = s.substring(0, s.length() - 1);
        return s + "…";
    }
}
