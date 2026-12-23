#pragma once
// Kahraman oyunlarda: kenarda durur, seyreder, sevinir, üzülür, alkışlar. Oyunun hiçbir durumuna dokunmaz ve
// dokunuş almaz; yalnızca ona ayrılan boş yere çizilir. Yeri: başlık çubuğunda yazıların arasındaki en geniş
// boşluk (doluluk haritasından bulunur, skor uzadıkça kendisi çekilir) ya da oyunun verdiği köşe (heroStage:
// satranç, Gölge Kılıcı). Tepkiler oyunlardan heroCheer(HC_*) ile gelir (os/shell.h).
static int hgX0 = 0, hgX1 = 0, hgFloor = 29;
static bool hgFixed = false;
static uint8_t hgMood = 255, hgIdle = 0;
static uint32_t hgMoodT = 0, hgIdleT = 0, hgIdleEnd = 0;
static float hgGoal = 0;

static void hgClipHeader() { hPX0 = 0, hPY0 = 0, hPX1 = SCR_W, hPY1 = 29, hgBg = C_BG; }
// Oyunun ayırdığı düz renkli yer: [x0,x1) × [y0,floorY); ayaklar floorY'nin hemen üstünde. İçindeki yazılara
// yine değmez (doluluk haritası); harita eskiyse önce occClear.
static void heroStage(int x0, int y0, int x1, int floorY, uint16_t bg) {
  if (hWhere != HW_GAME) return;
  bool moved = !hgFixed || floorY != hgFloor || x0 != hgX0 || x1 != hgX1;
  hgFixed = true, hgX0 = x0, hgX1 = x1, hgFloor = floorY, hgBg = bg;
  hPX0 = x0, hPY0 = y0, hPX1 = x1, hPY1 = floorY;
  if (moved) H.hidden = true, H.actT = 0, hPrevHero.w = 0;
}
static void heroStageOff() {  // bu ekranda yeri yok
  if (hWhere != HW_GAME) return;
  hgFixed = true, hgX0 = hgX1 = 0, H.hidden = true, hPrevHero.w = 0;
}
static void heroGameOpen() {  // oyun açılırken (ekranı çizilmeden önce); App.open yerine de verilebilir
  hgFixed = false, hgX0 = hgX1 = 0, hgFloor = 29, hgMood = 255, hgIdle = 0, hgIdleEnd = 0;
  occOn = true;
  if (occBits) memset(occBits, 0, OCC_STRIDE * OCC_H);
  occLineN = 0;
  float home = H.x;
  heroShow(HW_GAME);
  hgClipHeader();
  hAct(A_GAME);
  H.goal = hAt == HW_HOME ? home : 60;
  H.hidden = true, H.gust = false, H.hold = HI_NONE, H.face = HF_OPEN, H.vx = H.vy = 0, H.ex = H.ey = 0;
}
// Yerini bulur: başlıktaki en geniş boş aralık
static bool hgZone() {
  if (hgFixed) return hgX1 - hgX0 >= 22;
  if (!occBits) return false;
  int bx = 0, bw = 0, s = -1;
  for (int x = 36; x <= SCR_W; x += 2) {
    bool f = x < SCR_W && !occHit(x, 4, 2, 23);
    if (f && s < 0) s = x;
    if (!f && s >= 0) {
      if (x - s > bw) bw = x - s, bx = s;
      s = -1;
    }
  }
  hgX0 = bx, hgX1 = bx + bw, hgFloor = 29;
  return bw >= 22;
}
// Oyundan: bir şey oldu
static void heroCheer(uint8_t k) {
  if (hWhere != HW_GAME) return;
  if (hgMood != 255 && (hgMood == HC_WIN || hgMood == HC_LOSE) && k <= HC_TENSE && hgMoodT < 90) return;  // büyük tepki bitsin
  if (k == hgMood && hgMoodT < 12) return;
  hgMood = k, hgMoodT = 0;
  hgIdle = 0, hgIdleEnd = 0;
}
// Oyunun seslenip hemen oraya gelmesini beklediği an (satrançta top atmadan önce)
static bool heroPlaceNow() {
  if (hWhere != HW_GAME || !hcOk() || !hgZone()) return false;
  if (H.hidden) H.hidden = false, hTail.ok = false;
  H.x = constrain(H.x, hgX0 + 11.f, hgX1 - 11.f), H.y = hgFloor, H.dir = -1;
  return true;
}

