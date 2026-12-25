#pragma once
// Elle yazı klavyesi: ayarlar (NVS "klavye") ve öğrenilen yazılışlar (SD: /daxen/sys/elyazisi.bin).
// Dosya: "DXEL", ağın kimliği (hw_model.h HW_MODEL_ID), sonra HwOwn kayıtları (132 bayt). Ağ değişince eski
// örnekler geçersizdir; dosya baştan başlar. SD yoksa örnekler kart açık kaldıkça durur.
#include <SD.h>
#define KV_OWN_FILE "/daxen/sys/elyazisi.bin"

static void kvLoadSet() {
  prefs.begin("klavye", true);
  kvSet.layout = prefs.getUChar("duzen", KL_TR) == KL_EN ? KL_EN : KL_TR;
  kvSet.wait = std::min<uint8_t>(prefs.getUChar("bekle", 1), 2);
  kvSet.autoCap = prefs.getBool("buyuk", true);
  kvSet.bar = constrain(prefs.getUChar("boy", 62), 30, 92);
  prefs.end();
}
static void kvSaveSet() {
  prefs.begin("klavye", false);
  prefs.putUChar("duzen", kvSet.layout);
  prefs.putUChar("bekle", kvSet.wait);
  prefs.putBool("buyuk", kvSet.autoCap);
  prefs.putUChar("boy", kvSet.bar);
  prefs.end();
}

static void kvOwnHead(File& f) {
  uint32_t id = HW_MODEL_ID;
  f.write((const uint8_t*)"DXEL", 4);
  f.write((const uint8_t*)&id, 4);
}
static void kvOwnRewrite() {
  if (!sdOk) return;
  if (!SD.exists("/daxen")) SD.mkdir("/daxen");
  if (!SD.exists("/daxen/sys")) SD.mkdir("/daxen/sys");
  File f = SD.open(KV_OWN_FILE, FILE_WRITE);
  if (!f) return;
  kvOwnHead(f);
  for (int i = 0; i < kvOwnN; i++)
    if (kvOwn[i].ch) f.write((const uint8_t*)&kvOwn[i], sizeof(HwOwn));
  f.close();
}
// Yeni örnek dosyanın sonuna eklenir (yerine geçtiği eski örnek dosyada durur; okurken sırayla eskisini bastırır)
static void kvOwnAppend(const HwOwn& o) {
  if (!sdOk) return;
  if (!SD.exists(KV_OWN_FILE)) return kvOwnRewrite();
  File f = SD.open(KV_OWN_FILE, FILE_APPEND);
  if (!f) return;
  f.write((const uint8_t*)&o, sizeof o);
  f.close();
}
static void kvOwnLoad() {
  kvOwnN = 0;
  if (!sdOk) return;
  File f = SD.open(KV_OWN_FILE, FILE_READ);
  if (!f) return;
  uint8_t h[8];
  uint32_t id = HW_MODEL_ID;
  if (f.read(h, 8) != 8 || memcmp(h, "DXEL", 4) || memcmp(h + 4, &id, 4)) {
    f.close();
    return kvOwnRewrite();
  }
  HwOwn o;
  int n = 0;
  auto saved = kvSaved;
  kvSaved = nullptr;
  while (f.read((uint8_t*)&o, sizeof o) == (int)sizeof o) {
    n++;
    if ((hwIdx(o.ch) >= 0 || (o.ch >= '0' && o.ch <= '9')) && o.mark <= 3) kvLearn(o.ch, o.mark, o.v);
  }
  kvSaved = saved;
  f.close();
  if (n > kvOwnN + 60) kvOwnRewrite();  // çok eski kayıt birikti
}
