// Daxen: iki özgün zırh. Hacimli model -> malzeme/ton/plaka numarası/derinlik (piksel işleme px.py'de)
#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <pthread.h>
typedef float F; typedef struct{F x,y,z;}V; typedef struct{F x,y;}P2;
static inline V v(F x,F y,F z){V a={x,y,z};return a;} static inline V A(V a,V b){return v(a.x+b.x,a.y+b.y,a.z+b.z);} static inline V S(V a,V b){return v(a.x-b.x,a.y-b.y,a.z-b.z);}
static inline V M(V a,F k){return v(a.x*k,a.y*k,a.z*k);} static inline F D(V a,V b){return a.x*b.x+a.y*b.y+a.z*b.z;} static inline F L(V a){return sqrtf(D(a,a));} static inline V N(V a){return M(a,1/(L(a)+1e-9f));}
static inline V X(V a,V b){return v(a.y*b.z-a.z*b.y,a.z*b.x-a.x*b.z,a.x*b.y-a.y*b.x);}
#define MX(a,b) ((a)>(b)?(a):(b))
#define MN(a,b) ((a)<(b)?(a):(b))
#define DEG .0174533f
static inline F cl(F a,F b,F c){return a<b?b:a>c?c:a;} static inline F ss(F a,F b,F t){t=cl((t-a)/(b-a),0,1);return t*t*(3-2*t);}
static inline V rz(V p,F a){F c=cosf(a),s=sinf(a);return v(c*p.x+s*p.y,-s*p.x+c*p.y,p.z);}
static inline V rx(V p,F a){F c=cosf(a),s=sinf(a);return v(p.x,c*p.y+s*p.z,-s*p.y+c*p.z);}
static inline V ry(V p,F a){F c=cosf(a),s=sinf(a);return v(c*p.x-s*p.z,p.y,s*p.x+c*p.z);}
static inline F box(V p,F a,F b,F c){F x=fabsf(p.x)-a,y=fabsf(p.y)-b,z=fabsf(p.z)-c;V q=v(MX(x,0),MX(y,0),MX(z,0));return L(q)+MN(MX(x,MX(y,z)),0);}
static inline F cbox(V p,F a,F b,F c,F h){F d=box(p,a,b,c);F x=fabsf(p.x),y=fabsf(p.y),z=fabsf(p.z);F e=MX((x+y-(a+b-h)),MX((y+z-(b+c-h)),(x+z-(a+c-h))))*.7071f;return MX(d,e);}
static inline F cap(V p,V a,V b,F r0,F r1){V pa=S(p,a),ba=S(b,a);F h=cl(D(pa,ba)/D(ba,ba),0,1);return (L(S(pa,M(ba,h)))-(r0+(r1-r0)*h))*.95f;}
static F poly(F x,F y,const P2*q,int n){F d=1e9;int in=0;for(int i=0,j=n-1;i<n;j=i++){F ex=q[j].x-q[i].x,ey=q[j].y-q[i].y,wx=x-q[i].x,wy=y-q[i].y;F t=cl((wx*ex+wy*ey)/(ex*ex+ey*ey+1e-12f),0,1);F bx=wx-ex*t,by=wy-ey*t;d=MN(d,bx*bx+by*by);if((q[i].y>y)!=(q[j].y>y)&&x<(q[j].x-q[i].x)*(y-q[i].y)/(q[j].y-q[i].y)+q[i].x)in=!in;}d=sqrtf(d);return in?-d:d;}
#define PO(...) (const P2[]){__VA_ARGS__},(int)(sizeof((const P2[]){__VA_ARGS__})/sizeof(P2))
// --- malzeme: 0 obsidyen 1 gümüş 2 çelik 3 iç giysi 4 ışık 5 koyu mavi 6 cam 7 kısık ışık
typedef struct{F d;int m,id;F e,lu,lv;}H; static __thread int ID; static __thread F LE=-1,LU,LV;
static inline void u_(H*h,F d,int m){ID++;if(d<h->d){h->d=d;h->m=m;h->id=ID;h->e=-1;}}
static inline void pt(H*h,F d,int m,int k,F w){ID++;if(d<h->d){h->d=d;h->m=LE>-w?k:m;h->id=ID;h->e=LE;h->lu=LU;h->lv=LV;}}
// --- lofting: elips kesitler (v, rx, rz, cz, ön üs, arka üs)
typedef struct{F v,rx,rz,cz,nf,nb;}K; typedef struct{F f,u,v,R;}B;
static inline F cr(F a,F b,F c,F d,F t){return b+.5f*t*((c-a)+t*((2*a-5*b+4*c-d)+t*(3*(b-c)+d-a)));}
static B loft(V p,F y,const K*s,int n){int i=0;while(i<n-2&&y>s[i+1].v)i++;F t=cl((y-s[i].v)/(s[i+1].v-s[i].v),0,1);const K*a=s+(i?i-1:0),*b=s+i,*c=s+i+1,*d=s+(i+2<n?i+2:n-1);
  #define Q(k) cr(a->k,b->k,c->k,d->k,t)
  F X_=Q(rx),Z_=Q(rz),C=Q(cz),nf=b->nf+(c->nf-b->nf)*t,nb=b->nb+(c->nb-b->nb)*t; F q=p.x/X_,w=(p.z-C)/Z_;F e=w>0?nf:nb;F aq=fabsf(q),aw=fabsf(w);F g=e==2?sqrtf(aq*aq+aw*aw):powf(powf(aq+1e-5f,e)+powf(aw+1e-5f,e),1/e);
  B r;r.f=(g-1)*MN(X_,Z_)*(g>1?1.f:1.f);if(g>1.4f)r.f=MX(r.f,(sqrtf(p.x*p.x+(p.z-C)*(p.z-C))-MX(X_,Z_)));r.u=atan2f(q,w);r.v=y;r.R=.5f*(X_+Z_);return r;}
// plaka: açık yüzeyde (derece, v) çokgeni; t kalınlık, tv boyuna eğim, tu açıya göre eğim, c pah
static F plk(B b,F u,F t,F tv,F v0,F tu,F u0,F c,const P2*q,int n){F du=fabsf(u);(void)du;F R=b.R;P2 k[10];for(int i=0;i<n;i++){k[i].x=q[i].x*DEG*R;k[i].y=q[i].y;}F e=poly(u*R,b.v,k,n);LE=e;LU=u*R;LV=b.v;F f=b.f-(t+tv*(b.v-v0)+tu*(u/DEG-u0)/90.f);return MX(MX(f,e),(f+e)*.7071f+c*.7071f)*.72f;}
static F kab(F d,B b,F in){return MX(d,-(b.f-in));} // kabuk
static F seg(F x,F y,F x0,F y0,F x1,F y1){F ex=x1-x0,ey=y1-y0,t=cl(((x-x0)*ex+(y-y0)*ey)/(ex*ex+ey*ey),0,1);return sqrtf((x-x0-ex*t)*(x-x0-ex*t)+(y-y0-ey*t)*(y-y0-ey*t));}
static F cizgi(B b,F u,F t,F w,F u0,F v0,F u1,F v1){F R=b.R*DEG;return MX(b.f-t,seg(u*b.R,b.v,u0*R,v0,u1*R,v1)-w)*.72f;}
static F bicak(F x,F y,F z,F th,F k,const P2*q,int n){F e=poly(x,y,q,n);LE=e;LU=x;LV=y;F a=fabsf(z);return MX(a-th,(e+a*k)/sqrtf(1+k*k))*.9f;}
// --- poz
static int CH; static struct{F hy,hp,hr,ly,lp,lr,dy,tw; F sa[2],sb[2],eb[2]; F fan,agiz,hip,ei[2],fz[2],fy[2],fp[2],hh,et;} T={.sa={.16,.16},.sb={.02,.02},.eb={.22,.22}};
typedef struct{V o,x,y,z;F len;}Fr; static inline V loc(Fr f,V p){V a=S(p,f.o);return v(D(a,f.x),D(a,f.y),D(a,f.z));}
static Fr fr(V a,V b,V fw){Fr r;r.o=a;V d=S(b,a);r.len=L(d);r.y=M(d,1/r.len);r.z=N(S(fw,M(r.y,D(fw,r.y))));r.x=X(r.z,r.y);r.x=M(r.x,r.x.x<0?-1:1);return r;}
static Fr UL[2],LL[2],UA[2],LA[2]; static V WR[2],AN[2];
static void kur(void){for(int i=0;i<2;i++){V hip=v(.092,.93f-T.hh,0),an=v(.158,.095f+T.fy[i],-.018f+T.fz[i]);AN[i]=an;F l1=.4275f,l2=.4135f;V d=S(an,hip);F D_=L(d);if(D_>l1+l2-.0005f){an=A(hip,M(d,(l1+l2-.0005f)/D_));AN[i]=an;d=S(an,hip);D_=L(d);}F a=(l1*l1-l2*l2+D_*D_)/(2*D_),h=sqrtf(MX(l1*l1-a*a,0));V u=M(d,1/D_),f=N(S(v(.10,0,1),M(u,D(v(.10,0,1),u))));V kn=A(A(hip,M(u,a)),M(f,h));UL[i]=fr(hip,kn,v(.18,0,1));LL[i]=fr(kn,an,v(.24,0,1));}
  for(int i=0;i<2;i++){V sh=v(CH?.205f:.222f,1.475f,-.012f);F a=T.sa[i],b=T.sb[i],e=T.eb[i];V d=N(v(sinf(a),-cosf(a)*cosf(b),sinf(b)-.05f));V el=A(sh,M(d,.275f));V d2=N(v(sinf(a*.35f)-T.ei[i],-cosf(e)*cosf(b*.3f),sinf(e+b)));if(e+b>1.5708f){F t=e+b;d2=N(v(sinf(a*.35f)-T.ei[i],-cosf(t),MX(sinf(t),.05f)));}V wr=A(el,M(d2,.255f));UA[i]=fr(sh,el,v(.35,.2,1));LA[i]=fr(el,wr,v(.30,.5,1));WR[i]=wr;}}
