#pragma once
// Elle yazı klavyesinin işleyişi (docs/klavye.md): iki yazma kutusu, harfin ne zaman bittiği, yollanması, düzeltme,
// öğrenme. Ekrana ve Bluetooth'a dokunmaz: tuşları kvOut ile verir, tanımayı kvAsk ile ister. Bilgisayarda da derlenir.
//
// Bir harf şu üç durumdan biriyle biter: öteki kutuya yazmaya başlamak, bir tuşa basmak, bekleme süresinin dolması.
// Biten harf hemen yollanır; yanlışsa altındaki adaylardan doğrusu seçilir: eskisi silinir, doğrusu yazılır ve
// o yazılış öğrenilir.
#include <new>
#include "hw.h"
#include "kv_keys.h"

static const int KV_BW = 160, KV_BH = 128;      // bir kutu (ikisi yan yana: 320 × 128)
static const uint32_t KV_WAIT[3] = {450, 700, 1100};  // harfin bitti sayılması (ms): hızlı, normal, yavaş
static const uint32_t KV_LATE = 1600;           // yollanan harfe sonradan konan nokta bu süre içinde sayılır
static const int KV_TAIL = 64;                  // kartta gösterilen son yazı
static const uint8_t KV_ABC = 0, KV_NUM = 1;

struct KvSet {
  uint8_t layout = KL_TR, wait = 1;
  bool autoCap = true;
  uint8_t bar = 62;  // ı ile l'yi ayıran boy (kutunun yüzdesi); düzeltmelerle kayar
};
struct KvState {
  HwInk ink[2], old;          // old: az önce yollanan harfin çizimi (noktası sonradan konabilir)
  bool oldOk = false;
  int box = -1;               // yazılan kutu (−1: bekleyen harf yok)
  bool pen = false;           // kalem basılı
  int px = 0, py = 0, sx = 0, sy = 0;  // son ve ilk nokta (iki kutunun ortak ekseninde)
  uint32_t upAt = 0;
  uint8_t mode = KV_ABC, shift = 0;    // shift 0 kapalı, 1 bir harf, 2 kilitli
  uint32_t shiftAt = 0;
  HwAns ans;                  // bekleyen ya da son yollanan harfin adayları
  bool ansOk = false, asked = false;
  bool sent = false;          // ans yollandı (adaya dokununca düzeltilir)
  uint16_t sentCh = 0;        // yollanan karakter (büyük/küçük haliyle)
  uint8_t sentBox = 0;
  uint32_t sentAt = 0;
  bool fix = false, fixUp = false;  // bekleyen harf, son yollananın yerine geçecek (büyük yazılmıştı)
  uint16_t tail[KV_TAIL];
  int tailN = 0;
  uint32_t rev = 0;           // ekran: adaylar/yazı değişti
  uint32_t learned = 0;
  uint16_t teach = 0;         // öğretme ekranı: yazılanlar yollanmaz, bu harfin örneği olur
};
static KvState KV;
static KvSet kvSet;
static HwOwn kvOwn[HW_OWN_MAX];
static int kvOwnN = 0;

// Dışarının sağladıkları
static bool (*kvOut)(KvKey k) = nullptr;                       // tuşu yollar (bağlı değilse false)
static void (*kvAsk)(const HwInk& k, int prev, bool digits) = nullptr;  // tanımayı başlatır (çizim kopyalanır)
static bool (*kvGet)(HwAns& a, bool wait) = nullptr;           // son istenenin sonucu (wait: hazır olana dek bekler)
static void (*kvSaved)(const HwOwn& o) = nullptr;              // yeni örnek SD'ye

static int kvPrev() {  // önceki harfin KV_BI satırı
  int i = KV.tailN ? hwIdx(kvLower(KV.tail[KV.tailN - 1])) : -1;
  return i + 1;
}
static void kvTailAdd(uint16_t c) {
  if (KV.tailN == KV_TAIL) memmove(KV.tail, KV.tail + 1, sizeof KV.tail - 2), KV.tailN--;
  KV.tail[KV.tailN++] = c;
}
static void kvEmit(uint16_t c) {
  KvKey k;
  if (kvKeyOf(c, kvSet.layout, k) && kvOut) kvOut(k);
  if (c == '\n') KV.tailN = 0;
  else kvTailAdd(c);
  KV.rev++;
}
static void kvErase() {
  KvKey k = {0, KU_BACK};
  if (kvOut) kvOut(k);
  if (KV.tailN) KV.tailN--;
  KV.rev++;
}
static bool kvLetter(uint16_t c) { return hwIdx(kvLower(c)) >= 0; }
static uint16_t kvCase(uint16_t c) { return KV.shift ? kvUpper(c) : c; }

