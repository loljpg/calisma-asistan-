#pragma once
// DAXEN VANE sistem katmanı · Klima: kızılötesi LED'den gönderme, IR alıcıdan öğrenme.
// Kütüphane IRremoteESP8266 2.8.6 (platformio.ini; yalnızca klima protokolleri derlenir: -D_IR_ENABLE_DEFAULT_=false).
// Uygulama apps/klima.h, hesaplar core/klimacalc.h. Ayrıntı: docs/klima.md.
//  - LED IO27'de (CN1). Direnç yoksa akımı pinin sürme gücü sınırlar: varsayılan en düşük kademe (GPIO_DRIVE_CAP_0).
//    Kütüphane her gönderişte pinMode çağırır; sürme gücü alanına dokunmaz, yine de her seferinde yeniden yazılır.
//  - Gönderme yazılımla (38 kHz, gecikmeli döngü): bir klima sinyali 0,1–0,4 sn arayüzü bekletir, kabul edilir.
//  - Alıcı yalnızca "Öğren" ekranı açıkken çalışır: 1024 kenarlık ara bellek (2 KB) ve zamanlayıcı 2.
//  - DS3231 pilli saat de IO27'yi (SCL) kullanır: takılıysa (dsState > 0) LED'e hiç dokunulmaz.
// main.cpp'den sırayla eklenir (tek çeviri birimi); kendinden önceki dosyalardaki tanımları kullanır.
#include <IRremoteESP8266.h>
#include <IRsend.h>
#include <IRrecv.h>
#include <IRac.h>
#include <IRutils.h>
#include <driver/gpio.h>

// core/klimacalc.h kütüphanenin numaralarını kullanır: sürüm değişirse burada durur
static_assert((int)decode_type_t::LG == KLMP_LG && (int)decode_type_t::COOLIX == KLMP_COOLIX, "IR protokol numarası");
static_assert((int)decode_type_t::DAIKIN == KLMP_DAIKIN && (int)decode_type_t::KELVINATOR == KLMP_KELVINATOR, "IR protokol numarası");
static_assert((int)decode_type_t::MITSUBISHI_AC == KLMP_MITSUBISHI && (int)decode_type_t::GREE == KLMP_GREE, "IR protokol numarası");
static_assert((int)decode_type_t::TOSHIBA_AC == KLMP_TOSHIBA && (int)decode_type_t::FUJITSU_AC == KLMP_FUJITSU, "IR protokol numarası");
static_assert((int)decode_type_t::MIDEA == KLMP_MIDEA && (int)decode_type_t::HAIER_AC == KLMP_HAIER, "IR protokol numarası");
static_assert((int)decode_type_t::HITACHI_AC == KLMP_HITACHI && (int)decode_type_t::HAIER_AC_YRW02 == KLMP_HAIER_YRW02, "IR protokol numarası");
static_assert((int)decode_type_t::WHIRLPOOL_AC == KLMP_WHIRLPOOL && (int)decode_type_t::SAMSUNG_AC == KLMP_SAMSUNG, "IR protokol numarası");
static_assert((int)decode_type_t::ELECTRA_AC == KLMP_ELECTRA && (int)decode_type_t::PANASONIC_AC == KLMP_PANASONIC, "IR protokol numarası");
static_assert((int)decode_type_t::LG2 == KLMP_LG2 && (int)decode_type_t::DAIKIN2 == KLMP_DAIKIN2, "IR protokol numarası");
static_assert((int)decode_type_t::VESTEL_AC == KLMP_VESTEL && (int)decode_type_t::TCL112AC == KLMP_TCL, "IR protokol numarası");
static_assert((int)decode_type_t::SHARP_AC == KLMP_SHARP && (int)decode_type_t::BOSCH144 == KLMP_BOSCH, "IR protokol numarası");

static IRrecv* irRx = nullptr;

