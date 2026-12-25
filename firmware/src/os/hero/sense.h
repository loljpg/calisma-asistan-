#pragma once
// Kahramanın çevresiyle ilgisi: parmağı kovalar, saatin ve kutucukların üstüne tırmanır, odanın ışığını ve çevrede
// beliren Wi-Fi ağlarını fark eder, biten pomodoro için yere küçük bir nesne koyar (nesneler: gift.h).

#ifdef DX_MUSIC  // müzik oturumunda yok
static bool hPeekRub = false;
static bool heroAt(int, int) { return false; }
static bool heroChase(int, int) { return false; }
static void heroChaseMove(int, int) {}
static bool hNapTouch() { return false; }
static bool hClimbing() { return false; }
static void hClimbAct(uint32_t) { hIdle(500); }
static void hChaseAct(uint32_t) { hIdle(500); }
static void hSenseAct(uint32_t, uint32_t) { hIdle(500); }
static void hSenseTick() {}
static void hLuxTick(uint32_t) {}
static void hPomoLoad() {}
#else

// Şeritte, ayakta ve bölünebilir bir işte
static bool hFreeNow() {
  return !hBusy() && !H.gust && !H.hidden && H.ground && H.y == ST_FLOOR && H.act != A_KNOCK && H.act != A_THROWB && H.act != A_FETCH &&
         H.act != A_LEVEL && H.act != A_GREET && H.act != A_TOUR && H.act != A_PARTY && H.act < A_CHASE;
}
static void hInterrupt(uint8_t act) {
  propsLeave();
  if (hBall.held == 1) ballDrop(H.dir * 0.8f, 0);
  H.vx = 0, H.ex = H.ey = 0;
  hAct(act);
}

// ============================================================================
// Parmağı kovalama: basılı tutulan yere koşar; dokunulmazsa orada uyur
// ============================================================================
static float hChX = 0, hChY = 0;  // parmağın yeri
static bool hChNew = false;
static bool heroAt(int x, int y) { return !H.hidden && !H.gust && hWhere == HW_HOME && abs(x - (int)H.x) <= 13 && y > H.y - 32 && y < H.y + 5; }
static bool heroChase(int x, int y) {
  if (hWhere != HW_HOME || H.hidden || hBusy() || H.act == A_KNOCK || H.act == A_TOUR || hDay == HD_BUILD || hDay == HD_NIGHT) return false;
  hChX = x, hChY = y, hChNew = false;
  sayEnd();
  hInterrupt(A_CHASE);
  hEmote(HE_BANG, 600);
  return true;
}
static void heroChaseMove(int x, int y) {  // parmak kalkmadan kaydı
  if (H.act != A_CHASE || (fabsf(x - hChX) < 12 && fabsf(y - hChY) < 12)) return;
  hChX = x, hChY = y, hChNew = true;
}
static bool hNapTouch() {  // uyurken dokunuldu
  if (H.act != A_CHASE || H.ph < 4) return false;
  if (H.ph < 6) hPh(6);
  return true;
}
// Parmağa en yakın basılabilecek yer: şeridin kendisi ya da bir kutunun, yazının üstü
static void hNearSpot(float tx, float ty, float& ox, float& oy) {
  ox = constrain(tx, 14.f, 306.f), oy = ST_FLOOR;
  float b = (ox - tx) * (ox - tx) + (oy - 11 - ty) * (oy - 11 - ty);
  if (!occBits) return;
  for (int y = 26; y <= SCR_H; y += 2) {
    float dy = y - 11 - ty;
    if (dy * dy >= b || (y > ST_FLOOR - 26 && y <= ST_FLOOR)) continue;
    for (int x = 8; x < SCR_W - 6; x += 4) {
      float d = (x - tx) * (x - tx) + dy * dy;
      if (d >= b || occAt(x, y - 2) || (y < SCR_H && !occAt(x, y)) || !hSolid(x, y) || !hFree(x - 7, y - 23, 15, 23)) continue;
      b = d, ox = x, oy = y;
    }
  }
}
static void hChaseAct(uint32_t pt) {
  float x, y;
  switch (H.ph) {
    case 0:  // nereye
      if (H.gust && !hTripTick()) return;  // yoldaydı: varsın
      if (!H.ground && pt < 60) return;
      hChNew = false;
      hNearSpot(hChX, hChY, x, y);
      if (y == ST_FLOOR && H.y == ST_FLOOR) {
        H.goal = x;
        return hPh(1);
      }
      if (fabsf(x - H.x) < 6 && y == H.y) return hPh(3);
      if (hTrip(x, y)) return hPh(2);
      hEmote(HE_ASK, 1200);  // yol yok
      return hPh(3);
    case 1:  // şeritte koşar
      if (hChNew) return hPh(0);
      if (hGo(H.goal, 2.6f)) hPh(3);
      return;
    case 2:  // esintiyle gider
      if (hTripTick()) hPh(hChNew ? 0 : 3);
      return;
    case 3:  // yanında bekler
      if (hChNew) return hPh(0);
      H.vx = 0;
      if (pt == 2) hFace(HF_HAPPY, 1800), hEmote(HE_HEART, 1300);
      if (H.ground) hPose(pt < 45 ? HP_CHEER : pt / 60 % 3 == 1 ? HP_SIT : HP_LOOKUP);
      if (swRunning && !pomoBreak && pt > 60) return hAct(A_COME);
      if (hIdleMs() > 8000) hPh(4);
      return;
    case 4:  // esner
      hPose(HP_STRETCH);
      H.face = HF_SLEEP, H.faceUntil = millis() + 300;
      if (hIdleMs() < 500) return hPh(6);
      if (pt > 50) hPh(5);
      return;
    case 5:  // uyur: dokunulana dek, en çok 20 dakika
      hPose(HP_SLEEP);
      H.face = HF_SLEEP, H.faceUntil = millis() + 300;
      if (pt % 70 == 10) hEmote(HE_Z, 1300);
      if (hIdleMs() < 500 || pt > 36000 || (swRunning && !pomoBreak)) hPh(6);
      return;
    default:  // uyanır
      if (!pt) H.emote = HE_NONE, H.face = HF_OPEN;
      hPose(pt < 34 ? HP_RUB : HP_STRETCH);
      if (pt > 80) hAct(A_COME);
      return;
  }
}