// Kendi örneklerine ekler: harf başına en çok HW_OWN_PER, dolunca en eskisinin yerine
static void (*kvSetChanged)() = nullptr;  // ayar değişti (kaydedilsin)
static void kvLearn(uint16_t ch, uint8_t mark, const int8_t* v) {
  int at = -1, n = 0, old = -1;
  uint8_t top = 0;
  for (int i = 0; i < kvOwnN; i++)
    if (kvOwn[i].ch == ch) {
      n++;
      if (kvOwn[i].age >= top) top = kvOwn[i].age + 1;
      if (old < 0 || kvOwn[i].age < kvOwn[old].age) old = i;
    } else if (!kvOwn[i].ch && at < 0) at = i;
  if (n >= HW_OWN_PER) at = old;
  else if (at < 0 && kvOwnN < HW_OWN_MAX) at = kvOwnN++;
  if (at < 0) return;
  HwOwn& o = kvOwn[at];
  if (top == 255)  // sıra taştı: hepsi kaydırılır
    for (int i = 0; i < kvOwnN; i++)
      if (kvOwn[i].ch == ch) kvOwn[i].age = kvOwn[i].age > 200 ? kvOwn[i].age - 200 : 0;
  o.ch = ch, o.mark = mark, o.age = top == 255 ? 55 : top;
  memcpy(o.v, v, HW_D1X);
  KV.learned++;
  if (kvSaved) kvSaved(o);
}
// Bir yazılıştan öğrenir. Düz çizgi (ı, l) biçiminden ayrılamaz: örnek saklanmaz, ayıran boy kayar
static void kvLearnFrom(uint16_t ch, const HwAns& a) {
  if (a.bar > 0 && ch == 'i') return;  // noktası unutulmuş
  if (a.bar > 0 && (ch == 0x131 || ch == 'l')) {
    int h = (int)(a.bar * 100 + 0.5f), b = kvSet.bar;
    if (ch == 'l' && h < b + 8) b = h - 8;
    if (ch == 0x131 && h > b - 8) b = h + 8;
    kvSet.bar = b < 30 ? 30 : b > 92 ? 92 : b;
    KV.learned++;
    if (kvSetChanged) kvSetChanged();
    return;
  }
  kvLearn(ch, a.mark, a.v);
}
static int kvOwnCount(uint16_t ch) {
  int n = 0;
  for (int i = 0; i < kvOwnN; i++) n += kvOwn[i].ch == ch;
  return n;
}
static void kvOwnForget(uint16_t ch) {  // 0: hepsi
  for (int i = 0; i < kvOwnN; i++)
    if (!ch || kvOwn[i].ch == ch) kvOwn[i].ch = 0;
  if (!ch) kvOwnN = 0;
}

// Çok küçük çizim: altta nokta ya da virgül, üstte kesme işareti
static bool kvSmall(const HwInk& k, HwAns& a) {
  HwBox b = hwBox(k, (1u << k.ns) - 1);
  if (k.ns != 1 || b.size() > 0.17f * KV_BH) return false;
  bool low = b.cy() > 0.5f * KV_BH, dot = b.size() < 0.075f * KV_BH;
  static const uint16_t S[3][5] = {{'.', ',', '\'', ':', '-'}, {',', '.', '\'', ';', '-'}, {'\'', '"', '.', ',', '-'}};
  const uint16_t* s = S[!low ? 2 : dot ? 0 : 1];
  a.n = 5, a.mark = 0, a.bar = 0;
  for (int i = 0; i < 5; i++) a.ch[i] = s[i], a.p[i] = i ? 0.05f : 0.8f;
  memset(a.v, 0, sizeof a.v);
  return true;
}
// Adaylarda harfin işaretli/işaretsiz kardeşi hep bulunsun (s ↔ ş): yoksa sondakinin yerine girer
static uint16_t kvSibling(uint16_t c) {
  static const uint16_t P[6][2] = {{'c', 0xE7}, {'g', 0x11F}, {0x131, 'i'}, {'o', 0xF6}, {'s', 0x15F}, {'u', 0xFC}};
  for (auto& p : P) {
    if (p[0] == c) return p[1];
    if (p[1] == c) return p[0];
  }
  return 0;
}
static const int KV_CHIPS = 6;  // ekrandaki aday sayısı (ilki seçilen)
static void kvFixAns(HwAns& a) {
  uint16_t s = a.n ? kvSibling(a.ch[0]) : 0;
  if (!s) return;
  int n = a.n < KV_CHIPS ? a.n : KV_CHIPS;
  for (int i = 0; i < n; i++)
    if (a.ch[i] == s) return;
  a.ch[n - 1] = s;
}

