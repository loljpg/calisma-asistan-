#pragma once
// DAXEN VANE sistem katmanı · SD karttan güncelleme.
// main.cpp'den sırayla eklenir (tek çeviri birimi); kendinden önceki dosyalardaki tanımları kullanır.

// ============================================================================
// SD karttan güncelleme (açılışta)
// ============================================================================
// Kartın kökündeki update.bin, firmware.bin ya da firmware-<model>.bin dosyası yazılımın
// içindeki "CSFW:<model>:<sürüm>;" işaretiyle tanınır. Yalnızca aynı modelin daha yeni sürümü
// yüklenir; işlenen dosyanın adı değiştirilir ki her açılışta tekrar denenmesin:
//   .yuklendi  yüklendi        .eski  aynı ya da eski sürüm (işaretsiz eski dosyalar da)
//   .bad       başka model ya da uygulama dosyası değil (ör. ilk-kurulum dosyası)
// pat: 5 harfli işaret başı ("CSFW:" bu yazılım, "DXMU:" müzik oturumunun yazılımı; core/fwmark.h)
static bool sdFindMarker(File& f, String& variant, int& build, const char* pat = "CSFW:") {
  FwMark mk(pat);
  uint8_t buf[512];
  size_t r;
  while ((r = f.read(buf, sizeof buf)) > 0)
    if (mk.feed(buf, r)) {
      variant = mk.variant;
      build = mk.build;
      return true;
    }
  return false;
}

static void sdRenameDone(const char* name, const char* suffix) {
  String to = String(name) + suffix;
  if (SD.exists(to)) SD.remove(to);
  if (!SD.rename(String(name), to)) SD.remove(name);
}

static void sdTryUpdate() {
  if (!sdOk) return;
  static const char* names[] = {"/update.bin", "/firmware.bin", "/firmware-" FW_VARIANT ".bin", SD_DIR "/update.bin"};
  for (const char* name : names) {
    if (!SD.exists(name)) continue;
    File f = SD.open(name, FILE_READ);
    if (!f) continue;
    size_t size = f.size();
    int magic = f.read();
    String variant;
    int build = -1;
    bool marked = magic == 0xE9 && size > 100000 && sdFindMarker(f, variant, build);
    f.close();
    if (magic != 0xE9 || (marked && variant != FW_VARIANT)) {
      sdRenameDone(name, ".bad");
      continue;
    }
    if (!marked || build <= FW_BUILD) {
      sdRenameDone(name, ".eski");
      continue;
    }
    f = SD.open(name, FILE_READ);
    if (!f) continue;
    esp_ota_mark_app_valid_cancel_rollback();
    otaProgress = 0;
    uiOtaProgress();
    bool ok = Update.begin(size, U_FLASH);
    if (ok) {
      Update.onProgress([](size_t cur, size_t total) {
        if (total) otaProgress = (int)((uint64_t)cur * 100 / total);
        uiOtaProgress();
      });
      ok = Update.writeStream(f) == size && Update.end(true);
    }
    f.close();
    if (ok) {
      sysLog("güncelleme", "SD'den yüklendi: " + String(name));
      sdRenameDone(name, ".yuklendi");
      otaProgress = 100;
      uiOtaProgress();
      delay(800);
      ESP.restart();
    }
    Update.abort();
    otaProgress = -1;
    sysLog("güncelleme", "SD'den yüklenemedi: " + String(name));
    sdRenameDone(name, ".bad");
    fillBg(0, 0, SCR_W, SCR_H);
    text("SD'den güncelleme olmadı", 160, 100, F_MD, C_TEXT, C_BG, MC_DATUM);
    text("Dosya bozuk olabilir; eski sürümle devam", 160, 128, F_SM, C_TEXT2, C_BG, MC_DATUM);
    delay(3000);
    return;
  }
}
