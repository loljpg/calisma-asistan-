from px import *
B=dict(yaw=-24,pit=2,sa0=.17,sa1=.17,eb0=.25,eb1=.25)
def kareler(c):
    o=[dict(),dict(dy=.012,sa0=.19,sa1=.19,fan=.03,lp=-.01),dict(dy=.024,sa0=.21,sa1=.21,fan=.06,lp=-.025),
       dict(hy=-.30),dict(hy=-.62,hp=.05)]
    if c==0: o+=[dict(fan=.30,sa0=.24,sa1=.24,dy=.01,lp=-.03),dict(fan=.68,sa0=.32,sa1=.32,dy=.02,lp=-.06),dict(fan=1.0,sa0=.38,sa1=.38,dy=.026,lp=-.08,hp=-.06)]
    else: o+=[dict(eb0=.85,sb0=.20,hp=.08,hy=.10,sa0=.22),dict(eb0=1.25,sb0=.48,hp=.20,hy=.24,sa0=.26),dict(eb0=1.40,sb0=.56,hp=.26,hy=.30,sa0=.28)]
    return [{**B,**k} for k in o]
def ciz(c,w,h,s,y,x=0,ks=None,gor=1.0,aa=4): return [isle(cek(f'a{c}',c=c,w=w,h=h,s=s,y=y,x=x,**k,aa=aa),gor=gor) for k in (ks or kareler(c))]
if __name__=='__main__':
    r=[]
    for c in (0,1): r.append(np.hstack(ciz(c,116,96,.0222,1.0,aa=6,gor=1.35)))
    C=np.vstack(r); Image.fromarray(renk(C)).resize((C.shape[1]*2,C.shape[0]*2),0).save('/tmp/a.png')
    r=np.hstack([ciz(c,236,222,.0092,.99,ks=[kareler(c)[k]])[0] for c in(0,1) for k in (0,7)])
    Image.fromarray(renk(r)).resize((r.shape[1]*2,r.shape[0]*2),0).save('/tmp/a2.png')