static V govdeye(V p){p.y-=T.dy*ss(1.0f,1.3f,p.y);V q=v(p.x,p.y-1.06f,p.z);F k=ss(-.05f,.15f,q.y);q=ry(q,T.ly*k);q=rx(q,T.lp*k);q=rz(q,T.lr*k);q.y+=1.06f;return q;}
static V basa(V p){V q=v(p.x,p.y-1.585f,p.z+.01f);q=rx(ry(rz(q,T.hr),T.hy),T.hp);return q;}

static const K kUL[]={{-.06,.085,.095,0,2,2},{0,.090,.100,.002,2,2},{.12,.093,.101,.010,2,2.2},{.27,.076,.084,.010,2,2},{.39,.057,.064,.006,2,2},{.48,.052,.058,.004,2,2}};
static const K kLL[]={{-.05,.052,.058,.004,2,2},{.04,.054,.060,.004,1.8,2},{.14,.060,.073,-.014,1.7,2},{.26,.047,.056,-.008,1.7,2},{.37,.037,.044,-.002,1.8,2},{.45,.038,.046,0,2,2}};
static const K kUA[]={{-.05,.052,.056,0,2,2},{.05,.056,.060,.002,2,2},{.13,.054,.060,.004,2,2},{.22,.043,.047,0,2,2},{.30,.040,.043,0,2,2}};
static const K kLA[]={{-.04,.040,.043,0,2,2},{.05,.050,.050,.002,2,2},{.13,.046,.045,0,2,2},{.21,.034,.036,0,2,2},{.28,.028,.032,0,2,2}};
static const K kTO[]={{.98,.122,.090,0,2.3,2.3},{1.06,.114,.084,0,2.3,2.3},{1.14,.122,.088,.002,2.3,2.3},{1.24,.150,.104,.004,2.3,2.4},{1.34,.180,.122,.006,2.3,2.5},{1.43,.192,.118,-.002,2.3,2.6},{1.50,.172,.096,-.016,2.2,2.4},{1.55,.105,.078,-.020,2,2},{1.60,.058,.060,-.012,2,2},{1.66,.052,.056,-.004,2,2}};
static const K kPE[]={{.82,.050,.060,0,2,2},{.86,.092,.082,0,2,2},{.92,.142,.106,0,2.2,2.2},{.98,.142,.104,0,2.3,2.3},{1.04,.122,.090,0,2.3,2.3},{1.08,.118,.088,0,2.3,2.3}};
static const K kSK[]={{.60,.215,.170,.0,2.4,2.4},{.80,.196,.150,.0,2.4,2.4},{.94,.160,.120,.0,2.4,2.4},{1.02,.140,.105,.0,2.4,2.4}};
static const K kPA[]={{.40,.262,.232,-.02,2.6,2.4},{.60,.232,.205,-.015,2.6,2.4},{.80,.196,.165,-.008,2.5,2.4},{.96,.158,.120,0,2.4,2.4},{1.05,.132,.098,0,2.4,2.4}};
// kasklar (v: boyun ekseninden yukarı)
static const K kH0[]={{.00,.040,.052,.010,1.7,2},{.035,.050,.082,.028,1.45,2},{.085,.066,.098,.022,1.35,2.2},{.145,.076,.106,.010,1.4,2.3},{.195,.076,.106,.0,1.6,2.3},{.240,.062,.088,-.010,2,2.2},{.272,.030,.046,-.018,2,2}};
static const K kH1[]={{.00,.040,.050,.008,2,2},{.035,.050,.070,.022,2.1,2},{.085,.066,.088,.018,2.2,2.2},{.145,.075,.098,.008,2.2,2.3},{.200,.074,.099,-.002,2.1,2.3},{.245,.056,.080,-.014,2,2.2},{.272,.026,.040,-.024,2,2}};

static inline F bnd(V p,V a,V b,F r){return cap(p,a,b,r,r);}
#define PART(n,dist) ID=(n)*64; if((dist)>.05f){if((dist)<h->d){h->d=dist;}}else

static void el_(V q,H*h,int kol){ // el: q = bilek çerçevesi (y parmaklara doğru, z öne, x dışa)
  V a=S(q,v(0,.045,.004));u_(h,cbox(a,.022,.040,.036,.012),0);u_(h,cbox(S(a,v(.020,-.004,0)),.010,.030,.028,.007),1);
  F c=kol?1.05f:.85f; for(int i=0;i<4;i++){V f=S(q,v(.002,.082f-fabsf(i-1.3f)*.004f,.030f-i*.0195f));V g=rz(f,c*.45f);u_(h,cbox(S(g,v(0,.016,0)),.0105,.022,.0085,.004),i&1?2:0);V k=rz(S(g,v(0,.036,0)),c);u_(h,cbox(S(k,v(0,.014,0)),.0095,.020,.008,.004),2);}
  V t=rz(rx(S(q,v(-.012,.040,.040)),.55f),.5f);u_(h,cbox(S(t,v(0,.018,0)),.0105,.027,.010,.004),2);
}
static void ayak(V q,H*h,int c){ // q: ayak bileği altı; z ileri, y yukarı, x yan
  F w=.034f+.018f*ss(-.06f,.08f,q.z)-.030f*ss(.09f,.21f,q.z); 
  F d=poly(q.z,q.y,PO({-.075,0},{.200,0},{.205,.014},{.125,.052},{.045,.092},{-.045,.100},{-.082,.060}));F e=fabsf(q.x)-w;d=MX(MX(d,e),(d+e+.016f)*.7071f)*.9f;u_(h,d,0);
  d=poly(q.z,q.y,PO({.085,.0},{.212,.0},{.216,.016},{.135,.058},{.092,.066}));e=fabsf(q.x)-w-.006f;LE=d;d=MX(MX(d,e),(d+e+.018f)*.7071f)*.9f;pt(h,d,0,1,.009);
  d=poly(q.z,q.y,PO({.018,.045},{.074,.012},{.074,.078},{.030,.104}));e=fabsf(q.x)-w-.007f;d=MX(MX(d,e),(d+e+.018f)*.7071f)*.9f;u_(h,d,c?0:2);
  d=poly(q.z,q.y,PO({-.092,.0},{-.040,.0},{-.034,.055},{-.070,.088},{-.098,.062}));e=fabsf(q.x)-w-.005f;d=MX(MX(d,e),(d+e+.016f)*.7071f)*.9f;u_(h,d,c?1:2);
  u_(h,box(S(q,v(0,.004,.06)),w+.004f,.006,.138),3);
}

