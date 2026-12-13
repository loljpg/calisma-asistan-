package tr.daxen.gozcu;

import android.content.Context;
import android.graphics.Canvas;
import android.graphics.Color;
import android.graphics.Paint;
import android.graphics.RectF;
import android.view.MotionEvent;
import android.view.View;

import java.util.ArrayDeque;
import java.util.ArrayList;
import java.util.List;

/**
 * Harita çizimi ve düzenleme. Parmakla boyanır (duvar, sil, oda zemini, kart yeri); yürüyerek çizimde
 * telefonun geçtiği kareler o odanın zemini olur. Canlı cihazlar tahmini odalarının ortasında görünür.
 */
final class MapView extends View {
    static final int T_NONE = 0, T_WALL = 1, T_ERASE = 2, T_FLOOR = 3, T_CARD = 4, T_PICK = 5;
    static final int[] ROOM_COLOR = {0xFF5A8CC8, 0xFFC89650, 0xFF78AA6E, 0xFFA078C8, 0xFF50AAAA, 0xFFC86E8C, 0xFF96966E};

    interface Listener {
        void onEdited();
        void onRoomTapped(int room);
        /** T_PICK: dokunulan nokta (kare biriminde) */
        void onPointPicked(float x, float y);
    }

    VaneMap map = new VaneMap();
    int tool = T_NONE, room = 1;
    Listener ls;
    List<Proto.Dev> devs = new ArrayList<>();
    boolean motion;  // nöbetçi hareket görüyor
    // mesafe halkası: seçili cihazın karttan tahmini uzaklığı (kare; 1 kare 50 cm), 0 yok
    float ringCells;
    String ringLabel = "";
    // yön çizgileri: {x, y, harita yönü derece} ve kesişim
    final List<float[]> bearings = new ArrayList<>();
    float[] cross;
    // ek düğümler: {x, y} ve adları; düğümlerle bulunan cihaz yerleri
    final List<float[]> nodePos = new ArrayList<>();
    final List<String> nodeNames = new ArrayList<>();
    final List<float[]> located = new ArrayList<>();
    final List<String> locatedNames = new ArrayList<>();
    // yürüyerek çizim
    boolean walking;
    float wx = -1, wy = -1, wHead;
    private final ArrayDeque<VaneMap> undo = new ArrayDeque<>();
    private final Paint p = new Paint(Paint.ANTI_ALIAS_FLAG);
    private final RectF r = new RectF();
    private float cs = 10, ox, oy;
    private boolean stroke;

    MapView(Context c) {
        super(c);
        setBackgroundColor(0xFF0A0D11);
    }

    @Override
    protected void onMeasure(int wm, int hm) {
        int w = MeasureSpec.getSize(wm);
        int h = w * VaneMap.H / VaneMap.W + 2;
        setMeasuredDimension(w, h);
    }

    void pushUndo() {
        undo.push(map.copy());
        while (undo.size() > 30) undo.removeLast();
    }

    boolean undo() {
        if (undo.isEmpty()) return false;
        VaneMap prev = undo.pop();
        prev.ver = map.ver;
        map = prev;
        invalidate();
        return true;
    }

    /** Yürürken: konumdaki ve çevresindeki kareler odanın zemini olur */
    void walkMark() {
        int cx = (int) Math.floor(wx), cy = (int) Math.floor(wy);
        for (int dy = -1; dy <= 1; dy++)
            for (int dx = -1; dx <= 1; dx++) {
                int x = cx + dx, y = cy + dy;
                if (!map.in(x, y)) continue;
                if (map.kind(x, y) == VaneMap.OUT || (dx == 0 && dy == 0)) map.set(x, y, VaneMap.FLOOR, room);
            }
        invalidate();
    }

    private void layout() {
        cs = Math.min((getWidth() - 2f) / VaneMap.W, (getHeight() - 2f) / VaneMap.H);
        ox = (getWidth() - cs * VaneMap.W) / 2f;
        oy = (getHeight() - cs * VaneMap.H) / 2f;
    }

    private static int mix(int a, int b, float t) {
        int ar = Color.red(a), ag = Color.green(a), ab = Color.blue(a);
        return Color.rgb((int) (ar + (Color.red(b) - ar) * t), (int) (ag + (Color.green(b) - ag) * t), (int) (ab + (Color.blue(b) - ab) * t));
    }

