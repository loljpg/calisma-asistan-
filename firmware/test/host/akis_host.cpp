// Akış oturumunun kart tarafı bilgisayarda: telefondaki Java koduyla (muzik-kopru) birlikte denenir (run.sh akis).
//   akis_host kodek <ham> <kodlu>               kodlayıcı ↔ çözücü: SNR
//   akis_host kart <port> <kayıp %> <gecikme ms> <ham> <halka>  gerçek UDP: AkisKopru.java yollar, burası 44,1 kHz'le tüketir
//   akis_host birim                             ayrıştırma, bozuk paketler
#include <arpa/inet.h>
#include <fcntl.h>
#include <math.h>
#include <sys/socket.h>
#include <unistd.h>
#include <chrono>
#include <cstdio>
#include <cstdlib>
#include <deque>
#include <vector>
#include "akis/proto.h"

static int fails = 0;
static void chk(bool ok, int line, const char* what) {
  if (!ok) printf("HATA akis_host.cpp:%d: %s\n", line, what), fails++;
}
#define CHECK(x) chk((x), __LINE__, #x)

static std::vector<int16_t> readPcm(const char* p) {
  std::vector<int16_t> v;
  FILE* f = fopen(p, "rb");
  if (!f) return v;
  fseek(f, 0, SEEK_END);
  v.resize(ftell(f) / 2);
  fseek(f, 0, SEEK_SET);
  v.resize(fread(v.data(), 2, v.size(), f));
  fclose(f);
  return v;
}
static double snr(const int16_t* a, const int16_t* b, size_t n) {
  double s = 0, e = 0;
  for (size_t i = 0; i < n; i++) s += (double)a[i] * a[i], e += ((double)a[i] - b[i]) * ((double)a[i] - b[i]);
  return 10 * log10((s + 1) / (e + 1));
}

static int kodek(char** v) {
  std::vector<int16_t> in = readPcm(v[0]), out;
  FILE* f = fopen(v[1], "rb");
  static AkDecoder d;
  d.reset();
  uint32_t n, w[64];
  long frames = 0, words = 0;
  while (f && fread(&n, 4, 1, f) == 1 && n <= 64 && fread(w, 4, n, f) == n) {
    int16_t p[512];
    d.frame(w, n, p);
    out.insert(out.end(), p, p + 512);
    frames++, words += n;
  }
  if (f) fclose(f);
  size_t N = out.size() > 512 ? std::min(in.size(), out.size() - 512) : 0;
  double r = snr(in.data(), out.data() + 512, N);
  printf("%ld çerçeve, %.0f kbps, SNR %.1f dB, bozuk %u\n", frames, words * 32.0 / std::max(1L, frames) * 44100 / 256 / 1000, r, d.bad);
  CHECK(frames > 100 && d.bad == 0);
  CHECK(r > 20);
  return fails ? 1 : 0;
}

static uint32_t nowMs() {
  static auto t0 = std::chrono::steady_clock::now();
  return (uint32_t)std::chrono::duration_cast<std::chrono::milliseconds>(std::chrono::steady_clock::now() - t0).count() + 1;
}

