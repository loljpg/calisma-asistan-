#pragma once
// Futbol · takımlar ve kadrolar (2026-27 Süper Lig). Forma renkleri gerçek; takım ve oyuncu adları tanınacak
// kadar yakın ama değiştirilmiş (tam gerçek ad değil). Logo yok. SD'deki /daxen/futbol/kadro.txt varsa onun
// adları ve değerleri bunların yerine geçer (telefondan düzenlenir, sonraki tur).
// Kadrolar Aralık 2026 aramalarından ve 2025-26 kadrolarından (kaynaklar birbirini tutmuyordu: birden çok
// kaynakta geçen adlar alındı). Erzurum, Amed ve Çorum için güvenilir kadro bulunamadı: uydurma kadro.
#include <stdint.h>

enum FbPos : uint8_t { FP_GK, FP_DF, FP_MF, FP_FW };
enum FbPattern : uint8_t { FPT_SOLID, FPT_STRIPES, FPT_HALVES, FPT_SLEEVES, FPT_HOOPS };

struct FbPlayerDef {
  const char* name;
  uint8_t num, pos, skin, hair;   // ten 0 açık … 4 koyu; saç 0 siyah 1 kahve 2 sarı 3 kızıl 4 kel/çok kısa
  uint8_t pac, sho, pas, dri, def, phy;  // hız, şut, pas, top sürme, savunma, fizik (kaleci: def = kalecilik)
};

struct FbTeamDef {
  const char* name;   // değiştirilmiş ad
  const char* abbr;   // 3 harf (skor tabelası)
  uint8_t c1[3], c2[3];  // forma ana ve ikinci renk
  uint8_t pattern;
  uint8_t shorts[3], socks[3];
  uint8_t gk[3];      // kaleci forması
  uint8_t power;      // 50-90: uydurma kadroların değerleri buradan
  uint8_t formation;  // FbFormation
  const FbPlayerDef* squad;
  uint8_t squadN;     // 0: uydurma kadro (fbGenSquad)
};
#include "fb_squads.h"  // Başakşehir … Gaziantep (tools/fbsquads.txt)

