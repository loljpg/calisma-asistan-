#pragma once
// PFE 13 · kalıcı kayıtlar: menü ayarları, takım başına kadro (oyuncu sayısına göre) ve telefondan
// değiştirilen adlar. Donanımdan bağımsız: kayıt ve okuma iki geri çağırma ile (futbol_main.cpp NVS'ye,
// bilgisayar testi belleğe bağlar). Bağlı değilse kayıt tutulmaz, oyun yine çalışır.
#include <stddef.h>
#include "fb_core.h"

static bool (*fbStoreSave)(const char* key, const void* d, size_t n) = nullptr;
static size_t (*fbStoreLoad)(const char* key, void* d, size_t n) = nullptr;

// --- adlar: seyrek liste (en çok FB_NAME_MAX değişiklik) ---
static const int FB_NAME_MAX = 96, FB_NAME_LEN = 20;  // ad en çok 19 bayt (UTF-8)
struct FbNameOv {
  uint8_t team, idx;  // idx 255: takım adı
  char s[FB_NAME_LEN];
};
static FbNameOv fbNames[FB_NAME_MAX];
static int fbNameN = 0;

static const char* fbNameLookup(int team, int idx) {
  for (int i = 0; i < fbNameN; i++)
    if (fbNames[i].team == team && fbNames[i].idx == idx) return fbNames[i].s;
  return nullptr;
}

// Geçerli ad: boş değil, en çok 19 bayt, düzgün UTF-8, denetim karakteri yok. Baş/son boşluk atılır.
static bool fbNameClean(const char* in, size_t n, char* out) {
  while (n && (*in == ' ')) in++, n--;
  while (n && in[n - 1] == ' ') n--;
  if (n == 0 || n >= FB_NAME_LEN) return false;
  for (size_t i = 0; i < n;) {
    uint8_t c = (uint8_t)in[i];
    int k = c < 0x80 ? 1 : (c & 0xE0) == 0xC0 ? 2 : (c & 0xF0) == 0xE0 ? 3 : 0;
    if (!k || i + k > n || (k == 1 && c < 0x20) || c == 0x7F) return false;
    for (int j = 1; j < k; j++)
      if (((uint8_t)in[i + j] & 0xC0) != 0x80) return false;
    i += k;
  }
  memcpy(out, in, n);
  out[n] = 0;
  return true;
}

static void fbNamesSave() {
  if (fbStoreSave) fbStoreSave("nm", fbNames, sizeof(FbNameOv) * fbNameN);
}
// Ad değiştir (s boş: varsayılana dön). Dönüş: kabul edildi mi
static bool fbNameSet(int team, int idx, const char* s, size_t n) {
  if (team < 0 || team >= FB_TEAM_N || (idx != 255 && (idx < 0 || idx >= FB_SQ))) return false;
  int at = -1;
  for (int i = 0; i < fbNameN; i++)
    if (fbNames[i].team == team && fbNames[i].idx == idx) at = i;
  char clean[FB_NAME_LEN];
  if (n == 0) {  // sıfırla
    if (at >= 0) fbNames[at] = fbNames[--fbNameN];
    fbNamesSave();
    return true;
  }
  if (!fbNameClean(s, n, clean)) return false;
  if (at < 0) {
    if (fbNameN >= FB_NAME_MAX) return false;
    at = fbNameN++;
  }
  fbNames[at].team = (uint8_t)team, fbNames[at].idx = (uint8_t)idx;
  memcpy(fbNames[at].s, clean, FB_NAME_LEN);
  fbNamesSave();
  return true;
}

// --- kadrolar: takım × oyuncu sayısı (5, 7, 11) ---
static FbLineup fbLu[FB_TEAM_N][3];
static uint8_t fbLuLoaded[FB_TEAM_N];  // bit: kayıttan okundu ya da kuruldu
static inline int fbSizeIdx(int n) { return n <= 5 ? 0 : n <= 7 ? 1 : 2; }
static inline int fbSizeOf(int k) { return k == 0 ? 5 : k == 1 ? 7 : 11; }

static FbLineup& fbLineupFor(int team, int n) {
  int k = fbSizeIdx(n);
  FbLineup& lu = fbLu[team][k];
  if (!(fbLuLoaded[team] >> k & 1)) {
    fbLuLoaded[team] |= (uint8_t)(1 << k);
    char key[8];
    snprintf(key, sizeof key, "l%d_%d", team, k);
    bool ok = fbStoreLoad && fbStoreLoad(key, &lu, sizeof lu) == sizeof lu && fbLineupValid(lu, fbSizeOf(k));
    if (!ok) fbDefaultLineup(lu, team, fbSizeOf(k));
  }
  return lu;
}
static void fbLineupSave(int team, int n) {
  char key[8];
  snprintf(key, sizeof key, "l%d_%d", team, fbSizeIdx(n));
  if (fbStoreSave) fbStoreSave(key, &fbLu[team][fbSizeIdx(n)], sizeof(FbLineup));
}
static void fbLineupReset(int team, int n) {
  fbDefaultLineup(fbLu[team][fbSizeIdx(n)], team, n);
  fbLuLoaded[team] |= (uint8_t)(1 << fbSizeIdx(n));
  fbLineupSave(team, n);
}

// --- ayarlar ---
struct FbSettings {
  uint8_t ver = 1;
  uint8_t team[2] = {0, 1};
  uint8_t minIdx = 1, diff = 1, mode = 0, size = 0, zoom = 0;  // size: 0 → 5'e 5, 1 → 7'ye 7, 2 → 11'e 11
  uint8_t tone = 0;  // 0 Doğal, 1 Canlı, 2 Koyu (sonradan eklendi: eski kayıtta yok)
};

static void fbStoreInit() {
  fbNameN = 0;
  memset(fbLuLoaded, 0, sizeof fbLuLoaded);
  if (fbStoreLoad) {
    size_t n = fbStoreLoad("nm", fbNames, sizeof fbNames);
    fbNameN = (int)(n / sizeof(FbNameOv));
    int k = 0;  // bozuk kayıtları at
    for (int i = 0; i < fbNameN; i++) {
      FbNameOv& o = fbNames[i];
      char c[FB_NAME_LEN];
      o.s[FB_NAME_LEN - 1] = 0;
      if (o.team < FB_TEAM_N && (o.idx < FB_SQ || o.idx == 255) && fbNameClean(o.s, strlen(o.s), c)) fbNames[k++] = o;
    }
    fbNameN = k;
  }
  fbNameHook = fbNameLookup;
}