static bool irClash() { return dsState > 0; }  // pilli saat takılı: IO27 onun SCL'si

static void irDrive(uint8_t pwr) {
  gpio_set_drive_capability((gpio_num_t)PIN_IR_TX,
                            pwr >= KLMW_HIGH ? GPIO_DRIVE_CAP_3 : pwr == KLMW_MID ? GPIO_DRIVE_CAP_1 : GPIO_DRIVE_CAP_0);
}
static void irPinPrep(uint8_t pwr) {
  pinMode(PIN_IR_TX, OUTPUT);
  digitalWrite(PIN_IR_TX, LOW);
  irDrive(pwr);
}
static void irPinIdle() { digitalWrite(PIN_IR_TX, LOW); }  // LED sönük; çıkış düşükte kalır

static bool irSupported(int16_t proto) { return proto >= 0 && IRac::isProtocolSupported((decode_type_t)proto); }

static stdAc::state_t irToLib(const KlmState& k) {
  stdAc::state_t s;
  IRac::initState(&s);
  s.protocol = (decode_type_t)k.proto;
  s.model = k.model;
  s.power = k.power;
  static const stdAc::opmode_t M[KLMM_N] = {stdAc::opmode_t::kAuto, stdAc::opmode_t::kCool, stdAc::opmode_t::kHeat,
                                          stdAc::opmode_t::kDry, stdAc::opmode_t::kFan};
  static const stdAc::fanspeed_t F[KLMF_N] = {stdAc::fanspeed_t::kAuto, stdAc::fanspeed_t::kLow, stdAc::fanspeed_t::kMedium,
                                            stdAc::fanspeed_t::kHigh};
  s.mode = M[k.mode < KLMM_N ? k.mode : KLMM_COOL];
  s.degrees = k.temp;
  s.celsius = true;
  s.fanspeed = F[k.fan < KLMF_N ? k.fan : KLMF_AUTO];
  s.swingv = k.swing ? stdAc::swingv_t::kAuto : stdAc::swingv_t::kOff;
  s.swingh = stdAc::swingh_t::kOff;
  s.turbo = k.turbo;
  s.quiet = k.quiet;
  s.beep = true;  // klima "bip" etsin: arama modunda hangi markanın tuttuğu duyulur
  return s;
}

static void irFromLib(const stdAc::state_t& s, KlmState& k) {
  k.proto = (int16_t)s.protocol;
  k.model = s.model;
  k.power = s.power;
  switch (s.mode) {
    case stdAc::opmode_t::kAuto: k.mode = KLMM_AUTO; break;
    case stdAc::opmode_t::kHeat: k.mode = KLMM_HEAT; break;
    case stdAc::opmode_t::kDry: k.mode = KLMM_DRY; break;
    case stdAc::opmode_t::kFan: k.mode = KLMM_FAN; break;
    case stdAc::opmode_t::kCool: k.mode = KLMM_COOL; break;
    default: break;  // kOff: kip bilinmiyor, olduğu gibi
  }
  if (s.celsius && s.degrees >= 10 && s.degrees <= 40) k.temp = (uint8_t)(s.degrees + 0.5f);
  switch (s.fanspeed) {
    case stdAc::fanspeed_t::kMin:
    case stdAc::fanspeed_t::kLow: k.fan = KLMF_LOW; break;
    case stdAc::fanspeed_t::kMedium:
    case stdAc::fanspeed_t::kMediumHigh: k.fan = KLMF_MID; break;
    case stdAc::fanspeed_t::kHigh:
    case stdAc::fanspeed_t::kMax: k.fan = KLMF_HIGH; break;
    default: k.fan = KLMF_AUTO; break;
  }
  k.swing = s.swingv != stdAc::swingv_t::kOff;
  k.turbo = s.turbo;
  k.quiet = s.quiet;
  k.fix();
}