// ---------------------------------------------------------------------------------------------------------
// Kadrolar: ilk 11 dizilişin sırasıyla (kaleci, sağ bek, stoperler, sol bek, orta, forvet), sonra yedekler
// ---------------------------------------------------------------------------------------------------------
static const FbPlayerDef FB_SQ_GS[] = {
    {"U. Çakar", 1, FP_GK, 1, 0, 50, 20, 60, 40, 84, 70},
    {"R. Sallay", 7, FP_DF, 0, 1, 82, 70, 76, 78, 72, 74},
    {"D. Sanches", 6, FP_DF, 4, 0, 74, 40, 64, 58, 83, 86},
    {"A. Bardakçe", 42, FP_DF, 1, 0, 62, 45, 70, 58, 80, 80},
    {"E. Elmalu", 17, FP_DF, 1, 0, 78, 50, 72, 70, 74, 72},
    {"L. Torreyra", 34, FP_MF, 2, 0, 66, 66, 84, 80, 80, 72},
    {"G. Sarah", 8, FP_MF, 2, 0, 72, 78, 86, 82, 64, 68},
    {"L. Sanè", 10, FP_MF, 4, 0, 90, 82, 82, 88, 36, 72},
    {"R. Leaó", 27, FP_MF, 3, 0, 93, 80, 76, 89, 30, 76},
    {"B. Yılmas", 53, FP_FW, 1, 0, 88, 76, 70, 80, 56, 82},
    {"V. Osimhem", 45, FP_FW, 4, 4, 88, 88, 64, 80, 40, 86},
    {"G. Güvenc", 19, FP_GK, 0, 1, 48, 20, 56, 36, 76, 70},
    {"L. Ugochuku", 18, FP_MF, 4, 0, 70, 58, 72, 70, 76, 80},
    {"A. Batrakof", 83, FP_MF, 0, 2, 76, 74, 80, 82, 48, 62},
    {"D. Güll", 21, FP_FW, 1, 0, 80, 74, 58, 72, 30, 74},
    {"R. Nhagaa", 74, FP_MF, 4, 0, 74, 60, 74, 76, 62, 66},
    {"Y. Akgünn", 11, FP_MF, 1, 0, 82, 72, 76, 80, 40, 62},
    {"W. Singó", 90, FP_DF, 4, 0, 82, 48, 68, 70, 76, 80},
};
static const FbPlayerDef FB_SQ_FB[] = {
    {"Ederzon", 31, FP_GK, 2, 4, 52, 20, 82, 50, 85, 76},
    {"N. Semedu", 27, FP_DF, 4, 0, 82, 54, 74, 76, 74, 74},
    {"M. Skriniyar", 37, FP_DF, 0, 0, 68, 46, 66, 60, 84, 86},
    {"Ç. Söyüncu", 4, FP_DF, 1, 0, 70, 44, 64, 58, 80, 82},
    {"A. Browne", 3, FP_DF, 0, 1, 80, 52, 70, 70, 72, 70},
    {"M. Guendozi", 6, FP_MF, 3, 0, 72, 70, 82, 78, 72, 80},
    {"İ. Yüksék", 5, FP_MF, 1, 0, 70, 62, 74, 70, 78, 78},
    {"M. Asencio", 10, FP_MF, 1, 0, 72, 84, 86, 84, 40, 64},
    {"M. Greenwod", 11, FP_MF, 3, 0, 84, 86, 78, 86, 34, 72},
    {"K. Aktürkolu", 9, FP_FW, 1, 0, 86, 80, 76, 84, 36, 64},
    {"R. Lukakú", 19, FP_FW, 4, 0, 78, 86, 70, 74, 36, 92},
    {"İ. Eğribayad", 1, FP_GK, 1, 0, 48, 20, 58, 36, 74, 72},
    {"N. Akè", 2, FP_DF, 4, 0, 70, 46, 72, 66, 80, 76},
    {"M. Müldur", 16, FP_DF, 1, 1, 76, 52, 70, 68, 74, 74},
    {"V. Muriki", 18, FP_FW, 0, 0, 70, 80, 64, 70, 40, 88},
    {"Ö. Kahvecí", 20, FP_MF, 1, 0, 74, 72, 78, 80, 44, 60},
    {"O. Aydınn", 70, FP_MF, 1, 0, 84, 70, 72, 78, 40, 62},
    {"J. Oosterwolt", 24, FP_DF, 0, 2, 76, 46, 66, 64, 78, 76},
};
static const FbPlayerDef FB_SQ_BJK[] = {
    {"A. Nübell", 22, FP_GK, 0, 2, 50, 20, 60, 40, 82, 76},
    {"G. Sazdagı", 2, FP_DF, 1, 0, 76, 48, 66, 64, 72, 72},
    {"F. Uduokay", 14, FP_DF, 4, 0, 70, 42, 60, 56, 80, 84},
    {"E. Topcu", 53, FP_DF, 1, 0, 70, 40, 62, 56, 76, 80},
    {"R. Yılmaş", 3, FP_DF, 1, 0, 80, 50, 70, 72, 70, 66},
    {"W. Ndidy", 4, FP_MF, 4, 0, 70, 62, 74, 70, 82, 84},
    {"S. Özcen", 6, FP_MF, 0, 2, 68, 66, 78, 72, 74, 76},
    {"O. Kökcü", 10, FP_MF, 1, 0, 70, 80, 86, 82, 58, 66},
    {"L. Trosard", 19, FP_MF, 2, 0, 82, 82, 80, 86, 40, 66},
    {"F. Miretty", 8, FP_MF, 1, 0, 74, 72, 80, 80, 56, 66},
    {"D. Vlahoviç", 9, FP_FW, 0, 0, 76, 86, 66, 74, 34, 88},
    {"D. Alemdár", 1, FP_GK, 1, 0, 48, 20, 56, 36, 74, 70},
    {"E. Yaşer", 30, FP_GK, 1, 0, 46, 20, 52, 34, 68, 66},
    {"C. Ündér", 17, FP_MF, 1, 0, 84, 78, 74, 80, 36, 60},
    {"S. Kılıçsoy", 90, FP_FW, 1, 0, 84, 76, 64, 78, 32, 70},
    {"J. Svenson", 5, FP_DF, 0, 2, 72, 46, 68, 62, 74, 74},
    {"M. Raşica", 7, FP_MF, 0, 0, 84, 74, 74, 80, 36, 62},
    {"T. Uçarr", 66, FP_DF, 1, 0, 70, 40, 60, 56, 72, 74},
};
static const FbPlayerDef FB_SQ_TS[] = {
    {"A. Onanna", 24, FP_GK, 4, 4, 50, 20, 70, 44, 82, 78},
    {"W. Pinha", 2, FP_DF, 4, 0, 82, 50, 66, 70, 72, 74},
    {"S. Saviç", 15, FP_DF, 0, 1, 60, 44, 66, 56, 82, 84},
    {"S. Akaydén", 5, FP_DF, 1, 0, 66, 42, 64, 56, 78, 80},
    {"M. Eskihellac", 3, FP_DF, 1, 0, 78, 50, 70, 70, 70, 68},
    {"O. Yokuslu", 6, FP_MF, 1, 0, 62, 64, 76, 68, 78, 82},
    {"B. Mendi", 26, FP_MF, 4, 0, 70, 60, 70, 68, 76, 82},
    {"E. Muçy", 10, FP_MF, 0, 0, 78, 78, 78, 80, 40, 64},
    {"O. Tufán", 8, FP_MF, 1, 0, 68, 76, 76, 74, 56, 74},
    {"Frankulino", 9, FP_FW, 4, 0, 86, 76, 60, 76, 30, 74},
    {"P. Onuachü", 30, FP_FW, 4, 0, 60, 82, 58, 62, 36, 92},
    {"A. Yıldırın", 1, FP_GK, 1, 0, 48, 20, 54, 34, 72, 68},
    {"A. Batagof", 44, FP_DF, 0, 1, 64, 40, 60, 54, 74, 80},
    {"E. Ozdemír", 7, FP_MF, 1, 0, 74, 66, 72, 74, 54, 66},
    {"U. Bozok", 99, FP_FW, 1, 0, 76, 72, 58, 70, 30, 70},
    {"M. Zubkof", 11, FP_MF, 0, 1, 80, 72, 74, 78, 40, 62},
    {"C. Augustó", 20, FP_MF, 2, 0, 72, 70, 74, 76, 50, 66},
    {"B. Buşuari", 17, FP_MF, 4, 0, 74, 66, 74, 74, 56, 66},
};