static void bacak(V p,H*h,int c){ int s_=p.x<0?0:1;V g=v(fabsf(p.x),p.y,p.z);
  { F bd=bnd(g,UL[s_].o,LL[s_].o,.135f); PART(1,bd){ V q=loc(UL[s_],g);B b=loft(q,q.y,kUL,6);F u=b.u/DEG;(void)u;
    F ic=MX(b.f-.0f+.0022f*sinf(q.y*330.f),MX(-q.y-.04f,q.y-.47f));u_(h,ic*.72f,3);
    if(c==0){ F ub=b.u<0?b.u+2*3.14159f:b.u;
      pt(h,plk(b,b.u,.012,.04,.2,0,0,.010,PO({-52,.03},{26,.00},{34,.12},{20,.30},{-4,.385},{-30,.33},{-56,.15})),0,2,.007);
      pt(h,plk(b,b.u,.020,.02,.2,0,0,.009,PO({30,-.01},{74,.02},{66,.17},{30,.345},{42,.17})),1,1,0);
      pt(h,plk(b,b.u,.015,0,.2,0,0,.008,PO({80,.03},{122,.05},{112,.19},{58,.355},{76,.19})),2,1,.006);
      pt(h,plk(b,ub,.012,.02,.2,0,0,.008,PO({132,.06},{292,.06},{284,.26},{210,.36},{130,.24})),0,2,.007);
      u_(h,cizgi(b,b.u,.0145,.0050,76,.05,71,.19),4);
    }else{
      pt(h,plk(b,b.u,.010,0,.2,0,0,.010,PO({-62,.03},{26,.01},{34,.16},{10,.36},{-30,.37},{-58,.20})),0,2,.007);
      u_(h,plk(b,b.u,.018,-.02,.2,0,0,.010,PO({38,-.02},{120,.0},{128,.13},{76,.33},{40,.37},{24,.35},{48,.17})),1);
      F ub=b.u<0?b.u+2*3.14159f:b.u; u_(h,plk(b,ub,.010,.01,.2,0,0,.008,PO({136,.05},{282,.08},{276,.27},{190,.35},{122,.29},{142,.14})),0);
      u_(h,cizgi(b,b.u,.0125,.005,39,.17,24,.30),4);
    } } }
  { F bd=bnd(g,LL[s_].o,AN[s_],.135f); PART(2,bd){ V q=loc(LL[s_],g);B b=loft(q,q.y,kLL,6);
    F ic=MX(b.f+.0022f*sinf(q.y*330.f),MX(-q.y-.05f,q.y-.43f));u_(h,ic*.72f,3);
    F ub=b.u<0?b.u+2*3.14159f:b.u;
    if(c==0){
      pt(h,plk(b,b.u,.040,.25,-.02,0,0,.012,PO({-32,-.05},{0,-.085},{32,-.05},{36,.0},{0,.080},{-36,.0})),1,1,0);
      pt(h,plk(b,b.u,.026,-.02,0,0,0,.010,PO({-66,-.03},{66,-.03},{58,.05},{0,.12},{-58,.05})),0,2,.007);
      pt(h,plk(b,b.u,.020,0,.2,-.012,0,.010,PO({-40,.07},{0,.135},{40,.07},{58,.13},{36,.30},{16,.39},{-16,.39},{-36,.30},{-58,.13})),0,2,.008);
      pt(h,plk(b,b.u,.030,0,.2,0,0,.008,PO({-9,.155},{0,.135},{9,.155},{5,.36},{-5,.36})),1,1,0);
      pt(h,plk(b,b.u,.022,0,.2,0,0,.008,PO({60,.03},{112,.02},{108,.16},{62,.385},{46,.37},{70,.16})),1,1,0);
      pt(h,plk(b,-b.u,.014,0,.2,0,0,.008,PO({56,.05},{112,.03},{116,.20},{84,.36},{34,.40},{40,.30},{62,.15})),2,2,0);
      pt(h,plk(b,ub,.014,.03,.1,0,0,.010,PO({122,.03},{180,.0},{238,.03},{236,.19},{180,.31},{124,.19})),0,2,.008);
      { V k=S(q,v(0,0,0)); F bl=bicak(k.z,k.y,k.x,.012,.5,PO({-.060,.05},{-.105,.02},{-.128,.10},{-.090,.24},{-.052,.30})); u_(h,bl,1);} // baldır yüzgeci
    }else{
      u_(h,plk(b,b.u,.028,0,0,0,0,.014,PO({-48,-.05},{48,-.05},{56,.02},{30,.075},{-30,.075},{-56,.02})),0);
      u_(h,plk(b,b.u,.034,0,0,0,0,.010,PO({-20,-.045},{20,-.045},{10,.055},{-10,.055})),1);
      pt(h,plk(b,b.u,.016,-.02,.2,0,0,.010,PO({-46,.09},{8,.09},{14,.24},{-4,.39},{-40,.39},{-60,.22})),0,2,.007);
      u_(h,plk(b,b.u,.024,-.03,.2,0,0,.010,PO({18,.07},{108,.05},{124,.17},{92,.31},{52,.40},{6,.40},{24,.24})),1);
      u_(h,plk(b,ub,.012,.0,.1,0,0,.010,PO({132,.03},{282,.05},{288,.20},{200,.34},{116,.36},{132,.18})),0);
      { F bl=bicak(q.z,q.y,q.x,.011,.5,PO({-.045,.26},{-.075,.22},{-.150,.40},{-.055,.415})); u_(h,bl,1);} // topuk bıçağı
      u_(h,cizgi(b,b.u,.0185,.005,14,.11,18,.20),4);
    } } }
  { V c0=v(AN[s_].x,AN[s_].y-.095f,AN[s_].z+.006f); V q=ry(S(g,c0),.24f);if(T.fp[s_]){q.y-=.08f;q=rx(q,T.fp[s_]);q.y+=.08f;} F bd=box(S(q,v(0,.05,.06)),.06,.07,.17); PART(3,bd){ ayak(q,h,c); u_(h,cap(q,v(0,.06,-.005),v(0,.12,-.005),.036,.036),3);} }
}
static void kalca(V p,H*h,int c){ F bd=box(S(p,v(0,.90,0)),.20,.16,.15); PART(4,bd){ B b=loft(p,p.y,kPE,6);F u=fabsf(b.u);
    F ic=MX(b.f+.002f*sinf(p.y*330.f),MX(.82f-p.y,p.y-1.07f));u_(h,ic*.72f,3);
    if(c==0){
      u_(h,plk(b,u,.022,.0,.95,0,0,.010,PO({-5,.80},{8,.80},{30,.90},{34,.985},{0,.945},{-5,.945})),1);
      u_(h,plk(b,u,.022,0,1,0,0,.010,PO({-5,.965},{36,1.005},{180,1.005},{185,1.04},{40,1.045},{-5,1.005})),2);
      B s=loft(p,p.y,kSK,4);F su=fabsf(s.u);
      pt(h,kab(plk(s,su,.010,0,.9,0,0,.008,PO({64,1.0},{122,1.0},{116,.90},{84,.79},{70,.90})),s,-.012),0,1,.009);
      pt(h,kab(plk(s,su,-.004,0,.9,0,0,.008,PO({122,.99},{186,.99},{186,.86},{168,.80},{134,.88})),s,-.020),0,2,.009);
    }else{
      u_(h,plk(b,u,.012,.0,.95,0,0,.010,PO({-5,.82},{10,.82},{42,.92},{60,1.0},{20,1.03},{-5,1.03})),0);
      u_(h,plk(b,u,.020,.0,.95,0,0,.010,PO({-5,.845},{6,.845},{18,.92},{14,1.0},{-5,.985})),1);
      u_(h,plk(b,u,.016,0,1,0,0,.010,PO({70,1.03},{120,1.03},{124,.95},{96,.905},{62,.955})),1);
      u_(h,plk(b,u,.012,0,1,0,0,.010,PO({132,1.03},{186,1.03},{186,.88},{150,.89},{130,.95})),0);
      u_(h,cizgi(b,u,.0145,.005,24,.93,58,.985),4);
    } } }