static uint8_t irSend(const KlmState& k, const KlmState* prev, uint8_t pwr) {
  if (k.proto < 0) return KLMS_NOBRAND;
  if (!irSupported(k.proto)) return KLMS_UNSUP;
  if (irClash()) return KLMS_CLASH;
  irPinPrep(pwr);
  IRac ac(PIN_IR_TX);
  stdAc::state_t want = irToLib(k), before;
  const stdAc::state_t* pp = nullptr;
  if (prev && prev->proto == k.proto) {
    before = irToLib(*prev);
    pp = &before;
  }
  irDrive(pwr);
  bool ok = ac.sendAc(want, pp);
  irPinIdle();
  return ok ? KLMS_OK : KLMS_UNSUP;
}

static uint8_t irSendRaw(const KlmRaw& r, uint8_t pwr) {
  if (irClash()) return KLMS_CLASH;
  if (r.us.empty()) return KLMS_UNSUP;
  irPinPrep(pwr);
  IRsend tx(PIN_IR_TX);
  tx.begin();
  irDrive(pwr);
  tx.sendRaw(r.us.data(), r.us.size(), r.khz);
  irPinIdle();
  return KLMS_OK;
}

// 50 ms yanık, 50 ms sönük (38 kHz): telefon kamerasında mor yanıp söner
static uint8_t irBlink(uint8_t pwr, int ms) {
  if (irClash()) return KLMS_CLASH;
  KlmRaw r;
  for (int t = 0; t + 100 <= ms && (int)r.us.size() + 2 <= KLM_RAW_MAX; t += 100) {
    r.us.push_back(50000);
    r.us.push_back(50000);
  }
  if (!r.us.empty()) r.us.pop_back();  // son boşluk gönderilmez
  return irSendRaw(r, pwr);
}

static bool irRxIdleHigh() {
  pinMode(PIN_IR_RX, INPUT);
  int hi = 0;
  for (int i = 0; i < 20; i++) {
    hi += digitalRead(PIN_IR_RX) == HIGH;
    delayMicroseconds(500);
  }
  return hi == 20;
}

static bool irLearnOn() { return irRx != nullptr; }

static bool irLearnStart() {
  if (irRx) return true;
  if (sysHeapMaxAlloc() < KLM_RAW_MAX * 2 + 4096) return false;
  irRx = new IRrecv(PIN_IR_RX, KLM_RAW_MAX, 50, false, IR_RX_TIMER);  // 50 ms: klimaların çerçeve arası boşluğu sığsın
  irRx->setUnknownThreshold(KLM_RAW_MIN);
  irRx->enableIRIn();
  sysLog("klima", "alıcı açıldı (IO35)");
  return true;
}

static void irLearnStop() {
  if (!irRx) return;
  delete irRx;  // kesmeyi ve zamanlayıcıyı kapatır, ara belleği bırakır
  irRx = nullptr;
}

static int irLearnPoll(KlmCapture& c) {
  if (!irRx) return 0;
  decode_results res;
  if (!irRx->decode(&res)) return 0;
  c = KlmCapture();
  c.overflow = res.overflow;
  c.proto = (int16_t)res.decode_type;
  c.bits = res.bits;
  c.raw.khz = 38;
  for (uint16_t i = 1; i < res.rawlen && (int)c.raw.us.size() < KLM_RAW_MAX; i++) {
    uint32_t us = (uint32_t)res.rawbuf[i] * kRawTick;
    c.raw.us.push_back(us > 65535 ? 65535 : us);
  }
  if (c.raw.us.size() % 2 == 0 && !c.raw.us.empty()) c.raw.us.pop_back();
  if (c.proto >= 0 && IRac::isProtocolSupported(res.decode_type)) {
    stdAc::state_t st;
    if (IRAcUtils::decodeToState(&res, &st)) {
      irFromLib(st, c.state);
      c.isAc = klmKnown(c.state.proto);
    }
  }
  irRx->resume();
  return 1;
}