// ============================================================================
// Tırmanma: saatin, kutucuğun, yazının yanından üstüne çıkar, kenarda oturur, sarkar, atlar
// ============================================================================
static struct {
  int16_t x, y, hx, by;  // üstünde durulan yer; sarkarken x'i; tırmanmanın başladığı yer
  int8_t d;              // kenarın yönü: 1 sağ, -1 sol
} hEdge;
static bool hClimbing() { return H.act == A_CLIMB && ((H.ph >= 2 && H.ph <= 4) || H.ph == 6 || H.ph == 7); }  // hPhys çalışmaz (loop.h)
static bool hFindEdge() {
  int seen = 0;
  for (int y = 26; y < ST_FLOOR - 26; y += 2)
    for (int x = 8; x < SCR_W - 8; x += 2) {
      if (!occAt(x, y) || occAt(x, y - 2)) continue;
      for (int d = -1; d <= 1; d += 2) {
        if (occAt(x + 2 * d, y)) continue;                              // kenar değil
        int sx = d > 0 ? x - 5 : x + 6, hx = d > 0 ? x + 9 : x - 8;     // üstünde durulan yer, boşlukta asılı durulan yer
        if (sx < 8 || hx < 8 || hx > SCR_W - 8 || !hSolid(sx, y) || !hFree(sx - 7, y - 23, 15, 23) || !hFree(hx - 6, y - 22, 13, 44)) continue;
        int by = y + 22;
        while (by < ST_FLOOR && hFits(hx, by + 2)) by += 2;
        int w = by >= ST_FLOOR ? 6 : 1;  // yerden tırmanılabilen daha olası
        seen += w;
        if ((int)hRnd(seen) < w) hEdge.x = sx, hEdge.y = y, hEdge.hx = hx, hEdge.by = std::min(by, ST_FLOOR), hEdge.d = d;
      }
    }
  return seen > 0;
}
static bool hWallNear() { return occHit(hEdge.d > 0 ? hEdge.hx - 11 : hEdge.hx + 7, (int)H.y - 18, 4, 14); }
static void hClimbAct(uint32_t pt) {
  const float hangY = hEdge.y + 21;
  if (hClimbing()) {
    if (!hFits(H.x, H.y)) {  // saat değişti, yazı büyüdü: bırakır
      H.ground = false, H.vy = 0;
      return hAct(A_COME);
    }
    H.vx = 0, H.ground = false;
  }
  switch (H.ph) {
    case 0:
      if (!pt) {
        if (hBall.held == 1) ballDrop(0.8f, 0);
        if (!hFindEdge()) return hIdle(500);
        propsLeave();
      }
      if (hEdge.by >= ST_FLOOR) {
        if (hGo(hEdge.hx, 1.7f)) H.x = hEdge.hx, H.dir = -hEdge.d, hPuff(H.x, H.y, 5, hSnowOn() ? H_SNOW : H_GREY), hPh(2);
      } else if (hTrip(hEdge.hx, hEdge.by)) hPh(1);
      else hIdle(500);
      return;
    case 1:
      if (hTripTick()) H.dir = -hEdge.d, hPh(2);
      return;
    case 2:  // yukarı: duvara kadar sıçrar, sonra tırmanır
      if (hWallNear()) hPose(HP_CLIMB), H.y -= 0.7f;
      else hPose(HP_JUMP), H.y -= 2.4f;
      if (H.y <= hangY) H.y = hangY, hPh(3);
      return;
    case 3:  // kenara tutunur
      hPose(HP_HANG);
      if (pt == 10) hFace(HF_WOW, 900);
      if (pt > 55) hPh(4);
      return;
    case 4:  // kendini çeker
      hPose(H.y > hEdge.y + 6 ? HP_CLIMB : HP_CROUCH);
      if (H.y > hEdge.y) H.y = std::max<float>(H.y - 1.3f, hEdge.y);
      else {
        H.x -= hEdge.d * 1.4f;
        if ((H.x - hEdge.x) * hEdge.d <= 0) H.x = hEdge.x, H.ground = true, hFace(HF_HAPPY, 2200), hPh(5), H.goal = 170 + hRnd(220);
      }
      return;
    case 5:  // yukarıda: el sallar, kenarda oturur
      H.vx = 0;
      if (!H.ground) return;
      H.dir = hEdge.d;
      if (pt == 45) H.x = hEdge.x + hEdge.d * 5;  // tam kenara oturur, bacakları boşlukta
      hPose(pt < 45 ? HP_WAVE : HP_LEDGE);
      if (pt % 80 == 60) H.ex = (int)hRnd(3) - 1;
      if (pt > H.goal) {
        H.ex = 0;
        if (H.y != hEdge.y || fabsf(H.x - hEdge.x) > 6 || !hFree(hEdge.hx - 6, hEdge.y - 22, 13, 44)) return hAct(A_COME);  // yer değişti
        hPh(6);
      }
      return;
    case 6:  // kenardan aşağı iner
      H.dir = -hEdge.d;
      hPose(HP_CROUCH);
      if ((hEdge.hx - H.x) * hEdge.d > 0) H.x += hEdge.d * 1.4f;
      else {
        H.x = hEdge.hx, H.y += 1.3f;
        hPose(HP_HANG);
        if (H.y >= hangY) H.y = hangY, hPh(7);
      }
      return;
    case 7:  // sarkar, sallanır
      hPose(HP_HANG);
      if (pt == 8) hFace(HF_HAPPY, 2600);
      if (pt > 90) hPh(8), H.vy = 0;
      return;
    default:  // bırakır
      if (!H.ground) hPose(HP_FALL);
      else {
        hPuff(H.x, H.y, 4, H.y == ST_FLOOR && hSnowOn() ? H_SNOW : H_GREY);
        if (H.y == ST_FLOOR) hIdle(1000);
        else hAct(A_COME);
      }
      return;
  }
}

