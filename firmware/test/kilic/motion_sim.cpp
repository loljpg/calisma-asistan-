// Yapay telefonla hareket tanıma ölçümü (bilgisayarda): g++ -O2 motion_sim.cpp && ./a.out [sapma] [örnek aralığı ms]
#include <cstdio>
#include "../../src/apps/games/kilic/kl_motion.h"
#include "sim.h"
static void feed(KlMotion& m, Phone& p, std::vector<KlMotEvent>* ev = nullptr) {
  for (auto& s : p.out) { m.sample(s.first, s.second.first, s.second.second); KlMotEvent e; while (m.pop(e)) if (ev) ev->push_back(e); }
  p.out.clear();
}
// Kalibrasyon: hazır, kalkan, 8 yön (her birinden sonra geri getir ve bekle), iki daire
static bool calibrate(KlMotion& m, Phone& p, int* retries = nullptr) {
  m.startCal(true);
  p.hold(1500, 0.03f); feed(m, p);
  p.toShield(); p.hold(900, 0.03f); feed(m, p);
  p.fromShield(); p.hold(500, 0.03f); feed(m, p);
  for (int d = 0; d < 8; d++) {
    for (int tries = 0; tries < 6 && m.calStep == KCS_RIGHT + d; tries++) {
      std::vector<KlMotEvent> ev;
      p.swing(d, p.U(7, 11), p.U(170, 260), 0.12f, 1.2f); p.hold(150); p.recoil(0.4f, p.U(350, 500)); p.hold(500, 0.03f);
      feed(m, p, &ev);
      for (auto& e : ev) if (e.type == KM_CAL_RETRY && retries) (*retries)++;
    }
  }
  for (int c = 0; c < 2; c++) {
    for (int tries = 0; tries < 3 && m.calStep == KCS_CW + c; tries++) {
      p.circle(c == 0, p.U(6, 9), p.U(700, 1000)); p.hold(300); p.recoil(0.4f, 300); p.hold(500, 0.03f); feed(m, p);
    }
  }
  return m.calOk();
}
int main(int argc, char** argv) {
  int seeds = 30, ok = 0, wrong = 0, adj = 0, missed = 0, extra = 0, total = 0, calFail = 0, retries = 0, circOk = 0, circTot = 0;
  float jitter = argc > 1 ? atof(argv[1]) : 0.3f;
  if (argc > 2) SIM_DT = atof(argv[2]);
  float trackErr = 0; int trackN = 0;
  for (int s = 0; s < seeds; s++) {
    Phone p(s + 1);
    KlMotion m;
    if (!calibrate(m, p, &retries)) { calFail++; printf("seed %d: kalibrasyon olmadı (adım %d)\n", s, m.calStep); continue; }
    for (int k = 0; k < 48; k++) {
      int d = (int)p.U(0, 8) % 8;
      p.swing(d, p.U(6, 13), p.U(130, 300), jitter, 2.0f);
      p.hold(40);
      std::vector<KlMotEvent> e1; feed(m, p, &e1);
      // izleme: kılıcın yönü sahici yöne ne kadar yakın (savurmanın sonunda)
      KlVec b = m.blade();
      KlVec trueB = p.tip();  // kılıcın ucu (x sağ, y yukarı, z ileri)
      trackErr += acosf(fmaxf(-1.f, fminf(1.f, klDot(klNorm(b), trueB)))); trackN++;
      int got = -1, n = 0; for (auto& e : e1) if (e.type == KM_SWING) { n++; if (got < 0) got = e.dir; }
      total++;
      if (got == d) ok++; else if (got < 0) missed++; else if (klAdjacent(d, got) || (d >= 4 && got < 4 && klAdjacent(got, d))) adj++; else wrong++;
      if (n > 1) extra += n - 1;
      p.hold((int)p.U(40, 160)); p.recoil(0.4f, p.U(250, 500)); p.hold((int)p.U(100, 400), 0.15f);
      std::vector<KlMotEvent> e2; feed(m, p, &e2);
      for (auto& e : e2) if (e.type == KM_SWING && !e.weak) extra++;
      if (k % 8 == 7) {
        circTot++;
        bool cw = p.U(0, 1) < 0.5f;
        p.circle(cw, p.U(6, 9), p.U(600, 1000)); p.hold(200); p.recoil(0.4f, 300); p.hold(300);
        std::vector<KlMotEvent> e3; feed(m, p, &e3);
        for (auto& e : e3) if (e.type == KM_CIRCLE && e.dir == (cw ? KD_CW : KD_CCW)) { circOk++; break; }
      }
    }
  }
  printf("kalibrasyon: %d başarısız, %d yeniden dene; kılıç izleme ortalama hata %.1f°\n", calFail, retries, trackErr / std::max(1, trackN) * 57.3f);
  printf("8 yön: doğru %d/%d (%.1f%%), komşu çapraz %d, yanlış %d, kaçan %d, fazladan %d; daire %d/%d\n", ok, total,
         100.0 * ok / std::max(1, total), adj, wrong, missed, extra, circOk, circTot);
}