static void hgBig(int n) {  // kutlama kıvılcımları
  for (int i = 0; i < n; i++) hSpark(H.x + hRf(-12, 12), H.y - hRf(16, 24), hRf(-0.8f, 0.8f), -0.5f, 14, 1, hRnd(2) ? H_WARM : HWINDS[H.wind].hatA);
}
static bool hgMoodTick(float& hop) {  // false: tepki bitti
  uint32_t t = hgMoodT++;
  if (!t) H.hold = HI_NONE, H.ey = 0;
  switch (hgMood) {
    case HC_GOOD:
      hPose(HP_CLAP);
      if (!t) hFace(HF_HAPPY, 900);
      return t < 24;
    case HC_START:
      hPose(HP_WAVE);
      if (!t) hFace(HF_HAPPY, 1200);
      return t < 40;
    case HC_GREAT:
      hPose(HP_CHEER);
      hop = fabsf(sinf(t * 0.3f)) * 2;
      if (!t) hFace(HF_HAPPY, 1600);
      if (t % 9 == 0) hgBig(1);
      return t < 48;
    case HC_BAD:
      hPose(HP_FACEPALM);
      return t < 40;
    case HC_WIN:
      if (H.wind >= 4 && (t / 40) % 3 == 2) H.hold = HI_SWORD, hPose(HP_SWORD);
      else H.hold = HI_NONE, hPose((t / 40) & 1 ? HP_CHEER : HP_DANCE);
      if (t % 30 == 0) hFace(HF_HAPPY, 1200);
      if (t % 6 == 0) hgBig(1);
      hop = (t / 40) & 1 ? fabsf(sinf(t * 0.25f)) * 2 : 0;
      return t < 170;
    case HC_LOSE:
      if (t < 50) hPose(HP_FACEPALM);
      else if (t < 90) hPose(HP_SIT), H.face = t < 80 ? HF_SLEEP : HF_OPEN, H.faceUntil = 0;
      else hPose(HP_WAVE);  // "bir daha"
      return t < 135;
    case HC_TENSE:
      hPose(HP_SHIVER);
      if (!t) hFace(HF_WOW, 1200);
      return t < 40;
    case HC_THROW:  // topunu savurur, sonra şaşkın bakar (oyun başka bir şey diyene kadar)
      H.dir = -1;
      if (t < 13) {
        H.hold = HI_BALL, hPose(HP_WINDUP), hBall.a -= 0.3f;
        if (H.x < hgX1 - 14) H.x += 0.5f;
      } else {
        H.hold = HI_NONE;
        if (t < 24) hPose(HP_THROW), H.x = std::max(hgX0 + 11.f, H.x - 0.6f);
        else hPose((t / 34) & 1 ? HP_CHEER : HP_LOOKUP), hop = (t / 34) & 1 ? fabsf(sinf(t * 0.3f)) * 2 : 0;
        if (t == 24) hFace(HF_WOW, 900);
      }
      return t < 240;
    case HC_BLOW:  // rüzgâr gülünü kaldırır, taşları üfler
      H.dir = -1, H.hold = HI_WHEEL, H.ga -= 0.9f;
      hPose(HP_HOLD);
      if (t % 2 == 0) hSpark(H.x - 8, H.y - hRf(4, 16), hRf(-3.6f, -2.4f), 0, 9, 0, H_GREY);
      return t < 60;
    case HC_CATCH:  // topu geri aldı
      H.dir = -1, H.hold = HI_BALL, hPose(t < 16 ? HP_HOLD : HP_CHEER);
      if (!t) hFace(HF_HAPPY, 1400);
      return t < 46;
  }
  return false;
}
// Kendi kendine: seyreder, gezinir, oturur, fırıldağını çevirir, topuyla oynar, çay içer; uzun süre dokunulmazsa uyuklar
enum HeroGameIdle : uint8_t { GI_WATCH, GI_WALK, GI_SIT, GI_WHEEL, GI_BALL, GI_TEA, GI_STRETCH, GI_WAVE, GI_DOZE, GI_N };
static void hgIdleTick(float lo, float hi) {
  bool still = millis() - lastInteract > 75000;
  if (hgIdle == GI_DOZE) {
    if (!still) {  // dokunuldu: irkilir
      hgIdle = GI_WATCH, hgIdleT = 0, hgIdleEnd = 90;
      hFace(HF_WOW, 700);
      H.emote = HE_BANG, H.emoteUntil = millis() + 700;
    } else {
      hPose(HP_SLEEP), H.face = HF_SLEEP, H.faceUntil = 0;
      if (hT % 40 == 0) hSpark(H.x + 5, H.y - 17, 0.12f, -0.2f, 22, 4, H_GREY);
      return;
    }
  }
  if (hgIdleT >= hgIdleEnd) {
    hgIdleT = 0, H.hold = HI_NONE, H.ey = 0;
    if (still) {
      hgIdle = GI_DOZE;
      return;
    }
    static const uint8_t W[GI_DOZE] = {34, 22, 14, 8, 8, 6, 5, 3};
    int r = hRnd(100);
    hgIdle = GI_WATCH;
    for (int i = 0; i < GI_DOZE; i++)
      if ((r -= W[i]) < 0) {
        hgIdle = i;
        break;
      }
    hgIdleEnd = 90 + hRnd(150);
    if (hgIdle == GI_WALK) {
      if (hi - lo < 12) hgIdle = GI_WATCH;
      else hgGoal = lo + hRnd((int)(hi - lo)), hgIdleEnd = 400;
    }
    if (hgIdle == GI_WAVE) hgIdleEnd = 50;
    if (hgIdle == GI_STRETCH) hgIdleEnd = 72;
    if (hgIdle != GI_WALK && hgFixed) H.dir = -1;  // oyuna bakar
  }
  uint32_t t = hgIdleT++;
  switch (hgIdle) {
    case GI_WALK:
      if (fabsf(hgGoal - H.x) <= 1) {
        hgIdleT = hgIdleEnd, hPose(HP_STAND);
        break;
      }
      H.dir = hgGoal > H.x ? 1 : -1, H.x += H.dir * 0.8f;
      hPose(HP_WALK);
      break;
    case GI_SIT: hPose(HP_SIT), H.ey = 1; break;
    case GI_WHEEL: H.hold = HI_WHEEL, hPose(HP_HOLD), H.ga += 0.12f + 0.1f * sinf(t * 0.05f); break;
    case GI_BALL: H.hold = HI_BALL, hPose(HP_HOLD), hBall.a += 0.08f; break;
    case GI_TEA: H.hold = HI_TEA, hPose(HP_DRINK); break;
    case GI_STRETCH: hPose(HP_STRETCH); break;
    case GI_WAVE: hPose(HP_WAVE); break;
    default:
      hPose(HP_STAND), H.ey = t % 120 < 80 ? 1 : 0;
      if (t == 100 && !hgFixed) H.dir = -H.dir;
  }
}

