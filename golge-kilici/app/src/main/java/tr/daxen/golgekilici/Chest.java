package tr.daxen.golgekilici;

import android.graphics.Bitmap;
import android.util.SparseArray;

/**
 * Güçlendirme sandığı: 28×24 piksel sanat (kapalı ve açık). Açık sandığın ağzındaki ışık güçlendirmenin
 * rengini alır. Görseller bir kez üretilip saklanır; ekrana filtresiz (keskin piksel) büyütülerek basılır.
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

    private static int color(char c, int glow) {
        switch (c) {
            case 'K': return 0xFF2A160C;
            case 'W': return 0xFFB0703A;
            case 'w': return 0xFF8A5228;
            case 'd': return 0xFF5E3418;
            case 'n': return 0xFF3A2010;
            case 'G': return 0xFFFFE68A;
            case 'g': return 0xFFE8B840;
            case 'o': return 0xFF9A6A1C;
            case 'k': return 0xFF1A0E08;
            case 'L': return mix(glow, 0xFFFFFFFF, 0.65f);
            case 'l': return mix(glow, 0xFFFFE68A, 0.35f);
            default: return 0;
        }
    }

    /** Sandık görseli; glow: açık sandığın içindeki ışığın rengi */
    static Bitmap get(boolean open, int glow) {
        int key = (glow & 0xFFFFFF) * 2 + (open ? 1 : 0);
        Bitmap b = cache.get(key);
        if (b != null) return b;
        String[] rows = open ? OPEN : CLOSED;
        int[] px = new int[W * H];
        for (int y = 0; y < H; y++)
            for (int x = 0; x < W; x++) px[y * W + x] = color(rows[y].charAt(x), glow);
        b = Bitmap.createBitmap(px, W, H, Bitmap.Config.ARGB_8888);
        cache.put(key, b);
        return b;
    }
}