static int kart(char** v) {
  int port = atoi(v[0]), loss = atoi(v[1]), delay = atoi(v[2]), slots = atoi(v[4]);
  std::vector<int16_t> in = readPcm(v[3]);
  int fd = socket(AF_INET, SOCK_DGRAM, 0);
  sockaddr_in a{};
  a.sin_family = AF_INET, a.sin_port = htons(port), a.sin_addr.s_addr = htonl(INADDR_LOOPBACK);
  if (bind(fd, (sockaddr*)&a, sizeof a)) return printf("port açılamadı\n"), 1;
  fcntl(fd, F_SETFL, O_NONBLOCK);
  static AkRing r;
  static AkDecoder d;
  r.n = slots;
  for (int i = 0; i < slots; i++) r.s[i].w = new uint32_t[AK_PAYW];
  struct Late {
    uint32_t at;
    std::vector<uint8_t> b;
  };
  std::deque<Late> q, back;  // gelen ve giden yolun gecikmesi
  sockaddr_in peer{};
  bool have = false;
  std::vector<int16_t> out;
  uint32_t t0 = 0, statAt = 0, lastRx = nowMs();
  double due = 0;
  long silent = 0, lost = 0, maxLevel = 0;
  srand(port);
  bool ended = false;
  while (!ended && nowMs() - lastRx < 4000) {
    uint32_t now = nowMs();
    alignas(4) uint8_t b[2048];
    socklen_t sl = sizeof peer;
    ssize_t n;
    while ((n = recvfrom(fd, b, sizeof b, 0, (sockaddr*)&peer, &sl)) > 0) {
      have = true, lastRx = now;
      if (rand() % 100 < loss) continue;
      q.push_back({now + delay + rand() % (delay / 2 + 1), std::vector<uint8_t>(b, b + n)});
    }
    bool gap = false;
    while (!q.empty() && q.front().at <= now) {
      memcpy(b, q.front().b.data(), q.front().b.size());
      n = q.front().b.size();
      q.pop_front();
      if (akType(b, n) != 'A' || akU32(b + 4) != 0x1234ABCD) continue;
      int c = r.put(b, n);
      if (c == 4) {
        r.restart(akU16(b + 12), now);
        d.reset();
        c = r.put(b, n);
      }
      CHECK(c != 3);
      if (r.top > r.base + 1 && !r.have(r.base)) gap = true;
    }
    if (have && (now - statAt >= 60 || (gap && now - statAt >= 20))) {
      statAt = now;
      AkStatus st;
      std::vector<uint8_t> s(AK_FLEN);
      akStatus(s.data(), 0x1234ABCD, r, st);
      if (rand() % 100 >= loss) back.push_back({now + delay, s});
    }
    while (!back.empty() && back.front().at <= now) {
      sendto(fd, back.front().b.data(), back.front().b.size(), 0, (sockaddr*)&peer, sizeof peer);
      back.pop_front();
    }
    if (r.level() > maxLevel) maxLevel = r.level();
    if (r.open && !t0) t0 = now;
    if (t0) {  // kulaklık: saniyede 172,3 çerçeve
      while (due < (now - t0) * 44.1 / 256) {
        due += 1;
        const uint32_t* w = nullptr;
        int k = 0, g = r.next(w, k, now);
        int16_t p[512];
        if (g > 0) {
          d.frame(w, k, p);
          bool last = r.s[r.base % r.n].last && r.fi + 1 >= r.s[r.base % r.n].frames;
          r.advance();
          out.insert(out.end(), p, p + 512);
          if (last) ended = true;
        } else if (g < 0) {
          lost++;
        } else if (!out.empty()) {
          silent++;
        }
      }
    }
    usleep(1000);
  }
  CHECK(ended);
  size_t N = out.size() > 1024 ? std::min(in.size(), out.size() - 512) : 0;
  double s = lost ? 0 : snr(in.data(), out.data() + 512, N);
  printf("kayıp %%%d, gecikme %d ms, %d paketlik halka: %.1f sn ses, SNR %.1f dB, sessiz %ld çerçeve, atlanan paket %ld, kesinti %u, "
         "yinelenen %u, en dolu %.0f ms\n",
         loss, delay, slots, N / 88200.0, s, silent, lost, (unsigned)r.under, (unsigned)r.dup, maxLevel * 5.805);
  CHECK(N > in.size() * 9 / 10);
  if (loss <= 10) CHECK(!lost && silent < 40 && s > 15);
  else CHECK(lost < 6);
  CHECK(d.bad == 0);
  return fails ? 1 : 0;
}

