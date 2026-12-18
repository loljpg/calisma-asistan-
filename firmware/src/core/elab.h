#pragma once
// DAXEN VANE · El Laboratuvarı eşleştirmesi (docs/firebase.md "device/elab").
// Ayarlar → Bulut hesabı → "El Lab'a bağla" ekranındaki QR: http://<kartın IP'si>/el?c=<KOD>.
// Kod 10 harf, 5 dakika geçerli, bir kez kullanılır; 5 yanlış denemede silinir. Doğru kodla gelen
// tarayıcı El Laboratuvarı'na yönlendirilir; adresin # sonrasında veritabanı adresi, Web API anahtarı,
// uid, eşleşme kimliği (s) ve kartın 1 saatlik kimlik belgesi (t) vardır. Şifre ve yenileme anahtarı
// hiçbir zaman verilmez. Kart belgesini yeniledikçe device/elab'a yazar; site oradan yenisini alır.
// Her yeni eşleşme yeni bir s üretir (önceki tablet bırakılır); "Bağlantıyı kes" düğümü siler.

static const uint32_t ELAB_CODE_MS = 5UL * 60UL * 1000UL;
static const char ELAB_SITE[] = "https://el-laboratuvari.vercel.app/";

static String elabRand(int n, const char* abc) {
  String s;
  size_t k = strlen(abc);
  for (int i = 0; i < n; i++) s += abc[esp_random() % k];
  return s;
}

static String elabNewCode() {
  String c = elabRand(10, "ABCDEFGHJKMNPQRSTUVWXYZ23456789");
  Lock l;
  strncpy(elabCode, c.c_str(), sizeof elabCode - 1);
  elabCode[sizeof elabCode - 1] = 0;
  elabCodeUntil = millis() + ELAB_CODE_MS;
  elabCodeFails = 0;
  return c;
}

static void elabCodeClear() {
  Lock l;
  elabCode[0] = 0;
}

// Kodun kalan süresi (ms); kod yoksa ya da bittiyse 0
static uint32_t elabCodeLeft() {
  Lock l;
  if (!elabCode[0]) return 0;
  int32_t d = (int32_t)(elabCodeUntil - millis());
  return d > 0 ? (uint32_t)d : 0;
}

static uint32_t elabPairedAtGet() {
  Lock l;
  return elabPairedAt;
}

static bool elabPaired() {
  Lock l;
  return elabSid.length() > 0;
}

// Web isteğindeki kod: doğruysa eşleşme kurulur ve kimliği döner; değilse boş döner, why nedeni söyler.
// Kart buluta girmemişse kod harcanmaz.
static String elabClaim(const String& code, String* why) {
  Lock l;
  if (!elabCode[0]) {
    if (why) *why = "Kod yok ya da kullanıldı. Kartta yeni kod al.";
    return "";
  }
  if ((int32_t)(millis() - elabCodeUntil) >= 0) {
    elabCode[0] = 0;
    if (why) *why = "Kodun süresi doldu. Kartta yeni kod al.";
    return "";
  }
  size_t n = strlen(elabCode);
  uint8_t diff = code.length() != n;
  for (size_t i = 0; i < n; i++) diff |= (uint8_t)(i < code.length() ? code[i] : 0) ^ (uint8_t)elabCode[i];
  if (diff) {
    if (++elabCodeFails >= 5) elabCode[0] = 0;
    if (why) *why = "Kod yanlış.";
    return "";
  }
  if (!elabTok.length() || !elabUid.length()) {
    if (why) *why = "Kart buluta bağlı değil. Ayarlar → Bulut hesabı'nı kontrol et.";
    return "";
  }
  elabCode[0] = 0;  // tek kullanımlık
  elabSid = elabRand(16, "0123456789abcdef");
  prefs.begin("cs", false);
  prefs.putString("elab", elabSid);
  prefs.end();
  elabPubWant = true;
  elabDelWant = false;
  elabPairedAt = millis() | 1;
  return elabSid;
}

static void elabUnpair() {
  Lock l;
  elabSid = "";
  elabCode[0] = 0;
  elabPubWant = false;
  elabDelWant = true;
  elabPairedAt = 0;
  prefs.begin("cs", false);
  prefs.remove("elab");
  prefs.end();
}

static String elabUrlEnc(const String& s) {
  String o;
  const char* hex = "0123456789ABCDEF";
  for (size_t i = 0; i < s.length(); i++) {
    uint8_t c = s[i];
    if (isalnum(c) || c == '-' || c == '_' || c == '.' || c == '~') o += (char)c;
    else {
      o += '%';
      o += hex[c >> 4];
      o += hex[c & 15];
    }
  }
  return o;
}

// Yönlendirme adresi (eşleşme kurulduktan sonra): ELAB_SITE#daxen=1&db=…&k=…&u=…&s=…&exp=…&t=…
static String elabRedirectUrl(const String& sid) {
  Lock l;
  char exp[24];
  snprintf(exp, sizeof exp, "%lld", elabTokExp);
  return String(ELAB_SITE) + "#daxen=1&db=" + elabUrlEnc(cfg.dbUrl) + "&k=" + elabUrlEnc(cfg.apiKey) + "&u=" + elabUrlEnc(elabUid) +
         "&s=" + sid + "&exp=" + exp + "&t=" + elabUrlEnc(elabTok);
}