// ============================================================================
// Odanın ışığı (GPIO34). Sensörün ölçeği karttan karta değişir, bazılarında hiç oynamaz: mutlak değere değil,
// gördüğü en karanlık ile en aydınlık arasındaki yere bakılır. Fark küçükse hiçbir şey yapılmaz.
// ============================================================================
struct HeroLux {
  float a, lo, hi;
  uint8_t dark, hold;  // dark: 1 karanlık, 0 aydınlık, 2 bilinmiyor
  uint16_t n;
  HeroLux() : a(-1), lo(0), hi(0), dark(2), hold(0), n(0) {}
  uint8_t step(int pct) {  // yarım saniyede bir; dönüş: 1 karardı, 2 aydınlandı
    if (a < 0) {
      a = lo = hi = pct;
      return 0;
    }
    a += (pct - a) * 0.35f;
    lo = std::min(lo, a), hi = std::max(hi, a);
    if (++n % 120 == 0) {  // uçları yavaşça unutur
      if (lo < a) lo += 0.4f;
      if (hi > a) hi -= 0.4f;
    }
    if (hi - lo < 30) return 0;
    float k = (a - lo) / (hi - lo);
    uint8_t d = k < 0.35f ? 1 : k > 0.65f ? 0 : dark;
    if (d == dark) hold = 0;
    else if (++hold >= 4) {  // 2 saniye sürerse
      hold = 0, dark = d;
      return d ? 1 : 2;
    }
    return 0;
  }
};
static HeroLux hLux;
static uint8_t hLuxEv = 0;      // bekleyen olay
static uint32_t hLuxAt = 0;
static bool hPeekRub = false;   // gece ışık açıldı: kapıdan gözünü ovuşturarak bakar
static void hLuxTick(uint32_t ms) {
  static uint32_t last = 0;
  if (ms - last < 500) return;
  last = ms;
  uint8_t e = hLux.step(sysLightPct());
  if (e) hLuxEv = e, hLuxAt = ms;
}

