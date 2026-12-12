#pragma once
// Ev haritası (DAXEN Gözcü telefon uygulaması çizer, kart gösterir) ve oda kestirimi.
//
// Harita 40 × 28 karelik bir ızgara; bir kare telefonda 50 cm (20 m × 14 m). Her kare: zemin, duvar ya da
// dışarı; zemin karesi bir odaya (1..7) ait olabilir. Kartın yeri de haritada.
// Oda kestirimi: tek antenli kart yön ölçemez, yalnızca sinyal gücü (yakınlık) ölçer. Kullanıcı
// telefonla her odada durup "Odayı öğret"e basınca kart o odadaki telefonun sinyalini kaydeder (parmak
// izi). Sonra bir cihazın sinyali en yakın parmak izine göre bir odaya konur. Karta aynı uzaklıktaki iki
// oda ayırt edilemez: o zaman kestirim "belirsiz" olur.
// Telefondan gelen dosya biçimi (vmEncode / vmDecode, küçük uçlu):
//   "VM1" | sürüm u16 | W u8 | H u8 | kartX i8 | kartY i8 | W×H kare | 7 × 16 bayt oda adı | 7 × i8 parmak izi
#include <cstring>
#include <cstdint>

#define VM_W 40
#define VM_H 28
#define VM_ROOMS 7  // oda 1..7; 0 oda yok
#define VM_NAME 16
#define VM_BYTES (3 + 2 + 4 + VM_W * VM_H + VM_ROOMS * VM_NAME + VM_ROOMS)
enum VmKind : uint8_t { VK_OUT = 0, VK_FLOOR = 1, VK_WALL = 2 };

struct VaneMap {
  uint16_t ver = 0;
  int8_t cardX = -1, cardY = -1;
  uint8_t cell[VM_W * VM_H];  // bit 0-1 tür, bit 4-6 oda
  char name[VM_ROOMS][VM_NAME];
  int8_t fp[VM_ROOMS];  // dBm; 0: öğretilmedi
  bool ok = false;

  VaneMap() { clear(); }
  void clear() {
    memset(cell, 0, sizeof cell);
    memset(name, 0, sizeof name);
    memset(fp, 0, sizeof fp);
    cardX = cardY = -1;
    ver = 0;
    ok = false;
  }
  uint8_t kind(int x, int y) const { return x < 0 || y < 0 || x >= VM_W || y >= VM_H ? VK_OUT : cell[y * VM_W + x] & 3; }
  uint8_t room(int x, int y) const { return x < 0 || y < 0 || x >= VM_W || y >= VM_H ? 0 : (cell[y * VM_W + x] >> 4) & 7; }
  int rooms() const {  // içinde en az bir kare olan oda sayısı
    bool have[VM_ROOMS + 1] = {false};
    for (auto c : cell) have[(c >> 4) & 7] = true;
    int n = 0;
    for (int r = 1; r <= VM_ROOMS; r++) n += have[r];
    return n;
  }
  String roomName(int r) const {
    if (r < 1 || r > VM_ROOMS) return "";
    char b[VM_NAME + 1];
    memcpy(b, name[r - 1], VM_NAME);
    b[VM_NAME] = 0;
    String s(b);
    return s.length() ? s : "Oda " + String(r);
  }
};

static int vmEncode(const VaneMap& m, uint8_t* o, int cap) {
  if (cap < VM_BYTES) return 0;
  int p = 0;
  o[p++] = 'V', o[p++] = 'M', o[p++] = '1';
  o[p++] = (uint8_t)m.ver, o[p++] = (uint8_t)(m.ver >> 8);
  o[p++] = VM_W, o[p++] = VM_H, o[p++] = (uint8_t)m.cardX, o[p++] = (uint8_t)m.cardY;
  memcpy(o + p, m.cell, sizeof m.cell);
  p += sizeof m.cell;
  memcpy(o + p, m.name, sizeof m.name);
  p += sizeof m.name;
  memcpy(o + p, m.fp, sizeof m.fp);
  p += sizeof m.fp;
  return p;
}
static bool vmDecode(const uint8_t* b, int n, VaneMap& m) {
  if (n != VM_BYTES || memcmp(b, "VM1", 3) || b[5] != VM_W || b[6] != VM_H) return false;
  VaneMap t;
  t.ver = (uint16_t)(b[3] | b[4] << 8);
  t.cardX = (int8_t)b[7], t.cardY = (int8_t)b[8];
  if (t.cardX >= VM_W || t.cardY >= VM_H) t.cardX = t.cardY = -1;
  int p = 9;
  memcpy(t.cell, b + p, sizeof t.cell);
  p += sizeof t.cell;
  for (auto& c : t.cell) c &= 0x73;  // tanımsız bitler ve tür 3 temizlenir
  for (auto& c : t.cell)
    if ((c & 3) == 3) c &= 0x70;
  memcpy(t.name, b + p, sizeof t.name);
  p += sizeof t.name;
  for (auto& nm : t.name) nm[VM_NAME - 1] = 0;
  memcpy(t.fp, b + p, sizeof t.fp);
  for (auto& f : t.fp)
    if (f > -20 || f < -100) f = 0;
  t.ok = true;
  m = t;
  return true;
}

// Odanın orta noktası (karelerin ortalaması); oda yoksa false
static bool vmRoomCenter(const VaneMap& m, int r, float& cx, float& cy) {
  long sx = 0, sy = 0, n = 0;
  for (int y = 0; y < VM_H; y++)
    for (int x = 0; x < VM_W; x++)
      if (m.room(x, y) == r) sx += x, sy += y, n++;
  if (!n) return false;
  cx = (float)sx / n + 0.5f, cy = (float)sy / n + 0.5f;
  return true;
}
// Kartın bulunduğu oda (0: yok)
static int vmCardRoom(const VaneMap& m) { return m.cardX < 0 ? 0 : m.room(m.cardX, m.cardY); }

// Sinyalden oda: en yakın parmak izi (8 dB içinde). İkinci en yakın 3 dB'den yakınsa belirsiz:
// sonuç eksi işaretli (−oda: "büyük ihtimalle"). Hiçbiri tutmazsa 0.
static int vmRoomFor(const VaneMap& m, int rssi) {
  if (!m.ok || rssi >= 0) return 0;
  int best = 0, bd = 999, second = 999;
  for (int r = 1; r <= VM_ROOMS; r++) {
    if (!m.fp[r - 1]) continue;
    int d = abs(rssi - m.fp[r - 1]);
    if (d < bd) second = bd, bd = d, best = r;
    else if (d < second) second = d;
  }
  if (!best || bd > 8) return 0;
  return second - bd < 3 ? -best : best;
}
