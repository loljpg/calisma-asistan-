#include <cstdio>
#include "../../src/apps/games/kilic/kl_motion.h"
#include "sim.h"
static void feed(KlMotion& m, Phone& p, std::vector<KlMotEvent>* ev = nullptr) {
  for (auto& s : p.out) { m.sample(s.first, s.second.first, s.second.second); KlMotEvent e; while (m.pop(e)) if (ev) ev->push_back(e); }
  p.out.clear();
}
int main(int argc, char** argv) {
  int fpIn = 0, fpE3 = 0, fpE5 = 0; int weakFP = 0; float lastP = 0, lastD = 0; int seeds = 40, ok = 0, wrong = 0, missed = 0, falsePos = 0, total = 0, calFail = 0, shOk = 0, shTot = 0, shFalse = 0;
  float jitter = argc > 1 ? atof(argv[1]) : 0.35f;
  for (int s = 0; s < seeds; s++) {
    Phone p(s + 1);
    KlMotion m;
    m.startCal(true);
    std::vector<KlMotEvent> ev;
    p.hold(1200, 0.03f); feed(m, p, &ev);
    p.toShield(); p.hold(900, 0.03f); feed(m, p, &ev);
    p.fromShield(); p.hold(400, 0.03f); feed(m, p, &ev);
    for (int d = 0; d < 4; d++) { p.swing(d, p.U(7, 11), p.U(160, 260), 0.15f, 1.5f); p.hold(150); p.recoil(0.4f, p.U(350, 500)); p.hold(400); feed(m, p, &ev); }
    if (!m.calOk()) { calFail++; printf("seed %d: kalibrasyon olmadı (adım %d)\n", s, m.calStep); continue; }
    ev.clear();
    for (int k = 0; k < 40; k++) {
      int d = (int)p.U(0, 4) % 4;
      lastP = p.U(5, 14); lastD = p.U(120, 320);
      p.swing(d, lastP, lastD, jitter, 2.5f);
      p.hold(40); std::vector<KlMotEvent> e1; feed(m, p, &e1); uint32_t swingEndT = p.t;
      int nsw = 0, got = -1; for (auto& e : e1) if (e.type == KM_SWING) { nsw++; if (got < 0) got = e.dir; }
      total++;
      if (got == d) ok++; else if (got < 0) { missed++; if (missed < 12) printf("kaçan: P=%.1f D=%.0f\n", lastP, lastD); } else wrong++;
      if (nsw > 1) { falsePos += nsw - 1; fpIn += nsw - 1; }
      p.hold((int)p.U(40, 160));
      p.recoil(0.4f, p.U(250, 500));
      std::vector<KlMotEvent> e2; feed(m, p, &e2);
      for (auto& e : e2) if (e.type == KM_SWING) { if (e.weak) weakFP++; else { falsePos++; if (falsePos < 15) printf("geri dönüş kesme: yön %d (asıl %d, algılanan %d) dt=%u\n", e.dir, d, got, e.t - swingEndT); } }
      p.hold((int)p.U(100, 400), 0.15f); std::vector<KlMotEvent> e3; feed(m, p, &e3);
      for (auto& e : e3) if (e.type == KM_SWING) { falsePos++; fpE3++; }
      if (k % 8 == 7) {  // kalkan
        shTot++;
        p.toShield(p.U(250, 450)); p.hold(400, 0.1f); std::vector<KlMotEvent> e4; feed(m, p, &e4);
        bool on = false; for (auto& e : e4) if (e.type == KM_SHIELD_ON) on = true;
        if (on) shOk++;
        p.fromShield(p.U(250, 450)); p.hold(200); std::vector<KlMotEvent> e5; feed(m, p, &e5);
        for (auto& e : e5) if (e.type == KM_SWING) { if (e.weak) weakFP++; else { falsePos++; fpE5++; } }
      }
    }
  }
  printf("fazladan: aynı savurmada %d, durunca %d, kalkandan inerken %d\n", fpIn, fpE3, fpE5);
  printf("zayıf (geri dönüş sayılan) %d\n", weakFP);
  printf("doğru %d/%d (%.1f%%), yanlış yön %d, kaçan %d, fazladan kesme %d, kalibrasyon hatası %d, kalkan %d/%d\n", ok, total, 100.0 * ok / total, wrong, missed, falsePos, calFail, shOk, shTot);
}