static void heroGameTick() {
  static uint32_t zoneAt = 0;
  if (H.hidden || hT - zoneAt > 15) {
    zoneAt = hT;
    if (!hgZone()) {
      H.hidden = true;
      return;
    }
  }
  float lo = hgX0 + 11, hi = hgX1 - 11;
  H.y = hgFloor, H.ground = true, H.tuck = false;
  if (H.hidden) {  // kenardan gelir
    if (H.actT < 24) return;
    H.hidden = false;
    H.x = hgX1 + 10, H.dir = -1, hTail.ok = false;
    hgIdleT = hgIdleEnd = 0, hgIdle = 0;
  }
  if (H.x > hi + 1 || H.x < lo - 1) {  // yerine yürür (yer daraldıysa çekilir)
    H.dir = H.x > hi ? -1 : 1;
    H.x += H.dir * std::max(1.2f, (H.x > hi ? H.x - hi : lo - H.x) * 0.08f);
    H.hold = HI_NONE;
    hPose(HP_WALK);
    if (hgMood != 255 && ++hgMoodT > 60) hgMood = 255;
    return;
  }
  float hop = 0;
  if (hgMood != 255) {
    if (!hgMoodTick(hop)) hgMood = 255, H.hold = HI_NONE, hgIdle = 0, hgIdleT = 0, hgIdleEnd = 40;
    H.y = hgFloor - hop;
    return;
  }
  hgIdleTick(lo, hi);
}
