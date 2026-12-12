// Yapay telefon: dünya sağ el kuralıyla (gerçek telefonun jiroskobu gibi): X sağ, Y yukarı, Z oyuncuya doğru;
// ileri (CYD'ye doğru) -Z. Telefon "kılıç": cihazın +Y ekseni kılıcın ucu. Tutuş: kılıç ekseni etrafında rastgele
// dönüş + küçük eğiklik. (Eskiden Z ileriydi: sol elli bir dünya, sağ-sol aynalı hatayı gizliyordu.)
#include <random>
#include <vector>
#include <cmath>
static float SIM_DT = 5;  // örnek aralığı (ms): telefon ~200 örnek/sn yollar
struct M3 { float m[3][3]; };
static M3 mmul(const M3& a, const M3& b) { M3 r{}; for (int i=0;i<3;i++) for(int j=0;j<3;j++){ float s=0; for(int k=0;k<3;k++) s+=a.m[i][k]*b.m[k][j]; r.m[i][j]=s;} return r; }
static M3 mT(const M3& a) { M3 r; for(int i=0;i<3;i++) for(int j=0;j<3;j++) r.m[i][j]=a.m[j][i]; return r; }
static KlVec mv(const M3& a, KlVec v) { return KlVec{a.m[0][0]*v.x+a.m[0][1]*v.y+a.m[0][2]*v.z, a.m[1][0]*v.x+a.m[1][1]*v.y+a.m[1][2]*v.z, a.m[2][0]*v.x+a.m[2][1]*v.y+a.m[2][2]*v.z}; }
static M3 rotAxis(KlVec u, float a) { u = klNorm(u); float c=cosf(a), s=sinf(a), t=1-c; M3 r; 
  r.m[0][0]=t*u.x*u.x+c; r.m[0][1]=t*u.x*u.y-s*u.z; r.m[0][2]=t*u.x*u.z+s*u.y;
  r.m[1][0]=t*u.x*u.y+s*u.z; r.m[1][1]=t*u.y*u.y+c; r.m[1][2]=t*u.y*u.z-s*u.x;
  r.m[2][0]=t*u.x*u.z-s*u.y; r.m[2][1]=t*u.y*u.z+s*u.x; r.m[2][2]=t*u.z*u.z+c; return r; }