static void govde(V p,H*h,int c){ F bd=box(S(p,v(0,1.32,-.01)),.22,.33,.16); PART(5,bd){ B b=loft(p,p.y,kTO,10);F u=fabsf(b.u);
    F ic=MX(b.f+.0024f*sinf(p.y*300.f)*(p.y<1.56f),MX(1.0f-p.y,p.y-1.66f));u_(h,ic*.72f,3);
    if(c==0){
      // boyunluk
      u_(h,plk(b,u,.030,-.10,1.55,0,0,.010,PO({-5,1.500},{40,1.535},{100,1.560},{185,1.570},{185,1.615},{100,1.610},{50,1.590},{-5,1.560})),2);
      // göğüs: obsidyen gövde üstünde amblem: iki yana açılan üçer gümüş tüy, altta V
      pt(h,plk(b,u,.012,0,1.4,0,0,.012,PO({-6,1.27},{36,1.255},{72,1.29},{84,1.38},{78,1.51},{30,1.530},{-6,1.500})),0,2,.007);
      pt(h,plk(b,u,.034,-.05,1.4,-.004,0,.009,PO({5,1.345},{14,1.385},{60,1.500},{92,1.525},{84,1.468},{40,1.405})),1,1,0);
      pt(h,plk(b,u,.028,-.05,1.4,0,0,.009,PO({7,1.318},{42,1.390},{84,1.455},{92,1.452},{78,1.400},{34,1.338})),1,1,0);
      pt(h,plk(b,u,.022,-.05,1.3,0,0,.009,PO({10,1.288},{36,1.322},{78,1.386},{88,1.378},{66,1.322},{26,1.268})),2,1,.005);
      pt(h,plk(b,u,.036,0,1.3,0,0,.008,PO({-6,1.268},{4,1.275},{15,1.338},{8,1.352},{-6,1.318})),1,1,0);
      // karın: V pullar
      for(int i=0;i<3;i++){F y=1.205f-i*.058f,w=46-i*4;P2 q[]={{-6,y-.036f},{w,y+.012f},{w+6,y+.052f},{-6,y+.010f}};F d=plk(b,u,.016f-.003f*i,-.16f,y,0,0,.008,q,4);pt(h,d,0,2,.006);}
      pt(h,plk(b,u,.014,0,1.2,0,0,.010,PO({58,1.27},{84,1.30},{120,1.28},{112,1.13},{74,1.10},{54,1.16})),0,2,.007);
      u_(h,cizgi(b,u,.0165,.0050,66,1.155,74,1.245),4);
      // sırt
      pt(h,plk(b,u,.018,0,1.3,0,0,.010,PO({90,1.49},{186,1.535},{186,1.28},{146,1.22},{116,1.28},{94,1.36})),0,2,.008);
      pt(h,plk(b,u,.014,0,1.2,0,0,.010,PO({122,1.26},{148,1.205},{186,1.26},{186,1.07},{130,1.07},{118,1.14})),0,2,.007);
      for(int i=0;i<6;i++){F y=1.50f-i*.076f;V k=S(p,v(0,y,-.118f+.035f*ss(1.35f,1.05f,y)));k=rx(k,.55f);u_(h,cbox(k,.018f-.001f*i,.036,.022,.008),i&1?0:1);}
    }else{
      // yüksek yaka: önü açık, arkası uzun
      pt(h,kab(plk(b,u,.040,.30,1.55,0,0,.010,PO({58,1.535},{100,1.540},{186,1.550},{186,1.685},{128,1.668},{72,1.600})),b,.012),0,1,.010);
      // obsidyen gövde
      pt(h,plk(b,u,.014,0,1.4,0,0,.012,PO({-5,1.30},{30,1.285},{66,1.30},{80,1.40},{76,1.52},{20,1.535},{-5,1.505})),0,2,.006);
      pt(h,plk(b,u,.010,0,1.2,0,0,.010,PO({-5,1.285},{36,1.27},{32,1.225},{-5,1.225})),0,2,.006);
      pt(h,plk(b,u,.008,0,1.2,0,0,.010,PO({-5,1.212},{31,1.212},{26,1.155},{-5,1.150})),0,2,.006);
      pt(h,plk(b,u,.006,0,1.1,0,0,.010,PO({-5,1.138},{24,1.142},{18,1.09},{-5,1.08})),0,2,.006);
      pt(h,plk(b,u,.012,0,1.2,0,0,.010,PO({44,1.27},{78,1.285},{112,1.27},{106,1.13},{60,1.10},{38,1.17})),0,2,.007);
      { F U=b.u; // asimetrik zırh: gümüş sol göğüs, çapraz ışıklı ek yeri
        pt(h,plk(b,U,.030,-.16,1.46,0,0,.009,PO({-86,1.530},{-30,1.548},{-12,1.522},{-2,1.478},{-40,1.462},{-86,1.450})),1,1,0);
        pt(h,plk(b,U,.026,-.16,1.39,0,0,.009,PO({-86,1.470},{-40,1.480},{-1,1.476},{11,1.424},{-36,1.386},{-84,1.380})),2,1,.007);
        pt(h,plk(b,U,.022,-.16,1.32,0,0,.009,PO({-82,1.400},{-36,1.405},{12,1.420},{22,1.380},{8,1.322},{-34,1.300},{-76,1.312})),1,1,0);
        pt(h,plk(b,U,.018,-.10,1.25,0,0,.009,PO({-76,1.330},{-34,1.320},{7,1.330},{3,1.280},{-36,1.238},{-70,1.255})),0,1,.007);
        pt(h,plk(b,U,.022,0,1.4,0,0,.010,PO({14,1.296},{27,1.368},{60,1.250},{66,1.165},{40,1.190})),1,1,0);
        pt(h,plk(b,U,.024,0,1.4,0,0,.010,PO({-4,1.525},{34,1.535},{76,1.515},{80,1.405},{64,1.310},{34,1.385},{10,1.470})),0,1,.006);
        u_(h,cizgi(b,U,.0235,.0055,-3,1.510,27,1.388),4);u_(h,cizgi(b,U,.0235,.0050,34,1.362,58,1.275),4); }
      // sırt: bıçak yuvası
      pt(h,plk(b,u,.022,0,1.3,0,0,.012,PO({112,1.50},{186,1.53},{186,1.30},{150,1.26},{116,1.34})),0,2,.008);
      pt(h,plk(b,u,.030,0,1.3,0,0,.010,PO({150,1.49},{186,1.50},{186,1.40},{160,1.36})),1,1,0);
      pt(h,plk(b,u,.012,0,1.1,0,0,.010,PO({130,1.25},{186,1.285},{186,1.09},{150,1.08},{122,1.14})),0,2,.007);
      for(int i=0;i<4;i++){V k=S(p,v(0,1.27f-i*.062f,-.100f));u_(h,cbox(k,.014,.022,.018,.006),1);}
    } }
  if(c==0){ // sırtta katlı iki kanat: bilek omuzun üstünde, tüyler aşağı
    V g=v(fabsf(p.x),p.y,p.z);F bd2=box(S(g,v(.24f+.60f*T.fan,1.25+.2f*T.fan,-.20)),.24f+.85f*T.fan,.62+.5f*T.fan,.10);PART(6,bd2){
      V k0=v(.075,1.40,-.145),k1=v(.235f+.14f*T.fan,1.735f+.07f*T.fan,-.205);
      pt(h,cap(g,k0,k1,.024,.018),1,1,0);u_(h,L(S(g,k1))-.026f,2);u_(h,L(S(g,k0))-.038f,0);
      for(int i=0;i<5;i++){F o=i/4.f;V r=A(k1,M(S(k0,k1),o*.74f));r.z-=.034f-.010f*i;F ac=.17f-o*.13f+T.fan*(1.72f-o*1.12f);V q=rz(S(g,r),ac);q=ry(q,.28f);q.y=-q.y;F le=.98f-o*.44f,G=1.f+.55f*T.fan;
        P2 k[]={{-.036,-.020},{.022,-.036},{.050f*G,.14},{.050f*G,le*.66f},{.014,le},{-.024f*G,le*.84f},{-.046f*G,.22}};F d=bicak(q.x,q.y,q.z,.0085,.35,k,7);pt(h,d,i&1?2:0,1,.010);}
    } }
  if(c==1){ // sert, yırtmaçlı palto: beli saran uzun levhalar
    F bd2=box(S(p,v(0,.76,-.03)),.27,.36,.24f+fabsf(T.et));PART(6,bd2){ V w=p;w.z-=T.et*ss(1.0f,.4f,p.y);B s=loft(w,w.y,kPA,5);F u=s.u<0?s.u+6.28319f:s.u;u/=DEG;
      static const F A0[6]={50,102,154,206,258,0},A1[6]={102,154,206,258,310,0},AL[6]={.56,.46,.40,.46,.56,0};
      for(int i=0;i<5;i++){F m=(A0[i]+A1[i])*.5f;P2 q[]={{A0[i]-6,1.035},{A1[i]+2,1.035},{A1[i]+1,AL[i]+.07f},{m+4,AL[i]},{A0[i]-2,AL[i]+.05f}};F d=kab(plk(s,u*DEG,.004f+.012f*(i&1),0,.9,0,0,.006,q,5),s,-.012f+.012f*(i&1));pt(h,d,0,1,.009);} 
      u_(h,cizgi(s,u*DEG,.0045,.0045,88,.70,88,.92),4);
    } }
}
static void kol(V p,H*h,int c){ int s=p.x<0?0:1;V g=v(fabsf(p.x),p.y,p.z);
  { V sh=UA[s].o;V q=S(g,sh);F bd=L(S(q,v(.05,-.02,0)))-(c?.17f:.27f); PART(8,bd){ ID+=s*16384;
    u_(h,L(q)-.062f,3);
    F ex=L(v(q.x/.098f,q.y/.094f,q.z/.104f)); F f=(ex-1)*.094f; B b; b.f=f;b.u=atan2f(q.x,q.y);b.v=q.z;b.R=.10f; // u: 0 tepe, 90 dış yan
    if(c==0){
      u_(h,kab(plk(b,b.u,-.012,0,0,0,0,.008,PO({-20,-.070},{100,-.070},{116,0},{100,.070},{-20,.070})),b,-.04),0);
      // amblemden: dışa ve aşağı süpürülen üç tüy, çalışırken açılır
      for(int i=2;i>=0;i--){F ac=1.72f-(1-0)*0.f+(i)*.40f-.10f-T.fan*(.70f-i*.16f);V k=rz(S(q,v(-.020f+i*.012f,.058f-i*.030f,0)),-ac+1.5708f);F le=.225f-i*.010f;F ro=.050f-i*.004f;
        P2 w[]={{-.046,-.030},{-.030,.030},{le*.30f,.040},{le*.72f,.022},{le,-.010},{le*.55f,-.024}};
        F e=poly(k.x,k.y,w,6);LE=e;LU=k.x;LV=k.y;F g2=fabsf(k.z)*.55f;F th=.074f-.032f*cl(k.x/le,0,1)-i*.004f;F d=MX(MX(fabsf(k.z)-th,e+g2-.012f),-(k.y+.040f));(void)ro;pt(h,d*.8f,i==1?0:1,i==1?1:1,.008);}
    }else{
      pt(h,kab(plk(b,b.u,-.010,0,0,0,0,.010,PO({-30,-.070},{70,-.082},{116,-.05},{128,0},{116,.05},{70,.082},{-30,.070})),b,-.05),0,2,.008);
      if(s==0) {pt(h,kab(plk(b,b.u,.014,0,0,.03,60,.010,PO({-40,-.070},{30,-.098},{96,-.070},{108,0},{96,.070},{30,.098},{-40,.070})),b,-.006),1,1,0);pt(h,kab(plk(b,b.u,.034,0,0,.04,30,.010,PO({-44,-.060},{10,-.080},{52,-.056},{62,0},{52,.056},{10,.080},{-44,.060})),b,.012),2,1,.007);F bl=bicak(q.x,q.y,q.z,.085,.5,PO({-.075,.085},{-.020,.080},{.020,.105},{-.030,.150},{-.070,.225},{-.092,.170}));pt(h,MX(bl,fabsf(q.z+.01f)-.085f),0,1,.009);}
      else {u_(h,kab(plk(b,b.u,.000,0,0,0,0,.010,PO({20,-.060},{74,-.050},{88,0},{74,.050},{20,.060})),b,-.02),2);}
    } } }
  { Fr f=UA[s];F bd=bnd(g,f.o,LA[s].o,.10f); PART(9,bd){ ID+=s*16384;V q=loc(f,g);B b=loft(q,q.y,kUA,5);F ub=b.u<0?b.u+6.28319f:b.u;
    F ic=MX(b.f+.0022f*sinf(q.y*330.f),MX(-q.y-.03f,q.y-.29f));u_(h,ic*.72f,3);
    if(c==0){pt(h,plk(b,b.u,.010,0,.1,0,0,.009,PO({-60,.05},{60,.05},{74,.15},{0,.225},{-74,.15})),0,2,.007);u_(h,plk(b,b.u,.016,0,.1,0,0,.009,PO({72,.05},{128,.05},{120,.17},{94,.225},{66,.18},{84,.13})),1);u_(h,plk(b,ub,.010,0,.1,0,0,.009,PO({140,.05},{286,.05},{280,.15},{210,.22},{130,.18})),2);}
    else{u_(h,plk(b,b.u,.007,0,.1,0,0,.009,PO({-70,.05},{34,.05},{48,.13},{20,.215},{-60,.20})),0);u_(h,plk(b,b.u,.011,0,.1,0,0,.009,PO({48,.05},{134,.05},{126,.17},{70,.225},{34,.215},{62,.14})),0);u_(h,plk(b,ub,.007,0,.1,0,0,.009,PO({148,.05},{276,.05},{276,.18},{150,.20})),2);u_(h,cizgi(b,b.u,.0125,.0045,84,.08,80,.19),4);}
  } }
  { Fr f=LA[s];V wr=WR[s];F bd=bnd(g,f.o,A(wr,M(f.y,.10f)),.125f); PART(10,bd){ ID+=s*16384;V q=loc(f,g);B b=loft(q,q.y,kLA,5);F ub=b.u<0?b.u+6.28319f:b.u;
    F ic=MX(b.f+.0022f*sinf(q.y*330.f),MX(-q.y-.03f,q.y-.27f));u_(h,ic*.72f,3);
    if(c==0){
      u_(h,cbox(rx(S(q,v(0,-.004,-.036)),.2f),.030,.040,.022,.012),1); // dirsek
      u_(h,plk(b,b.u,.018,-.03,.1,0,0,.010,PO({24,.02},{90,-.01},{140,.03},{130,.17},{92,.245},{50,.21},{30,.13})),1);
      pt(h,plk(b,b.u,.012,-.02,.1,0,0,.010,PO({-96,.03},{16,.03},{22,.14},{40,.225},{-60,.235},{-100,.16})),0,2,.007);
      u_(h,plk(b,ub,.010,0,.1,0,0,.010,PO({150,.04},{254,.04},{252,.16},{200,.225},{144,.17})),2);
      for(int i=0;i<3;i++){V k=S(q,v(0,.050f+i*.060f,0));k=ry(k,1.92f);F bl=bicak(k.z,k.y,k.x,.009,.6,PO({.045,-.022},{.050,.030},{.098f-i*.008f,-.052}));u_(h,bl,1);} // kol yüzgeçleri (vane)
      u_(h,cizgi(b,b.u,.0215,.005,62,.06,74,.19),4);
    }else{
      u_(h,cbox(rx(S(q,v(0,-.004,-.034)),.2f),.026,.034,.020,.012),2);
      u_(h,plk(b,b.u,.012,0,.1,0,0,.010,PO({-110,.02},{10,.02},{0,.11},{-110,.11})),0);
      u_(h,plk(b,b.u,.030,.10,.14,0,0,.012,PO({-30,.115},{40,.055},{118,.025},{176,.08},{176,.235},{-30,.235})),1);
      u_(h,plk(b,ub,.030,.10,.14,0,0,.012,PO({184,.115},{324,.115},{324,.235},{184,.235})),0);
      u_(h,plk(b,b.u,.012,0,.1,0,0,.010,PO({26,.01},{112,-.01},{108,.02},{36,.05})),0);
      { V k=ry(q,1.57f);F bl=bicak(k.z,k.y,k.x,.010,.5,PO({.060,.09},{.075,.225},{.092,.10},{.080,-.075}));u_(h,bl,0);} // dirseğe uzanan bıçak
      u_(h,cizgi(b,b.u,.0415,.005,50,.21,130,.21),4);
    }
    V e=S(q,v(0,f.len-.008f,0));el_(e,h,s);
  } }
}
static void kafa(V p,H*h,int c){ V q=basa(p); 
  F bd=box(S(q,v(0,.17,-.09)),.20,.22,.24); PART(7,bd){
  u_(h,cap(q,v(0,-.06,0),v(0,.05,.0),.050,.046)+.0022f*sinf(q.y*330.f),3);
  if(c==0){ B b=loft(q,q.y,kH0,7);F u=fabsf(b.u);F uc=MX(.004f-q.y,q.y-.215f);
    u_(h,MX(b.f,uc)*.72f,0);
    {V k=S(q,v(0,.196,-.006));F f=(L(v(k.x/.076f,k.y/.088f,k.z/.106f))-1)*.076f;LE=-1;u_(h,MX(f,-k.y)*.8f,0);F m=MX(MX(f-.007f,fabsf(k.x)-.012f),-(k.z*.2f+k.y-.028f));u_(h,m*.8f,1);m=MX(MX(f-.005f,-(k.y-.040f-.25f*fabsf(k.x))),fabsf(k.x)-.055f);u_(h,m*.8f,2);}
    // kapalı ön: keskin omurgalı iki yarım
    pt(h,plk(b,u,.008,0,.1,0,0,.007,PO({-6,.004},{34,.012},{58,.080},{66,.150},{-6,.066})),0,2,.005);
    pt(h,plk(b,u,.012,0,.1,0,0,.007,PO({-6,.106},{62,.178},{68,.222},{34,.238},{-6,.205})),2,1,.006);
    // tek ışık: amblemin V'si
    u_(h,cizgi(b,u,.0065,.0072-.0022f*cl(u/1.1f,0,1),0,.082,60,.166),4);
    pt(h,plk(b,u,.026,0,.1,0,0,.006,PO({-6,.128},{0,.120},{11,.176},{5,.236},{-6,.240})),1,1,0); // alın elması
    pt(h,plk(b,u,.022,0,.1,0,0,.006,PO({-6,.0},{16,.004},{22,.030},{0,.060},{-6,.060})),1,1,0); // çene ucu
    pt(h,plk(b,u,.014,0,.16,0,0,.008,PO({64,.215},{186,.215},{186,.03},{120,.015},{52,.004},{68,.090})),0,2,.007);
        // kafadan geriye üçer kanat plakası
    for(int i=2;i>=0;i--){V k=S(v(fabsf(q.x),q.y,q.z),v(.080f-i*.004f,.150f-i*.040f,.030f-i*.012f));F yn=-(.46f+i*.05f+T.fan*.30f);k=ry(k,yn);k=rx(k,.80f-i*.40f+T.fan*.18f);F le=.290f-i*.050f;
      P2 w[]={{.034,-.010},{.018,.026},{-le*.35f,.036},{-le,.016},{-le*.62f,-.014},{-.02,-.026}};F d=bicak(k.z,k.y,k.x,.0085,.30,w,6);pt(h,d,i==1?2:1,1,.008);}
  } else { B b=loft(q,q.y,kH1,7);F u=fabsf(b.u);F uc=MX(.004f-q.y,q.y-.270f);
    u_(h,MX(b.f,uc)*.72f,6);
    // camın içinde iki dikey ışık yarığı
    { F y=q.y-.128f; F w=.0072f*(1-cl(fabsf(y+.010f)/.044f,0,1)*.75f); F d=MX(b.f-.0012f,seg(u*b.R,q.y,15*DEG*b.R,.078,30*DEG*b.R,.156)-w*.85f)*.72f; u_(h,d,4);}
    // kukuleta: sivri alın, çeneye inen iki kanat, arkada sırt
    {V k=S(q,v(0,.186,-.012));F f=(L(v(k.x/.082f,k.y/.100f,k.z/.116f))-1)*.082f;u_(h,MX(f,-k.y+.0f)*.8f,0);
     F m=MX(MX(f-.010f,fabsf(k.x)-.010f-.10f*MX(k.z,0)),-(k.y-.012f));u_(h,m*.8f,1);
     F bl=bicak(q.z,q.y,q.x,.020,.7,PO({.060,.262},{-.020,.296},{-.110,.300},{-.215,.262},{-.140,.225},{-.06,.24}));pt(h,bl,1,1,0);}
    pt(h,plk(b,u,.030,0,.15,0,0,.010,PO({-6,.166},{0,.160},{30,.196},{66,.206},{92,.232},{84,.256},{-6,.256})),1,1,0); // kaş
    pt(h,plk(b,u,.020,0,.15,0,0,.009,PO({40,.200},{52,.150},{50,.095},{26,.040},{-6,.010},{-6,-.012},{34,.002},{74,.060},{86,.215})),0,1,.0065);
    pt(h,plk(b,u,.026,0,.15,0,0,.009,PO({74,.215},{132,.232},{124,.160},{98,.090},{70,.040},{62,.055},{80,.130})),1,1,0);
    pt(h,plk(b,u,.014,0,.15,0,0,.010,PO({110,.24},{186,.24},{186,.03},{120,.015},{84,.04},{100,.10})),0,2,.007);
    u_(h,cizgi(b,u,.0165,.0045,112,.085,128,.150),4);
  } } }