// ============================================================================
// Pomodoro ödülü
// ============================================================================
static void hPomoLoad() {
  Lock l;
  prefs.begin("kedi", true);
  uint16_t v = prefs.getUShort("pomo", 0);
  prefs.end();
  hPomoDay = v >> 6, hPomoN = hPomoShown = v & 63;
}
static void hPomoDayCheck() {  // ertesi gün: yer temizlenir
  if (!hNowOk || !hPomoN || !hPomoDay || hPomoDay == hNow.tm_yday + 1) return;
  hPomoN = hPomoShown = 0, hStripPoke = 2;
}
static void heroPomoDone() {  // main.cpp: bir pomodoro bitti
  struct tm t;
  uint16_t d = localNow(t) ? t.tm_yday + 1 : hPomoDay;
  if (d != hPomoDay) hPomoN = hPomoShown = 0;
  hPomoDay = d;
  if (hPomoN < 63) hPomoN++;
  Lock l;
  prefs.begin("kedi", false);
  prefs.putUShort("pomo", hPomoDay << 6 | hPomoN);
  prefs.end();
}

// ============================================================================
// Olaylar: uygun olunca bir işe dönüşür (ana ekranda, her karede)
// ============================================================================
static void hSenseTick() {
  static uint16_t wait = 0;
  hPomoDayCheck();
  uint32_t ms = millis();
  // pomodoro: nesneyi götürüp koyar; 40 saniye uygun olmazsa kendiliğinden durur
  if (hPomoShown < hPomoN) {
    if (hPomoN - hPomoShown > 1) hPomoShown = hPomoN - 1, hStripPoke = 2;  // başka ekrandayken birikenler
    if (H.act == A_GIFT) wait = 0;
    else if (hPomoN > GIFT_MAX || ++wait > 1200) hPomoShown = hPomoN, hStripPoke = 2, wait = 0;
    else if (hFreeNow()) {
      wait = 0;
      return hInterrupt(A_GIFT);
    }
  }
  if (hLuxEv && ms - hLuxAt > 120000) hLuxEv = 0;  // uzun bir parkurdaysa bitince fark eder
  if (hLuxEv) {
    uint8_t e = hLuxEv;
    if (hDay == HD_NIGHT || hDay == HD_MELT) {
      hLuxEv = 0;
      if (e == 2 && H.act == A_SLEEP && hDay == HD_NIGHT) hPeekRub = true, hAct(A_PEEK);
    } else if (hDay != HD_DAY) hLuxEv = 0;
    else if (H.act == A_STUDY) {  // okurken: kandili yanına koyar
      hLuxEv = 0;
      if (e == 1 && !propFind(PK_LAMP)) propAdd(PK_LAMP, (int)H.x - 18, 4 * 3600000UL);
    } else if (hFreeNow()) {
      hLuxEv = 0;
      return hInterrupt(e == 1 ? A_DARK : A_LIGHT);
    }
  }
  if (hLux.dark != 1)
    if (HeroProp* p = propFind(PK_LAMP)) p->leave = true;  // aydınlandı: söner
  static uint32_t netAt = 0;
  uint32_t w = wifiNewAt;
  if (w && ms - w > 300000) wifiNewAt = 0;
  else if (w && hDay == HD_DAY && H.act == A_IDLE && hFreeNow() && !swRunning && (!netAt || ms - netAt > 600000)) {
    netAt = ms | 1;
    hInterrupt(A_NET);
  }
}

