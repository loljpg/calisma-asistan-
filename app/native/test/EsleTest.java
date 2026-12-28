package com.loljpg.calismaasistani;

import java.util.ArrayList;
import java.util.List;
import java.util.Map;
import java.util.TreeMap;

/** node --test (tests/takvim.test.mjs) javac ile derleyip çalıştırır. */
public final class EsleTest {
    static int n = 0;

    static void bak(boolean k, String ne) {
        n++;
        if (!k) throw new AssertionError(ne);
    }

    static final class Sahte implements Esle.Takvim {
        final Map<Long, Esle.Etkinlik> e = new TreeMap<>();
        long no = 100;
        boolean yazilmaz = false;

        public Esle.Etkinlik bul(long id) {
            return e.get(id);
        }

        public long ekle(long t, String a) {
            if (yazilmaz) return -1;
            e.put(++no, new Esle.Etkinlik(t, a, false, false));
            return no;
        }

        public void sil(long id) {
            bak(e.remove(id) != null, "olmayan etkinlik silindi");
        }
    }

    static List<Esle.Plan> p(Object... x) {
        List<Esle.Plan> v = new ArrayList<>();
        for (int i = 0; i < x.length; i += 4) v.add(new Esle.Plan((Integer) x[i], (Long) x[i + 1], (String) x[i + 2], (Boolean) x[i + 3]));
        return v;
    }

    public static void main(String[] args) {
        long s = 1800000000000L, sa = 3600000L;
        Sahte t = new Sahte();
        t.e.put(1L, new Esle.Etkinlik(s + sa, "Telefonda açılan", false, false));
        List<Esle.Kayit> k = Esle.isle(p(3, s + 2 * sa, "Dişçi", false, 4, s - 1, "geçmiş", false), new ArrayList<>(), t, s);
        bak(k.size() == 1 && t.e.size() == 2 && k.get(0).k == 3 && t.e.get(101L).a.equals("Dişçi"), "ekleme");
        for (int i = 0; i < 3; i++) k = Esle.isle(p(3, s + 2 * sa, "Dişçi", false), k, t, s);
        bak(t.e.size() == 2, "aynı plan bir kez yazılır");
        k = Esle.isle(p(), k, t, s);
        bak(k.size() == 1 && t.e.size() == 2, "plan listeden düşünce takvime dokunulmaz");
        t.e.put(101L, new Esle.Etkinlik(s + 5 * sa, "Dişçi (geç)", false, false));
        k = Esle.isle(p(3, s + 5 * sa, "Dişçi (geç)", false), k, t, s);
        bak(t.e.size() == 2, "telefonda değişen, kart yeni haliyle gönderince ikinci kez yazılmaz");
        k = Esle.isle(p(9, s + 5 * sa, "Dişçi (geç)", true, 3, s + 9 * sa, "başka", true), k, t, s);
        bak(t.e.size() == 2 && k.size() == 1, "eşleşmeyen silme bir şey silmez");
        k = Esle.isle(p(3, s + 5 * sa, "Dişçi (geç)", true), k, t, s);
        bak(t.e.size() == 1 && t.e.containsKey(1L) && k.isEmpty(), "kartta silinen takvimden de silinir");
        k = Esle.isle(p(3, s + 5 * sa, "Dişçi (geç)", true), k, t, s);
        bak(t.e.size() == 1, "silme yinelenebilir");

        k = Esle.isle(p(5, s + 2 * sa, "Kargo", false), k, t, s);
        t.e.remove(102L);
        k = Esle.isle(p(5, s + 2 * sa, "Kargo", false), k, t, s);
        bak(t.e.size() == 1, "takvimden silinen yeniden yazılmaz");
        k = Esle.isle(p(5, s + 3 * sa, "Sinema", false), k, t, s);
        bak(t.e.size() == 2 && k.size() == 1 && k.get(0).a.equals("Sinema"), "sıfırlanan kartın aynı numarası yeni plandır");
        t.e.put(103L, new Esle.Etkinlik(s + 3 * sa, "Sinema", false, true));
        k = Esle.isle(p(5, s + 3 * sa, "Sinema", true), k, t, s);
        bak(t.e.size() == 2 && k.isEmpty(), "tekrarlı hale getirilen etkinlik silinmez");

        t.yazilmaz = true;
        k = Esle.isle(p(6, s + 3 * sa, "Yazılamayan", false), k, t, s);
        bak(k.isEmpty(), "yazılamayan sonra yeniden denenir");
        t.yazilmaz = false;
        k = Esle.isle(p(6, s + 3 * sa, "Yazılamayan", false), k, t, s);
        bak(k.size() == 1, "sonra yazılır");
        k = Esle.isle(p(6, s + 3 * sa, "Yazılamayan", true), k, t, s + 4 * sa);
        bak(k.isEmpty() && t.e.size() == 3, "vakti geçen etkinlik silinmez");
        k = Esle.isle(p(7, s + 3 * sa, "x", false), k, t, s);
        k = Esle.isle(p(), k, t, s + 40 * sa);
        bak(k.isEmpty(), "eski eşleme bırakılır");

        bak(Esle.kisalt(" a|b\n c\t ").equals("a/b  c"), "kisalt");
        bak(Esle.kisalt("ş".repeat(40)).equals("ş".repeat(30)) && Esle.kisalt("a" + "ş".repeat(40)).equals("a" + "ş".repeat(29)), "kisalt 60 bayt");
        bak(Esle.kisalt("😀".repeat(20)).equals("😀".repeat(15)) && Esle.kisalt(null).isEmpty(), "kisalt çift birim");
        System.out.println(n + " denetim geçti");
    }
}
