package tr.daxen.golgekilici;

/** CYD ile ortak sayılar. Kaynağı: firmware/src/apps/games/kilic/kl_proto.h (ikisi birlikte değişir). */
final class Proto {
    private Proto() {}

    static final int PORT = 47800;
    static final int VER = 3;  // 3: zorluk, altın, demirci, bölgeler, büyüler (2: 8 yön + daire)
    static final int OLD_VER = 2;  // eski CYD yazılımını tanımak için bağlanana dek bu sürümle de merhaba

    // Evreler
    static final int P_MENU = 0, P_CAL = 1, P_READY = 2, P_PLAY = 3, P_CARDS = 4, P_PAUSE = 5, P_OVER = 6, P_TEST = 7,
            P_SHOP = 8;
    // Kesme yönleri: 0 sağ, 1 sol, 2 yukarı, 3 aşağı, 4 sağ üst, 5 sol üst, 6 sağ alt, 7 sol alt, 8 saat yönü, 9 ters
    static final int D_CW = 8, D_CCW = 9;
    // Kalibrasyon adımları: savurma adımında yön = adım - 2. Savurma adımları iki kez (T_CALREP: 0 ilk, 1 ikinci)
    static final int C_READY = 0, C_SHIELD = 1, C_RIGHT = 2, C_DL = 9, C_CW = 10, C_CCW = 11, C_DONE = 12;
    // Bayraklar (u16)
    static final int F_SHIELD = 1, F_SOUL = 2, F_FLAME = 4, F_TIME = 8, F_BLOOD = 16, F_POTION = 32, F_BOSS = 64,
            F_CALRET = 128,  // kalibrasyon: ortaya getir ve bekle
            F_HASTE = 256, F_HOLY = 512, F_SHADOW = 1024;
    // 'T' paketinde alanların yeri (kl_proto.h KLT_*)
    static final int T_PHASE = 4, T_HEARTS = 5, T_MAXH = 6, T_SCORE = 7, T_MULT = 11, T_WAVE = 12, T_CAL = 14,
            T_CALREP = 15, T_FLAGS = 16, T_TIME = 18, T_OFFER = 22, T_CARDS = 23, T_GOLD = 26, T_SOULS = 28,
            T_DIFF = 29, T_REGION = 30, T_SHOP = 31, T_RING = 38, T_SLAM = 39, T_EVN = 40, T_EV0 = 41;
    // Olaylar
    static final int E_CUT = 1, E_KILL = 2, E_SHIELD_BREAK = 3, E_MISS = 4, E_HURT = 5, E_BLOCK = 6, E_COMBO = 7,
            E_WAVE = 8, E_BOSS = 9, E_BOSS_WARN = 10, E_BOSS_STEP = 11, E_BOSS_DOWN = 12, E_CARDS = 13, E_PICK = 14,
            E_OVER = 15, E_CAL_OK = 16, E_CAL_RETRY = 17, E_GOBLIN_FLIP = 18, E_SHIELD_UP = 19, E_WHIRL = 20,
            E_STOMP = 21, E_BOSS_HIT = 22, E_INRANGE = 23, E_GOLD = 24, E_SOULSTONE = 25, E_RING = 26, E_SLAM = 27,
            E_PARRY = 28, E_SHOOT = 29, E_SHOP = 30, E_BUY = 31, E_REGION = 32, E_ELITE = 33, E_ARMOR_HIT = 34,
            E_FREEZE = 35, E_CHAIN = 36, E_SPELL_READY = 37;
    // Düşmanlar
    static final int N_SKEL = 0, N_GOBLIN = 1, N_ORC = 2, N_BAT = 3, N_KNIGHT = 4, N_GUARD = 5, N_ARCHER = 6, N_BOLT = 7;

    static final String[] DIFF_NAME = {"Kolay", "Normal", "Kâbus"};
    static final String[] REGION_NAME = {"Meşaleli Zindan", "Lanetli Orman", "Buz Mağarası", "Volkan"};
    static final String[] KNIGHT_NAME = {"Kara Şövalye", "Orman Bekçisi", "Buz Devi", "Kor Lordu"};
    static final int[] REGION_COLOR = {0xFFFF9A3C, 0xFF7CD26E, 0xFF8CD2FF, 0xFFFF5A28};