static void kvAskNow() {
  const HwInk& k = KV.ink[KV.box];
  KV.asked = false;
  if (kvSmall(k, KV.ans)) KV.ansOk = true;
  else {
    KV.ansOk = false, KV.asked = true;
    if (kvAsk) kvAsk(k, kvPrev(), KV.mode == KV_NUM);
  }
  KV.sent = false;
  KV.rev++;
}
static void kvPoll(bool wait) {
  if (!KV.asked || !kvGet) return;
  if (!kvGet(KV.ans, wait)) return;
  kvFixAns(KV.ans);
  KV.asked = false, KV.ansOk = KV.ans.n > 0;
  KV.rev++;
}
static void kvDrop() {  // bekleyen çizim atılır
  if (KV.box >= 0) KV.ink[KV.box].clear();
  KV.asked = false;
  KV.box = -1, KV.pen = false, KV.fix = false, KV.oldOk = false;
  if (!KV.sent) KV.ansOk = false;
  KV.rev++;
}
// Büyük harf: cümle bitince (. ? ! ve boşluk) ya da satır başında
static void kvAutoCap() {
  if (!kvSet.autoCap || KV.shift == 2) return;
  int i = KV.tailN - 1;
  if (i >= 0 && KV.tail[i] != ' ') return;
  while (i >= 0 && KV.tail[i] == ' ') i--;
  if (i < 0 ? KV.tailN == 0 : KV.tail[i] == '.' || KV.tail[i] == '?' || KV.tail[i] == '!') KV.shift = 1;
}
static void kvSend(uint16_t low) {
  uint16_t c = KV.fix ? (KV.fixUp ? kvUpper(low) : low) : kvCase(low);
  if (KV.fix) kvErase();
  else if (KV.shift == 1 && kvLetter(c)) KV.shift = 0;
  KV.fix = false;
  kvEmit(c);
  KV.sentCh = c, KV.sent = true;
}
static bool kvBlank(const HwAns& a) {  // nokta, virgül: ağdan geçmedi, örnek olmaz
  for (int8_t v : a.v)
    if (v) return false;
  return true;
}
// Bekleyen harfi bitirip yollar
static void kvCommit(uint32_t now) {
  if (KV.box < 0) return;
  kvPoll(true);
  int b = KV.box;
  KV.box = -1, KV.pen = false;
  if (KV.teach) {
    if (KV.ansOk && KV.ans.n && !kvBlank(KV.ans)) kvLearnFrom(KV.teach, KV.ans);
  } else if (KV.ansOk && KV.ans.n) {
    kvSend(KV.ans.ch[0]);
    KV.sentBox = b, KV.sentAt = now;
    KV.old = KV.ink[b], KV.oldOk = KV.mode == KV_ABC;  // noktası sonradan konabilir
  }
  KV.ink[b].clear();
  KV.rev++;
}


// Yollanan harfin üstüne ya da altına sonradan konan işaret (ı → i, s → ş): harf geri açılır, bitince yerine geçer
static bool kvLateMark(uint32_t strokeAt) {
  HwInk& k = KV.ink[KV.box];
  if (!KV.oldOk || KV.box != KV.sentBox || k.ns != 1 || strokeAt - KV.sentAt > KV_LATE || KV.old.ns >= HW_MAXS) return false;
  int base = KV.old.ns;
  if (!KV.old.begin()) return false;
  for (int i = 0; i < k.n; i++) KV.old.add(k.x[i], k.y[i]);
  uint32_t up, down;
  hwSplit(KV.old, up, down);
  KV.oldOk = false;
  if (!((up | down) >> base & 1)) return false;
  k = KV.old;
  KV.fix = true, KV.fixUp = KV.sentCh != kvLower(KV.sentCh);
  return true;
}

enum KvGest : uint8_t { KG_NONE = 0, KG_SPACE, KG_BACK };
static void kvSpace(uint32_t now);
static void kvBack(uint32_t now);

