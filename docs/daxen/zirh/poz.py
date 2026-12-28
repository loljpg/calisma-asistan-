from px import *
from sah import arka,S
import math
SOL=dict(yaw=90,pit=5); ON=dict(yaw=-24,pit=5,sa0=.17,sa1=.17,eb0=.25,eb1=.25)
def yuru(i,n=8,c=1):
    k={**SOL,'yaw':78}
    for b in (0,1):
        t=(i/n+b*.5)%1; st=.30
        if t<.5: z=st-(t/.5)*2*st; y=0; fp=-.25*max(0,1-t/.08) + .5*max(0,(t-.38)/.12)
        else: u=(t-.5)/.5; z=-st+u*2*st; y=.13*math.sin(math.pi*u); fp=.75*(1-u)-.25*u
        k[f'fz{b}']=z; k[f'fy{b}']=y+max(0,fp)*.06; k[f'fp{b}']=fp
        k[f'sb{b}']=-.42*math.cos(2*math.pi*t)+.02; k[f'eb{b}']=.35
    k['hh']=.035+.018*math.cos(4*math.pi*i/n); k['lp']=.06; k['et']=.05+.03*math.sin(4*math.pi*i/n); k['sa0']=k['sa1']=.12
    return k
K={ # c=1 zırhlı
 'nefes':[{**ON},{**ON,'dy':.012,'sa0':.19,'sa1':.19,'lp':-.01},{**ON,'dy':.024,'sa0':.21,'sa1':.21,'lp':-.025}],
 'kaynak':[{**SOL,'yaw':72,'lp':.20,'hp':.22,'sb1':.62,'eb1':.85,'ei1':.25,'sb0':.55,'eb0':.95,'ei0':.35,'sa1':.10,'sa0':.10,'hh':.02,'fz0':.10,'fz1':-.12,'alet':1,'wx':-.05+j*.01,'wy':1.20,'wz':.74,'wi':w} for j,w in ((0,1.0),(1,.10),(0,.45))],
 'cekic':[{**SOL,'yaw':72,'lp':l,'hp':.25,'sb1':a,'eb1':e,'ei1':.15,'sb0':.55,'eb0':.8,'ei0':.3,'sa1':.12,'hh':.02,'fz0':.12,'fz1':-.14,'alet':2} for l,a,e in ((.10,.75,1.55),(.02,1.35,1.75),(.24,.60,.75))],
 'yuru':[yuru(i) for i in range(8)],
 'don':[{**ON,'yaw':40,'sa0':.14,'sa1':.14}],
 'dusun':[{**ON,'hy':.25,'hp':.18+q,'sb1':.75,'eb1':1.95,'ei1':.62,'sb0':.45,'eb0':1.15,'ei0':.75,'sa0':.05,'sa1':.05,'dy':.01*j} for j,q in ((0,0),(1,.05))],
 'dinle':[{**ON,'hr':.16,'hy':-.42,'hp':.06,'lp':.04},{**ON,'hr':.20,'hy':-.42,'hp':.08,'lp':.05,'dy':.010}],
 'konus':[{**ON,'hy':-.30,'sb1':.50,'eb1':1.05,'ei1':-.25,'sa1':.26},{**ON,'hy':-.36,'hp':-.07,'sb1':.70,'eb1':1.20,'ei1':-.45,'sa1':.34,'sb0':.35,'eb0':.8,'dy':.01},{**ON,'hy':-.24,'hp':.09,'sb1':.62,'eb1':.80,'ei1':.05,'sa1':.20}],
 'dikdik':[{'yaw':0,'pit':5,'sa0':.24,'sa1':.24,'eb0':.25,'eb1':.25,'hp':.10}],
 'gerin':[{'yaw':10,'pit':3,'per':2.2,'ly':-.45,'lp':.05,'sb1':-.55,'eb1':2.1,'sa1':.40,'sb0':.8,'eb0':1.5,'ei0':.4,'fz0':.12,'fz1':-.18,'hh':.05,'hp':.1},{'yaw':10,'pit':3,'per':2.2,'ly':-.62,'lp':.07,'sb1':-.75,'eb1':2.2,'sa1':.42,'sb0':.9,'eb0':1.5,'ei0':.4,'fz0':.14,'fz1':-.20,'hh':.07,'hp':.1}],
 'yumruk':[{'yaw':0,'pit':2,'per':1.0,'ly':.35,'lp':.16,'sb1':1.42,'eb1':.03,'sa1':-.62,'ei1':.30,'sb0':-.2,'eb0':1.8,'sa0':.3,'fz0':.05,'fz1':.10,'hh':.06}],
 'bak':[{'yaw':168,'pit':5,'sa0':.16,'sa1':.16,'hp':-.18,'eb0':.2,'eb1':.2}],
 'selam':[{**ON,'yaw':-14,'sb1':.55,'eb1':1.45,'sa1':.30,'ei1':.20},{**ON,'yaw':-14,'hy':-.12,'hp':.05,'sb1':.70,'eb1':2.10,'sa1':.95,'ei1':1.05},{**ON,'yaw':-14,'hy':-.12,'hp':-.08,'sb1':.95,'eb1':1.25,'sa1':.75,'ei1':-.35}],
 'islem':[{**ON,'hp':.18,'hy':-.10,'sb1':.45,'eb1':1.0,'ei1':.05,'sb0':.45,'eb0':1.0,'ei0':.05},{**ON,'hp':.14,'hy':-.10,'sb1':.52,'eb1':1.12,'ei1':.05,'sb0':.52,'eb0':1.12,'ei0':.05,'dy':.012}],
 'hata':[{**ON,'lp':.10,'hp':.32,'hr':.10,'hh':.02,'sa0':.10,'sa1':.10},{**ON,'hr':-.08,'hp':.12,'sb1':.60,'eb1':2.2,'sa1':1.10,'ei1':.70},{**ON,'hr':.26,'hp':.12,'sb1':.55,'eb1':2.35,'sa1':.95,'ei1':1.15}],
 'kapan':[{**ON,'hp':.30,'lp':.06,'hh':.03,'sa0':.10,'sa1':.10},{**ON,'yaw':-38,'hp':.35,'lp':.14,'hh':.20,'fz0':-.22,'fp0':.55,'fy0':.085,'fz1':.16,'sb1':.35,'eb1':.7,'ei1':.1},{**ON,'yaw':-38,'hp':.50,'lp':.20,'hh':.405,'fz0':-.42,'fp0':1.25,'fy0':.115,'fz1':.20,'sb1':.45,'eb1':.9,'ei1':.15,'sb0':.1,'eb0':.5}],
 'aski':[{'yaw':0,'pit':5,'sa0':.12,'sa1':.12,'eb0':.10,'eb1':.10,'hp':.30}],
}
A={ 'ayuru':[{**yuru(i),'yaw':-90} for i in range(8)], 'adur':[{'yaw':0,'pit':5,'eb0':.2,'eb1':.2}] }
def ciz1(k,c=1,w=150,aa=6,gor=1.35): return isle(cek('p',c=c,w=w,h=92,s=S,y=.955,**k,aa=aa),gor=gor)
if __name__=='__main__':
    ar=arka(lit=2,parca=3,gor=1.6); al=arka(lit=2,parca=3,gor=1.6,wx=-1.62,wy=1.22,wz=.05,wi=.5)
    R=[]
    def koy(z,C,x):
        o=z.copy(); w=C.shape[1]; a=max(0,x);b=min(320,x+w); q=C[:,a-x:b-x]; o[:,a:b]=np.where(q>0,q,o[:,a:b]); return o
    L=[('nefes',0,150,ar),('kaynak',0,43,al),('kaynak',1,43,ar),('cekic',0,43,ar),('cekic',1,43,ar),('cekic',2,43,ar),('dusun',0,90,ar),('dinle',0,90,ar),('konus',0,90,ar),('konus',1,90,ar),('konus',2,90,ar),('dikdik',0,90,ar),('gerin',1,90,ar),('yumruk',0,90,ar),('aski',0,173,ar),('don',0,90,ar)]
    for n,i,x,z in L: R.append(koy(z,ciz1(K[n][i]),x))
    for i in (0,1,2,3): R.append(koy(ar,ciz1(K['yuru'][i]),60))
    for i in (0,2): R.append(koy(ar,ciz1(A['ayuru'][i],c=2),150))
    R.append(koy(ar,ciz1(A['adur'][0],c=2),90)); R.append(ar)
    C=np.vstack([np.hstack(R[i:i+3]) for i in range(0,len(R),3)]); Image.fromarray(renk(C)).resize((C.shape[1]*2,C.shape[0]*2),0).save('/tmp/p.png')