static void hSenseAct(uint32_t t, uint32_t pt) {
  H.vx = 0;
  switch (H.act) {
    case A_DARK:  // esner, kandilini yakar, yanına oturur
      if (H.ph == 0) {
        hPose(HP_STRETCH);
        H.face = HF_SLEEP, H.faceUntil = millis() + 200;
        if (pt == 8) hEmote(HE_Z, 1500);
        if (pt > 58) hPh(1);
      } else if (H.ph == 1) {
        hPose(HP_HOLD), H.hold = HI_LAMP;
        if (pt == 6) for (int i = 0; i < 6; i++) hSpark(H.x + H.dir * 8, H.y - 10, hRf(-1, 1), hRf(-1.2f, 0), 12, 1, H_WARM);
        if (pt > 34) hPh(2);
      } else if (H.ph == 2) {
        hPose(HP_CROUCH);
        if (pt < 10) H.hold = HI_LAMP;
        else if (pt == 10) {
          H.hold = HI_NONE;
          if (HeroProp* p = propFind(PK_LAMP)) p->x = (int)H.x + H.dir * 13;
          else if ((p = propAdd(PK_LAMP, (int)H.x + H.dir * 13, 4 * 3600000UL))) p->grow = 8;
        }
        if (pt > 22) hPh(3);
      } else {
        hPose(HP_SIT);
        if (pt % 90 == 40) H.ex = (int)hRnd(3) - 1;
        if (pt > 220) H.ex = 0, hIdle(800);
      }
      return;
    case A_LIGHT:  // gözünü ovuşturur
      if (t < 50) {
        hPose(HP_RUB);
        H.face = HF_BLINK, H.faceUntil = millis() + 200;
      } else {
        hPose(HP_STRETCH);
        if (t == 50) H.face = HF_OPEN, hFace(HF_WOW, 900);
        if (t > 95) hIdle(900);
      }
      return;
    case A_GIFT:  // nesneyi başının üstünde getirir, yerine koyar
      if (H.ph == 0) {
        hPose(HP_CROUCH);
        if (!pt) hEmote(HE_STAR, 1300);
        if (pt % 5 == 0) hSpark(H.x + hRf(-8, 8), H.y - 4, hRf(-0.8f, 0.8f), -1.f, 12, 1, H_WARM);
        if (pt > 26) hPh(1);
      } else if (H.ph == 1) {
        H.hold = HI_GIFT;
        if (hGo(giftX(hPomoShown) + (H.x < giftX(hPomoShown) ? -12 : 12), 1.1f) || pt > 400) H.dir = giftX(hPomoShown) > H.x ? 1 : -1, hPh(2);
        else hPose(HP_CARRY);
      } else if (H.ph == 2) {
        hPose(HP_CROUCH);
        if (pt == 8) {
          H.hold = HI_NONE, hStripPoke = 2;
          if (hPomoShown < hPomoN) hPuff(giftX(hPomoShown++), ST_FLOOR, 4, H_GREY);
        }
        if (pt > 18) hPh(3);
      } else {
        hPose(HP_CHEER);
        if (!pt) hFace(HF_HAPPY, 2400), say(String((int)hPomoShown) + ". pomodoro bitti!", 3500);
        if (pt > 70) hIdle(1000);
      }
      return;
    default:  // A_NET: yeni ağ. Yönü bilinemez; ekranın Wi-Fi simgesine doğru bakar
      H.dir = 1, H.ex = 1;
      hPose(t < 24 ? HP_STAND : HP_LOOKUP);
      if (t >= 24) H.ey = -1;
      if (!t) hEmote(HE_ASK, 1400);
      if (t == 30) {
        String s;
        {
          Lock l;
          s = wifiNewSsid;
        }
        wifiNewAt = 0;
        say("Yeni ağ: " + fit(s, F_XS, 110), 4500);
      }
      if (t > 160) H.ex = H.ey = 0, hIdle(900);
      return;
  }
}
#endif