// Kalem: x 0..319 (iki kutu), y 0..KV_BH−1. Dönen: bir kutudan ötekine çekilen çizgi (→ boşluk, ← sil)
static uint32_t kvDownAt = 0;
static void kvPenDown(int x, int y, uint32_t now) {
  int b = x < KV_BW ? 0 : 1;
  if (KV.box >= 0 && KV.box != b) kvCommit(now);  // öteki kutu: önceki harf bitti
  if (KV.box < 0) KV.ink[b].clear(), KV.box = b;
  KV.asked = KV.ansOk = KV.sent = false;  // süren tanıma eskidi, sonucu beklenmez
  KV.pen = KV.ink[b].begin();
  if (!KV.pen) return;
  KV.ink[b].add(x - b * KV_BW, y);
  KV.px = KV.sx = x, KV.py = KV.sy = y;
  kvDownAt = now;
}
// Dönen: yeni nokta eklendi (ekran çizsin)
static bool kvPenMove(int x, int y) {
  if (!KV.pen || KV.box < 0) return false;
  int dx = x - KV.px, dy = y - KV.py;
  if (dx * dx + dy * dy < 5) return false;  // titreme
  KV.ink[KV.box].add(x - KV.box * KV_BW, y);
  KV.px = x, KV.py = y;
  return true;
}
static KvGest kvPenUp(uint32_t now) {
  if (!KV.pen || KV.box < 0) return KG_NONE;
  KV.pen = false, KV.upAt = now;
  HwInk& k = KV.ink[KV.box];
  int dx = KV.px - KV.sx, dy = KV.py - KV.sy, over = KV.box == 0 ? KV.px - KV_BW : KV_BW - KV.px;
  if (!KV.teach && k.ns == 1 && over > 24 && abs(dx) > 90 && abs(dy) * 3 < abs(dx)) {
    kvDrop();
    if (dx > 0) kvSpace(now);
    else kvBack(now);
    return dx > 0 ? KG_SPACE : KG_BACK;
  }
  kvLateMark(kvDownAt);
  kvAskNow();
  return KG_NONE;
}
// Bekleme: yeni vuruş gelmeyecek belli harflerde kısa, noktası/çengeli olabileceklerde tam
static uint32_t kvWait() {
  uint32_t w = KV_WAIT[kvSet.wait > 2 ? 1 : kvSet.wait];
  if (KV.ansOk && KV.ans.n && KV.ans.p[0] > 0.8f && KV.mode == KV_ABC)
    for (const char* q = "abdemnwz"; *q; q++)
      if (KV.ans.ch[0] == (uint8_t)*q) return w * 6 / 10;
  return w;
}
static void kvTick(uint32_t now) {
  kvPoll(false);
  if (KV.box >= 0 && !KV.pen && now - KV.upAt >= kvWait()) kvCommit(now);
}
// Adaya dokunuldu: bekleyen harf bununla biter; yollandıysa düzeltilir. Yanlış tanınan yazılış öğrenilir.
static void kvPick(int i, uint32_t now) {
  kvPoll(true);
  if (!KV.ansOk || i < 0 || i >= KV.ans.n) return;
  uint16_t c = KV.ans.ch[i];
  bool learn = i > 0 && (kvLetter(c) || (c >= '0' && c <= '9'));
  if (learn && !kvBlank(KV.ans)) kvLearnFrom(c, KV.ans);
  KV.ans.ch[i] = KV.ans.ch[0], KV.ans.ch[0] = c;
  if (KV.box >= 0) {
    kvCommit(now);
  } else if (KV.sent && i > 0) {
    KV.fix = true, KV.fixUp = KV.sentCh != kvLower(KV.sentCh);
    kvSend(c);
    KV.oldOk = false;
  }
  KV.rev++;
}
static void kvSettle() { KV.sent = false, KV.ansOk = false, KV.oldOk = false, KV.rev++; }  // düzeltme penceresi kapandı
static void kvSpace(uint32_t now) {
  kvCommit(now);
  kvEmit(' ');
  kvSettle();
  kvAutoCap();
}
static void kvEnter(uint32_t now) {
  kvCommit(now);
  kvEmit('\n');
  kvSettle();
  kvAutoCap();
}
static void kvBack(uint32_t now) {
  (void)now;
  if (KV.box >= 0) return kvDrop();  // yazılmakta olan harften vazgeç
  kvErase();
  kvSettle();
}
static void kvShiftKey(uint32_t now) {
  if (KV.shift == 0) KV.shift = 1;
  else if (KV.shift == 1 && now - KV.shiftAt < 450) KV.shift = 2;  // çift dokunuş: kilit
  else KV.shift = 0;
  KV.shiftAt = now;
  KV.rev++;
}
static void kvModeKey(uint32_t now) {
  kvCommit(now);
  KV.mode = KV.mode == KV_ABC ? KV_NUM : KV_ABC;
  kvSettle();
}
// Simge tablosundan: karakter (< 0xF000) ya da tuş (0xF000 | HID)
static void kvSymbol(uint16_t c, uint32_t now) {
  kvCommit(now);
  if ((c & 0xF000) == 0xF000) {
    KvKey k = {0, (uint8_t)c};
    if (kvOut) kvOut(k);
    KV.tailN = 0;  // imleç oynadı: karttaki yazı artık orayı göstermez
    KV.rev++;
  } else {
    kvEmit(c);
  }
  kvSettle();
}
static void kvReset() {
  new (&KV) KvState();  // yerinde kurulur (yığında 4 KB geçici oluşmasın)
  KV.ink[0].clear(), KV.ink[1].clear(), KV.old.clear();
}