    // Kartlar (CYD'deki sırayla)
    static final int K_N = 11;
    static final String[] CARD_NAME = {"Alevli kılıç", "Can iksiri", "Zaman büyüsü", "Ruh kalkanı", "Kan bağı",
        "Altın kesesi", "Ruh taşı", "Ejder yüreği", "Çeviklik", "Kutsal kılıç", "Gölge adımı"};
    static final String[] CARD_PLUS = {
        "Bir kesme yan yana iki düşmanı vurur",
        "Bir kalp geri gelir",
        "Düşmanlar bu dalga yavaşlar",
        "Sıradaki hasarı kendiliğinden engeller",
        "Iska komboyu sıfırlamaz, bir kademe düşürür",
        "Altın kazanırsın",
        "Demircide kılıç yolu için",
        "Bir kalp yeri daha, kalpler dolar",
        "Büyüler hemen hazır, bekleme yarıya iner",
        "Skor iki kat, kesme yanındakini de vurur",
        "Iska komboyu hiç bozmaz"};
    static final String[] CARD_MINUS = {
        "Kalkan daha kısa sürer",
        "Bu dalga kombo puanı yok",
        "Bu dalga skor yarı yarıya",
        "Sonraki dalgada bir düşman fazla",
        "En yüksek çarpan x3'te kalır",
        "Bedeli yok",
        "Bedeli yok",
        "Bedeli yok",
        "Kalkan daha kısa sürer",
        "Bedeli yok",
        "En yüksek çarpan x3'te kalır"};
    static final int[] CARD_COLOR = {0xFFFF8C28, 0xFFC878DC, 0xFF96C8FF, 0xFF96F0FF, 0xFFEB463C, 0xFFFFD24A,
        0xFFB48CFF, 0xFFFF5050, 0xFF78F0A0, 0xFFFFF0B4, 0xFF8070C0};
    // Nadirlik: 0 sıradan, 1 nadir, 2 destansı, 3 efsanevi
    static final int[] CARD_RAR = {1, 0, 1, 2, 0, 0, 1, 3, 2, 3, 2};
    static final String[] RAR_NAME = {"sıradan", "nadir", "destansı", "efsanevi"};
    static final int[] RAR_COLOR = {0xFFAA825A, 0xFFBEC8D7, 0xFFBE6EFF, 0xFFFFC83C};

    // Demirci (kl_game.h KL_SHOP_GOLD/SOUL): zırh, üç kılıç yolu (biri seçilince ötekiler kapanır), iki büyü, iksir
    static final int SH_ARMOR = 0, SH_FIRE = 1, SH_ICE = 2, SH_BOLT = 3, SH_RING = 4, SH_SLAM = 5, SH_POTION = 6, SH_N = 7;
    static final int MAX_HEART = 6;
    static final String[] SHOP_NAME = {"Zırh", "Alev yolu", "Buz yolu", "Şimşek yolu", "Alev halkası", "Yer sarsıntısı",
        "İksir"};
    static final String[] SHOP_DESC = {"+1 kalp yeri", "Kesme yanındakileri yakar", "Yakındakiler donar",
        "Şimşek başka düşmana sıçrar", "Daire çiz: çevreyi yakar", "İki kez aşağı: geri savurur", "Bir kalp"};
    static final int[][] SHOP_GOLD = {{60, 110, 170}, {80, 140, 220}, {80, 140, 220}, {80, 140, 220}, {0, 70, 130},
        {50, 90, 150}, {35, 35, 35}};
    static final int[][] SHOP_SOUL = {{0, 0, 0}, {1, 2, 3}, {1, 2, 3}, {1, 2, 3}, {0, 1, 1}, {0, 1, 1}, {0, 0, 0}};

    private static final String[] CAL_TITLE = {"Hazır duruş", "Kalkan duruşu", "Sağa savur", "Sola savur", "Yukarı savur",
        "Aşağı savur", "Sağ yukarı savur", "Sol yukarı savur", "Sağ aşağı savur", "Sol aşağı savur", "Saat yönünde daire",
        "Ters yönde daire"};

    static String calTitle(int s) {
        return s >= 0 && s < C_DONE ? CAL_TITLE[s] : "Hazır!";
    }

    static String calHelp(int s, int rep) {
        switch (s) {
            case C_READY: return "Telefonu kılıç gibi tut, ucunu CYD'ye doğrult. Kıpırdatmadan bekle.";
            case C_SHIELD: return "Telefonu dik kaldır (kalkan) ve kıpırdatmadan bekle.";
            case C_CW: return "Kılıcın ucuyla havada saat yönünde büyükçe bir daire çiz.";
            case C_CCW: return "Şimdi saat yönünün tersine bir daire çiz.";
            case C_DONE: return "Kesmelerin öğrenildi.";
            default: return rep > 0 ? "Bir kez daha, aynı yöne: iki savurmanın ortası öğrenilir." : "O yöne bir kez güçlüce savur.";
        }
    }
}