static int birim() {
  static AkRing r;
  r.n = 6;
  for (int i = 0; i < 6; i++) r.s[i].w = new uint32_t[AK_PAYW];
  alignas(4) uint8_t b[AK_PKT];
  auto pkt = [&](uint32_t seq, int ep, int frames, int len, int last = 0) {
    memset(b, 0, sizeof b);
    akHead(b, 'A', 7);
    akP32(b + 8, seq), akP16(b + 12, ep), b[14] = frames, b[15] = last;
    akP32(b + 16, seq * 100);
    int w = (frames + 3) / 4 + frames * len;
    akP16(b + 20, w);
    for (int i = 0; i < frames; i++) b[AK_AHDR + i] = len;
    return AK_AHDR + w * 4;
  };
  int n = pkt(0, 5, 10, 3);
  CHECK(akType(b, n) == 'A' && akType(b, 7) == 0);
  CHECK(r.put(b, n) == 4);
  r.restart(5, 1);
  CHECK(r.put(b, n) == 0 && r.put(b, n) == 1);
  CHECK(r.put(b, n - 4) == 3 && r.put(b, 20) == 3);
  b[AK_AHDR] = 200;
  CHECK(r.put(b, n) == 1);
  n = pkt(1, 5, 10, 3), b[AK_AHDR] = 200;  // çerçeve boyları yükü aşıyor
  CHECK(r.put(b, n) == 3);
  n = pkt(6, 5, 10, 3);
  CHECK(r.put(b, n) == 2);
  n = pkt(0, 4, 10, 3);
  CHECK(r.put(b, n) == 5);
  for (int s : {2, 3}) {
    n = pkt(s, 5, 10, 3);
    CHECK(r.put(b, n) == 0);
  }
  CHECK(r.bitmap() == 13 && r.level() == 10 && r.top == 4);
  const uint32_t* w;
  int k;
  CHECK(r.next(w, k, 2) == 0);  // dolmadı
  n = pkt(1, 5, 10, 3), CHECK(r.put(b, n) == 0);
  n = pkt(4, 5, 10, 3), CHECK(r.put(b, n) == 0);
  int got = 0;
  while (r.next(w, k, 3) == 1) CHECK(k == 3), r.advance(), got++;
  CHECK(got == 50 && r.under == 1 && r.filling && r.base == 5);
  n = pkt(6, 5, 10, 3), CHECK(r.put(b, n) == 0);
  CHECK(r.next(w, k, 100) == 0 && r.next(w, k, 2000) == 0);  // 5 bekleniyor
  n = pkt(5, 5, 10, 3), r.put(b, n);
  CHECK(r.next(w, k, 2000) == 1);
  CHECK(r.posMs == 500);
  // Rastgele bozuk paketler: taşma olmamalı (adres denetimiyle derlenir)
  srand(4);
  static AkDecoder d;
  for (int i = 0; i < 20000; i++) {
    n = pkt(r.base + rand() % 6, 5, 1 + rand() % 60, 1 + rand() % 8);
    if (n > AK_PKT) continue;
    for (int j = 0; j < 12; j++) b[8 + rand() % (n - 8)] = rand();
    int ln = rand() % 4 ? n : rand() % n;
    if (r.put(b, ln) == 4) r.restart(akU16(b + 12), i);
    int16_t p[512];
    for (int j = 0; j < 9; j++) {
      int g = r.next(w, k, i * 10);
      if (g == 1) CHECK(k <= AK_PAYW), d.frame(w, std::min(k, 64), p), r.advance();
    }
    AkMeta m;
    static AkLyrics l;
    for (int j = 8; j < n; j++) b[j] = rand();
    akMeta(b, ln, m);
    if (l.load(b, ln)) l.find(rand());
  }
  AkMeta m;
  uint8_t t[64] = {0};
  t[20] = 5, memcpy(t + 21, "Şarkı", 5);
  CHECK(akMeta(t, 60, m) && !strcmp(m.title, "Şark"));
  printf(fails ? "akış birim: %d hata\n" : "akış birim: tamam\n", fails);
  return fails ? 1 : 0;
}

int main(int c, char** v) {
  if (c >= 4 && !strcmp(v[1], "kodek")) return kodek(v + 2);
  if (c >= 7 && !strcmp(v[1], "kart")) return kart(v + 2);
  return birim();
}