static int SC=0,LIT=0,KAPI=0,PARCA=0; static V WL; static F WI=0,ALET=0; static int DOLU=0;
// zırhın altındaki adam: yalnız koyu siluet, yüzü yok
static void adam(V p,H*h){ int s_=p.x<0?0:1;V g=v(fabsf(p.x),p.y,p.z);ID=700;
  {V q=loc(UL[s_],g);B b=loft(q,q.y,kUL,6);u_(h,MX(b.f+.012f,MX(-q.y-.06f,q.y-.45f))*.7f,3);} {V q=loc(LL[s_],g);B b=loft(q,q.y,kLL,6);u_(h,MX(b.f+.004f,MX(-q.y-.05f,q.y-.40f))*.7f,3);}
  {V c0=v(AN[s_].x,AN[s_].y-.095f,AN[s_].z+.006f);V q=ry(S(g,c0),.2f);if(T.fp[s_]){q.y-=.08f;q=rx(q,T.fp[s_]);q.y+=.08f;}F d=poly(q.z,q.y,PO({-.075,0},{.175,0},{.175,.03},{.06,.085},{.03,.13},{-.06,.13}));F e=fabsf(q.x)-.042f;ID=720;u_(h,(MX(d,e)-.006f)*.9f,3);}
  V q=p;q.y+=T.hh;{ID=730;B b=loft(q,q.y,kPE,6);u_(h,MX(b.f+.004f,MX(.84f-q.y,q.y-1.07f))*.7f,3);} V t=govdeye(q);{B b=loft(t,t.y,kTO,10);ID=740;u_(h,MX(b.f+.012f,MX(1.0f-t.y,t.y-1.64f))*.7f,3);}
  {int s=t.x<0?0:1;V a=v(fabsf(t.x),t.y,t.z);ID=750;u_(h,L(S(a,UA[s].o))-.062f,3);V k=loc(UA[s],a);B b=loft(k,k.y,kUA,5);u_(h,MX(b.f,MX(-k.y-.03f,k.y-.29f))*.7f,3);k=loc(LA[s],a);b=loft(k,k.y,kLA,5);u_(h,MX(b.f,MX(-k.y-.03f,k.y-.27f))*.7f,3);k.y-=LA[s].len;u_(h,cap(k,v(0,.03,0),v(0,.09,.012),.030,.026),3);}
  {V k=basa(t);ID=760;F d=(L(v(k.x/.074f,(k.y-.150f)/.112f,(k.z-.008f)/.092f))-1)*.074f;d=MN(d,cap(k,v(0,.075,.035),v(0,.085,.045),.045,.040));u_(h,d*.9f,3);u_(h,cap(k,v(0,-.05,0),v(0,.06,.0),.052,.048),3);F sa=(L(v(k.x/.082f,(k.y-.170f)/.108f,(k.z+.012f)/.100f))-1)*.082f;sa=MX(sa,-(k.y-.165f+(-k.z)*.9f));u_(h,sa*.9f,3);}
}
static F cylz(V p,F r,F h){F a=sqrtf(p.x*p.x+p.y*p.y)-r,b=fabsf(p.z)-h;return MN(MX(a,b),0)+sqrtf(MX(a,0)*MX(a,0)+MX(b,0)*MX(b,0));}
static F cyly(V p,F r,F h){return cylz(v(p.x,p.z,p.y),r,h);}
// amblem: iki yana dörder tüy ve ortada V; LIT kadar tüy yanar (biten her odak bir tüy)
static void amblem(V p,H*h){V q=S(p,v(.30,1.34,-1.0));F bd=box(q,.72,.42,.05);if(bd>.05f){h->d=MN(h->d,bd);return;}F sx=q.x<0?0:1;q.x=fabsf(q.x);
  for(int i=0;i<4;i++){V k=rz(S(q,v(.085f+i*.012f,-.17f+i*.055f,0)),.42f+i*.10f);F le=.40f+i*.085f;F d=bicak(k.x,k.y,k.z,.020f,.5,PO({0,-.022},{le*.6f,-.030},{le,.030},{le*.5f,.034},{.02,.022}));ID=900+i*2+sx;int n=(int)(i*2+sx);u_(h,d,n<LIT?10:2);}
  F d=bicak(q.x,q.y+.20f,q.z,.030,.6,PO({0,-.14},{.115,.07},{.070,.085},{0,-.035}));ID=920;u_(h,d,LIT>=8?4:1);d=bicak(q.x,q.y-.01f,q.z,.030,.6,PO({0,-.05},{.035,0},{0,.06},{-.03,0}));u_(h,d,2);}
