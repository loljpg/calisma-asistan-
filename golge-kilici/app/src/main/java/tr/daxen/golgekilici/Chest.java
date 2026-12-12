package tr.daxen.golgekilici;

import android.graphics.Bitmap;
import android.util.SparseArray;

/**
 * Güçlendirme sandığı: 28×24 piksel sanat (kapalı ve açık). Açık sandığın ağzındaki ışık güçlendirmenin
 * rengini alır. Nadirlik sandığın kendisinden okunur: demir kuşaklı sıradan, gümüş nadir, mor destansı,
 * altın efsanevi. Görseller bir kez üretilip saklanır; ekrana filtresiz (keskin piksel) büyütülerek basılır.
 */
final class Chest {
    static final int W = 28, H = 24;
    private static final String[] CLOSED = {
            ".....KKKKKKKKKKKKKKKKKK.....",
            "...KWWGgWWWWWWWWWWWWGgWWK...",
            "..KWWWGgWWWWWWWWWWWWGgWWWK..",
            ".KwwwwGgwwwwwwwwwwwwGgwwwwK.",
            ".KwwwwGgwwwwwwwwwwwwGgwwwwK.",
            "KwwwwwGgwwwwwwwwwwwwGgwwwwwK",
            "KwwwwwGgwwwwwwwwwwwwGgwwwwwK",
            "KdddddGgdddoooooodddGgdddddK",
            "KKKKKKKKKKKoGGggoKKKKKKKKKKK",
            "KggWWWGgWWWoGkkgoWWWGgWWWggK",
            "KgwwwwGgwwwoGkkgowwwGgwwwwgK",
            "KwwwwwGgwwwoGGggowwwGgwwwwwK",
            "KwwwwwGgwwwoooooowwwGgwwwwwK",
            "KdddddGgddddddddddddGgdddddK",
            "KWWWWWGgWWWWWWWWWWWWGgWWWWWK",
            "KwwwwwGgwwwwwwwwwwwwGgwwwwwK",
            "KwwwwwGgwwwwwwwwwwwwGgwwwwwK",
            "KwwwwwGgwwwwwwwwwwwwGgwwwwwK",
            "KdddddGgddddddddddddGgdddddK",
            "KWWWWWGgWWWWWWWWWWWWGgWWWWWK",
            "KgwwwwGgwwwwwwwwwwwwGgwwwwgK",
            "KggwwwGgwwwwwwwwwwwwGgwwwggK",
            "KooooooooooooooooooooooooooK",
            ".KKKKKKKKKKKKKKKKKKKKKKKKKK."
    };
    private static final String[] OPEN = {
            "...KKKKKKKKKKKKKKKKKKKKKK...",
            "..KnnnoonnnnnnnnnnnnoonnnK..",
            ".KddddooddddddddddddooddddK.",
            ".KnnnnoonnnnnnnnnnnnoonnnnK.",
            "KdddddooddddddgdddddoodddddK",
            "KnnnnnoonnGnngGnngnnoonnnnnK",
            "KKKKKKKKKGgKKGgKgGKKKKKKKKKK",
            "KlllllLLLLLLLLLLLLLLLLlllllK",
            "KlllLLLLLLLLLLLLLLLLLLLLlllK",
            "KggWWWGgWWWooooooWWWGgWWWggK",
            "KgwwwwGgwwwoGkkgowwwGgwwwwgK",
            "KwwwwwGgwwwoGGggowwwGgwwwwwK",
            "KwwwwwGgwwwoooooowwwGgwwwwwK",
            "KdddddGgddddddddddddGgdddddK",
            "KWWWWWGgWWWWWWWWWWWWGgWWWWWK",
            "KwwwwwGgwwwwwwwwwwwwGgwwwwwK",
            "KwwwwwGgwwwwwwwwwwwwGgwwwwwK",
            "KwwwwwGgwwwwwwwwwwwwGgwwwwwK",
            "KdddddGgddddddddddddGgdddddK",
            "KWWWWWGgWWWWWWWWWWWWGgWWWWWK",
            "KgwwwwGgwwwwwwwwwwwwGgwwwwgK",
            "KggwwwGgwwwwwwwwwwwwGgwwwggK",
            "KooooooooooooooooooooooooooK",
            ".KKKKKKKKKKKKKKKKKKKKKKKKKK."
    };
    private static final SparseArray<Bitmap> cache = new SparseArray<>();

    private Chest() {
    }

    private static int mix(int a, int b, float t) {
        int r = (int) (((a >> 16) & 255) * (1 - t) + ((b >> 16) & 255) * t);
        int g = (int) (((a >> 8) & 255) * (1 - t) + ((b >> 8) & 255) * t);
        int bl = (int) ((a & 255) * (1 - t) + (b & 255) * t);
        return 0xFF000000 | (r << 16) | (g << 8) | bl;
    }

    // nadirliğe göre kuşak (açık, koyu, kilit) ve tahta (açık, orta, koyu, iç)
    private static final int[][] BAND = {{0xFFA8AEB6, 0xFF6E747E, 0xFF4C5058}, {0xFFEEF4FF, 0xFFB4C0D0, 0xFF7C889A},
        {0xFFE8BCFF, 0xFFB474F2, 0xFF6C3C9C}, {0xFFFFE68A, 0xFFE8B840, 0xFF9A6A1C}};
    private static final int[][] WOOD = {{0xFF9A6838, 0xFF784A26, 0xFF52301A, 0xFF34200E},
        {0xFFB0703A, 0xFF8A5228, 0xFF5E3418, 0xFF3A2010}, {0xFF6E4A86, 0xFF54386A, 0xFF38244A, 0xFF241630},
        {0xFF8A3A2A, 0xFF6C2A1E, 0xFF481A12, 0xFF2E100A}};

    private static int color(char c, int glow, int rar) {
        int[] b = BAND[rar], wd = WOOD[rar];
        switch (c) {
            case 'K': return 0xFF2A160C;
            case 'W': return wd[0];
            case 'w': return wd[1];
            case 'd': return wd[2];
            case 'n': return wd[3];
            case 'G': return b[0];
            case 'g': return b[1];
            case 'o': return b[2];
            case 'k': return 0xFF1A0E08;
            case 'L': return mix(glow, 0xFFFFFFFF, 0.65f);
            case 'l': return mix(glow, 0xFFFFE68A, 0.35f);
            default: return 0;
        }
    }

    /** Sandık görseli; glow: açık sandığın içindeki ışığın rengi, rar: nadirlik (0-3) */
    static Bitmap get(boolean open, int glow, int rar) {
        rar = Math.max(0, Math.min(3, rar));
        int key = ((glow & 0xFFFFFF) * 4 + rar) * 2 + (open ? 1 : 0);
        Bitmap b = cache.get(key);
        if (b != null) return b;
        String[] rows = open ? OPEN : CLOSED;
        int[] px = new int[W * H];
        for (int y = 0; y < H; y++)
            for (int x = 0; x < W; x++) px[y * W + x] = color(rows[y].charAt(x), glow, rar);
        b = Bitmap.createBitmap(px, W, H, Bitmap.Config.ARGB_8888);
        cache.put(key, b);
        return b;
    }
}
