import numpy as np, sys, subprocess, os
from PIL import Image
# 16 renk: 0 saydam, 1-10 soğuk nötr rampa, 11-15 mavi
N=['04050a','0a0c15','131725','20263a','333b54','4e5873','737e9b','a0aac3','cfd6e6','f6f9ff']
M=['08153a','12307a','2460d8','6ab8ff','e6f6ff']
PAL=np.array([[int(h[i:i+2],16) for i in (0,2,4)] for h in N+M],float)
def kuant(P): return np.stack([np.round(np.round(P[:,0]/255*31)*255/31),np.round(np.round(P[:,1]/255*63)*255/63),np.round(np.round(P[:,2]/255*31)*255/31)],1)
PAL=kuant(PAL); PAL[2]=(16,20,41); PAL[3]=(33,40,58) # ekranın 16 bitlik renkleri; koyu grilerde yeşil/mor kayma elle giderildi
ESIK=np.array([.012,.035,.07,.12,.19,.28,.40,.56,.78]) # ton -> basamak
B4=np.array([[0,8,2,10],[12,4,14,6],[3,11,1,9],[15,7,13,5]])/16.-.47
def oku(f,w,h,aa): return np.fromfile(f,np.float32).reshape(h,w,aa*aa,5)
def isle(a,dit=.34,cizgi=True,gor=1.0,koyu=3):
    h,w,n,_=a.shape; t,g,z,m,i=[a[...,k] for k in range(5)]
    dolu=(m>=0); kap=dolu.mean(2); var=kap>=.45
    kg=np.zeros((h,w)); ids=np.where(dolu,i,-1).astype(int); idx=np.full((h,w),-1); ton=np.zeros((h,w)); mal=np.full((h,w),-1); der=np.full((h,w),99.); 
    isik=(m==4).mean(2)
    for y,x in zip(*np.where(var)):
        q=ids[y,x]; u,c=np.unique(q[q>=0],return_counts=True); k=u[np.argmax(c)]; s=q==k
        kg[y,x]=g[y,x][s].mean(); idx[y,x]=k; ton[y,x]=t[y,x][s].mean(); mal[y,x]=np.bincount(m[y,x][s].astype(int)).argmax(); der[y,x]=z[y,x][s].mean()
    lev=np.interp(np.log(np.maximum(ton*gor,1e-4)),np.log(np.r_[.005,ESIK,1.1]),np.arange(11)-.0)
    yy,xx=np.mgrid[:h,:w]; lev=lev+B4[yy%4,xx%4]*dit-.5
    L=np.clip(np.round(lev),0,9).astype(int)
    if cizgi:
        for dy,dx in((1,0),(-1,0),(0,1),(0,-1)):
            ni=np.roll(idx,(dy,dx),(0,1)); nd=np.roll(der,(dy,dx),(0,1))
            arka=var&(ni!=idx)&(ni>=0)&(nd<der-.006)
            L=np.where(arka,np.maximum(L-koyu,0),L)
    C=np.where(var,L+1,0)
    mv=mal==5; C=np.where(mv&var,np.array([1,11,11,11,12,12,13,14,14,15])[L],C)
    C=np.where((kg>.5)&var&(mal!=4)&(L>=2),np.array([1,2,11,11,12,12,13,14,14,15])[L],C)
    # ışık: pikselin çekirdeği ve halesi
    C=np.where(isik>=.5,15,np.where(isik>=.22,14,C)); 
    p=np.pad(isik,1); hale=np.maximum.reduce([p[:-2,1:-1],p[2:,1:-1],p[1:-1,:-2],p[1:-1,2:]])
    C=np.where((hale>=.5)&(isik<.22)&var&(C<=6),np.where(C<=3,12,13),C)
    return C
def renk(C,zemin=(5,6,11)):
    P=np.vstack([[zemin],PAL]); return P[C].astype(np.uint8)
def cek(ad,aa=4,**k):
    f=f'/tmp/{ad}.f'; subprocess.run([os.path.join(os.path.dirname(os.path.abspath(__file__)),'z'),*(f'{x}={y}' for x,y in k.items()),f'aa={aa}',f'o={f}'],check=True); a=oku(f,k['w'],k['h'],aa); os.remove(f); return a