#define FB_RGB(r, g, b) {r, g, b}
static const FbTeamDef FB_TEAMS[] = {
    {"Galatasarey", "GSR", FB_RGB(170, 18, 40), FB_RGB(253, 185, 19), FPT_HALVES, FB_RGB(170, 18, 40), FB_RGB(170, 18, 40),
     FB_RGB(40, 170, 90), 86, 1, FB_SQ_GS, sizeof FB_SQ_GS / sizeof FB_SQ_GS[0]},
    {"Fenerbahçi", "FNB", FB_RGB(255, 214, 0), FB_RGB(10, 30, 92), FPT_STRIPES, FB_RGB(10, 30, 92), FB_RGB(255, 214, 0),
     FB_RGB(220, 60, 140), 85, 1, FB_SQ_FB, sizeof FB_SQ_FB / sizeof FB_SQ_FB[0]},
    {"Beşikdaş", "BJD", FB_RGB(240, 240, 240), FB_RGB(20, 20, 20), FPT_SOLID, FB_RGB(20, 20, 20), FB_RGB(240, 240, 240),
     FB_RGB(250, 150, 30), 82, 0, FB_SQ_BJK, sizeof FB_SQ_BJK / sizeof FB_SQ_BJK[0]},
    {"Trabzonspur", "TRS", FB_RGB(128, 18, 40), FB_RGB(60, 150, 220), FPT_STRIPES, FB_RGB(128, 18, 40), FB_RGB(128, 18, 40),
     FB_RGB(230, 230, 60), 80, 1, FB_SQ_TS, sizeof FB_SQ_TS / sizeof FB_SQ_TS[0]},
    {"Başakşehır", "BŞK", FB_RGB(244, 100, 36), FB_RGB(20, 34, 80), FPT_SLEEVES, FB_RGB(20, 34, 80), FB_RGB(244, 100, 36),
     FB_RGB(60, 200, 120), 74, 0, FB_SQ_BSK, sizeof FB_SQ_BSK / sizeof FB_SQ_BSK[0]},
    {"Samsunsport", "SAM", FB_RGB(214, 20, 36), FB_RGB(250, 250, 250), FPT_SOLID, FB_RGB(250, 250, 250), FB_RGB(214, 20, 36),
     FB_RGB(30, 30, 30), 74, 0, FB_SQ_SAM, sizeof FB_SQ_SAM / sizeof FB_SQ_SAM[0]},
    {"Göztepé", "GÖZ", FB_RGB(250, 210, 0), FB_RGB(206, 20, 30), FPT_HALVES, FB_RGB(206, 20, 30), FB_RGB(250, 210, 0),
     FB_RGB(40, 40, 160), 70, 0, FB_SQ_GOZ, sizeof FB_SQ_GOZ / sizeof FB_SQ_GOZ[0]},
    {"Kocaelispur", "KOC", FB_RGB(20, 130, 60), FB_RGB(20, 20, 20), FPT_STRIPES, FB_RGB(20, 20, 20), FB_RGB(20, 130, 60),
     FB_RGB(230, 120, 20), 66, 0, FB_SQ_KOC, sizeof FB_SQ_KOC / sizeof FB_SQ_KOC[0]},
    {"Gençlerbirligi", "GNÇ", FB_RGB(200, 16, 32), FB_RGB(16, 16, 16), FPT_HALVES, FB_RGB(16, 16, 16), FB_RGB(200, 16, 32),
     FB_RGB(240, 200, 30), 66, 0, FB_SQ_GNC, sizeof FB_SQ_GNC / sizeof FB_SQ_GNC[0]},
    {"Eyüpspur", "EYP", FB_RGB(104, 40, 136), FB_RGB(250, 214, 40), FPT_SOLID, FB_RGB(104, 40, 136), FB_RGB(104, 40, 136),
     FB_RGB(40, 200, 200), 70, 0, FB_SQ_EYP, sizeof FB_SQ_EYP / sizeof FB_SQ_EYP[0]},
    {"Kasımpasa", "KSP", FB_RGB(16, 34, 84), FB_RGB(250, 250, 250), FPT_SLEEVES, FB_RGB(16, 34, 84), FB_RGB(16, 34, 84),
     FB_RGB(230, 210, 40), 68, 0, FB_SQ_KSP, sizeof FB_SQ_KSP / sizeof FB_SQ_KSP[0]},
    {"Konyaspur", "KON", FB_RGB(16, 120, 56), FB_RGB(250, 250, 250), FPT_HOOPS, FB_RGB(250, 250, 250), FB_RGB(16, 120, 56),
     FB_RGB(40, 40, 40), 68, 0, FB_SQ_KON, sizeof FB_SQ_KON / sizeof FB_SQ_KON[0]},
    {"Alanyaspur", "ALN", FB_RGB(248, 128, 20), FB_RGB(20, 120, 60), FPT_SLEEVES, FB_RGB(20, 120, 60), FB_RGB(248, 128, 20),
     FB_RGB(40, 40, 160), 67, 0, FB_SQ_ALN, sizeof FB_SQ_ALN / sizeof FB_SQ_ALN[0]},
    {"Rizespur", "RİZ", FB_RGB(20, 130, 70), FB_RGB(40, 100, 200), FPT_STRIPES, FB_RGB(40, 100, 200), FB_RGB(20, 130, 70),
     FB_RGB(230, 120, 20), 66, 0, FB_SQ_RIZ, sizeof FB_SQ_RIZ / sizeof FB_SQ_RIZ[0]},
    {"Gaziantap", "GFK", FB_RGB(210, 20, 30), FB_RGB(20, 20, 20), FPT_STRIPES, FB_RGB(20, 20, 20), FB_RGB(210, 20, 30),
     FB_RGB(60, 180, 220), 66, 0, FB_SQ_GFK, sizeof FB_SQ_GFK / sizeof FB_SQ_GFK[0]},
    {"Erzurumspur", "ERZ", FB_RGB(30, 100, 200), FB_RGB(250, 250, 250), FPT_SOLID, FB_RGB(250, 250, 250), FB_RGB(30, 100, 200),
     FB_RGB(240, 120, 20), 63, 0, nullptr, 0},
    {"Amedspur", "AMD", FB_RGB(204, 20, 30), FB_RGB(20, 140, 60), FPT_HALVES, FB_RGB(20, 140, 60), FB_RGB(204, 20, 30),
     FB_RGB(240, 210, 30), 62, 0, nullptr, 0},
    {"Çorum FC", "ÇRM", FB_RGB(200, 16, 30), FB_RGB(250, 250, 250), FPT_HOOPS, FB_RGB(20, 20, 20), FB_RGB(200, 16, 30),
     FB_RGB(60, 200, 90), 62, 0, nullptr, 0},
};
static const int FB_TEAM_N = sizeof FB_TEAMS / sizeof FB_TEAMS[0];

// Uydurma kadrolar için adlar (gerçek kişi değil)
static const char* const FB_GEN_FIRST[] = {"A.", "B.", "C.", "E.", "F.", "H.", "İ.", "K.", "M.", "O.", "S.", "T.", "U.", "Y."};
static const char* const FB_GEN_LAST[] = {"Kaya",   "Demirel", "Akın",   "Tunalı", "Sarp",   "Erdem",  "Kandemir", "Yalın",
                                          "Coşar",  "Bilgen",  "Tekin",  "Uslu",   "Aydos",  "Ergün",  "Karlı",    "Soylu",
                                          "Oral",   "Tezcan",  "Dumlu",  "Gürsel", "Mertoğ", "Baysal", "Akbulut",  "Ilgaz",
                                          "Nkemba", "Dossou",  "Ferro",  "Varga",  "Lindh",  "Moreau", "Costa",    "Pavlov"};