struct Phone {
  std::mt19937 rng;
  M3 R;        // cihaz → dünya
  M3 grip;     // cihaz → kılıç
  KlVec bias{0.02f,-0.015f,0.01f};
  float noise = 0.05f;
  uint32_t t = 1000;
  double tf = 1000;
  std::vector<std::pair<uint32_t,std::pair<KlVec,KlVec>>> out;  // t, (w, a)
  float U(float a, float b) { return std::uniform_real_distribution<float>(a,b)(rng); }
  float N(float s) { return std::normal_distribution<float>(0,s)(rng); }
  Phone(int seed) : rng(seed) {
    // kılıç çerçevesi: +Y ileri (dünya -Z'ye) bakar
    M3 swordToWorld = rotAxis({1,0,0}, -(float)M_PI/2);  // Y→-Z
    float roll = U(0, 2*(float)M_PI), tilt = U(-0.25f,0.25f);
    M3 g = mmul(rotAxis({0,1,0}, roll), rotAxis({1,0,0}, tilt));
    grip = g;
    R = mmul(swordToWorld, grip);
    ready = R;
  }
  M3 ready;
  void emit(KlVec wWorld, KlVec linAccWorld) {
    // açısal hız cihaz çerçevesinde: R^T w
    KlVec w = mv(mT(R), wWorld);
    w = KlVec{w.x+bias.x+N(noise), w.y+bias.y+N(noise), w.z+bias.z+N(noise)};
    KlVec gw{linAccWorld.x, 1+linAccWorld.y, linAccWorld.z};
    KlVec a = mv(mT(R), gw);
    a = KlVec{a.x+N(0.02f), a.y+N(0.02f), a.z+N(0.02f)};
    out.push_back({t,{w,a}});
  }
  void step(KlVec wWorld, float dtms, KlVec lin = {0,0,0}) {
    float dt = dtms/1000.0f; float ang = klLen(wWorld)*dt;
    if (ang > 1e-6f) R = mmul(rotAxis(wWorld, ang), R);
    tf += dtms; t = (uint32_t)tf;
    emit(wWorld, lin);
  }
  void hold(int ms, float tremor = 0.08f) { for (int i=0;i<ms/SIM_DT;i++) step(KlVec{N(tremor),N(tremor),N(tremor)}, SIM_DT); }
  // Savurma: dünyada eksen (yön), tepe hız P, süre D ms. Yön sapması ve burulma
  static KlVec axisFor(int d) {
    switch(d){
      // yukarı etrafında artı dönüş ucu sola, sağ etrafında artı dönüş ucu yukarı götürür
      case KD_RIGHT: return {0,-1,0}; case KD_LEFT: return {0,1,0}; case KD_UP: return {1,0,0}; case KD_DOWN: return {-1,0,0};
      case KD_UR: return klNorm(KlVec{1,-1,0}); case KD_UL: return klNorm(KlVec{1,1,0});
      case KD_DR: return klNorm(KlVec{-1,-1,0}); default: return klNorm(KlVec{-1,1,0});
    } }
  // Daire: ucun hız yönü ekranda (sağ, yukarı) bir tur döner; saat yönünde açı azalır
  void circle(bool cw, float P, float D) {
    int n = (int)(D/SIM_DT); float ph0 = U(0, 6.28f);
    for (int i=0;i<n;i++){ float s = sinf((float)M_PI*(i+0.5f)/n); s = 0.35f + 0.65f*s;
      float ph = ph0 + (cw ? -1 : 1) * 2*(float)M_PI*(i+0.5f)/n;
      KlVec w{-P*s*sinf(ph), P*s*cosf(ph), 0}; step(w, SIM_DT, KlVec{N(0.2f), N(0.2f), N(0.2f)}); }
  }
  void swing(int d, float P, float D, float jitter, float twist) {
    KlVec ax = axisFor(d);
    KlVec j{U(-1,1),U(-1,1),U(-1,1)}; j = klNorm(j);
    KlVec axj = klNorm(KlVec{ax.x+j.x*jitter, ax.y+j.y*jitter, ax.z+j.z*jitter});
    float tw = U(-twist, twist);
    int n = (int)(D/SIM_DT);
    for (int i=0;i<n;i++) { float s = sinf((float)M_PI*(i+0.5f)/n); KlVec w{axj.x*P*s, axj.y*P*s, axj.z*P*s + tw*s};
      step(w, SIM_DT, KlVec{N(0.3f)*s, N(0.3f)*s, N(0.3f)*s}); }
  }
  // Geri dönüş: hazır duruşa doğru yavaş dönüş
  void recoil(float fracP, float D) {
    // R'den ready'ye dönüş ekseni: Rd = ready * R^T
    M3 Rd = mmul(ready, mT(R));
    float tr = Rd.m[0][0]+Rd.m[1][1]+Rd.m[2][2]; float ang = acosf(fmaxf(-1,fminf(1,(tr-1)/2)));
    if (ang < 1e-3f) return;
    KlVec ax{Rd.m[2][1]-Rd.m[1][2], Rd.m[0][2]-Rd.m[2][0], Rd.m[1][0]-Rd.m[0][1]}; ax = klNorm(ax);
    int n = (int)(D/SIM_DT); float P = ang / (D/1000.0f) * (float)M_PI/2;  // yarım sinüs: toplam ang
    (void)fracP;
    for (int i=0;i<n;i++) { float s = sinf((float)M_PI*(i+0.5f)/n); step(KlVec{ax.x*P*s, ax.y*P*s, ax.z*P*s}, SIM_DT); }
  }
  void toShield(float D=400) {  // dikey: uç yukarı: +X etrafında ~75°
    int n=(int)(D/SIM_DT); float ang = 1.3f; float P = ang/(D/1000.0f)*(float)M_PI/2;
    for (int i=0;i<n;i++){ float s=sinf((float)M_PI*(i+0.5f)/n); step(KlVec{P*s,0,0},SIM_DT);} }
  void fromShield(float D=400) { int n=(int)(D/SIM_DT); float ang=1.3f; float P=ang/(D/1000.0f)*(float)M_PI/2;
    for (int i=0;i<n;i++){ float s=sinf((float)M_PI*(i+0.5f)/n); step(KlVec{-P*s,0,0},SIM_DT);} }
  // Kılıcın ucu dünyada, oyuncu çerçevesinde (x sağ, y yukarı, z ileri): KlMotion::blade() ile karşılaştırılır
  KlVec tip() const { KlVec v = mv(R, mv(mT(grip), KlVec{0,1,0})); return KlVec{v.x, v.y, -v.z}; }
};
