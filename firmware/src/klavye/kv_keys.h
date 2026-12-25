#pragma once
// Elle yazı klavyesi: karakterden tuşa (docs/klavye.md). Bluetooth klavye harf değil tuş yollar; tuşun hangi
// harf olacağına tabletteki/telefondaki düzen karar verir. Buradaki tablo Android'in "Türkçe" fiziksel klavye
// düzeniyle (keyboard_layout_turkish.kcm, Android 13–16) ve Linux'un tr düzeniyle karşılaştırıldı.
// Android'de shift+3 (^) ölü tuş olduğundan kullanılmaz. Donanımdan bağımsız; bilgisayarda da derlenir.
#include <stdint.h>

enum : uint8_t { KV_SHIFT = 0x02, KV_ALTGR = 0x40 };
enum : uint8_t { KU_ENTER = 0x28, KU_ESC = 0x29, KU_BACK = 0x2A, KU_TAB = 0x2B, KU_SPACE = 0x2C, KU_DEL = 0x4C,
                 KU_RIGHT = 0x4F, KU_LEFT = 0x50, KU_DOWN = 0x51, KU_UP = 0x52 };
enum : uint8_t { KL_TR = 0, KL_EN = 1 };  // tablette seçili düzen: Türkçe (Q), İngilizce (ABD)
struct KvKey {
  uint8_t mod, use;
};
struct KvMap {
  uint16_t ch;
  uint8_t mod, use;
};
static const KvMap KV_TR[] = {
    {0x131, 0, 0x0C}, {'I', KV_SHIFT, 0x0C}, {'i', 0, 0x34},   {0x130, KV_SHIFT, 0x34}, {0x11F, 0, 0x2F}, {0x11E, KV_SHIFT, 0x2F},
    {0xFC, 0, 0x30},  {0xDC, KV_SHIFT, 0x30}, {0x15F, 0, 0x33}, {0x15E, KV_SHIFT, 0x33}, {0xF6, 0, 0x36},  {0xD6, KV_SHIFT, 0x36},
    {0xE7, 0, 0x37},  {0xC7, KV_SHIFT, 0x37}, {'.', 0, 0x38},   {':', KV_SHIFT, 0x38},   {',', 0, 0x31},   {';', KV_SHIFT, 0x31},
    {'*', 0, 0x2D},   {'?', KV_SHIFT, 0x2D},  {'\\', KV_ALTGR, 0x2D}, {'-', 0, 0x2E},    {'_', KV_SHIFT, 0x2E}, {'|', KV_ALTGR, 0x2E},
    {'"', 0, 0x35},   {'<', KV_ALTGR, 0x35},  {'!', KV_SHIFT, 0x1E}, {'>', KV_ALTGR, 0x1E}, {'\'', KV_SHIFT, 0x1F},
    {'#', KV_ALTGR, 0x20}, {'+', KV_SHIFT, 0x21}, {'$', KV_ALTGR, 0x21}, {'%', KV_SHIFT, 0x22}, {'&', KV_SHIFT, 0x23},
    {'/', KV_SHIFT, 0x24}, {'{', KV_ALTGR, 0x24}, {'(', KV_SHIFT, 0x25}, {'[', KV_ALTGR, 0x25}, {')', KV_SHIFT, 0x26},
    {']', KV_ALTGR, 0x26}, {'=', KV_SHIFT, 0x27}, {'}', KV_ALTGR, 0x27}, {'@', KV_ALTGR, 0x14}, {0x20AC, KV_ALTGR, 0x08},
};
static const KvMap KV_EN[] = {
    {'.', 0, 0x37}, {'>', KV_SHIFT, 0x37}, {',', 0, 0x36}, {'<', KV_SHIFT, 0x36}, {'/', 0, 0x38}, {'?', KV_SHIFT, 0x38},
    {';', 0, 0x33}, {':', KV_SHIFT, 0x33}, {'\'', 0, 0x34}, {'"', KV_SHIFT, 0x34}, {'-', 0, 0x2D}, {'_', KV_SHIFT, 0x2D},
    {'=', 0, 0x2E}, {'+', KV_SHIFT, 0x2E}, {'[', 0, 0x2F}, {'{', KV_SHIFT, 0x2F}, {']', 0, 0x30}, {'}', KV_SHIFT, 0x30},
    {'\\', 0, 0x31}, {'|', KV_SHIFT, 0x31}, {'!', KV_SHIFT, 0x1E}, {'@', KV_SHIFT, 0x1F}, {'#', KV_SHIFT, 0x20}, {'$', KV_SHIFT, 0x21},
    {'%', KV_SHIFT, 0x22}, {'&', KV_SHIFT, 0x24}, {'*', KV_SHIFT, 0x25}, {'(', KV_SHIFT, 0x26}, {')', KV_SHIFT, 0x27},
};
// Türkçe harfin sade karşılığı (İngilizce düzende ç yazılamaz: c gider)
static uint16_t kvFold(uint16_t c) {
  static const uint16_t T[][2] = {{0xE7, 'c'}, {0xC7, 'C'}, {0x11F, 'g'}, {0x11E, 'G'}, {0x131, 'i'}, {0x130, 'I'},
                                  {0xF6, 'o'}, {0xD6, 'O'}, {0x15F, 's'}, {0x15E, 'S'}, {0xFC, 'u'}, {0xDC, 'U'}};
  for (auto& t : T)
    if (t[0] == c) return t[1];
  return c;
}
// Türkçe büyük/küçük harf: i → İ, ı → I
static uint16_t kvUpper(uint16_t c) {
  if (c == 'i') return 0x130;
  if (c == 0x131) return 'I';
  if (c >= 'a' && c <= 'z') return c - 32;
  if (c == 0x11F || c == 0x15F) return c - 1;
  if (c == 0xE7 || c == 0xF6 || c == 0xFC) return c - 32;
  return c;
}
static uint16_t kvLower(uint16_t c) {
  if (c == 0x130) return 'i';
  if (c == 'I') return 0x131;
  if (c >= 'A' && c <= 'Z') return c + 32;
  if (c == 0x11E || c == 0x15E) return c + 1;
  if (c == 0xC7 || c == 0xD6 || c == 0xDC) return c + 32;
  return c;
}
// Karakterin tuşu; o düzende yoksa false
static bool kvKeyOf(uint16_t c, uint8_t layout, KvKey& k) {
  k.mod = 0, k.use = 0;
  if (c == ' ') return k.use = KU_SPACE, true;
  if (c == '\n') return k.use = KU_ENTER, true;
  if (c >= '1' && c <= '9') return k.use = 0x1E + (c - '1'), true;
  if (c == '0') return k.use = 0x27, true;
  if (layout == KL_EN) c = kvFold(c);
  const KvMap* m = layout == KL_EN ? KV_EN : KV_TR;
  int n = layout == KL_EN ? (int)(sizeof KV_EN / sizeof *KV_EN) : (int)(sizeof KV_TR / sizeof *KV_TR);
  for (int i = 0; i < n; i++)
    if (m[i].ch == c) return k.mod = m[i].mod, k.use = m[i].use, true;
  if (c >= 'a' && c <= 'z') return k.use = 0x04 + (c - 'a'), true;
  if (c >= 'A' && c <= 'Z') return k.mod = KV_SHIFT, k.use = 0x04 + (c - 'A'), true;
  return false;
}
// UTF-8'e (en çok 3 bayt + son)
static int kvUtf8(uint16_t c, char* o) {
  int n = 0;
  if (c < 0x80) o[n++] = c;
  else if (c < 0x800) o[n++] = 0xC0 | c >> 6, o[n++] = 0x80 | (c & 63);
  else o[n++] = 0xE0 | c >> 12, o[n++] = 0x80 | (c >> 6 & 63), o[n++] = 0x80 | (c & 63);
  o[n] = 0;
  return n;
}
