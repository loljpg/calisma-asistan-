package tr.daxen.golgekilici;

/** CYD ile ortak sayılar. Kaynağı: firmware/src/apps/games/kilic/kl_proto.h (ikisi birlikte değişir). */
final class Proto {
    private Proto() {}

    static final int PORT = 47800;
    static final int VER = 2;  // 2: 8 yön + daire, 12 adımlı kalibrasyon ("ortaya getir" adımıyla)
    static final int OLD_VER = 1;  // eski CYD yazılımını tanımak için bağlanana dek bu sürümle de merhaba

    // Evreler
    static final int P_MENU = 0, P_CAL = 1, P_READY = 2, P_PLAY = 3, P_CARDS = 4, P_PAUSE = 5, P_OVER = 6, P_TEST = 7;
    // Kesme yönleri: 0 sağ, 1 sol, 2 yukarı, 3 aşağı, 4 sağ üst, 5 sol üst, 6 sağ alt, 7 sol alt, 8 saat yönü, 9 ters
    static final int D_CW = 8, D_CCW = 9;
    // Kalibrasyon adımları: savurma adımında yön = adım - 2
    static final int C_READY = 0, C_SHIELD = 1, C_RIGHT = 2, C_DL = 9, C_CW = 10, C_CCW = 11, C_DONE = 12;
    // Bayraklar
    static final int F_SHIELD = 1, F_SOUL = 2, F_FLAME = 4, F_TIME = 8, F_BLOOD = 16, F_POTION = 32, F_BOSS = 64,
            F_CALRET = 128;  // kalibrasyon: ortaya getir ve bekle
    // Olaylar
    static final int E_CUT = 1, E_KILL = 2, E_SHIELD_BREAK = 3, E_MISS = 4, E_HURT = 5, E_BLOCK = 6, E_COMBO = 7,
            E_WAVE = 8, E_BOSS = 9, E_BOSS_WARN = 10, E_BOSS_STEP = 11, E_BOSS_DOWN = 12, E_CARDS = 13, E_PICK = 14,
            E_OVER = 15, E_CAL_OK = 16, E_CAL_RETRY = 17, E_GOBLIN_FLIP = 18, E_SHIELD_UP = 19, E_WHIRL = 20,
            E_STOMP = 21, E_BOSS_HIT = 22, E_INRANGE = 23;
    // Düşmanlar
    static final int N_SKEL = 0, N_GOBLIN = 1, N_ORC = 2, N_BAT = 3, N_KNIGHT = 4;

    // Kartlar (CYD'deki sırayla)
    static final String[] CARD_NAME = {"Alevli kılıç", "Can iksiri", "Zaman büyüsü", "Ruh kalkanı", "Kan bağı"};
    static final String[] CARD_PLUS = {
        "Bir kesme yan yana iki düşmanı vurur",
        "Bir kalp geri gelir",
        "Düşmanlar bir dalga boyunca yavaşlar",
        "Sıradaki hasarı kendiliğinden engeller",
        "Iskalayınca kombo sıfırlanmaz, bir kademe düşer"};
    static final String[] CARD_MINUS = {
        "Kalkan daha kısa sürer",
        "Bu dalganın kombo puanı yok",
        "O dalgada skor yarı yarıya",
        "Sonraki dalgada bir düşman fazla gelir",
        "En yüksek çarpan x3'te kalır"};
    static final int[] CARD_COLOR = {0xFFFF8C28, 0xFFC878DC, 0xFF96C8FF, 0xFF96F0FF, 0xFFEB463C};

    private static final String[] CAL_TITLE = {"Hazır duruş", "Kalkan duruşu", "Sağa savur", "Sola savur", "Yukarı savur",
        "Aşağı savur", "Sağ yukarı savur", "Sol yukarı savur", "Sağ aşağı savur", "Sol aşağı savur", "Saat yönünde daire",
        "Ters yönde daire"};

    static String calTitle(int s) {
        return s >= 0 && s < C_DONE ? CAL_TITLE[s] : "Hazır!";
    }

    static String calHelp(int s) {
        switch (s) {
            case C_READY: return "Telefonu kılıç gibi tut, ucunu CYD'ye doğrult. Kıpırdatmadan bekle.";
            case C_SHIELD: return "Telefonu dik kaldır (kalkan) ve kıpırdatmadan bekle.";
            case C_CW: return "Kılıcın ucuyla havada saat yönünde büyükçe bir daire çiz.";
            case C_CCW: return "Şimdi saat yönünün tersine bir daire çiz.";
            case C_DONE: return "Kesmelerin öğrenildi.";
            default: return "O yöne bir kez güçlüce savur.";
        }
    }
}