    @Override
    protected void onDraw(Canvas c) {
        layout();
        // ızgara
        p.setStyle(Paint.Style.STROKE);
        p.setStrokeWidth(1);
        p.setColor(0xFF161B21);
        for (int x = 0; x <= VaneMap.W; x++) c.drawLine(ox + x * cs, oy, ox + x * cs, oy + VaneMap.H * cs, p);
        for (int y = 0; y <= VaneMap.H; y++) c.drawLine(ox, oy + y * cs, ox + VaneMap.W * cs, oy + y * cs, p);
        p.setStyle(Paint.Style.FILL);
        for (int y = 0; y < VaneMap.H; y++)
            for (int x = 0; x < VaneMap.W; x++) {
                int k = map.kind(x, y);
                if (k == VaneMap.OUT) continue;
                int rm = map.room(x, y);
                p.setColor(k == VaneMap.WALL ? 0xFFB8C0C8 : rm > 0 ? mix(0xFF0A0D11, ROOM_COLOR[rm - 1], 0.45f) : 0xFF2A3038);
                r.set(ox + x * cs, oy + y * cs, ox + (x + 1) * cs, oy + (y + 1) * cs);
                c.drawRect(r, p);
            }
        // oda adları
        p.setTextAlign(Paint.Align.CENTER);
        p.setTextSize(cs * 1.1f);
        for (int rm = 1; rm <= VaneMap.ROOMS; rm++) {
            float[] ctr = map.roomCenter(rm);
            if (ctr == null) continue;
            p.setColor(Color.WHITE);
            c.drawText(map.roomName(rm), ox + ctr[0] * cs, oy + ctr[1] * cs - cs * 0.6f, p);
        }
        // kart
        if (map.cardX >= 0) {
            float cx = ox + (map.cardX + 0.5f) * cs, cy = oy + (map.cardY + 0.5f) * cs;
            p.setColor(0xFFC5C9CE);
            c.drawCircle(cx, cy, cs * 0.55f, p);
            p.setStyle(Paint.Style.STROKE);
            p.setStrokeWidth(cs * 0.18f);
            p.setColor(motion ? 0xFFD05550 : 0xFF7892A5);
            c.drawCircle(cx, cy, cs * 1.1f, p);
            p.setStyle(Paint.Style.FILL);
            p.setTextSize(cs * 0.9f);
            p.setColor(0xFFC5C9CE);
            c.drawText("DAXEN", cx, cy + cs * 2.1f, p);
        }
        // cihazlar: tahmini odasının ortasında
        int[] per = new int[VaneMap.ROOMS + 1];
        p.setTextSize(cs * 0.85f);
        for (Proto.Dev d : devs) {
            if (d.self() || d.away()) continue;
            int rm = Math.abs(d.room);
            if (rm == 0) continue;
            float[] ctr = map.roomCenter(rm);
            if (ctr == null) continue;
            int k = per[rm]++;
            float x = ox + (ctr[0] + (k % 3 - 1) * 2.2f) * cs, y = oy + (ctr[1] + 0.8f + (k / 3) * 1.8f) * cs;
            int col = Proto.KIND_COLOR[Math.min(d.kind, Proto.KIND_COLOR.length - 1)];
            p.setColor(col);
            if (d.room < 0) {
                p.setStyle(Paint.Style.STROKE);
                p.setStrokeWidth(cs * 0.15f);
            }
            c.drawCircle(x, y, cs * 0.45f, p);
            p.setStyle(Paint.Style.FILL);
            p.setColor(0xFFC5C9CE);
            String t = d.title.length() > 10 ? d.title.substring(0, 10) : d.title;
            c.drawText(t, x, y + cs * 1.2f, p);
        }
        // mesafe halkası (RSSI'den: gerçek uzaklık yarıdan iki katına dek şaşabilir, bant bunu gösterir)
        if (ringCells > 0 && map.cardX >= 0) {
            float cx = ox + (map.cardX + 0.5f) * cs, cy = oy + (map.cardY + 0.5f) * cs;
            p.setStyle(Paint.Style.STROKE);
            p.setStrokeWidth(ringCells * cs * 0.8f);
            p.setColor(0x33FFCE40);
            c.drawCircle(cx, cy, ringCells * cs, p);
            p.setStrokeWidth(cs * 0.15f);
            p.setColor(0xFFFFCE40);
            c.drawCircle(cx, cy, ringCells * cs, p);
            p.setStyle(Paint.Style.FILL);
            p.setTextSize(cs * 0.9f);
            c.drawText(ringLabel, cx, cy - ringCells * cs - cs * 0.4f, p);
        }
        // yön çizgileri ve kesişimleri
        p.setStrokeWidth(cs * 0.15f);
        for (float[] b : bearings) {
            float x = ox + b[0] * cs, y = oy + b[1] * cs;
            double a = Math.toRadians(b[2]);
            float L = (VaneMap.W + VaneMap.H) * cs;
            p.setColor(0xCC50AAAA);
            c.drawLine(x, y, x + (float) Math.sin(a) * L, y - (float) Math.cos(a) * L, p);
            p.setColor(0xFF50AAAA);
            c.drawCircle(x, y, cs * 0.45f, p);
        }
        if (cross != null) {
            float x = ox + cross[0] * cs, y = oy + cross[1] * cs;
            p.setColor(0xFFFFCE40);
            c.drawCircle(x, y, cs * 0.8f, p);
            p.setColor(0xFF0A0D11);
            c.drawCircle(x, y, cs * 0.35f, p);
        }
        // düğümler (kare) ve düğümlerle konumlanan cihazlar (elmas)
        p.setTextSize(cs * 0.8f);
        for (int i = 0; i < nodePos.size(); i++) {
            float[] n = nodePos.get(i);
            float x = ox + n[0] * cs, y = oy + n[1] * cs;
            p.setColor(0xFF7892A5);
            c.drawRect(x - cs * 0.45f, y - cs * 0.45f, x + cs * 0.45f, y + cs * 0.45f, p);
            p.setColor(0xFFC5C9CE);
            c.drawText(i < nodeNames.size() ? nodeNames.get(i) : "", x, y + cs * 1.3f, p);
        }
        for (int i = 0; i < located.size(); i++) {
            float[] d = located.get(i);
            float x = ox + d[0] * cs, y = oy + d[1] * cs;
            p.setColor(0xFFD278A0);
            c.save();
            c.rotate(45, x, y);
            c.drawRect(x - cs * 0.4f, y - cs * 0.4f, x + cs * 0.4f, y + cs * 0.4f, p);
            c.restore();
            p.setColor(0xFFC5C9CE);
            String t = i < locatedNames.size() ? locatedNames.get(i) : "";
            c.drawText(t.length() > 10 ? t.substring(0, 10) : t, x, y - cs * 0.8f, p);
        }
        // yürüyen kişi
        if (walking && wx >= 0) {
            float x = ox + wx * cs, y = oy + wy * cs;
            p.setColor(0xFFFFCE40);
            c.drawCircle(x, y, cs * 0.6f, p);
            p.setStrokeWidth(cs * 0.2f);
            p.setStyle(Paint.Style.STROKE);
            double a = Math.toRadians(wHead);
            c.drawLine(x, y, x + (float) Math.sin(a) * cs * 1.6f, y - (float) Math.cos(a) * cs * 1.6f, p);
            p.setStyle(Paint.Style.FILL);
        }
    }