static void sahne(V p,H*h){
  ID=1000;u_(h,p.y,8); // zemin
  {F X_=p.x+.35f,k=fabsf(X_-roundf(X_/.92f)*.92f);F d=p.z+1.05f+(k<.012f?.02f:0)+(fabsf(p.y-.62f)<.012f?.02f:0);u_(h,d*.8f,9);}
  ID=1010;u_(h,cbox(S(p,v(0,.09,-1.03)),9,.09,.05,.02),2);u_(h,cbox(S(p,v(0,1.93,-.95)),9,.030,.05,.01),2);
  amblem(p,h);
  if(p.x<-.9f){ // tezgâh, takımlar, tüpler
    ID=1020;V a=S(p,v(-2.08,.90,-.25));u_(h,cbox(a,.72,.045,.34,.012),1);u_(h,cbox(S(p,v(-2.08,.825,-.25)),.68,.035,.30,.01),0);V b=v(fabsf(a.x)-.60f,p.y-.40f,fabsf(a.z)-.25f);u_(h,cbox(b,.050,.40,.045,.012),2);
    u_(h,cbox(S(p,v(-2.38,.56,-.20)),.28,.22,.24,.02),0);V c=S(p,v(-2.38,.56,.045));c.y-=roundf(cl(c.y/.14f,-1,1))*.14f;u_(h,cbox(c,.24,.055,.012,.006),2);u_(h,cbox(S(c,v(0,.01,.016)),.07,.010,.010,.004),1);u_(h,cbox(S(p,v(-2.08,.16,-.25)),.62,.018,.26,.006),2);
    ID=1050;a=S(p,v(-2.62,1.00,-.18));u_(h,cbox(S(a,v(0,.0,0)),.10,.05,.09,.02),0);u_(h,cylz(S(a,v(.0,.10,.02)),.085,.022),1);u_(h,cylz(S(a,v(.0,.10,.02)),.030,.05),2); // taş motoru
    a=S(p,v(-2.22,.985,-.12));u_(h,cbox(a,.07,.045,.08,.012),2);u_(h,cbox(S(a,v(0,.075,0)),.085,.028,.045,.010),1); // mengene
    { // iş parçası: amblemin tüyü, aşama aşama
      V k=S(p,v(-1.72,.98,-.05));F le=.12f+PARCA*.075f;k=rz(k,1.18f);ID=1070;F d=bicak(k.x,k.y,k.z*.6f,.030,.4,PO({-.02,-.035},{le*.6f,-.060},{le+.07f,.010},{le*.6f,.050},{-.02,.035}));if(PARCA)u_(h,d,PARCA>4?10:1);
      u_(h,cbox(S(p,v(-1.72,.965,-.05)),.07,.030,.07,.010),2);}
    // pano ve takımlar
    ID=1100;a=S(p,v(-1.98,1.50,-.99));u_(h,cbox(a,.66,.24,.02,.008),0);b=a;F ix=cl(roundf(b.x/.17f),-3,3);b.x-=ix*.17f;F ln=.18f+.05f*sinf(ix*2.3f);F d=cap(b,v(0,.15,.05),v(0,.15-ln*1.5f,.05),.016,.013);int t=((int)ix+3)%3;d=MN(d,t==0?cbox(S(b,v(0,.15,.05)),.052,.026,.024,.008):t==1?MX(cylz(S(b,v(0,.15,.05)),.040,.012),-cylz(S(b,v(0,.165,.05)),.018,.05)):cbox(S(b,v(0,.12,.05)),.020,.055,.016,.006));ID=1110+(int)ix;u_(h,d,1);
    // gaz tüpleri
    ID=1130;for(int i=0;i<2;i++){V k=S(p,v(-3.32f+i*.26f,.52f-i*.06f,-.55));u_(h,cyly(k,.105,.50f-i*.05f)-.012f,i?0:5);u_(h,cyly(S(k,v(0,.57f-i*.05f,0)),.045,.06),1);u_(h,cyly(S(k,v(0,.25,0)),.121,.012),2);}
    // lamba
    ID=1150;a=S(p,v(-1.80,1.80,-.10));F r_=sqrtf(a.x*a.x+a.z*a.z);u_(h,MX(fabsf(r_-(.22f-(a.y+.05f)*1.5f))*.55f-.010f,fabsf(a.y)-.065f),2);u_(h,cap(p,v(-1.80,1.86,-.10),v(-1.80,2.6,-.10),.012,.012),2);u_(h,MX(r_-.17f,fabsf(a.y+.050f)-.012f),LIT==-1?2:4);
  }
  if(p.x>1.2f&&p.x<2.75f){ // zırh yuvası
    V a=S(p,v(1.95,0,-.62));V b=v(fabsf(a.x),a.y,a.z);ID=1200;u_(h,cbox(S(b,v(.50,.93,0)),.075,.93,.26,.03),0);u_(h,cbox(S(b,v(.425,.95,.18)),.012,.72,.035,.004),7);u_(h,cbox(S(a,v(0,1.90,0)),.57,.075,.28,.03),2);u_(h,cbox(S(a,v(0,.035,.12)),.46,.035,.42,.02),2);u_(h,cbox(S(a,v(0,.074,.12)),.34,.006,.30,.003),0);
    u_(h,cbox(S(a,v(0,.95,-.22)),.44,.90,.03,.01),0);for(int i=0;i<4;i++)u_(h,cbox(S(b,v(.0,.40f+i*.36f,-.18)),.30,.018,.02,.006),2);u_(h,cbox(S(a,v(0,.80,-.15)),.035,.75,.035,.01),2);
    if(DOLU==0){u_(h,cbox(S(a,v(0,1.46,-.06)),.20,.028,.05,.01),1);u_(h,cbox(S(b,v(.19,1.42,-.02)),.022,.05,.05,.008),1);}
  }
  if(p.x>2.6f){ // kapı
    V a=S(p,v(3.12,.92,-1.0));ID=1300;F ka=cbox(a,.40,.92,.10,.03);ka=MX(ka,-box(S(a,v(0,-.05,.05)),.31,.84,.2));u_(h,ka,2);
    if(KAPI){u_(h,box(S(a,v(0,-.05,-.02)),.31,.84,.01),7);}else{V b=v(fabsf(a.x),a.y,a.z);u_(h,cbox(S(b,v(.157,-.05,.01)),.150,.84,.03,.012),0);u_(h,cbox(S(b,v(.157,.30,.045)),.10,.16,.012,.006),2);u_(h,cbox(S(b,v(.157,-.35,.045)),.10,.30,.012,.006),2);}
    u_(h,cbox(S(a,v(0,.86,.115)),.09,.014,.01,.004),4);
  }
}
static H map(V p){H r={9,0,0,-1,0,0};H*h=&r;if(SC){sahne(p,h);return r;}if(CH==2){adam(p,h);return r;}bacak(p,h,CH);V q=p;q.y+=T.hh;kalca(q,h,CH);V g=govdeye(q);govde(g,h,CH);kol(g,h,CH);kafa(g,h,CH);
  if(ALET>0){V a=v(fabsf(g.x),g.y,g.z);if(g.x>0){Fr f=LA[1];V e=S(loc(f,a),v(0,f.len+.05f,.0));ID=800;if(ALET==1){u_(h,cap(e,v(0,-.02,.03),v(0,.06,.26),.022,.017),1);u_(h,cap(e,v(0,.06,.26),v(0,.17,.33),.013,.009),1);}else{u_(h,cap(e,v(0,.02,-.08),v(0,.02,.30),.016,.016),2);u_(h,cbox(S(e,v(0,.02,.33)),.040,.105,.050,.012),1);}}}
  return r;}
