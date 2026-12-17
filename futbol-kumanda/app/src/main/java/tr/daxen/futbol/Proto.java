package tr.daxen.futbol;

/** CYD ile aynı sayılar: firmware/src/apps/games/futbol/fb_proto.h */
final class Proto {
    static final int PORT = 47810;
    static final int VER = 1;
    // tuşlar (FB_B_*)
    static final int B_PASS = 1, B_SHOT = 2, B_THRU = 4, B_LOB = 8, B_RUN = 16, B_SWITCH = 32, B_SLIDE = 64, B_PAUSE = 128;
    // ekran
    static final int S_MENU = 0, S_MATCH = 1, S_PAUSE = 2, S_HALF = 3, S_END = 4, S_SQUAD = 5;
    // titreşim
    static final int V_NONE = 0, V_KICK = 1, V_TACKLE = 2, V_POST = 3, V_GOAL_US = 4, V_GOAL_THEM = 5, V_WHISTLE = 6, V_SAVE = 7;
    // mevki ('G' paketinde)
    static final String[] POS = {"K", "D", "O", "F"};
    // 'T' paketinde yerler
    static final int T_SLOT = 4, T_SCREEN = 5, T_SIDE = 6, T_SA = 7, T_SB = 8, T_MIN = 9, T_BALL = 10, T_EVSEQ = 11, T_EV = 12,
            T_COL = 13, T_OPP = 16, T_ABA = 19, T_ABB = 22, T_NUM = 25, T_PLAY = 26, T_HYPE = 27, T_ATK = 28,
            T_LEN = 26;  // en kısa kabul edilen (eski yazılım); T_PLAY, T_HYPE, T_ATK yenilerde
    // ses olayları ('S' paketi: tür, değer, biz mi)
    static final int SN_KICK = 1, SN_POST = 2, SN_SAVE = 3, SN_GOAL = 4, SN_WHISTLE = 5, SN_WHISTLE_LONG = 6, SN_TACKLE = 7,
            SN_MISS = 8, SN_CARD = 9, SN_NET = 10, SN_BLOCK = 11;

    private Proto() {}
}