    @Override
    public boolean onTouchEvent(MotionEvent e) {
        layout();
        int x = (int) Math.floor((e.getX() - ox) / cs), y = (int) Math.floor((e.getY() - oy) / cs);
        int a = e.getActionMasked();
        if (tool == T_NONE) {
            if (a == MotionEvent.ACTION_UP && ls != null) ls.onRoomTapped(map.room(x, y));
            return true;
        }
        if (tool == T_PICK) {
            if (a == MotionEvent.ACTION_UP && ls != null && map.in(x, y)) ls.onPointPicked(x + 0.5f, y + 0.5f);
            return true;
        }
        if (a == MotionEvent.ACTION_DOWN) {
            pushUndo();
            stroke = true;
            getParent().requestDisallowInterceptTouchEvent(true);
        }
        if (!stroke) return true;
        if (map.in(x, y)) {
            switch (tool) {
                case T_WALL:
                    map.set(x, y, VaneMap.WALL, 0);
                    break;
                case T_ERASE:
                    map.set(x, y, VaneMap.OUT, 0);
                    if (map.cardX == x && map.cardY == y) map.cardX = map.cardY = -1;
                    break;
                case T_FLOOR:
                    map.set(x, y, VaneMap.FLOOR, room);
                    break;
                case T_CARD:
                    map.cardX = x;
                    map.cardY = y;
                    if (map.kind(x, y) != VaneMap.FLOOR) map.set(x, y, VaneMap.FLOOR, map.room(x, y));
                    break;
                default:
                    break;
            }
            invalidate();
        }
        if (a == MotionEvent.ACTION_UP || a == MotionEvent.ACTION_CANCEL) {
            stroke = false;
            if (ls != null) ls.onEdited();
        }
        return true;
    }
}