static F md(V p){return map(p).d;}
static V nor(V p,F e){V n=v(0,0,0);static const V k[4]={{1,-1,-1},{-1,-1,1},{-1,1,-1},{1,1,1}};for(int i=0;i<4;i++)n=A(n,M(k[i],md(A(p,M(k[i],e)))));return N(n);}
static F shd(V p,V l){F t=.02f,r=1;for(int i=0;i<30&&t<.9f;i++){F d=md(A(p,M(l,t)));if(d<.0008f)return 0;r=MN(r,12*d/t);t+=cl(d,.010f,.09f);}return r;}
static F ao(V p,V n){F s=0,k=1;for(int i=1;i<5;i++){F h=.018f*i;s+=k*(h-md(A(p,M(n,h))));k*=.65f;}return cl(1-5.0f*s,0,1);}
static V eye,fw,rt,up;static F olc=1.0f,PX=0,PY=0,PER=0;static int W=160,Hh=240,AAx=4;static float*out;static int row;static pthread_mutex_t mu=PTHREAD_MUTEX_INITIALIZER;
// stüdyo ortamı (kamera uzayında): dar şeritler, sert ufuk, iki arka kenar ışığı
static F ser(F x,F m,F w,F s){return ss(w+s,w-s,fabsf(x-m));}
static F env(V r,F ro){F x=D(r,rt),y=D(r,up),z=-D(r,fw);F s=.05f+.28f*ro;F e=.02f+.07f*ss(-.1f,1.f,y);
  F ust=ss(.02f-s,.16f+s,y)*ss(1.1f,.80f,y); e+=1.15f*ser(x,-.30f,.17f,s)*ust; e+=.50f*ser(x,.20f,.07f,s)*ust; e+=.30f*ser(x,-.62f,.06f,s)*ust;
  e+=.30f*ser(x,.46f,.13f,s)*ss(-.7f,-.1f,y)*ss(.5f,.2f,y); e+=.13f*ss(-.25f,-.6f,y)*ser(x,-.1f,.5f,s);
  e+=1.1f*ss(.84f-s,.84f+s,fabsf(x))*ss(-.75f,-.2f,y); return e;}
