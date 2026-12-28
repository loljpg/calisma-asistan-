from px import *
S=.0222
def arka(w=320,x=0,aa=6,gor=1.0,dit=.34,**k): return isle(cek('ar',sc=1,w=w,h=92,s=S,x=x,y=.955,pit=5,**k,aa=aa),gor=gor,dit=dit,koyu=2)
if __name__=='__main__':
    r=[arka(lit=0,parca=2),arka(lit=5,parca=4,wx=-1.78,wy=1.05,wz=.0,wi=.5),arka(lit=-1,kapi=1,dolu=1)]
    C=np.vstack(r); Image.fromarray(renk(C)).resize((960,276*3),0).save('/tmp/ar.png')