typedef struct{F t,g,z;int m,id;}O_;
static O_ trace(V ro,V rd){O_ o={0,0,99,-1,0};F t=0;H h;int i;for(i=0;i<170;i++){h=map(A(ro,M(rd,t)));if(h.d<.0006f)break;t+=h.d*.92f;if(t>9)return o;} if(i==170&&h.d>.006f)return o;
  V p=A(ro,M(rd,t)),n=nor(p,.0012f),e=M(rd,-1);F oc=ao(p,n);o.z=t;o.m=h.m;o.id=h.id; F ne=cl(D(n,e),0,1);
  if(h.m==4){o.t=1;o.g=1;return o;}
  static const F al[10]={.045f,.36f,.15f,.035f,1,.10f,.012f,1,.13f,.085f}, sp[10]={.50f,.80f,.60f,.05f,0,.5f,.22f,0,.12f,.06f}, rr[10]={.12f,.30f,.40f,.9f,0,.3f,.02f,0,.5f,.8f};
  if(h.m==10){F k=.5f+.5f*D(n,N(v(-.5f,.8f,.6f)));o.t=.13f+.40f*k;o.g=1;return o;}
  if(h.m==7){o.t=.10f+.14f*ss(.2f,1.6f,p.y);o.g=1;return o;}
  V l=N(A(A(M(rt,-.55f),M(up,.95f)),M(fw,-.75f))); F nl=MX(D(n,l),0);F s=nl>0?.25f+.75f*shd(A(p,M(n,.004f)),l):.25f;
  V rf=S(M(n,2*D(n,e)),e);F fr=powf(1-ne,4.f); F E=env(rf,rr[h.m]);
  F c=al[h.m]*(nl*s*.95f+.10f*(.6f+.4f*D(n,up)))+ (sp[h.m]*(.55f+.45f*(1-ne))+fr*.35f*(h.m!=3))*E*(.35f+.65f*s);
  V r1=N(A(A(M(rt,.95f),M(up,.25f)),M(fw,.55f))),r2=N(A(A(M(rt,-.95f),M(up,.15f)),M(fw,.65f))); F rm=MX(MX(D(n,r1),0)*.9f,MX(D(n,r2),0)); c+=rm*rm*(h.m==3?.10f:.42f)*(.3f+.7f*al[h.m]*2);
  // işleme: kenara koşut ince oyuk, pahta parlak ağız, aşınma
  if(h.e>-.9f){F w=-h.e; if(w<.0045f)c=c*1.35f+al[h.m]*.10f*s; else if(w>.015f&&w<.0215f)c*=.42f; F k=h.lu*31.f+h.lv*17.f;F n1=sinf(h.lu*140.f+h.id)*sinf(h.lv*95.f+h.id*2.1f);c*=1.f+.16f*n1;if(w>.03f&&sinf(k*3.f+h.id)>.93f)c*=.6f;}
  if(CH==2&&!SC){F kn=powf(1-ne,2.2f)*(.35f+.65f*MX(D(n,N(A(M(rt,.8f),M(up,.6f)))),0));c=.006f+.55f*kn;if(kn>.12f)o.g=1;}
  c*=.18f+.82f*oc;
  if(SC){ // atölye: tepe lambası, yuvanın ve kapının mavi ışığı
    F k=0;V Lp=v(-1.80,1.74,-.10),d=S(Lp,p);F rr2=L(d);V l3=M(d,1/rr2);F nl3=D(n,l3);if(nl3>0&&LIT>=0){F sh=shd(A(p,M(n,.006f)),l3);k+=sh*ss(.15f,.75f,l3.y)*nl3*(al[h.m]*1.5f+sp[h.m]*.22f*powf(MX(D(rf,l3),0),12))/(rr2*rr2+.22f);}
    F bz=0;for(int i=-1;i<2;i+=2){d=S(v(1.95f+i*.40f,.95f,-.42f),p);d.y*=.35f;F q2=D(d,d);F n3=MX(D(n,N(d)),0);bz+=n3*(al[h.m]+.06f)*.10f/(q2+.03f);}
    o.t=(c*.16f+k*.75f+bz)*oc; o.g=bz>k*.75f+c*.16f?1:0; c=o.t; }
  if(WI>0){V d=S(WL,p);F q2=D(d,d);F r3=sqrtf(q2);V l3=M(d,1/r3);F n3=MX(D(n,l3),0);F k=WI*oc*(n3*(al[h.m]*1.2f+.10f)+sp[h.m]*.35f*powf(MX(D(rf,l3),0),6))/(q2*2.2f+.05f);if(SC)k*=.55f;if(k>c*.9f)o.g=1;c+=k;}
  o.t=c; return o;}
static void*work(void*_){for(;;){pthread_mutex_lock(&mu);int y=row++;pthread_mutex_unlock(&mu);if(y>=Hh)return 0;for(int x=0;x<W;x++)for(int a=0;a<AAx*AAx;a++){F u=((x+(a%AAx+.5f)/AAx)-W/2.f)*olc+PX,w=-((y+(a/AAx+.5f)/AAx)-Hh/2.f)*olc+PY;V hed=A(eye,A(M(rt,u),M(up,w)));O_ o;if(PER>0){V oz=A(eye,M(fw,2.5f-PER));oz=A(oz,A(M(rt,PX),M(up,PY)));V tt=A(hed,M(fw,2.5f));o=trace(oz,N(S(tt,oz)));}else o=trace(hed,fw);float*q=out+((y*W+x)*AAx*AAx+a)*5;q[0]=o.t;q[1]=o.g;q[2]=o.z;q[3]=o.m;q[4]=o.id;}}}
int main(int c,char**a){ // anahtar=değer ... o=çıktı
  F yaw=0,pit=0;const char*f="o.f";
  for(int i=1;i<c;i++){char*e=strchr(a[i],'=');if(!e)continue;*e=0;const char*k=a[i],*w=e+1;F x=atof(w);
    #define KK(n,t) else if(!strcmp(k,n))t=x;
    if(!strcmp(k,"o"))f=w; KK("c",CH)KK("w",W)KK("h",Hh)KK("aa",AAx)KK("s",olc)KK("x",PX)KK("y",PY)KK("yaw",yaw)KK("pit",pit)KK("hy",T.hy)KK("hp",T.hp)KK("hr",T.hr)KK("ly",T.ly)KK("lp",T.lp)KK("lr",T.lr)KK("dy",T.dy)KK("sa0",T.sa[0])KK("sa1",T.sa[1])KK("sb0",T.sb[0])KK("sb1",T.sb[1])KK("eb0",T.eb[0])KK("eb1",T.eb[1])KK("fan",T.fan)KK("agiz",T.agiz)KK("ei0",T.ei[0])KK("ei1",T.ei[1])KK("fz0",T.fz[0])KK("fz1",T.fz[1])KK("fy0",T.fy[0])KK("fy1",T.fy[1])KK("fp0",T.fp[0])KK("fp1",T.fp[1])KK("hh",T.hh)KK("et",T.et)KK("per",PER)KK("sc",SC)KK("lit",LIT)KK("kapi",KAPI)KK("parca",PARCA)KK("dolu",DOLU)KK("alet",ALET)KK("wx",WL.x)KK("wy",WL.y)KK("wz",WL.z)KK("wi",WI)}
  kur(); F y=yaw*DEG,q=pit*DEG; fw=v(-sinf(y)*cosf(q),-sinf(q),-cosf(y)*cosf(q)); rt=N(X(fw,v(0,1,0)));up=X(rt,fw); eye=S(v(0,0,0),M(fw,2.5f)); // PY dünya yüksekliği
  out=malloc((size_t)W*Hh*AAx*AAx*20); pthread_t t[8];for(int i=0;i<4;i++)pthread_create(t+i,0,work,0);for(int i=0;i<4;i++)pthread_join(t[i],0);
  FILE*o=fopen(f,"wb");fwrite(out,20,(size_t)W*Hh*AAx*AAx,o);fclose(o);return 0;}
