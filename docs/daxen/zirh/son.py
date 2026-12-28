from an import *
import json
def kaydet(C,ad,zem=(4,5,10)):
    P=[*zem]+[int(x) for x in PAL.flatten()]; im=Image.fromarray(C.astype(np.uint8),'P'); im.putpalette(P+[0]*(768-len(P))); im.save(f'out/{ad}.png',transparency=0,optimize=True); print(ad,im.size,os.path.getsize(f'out/{ad}.png'))
os.makedirs('out',exist_ok=True)
for c in (0,1):
    kaydet(np.hstack(ciz(c,270,246,.0092,1.09)),f'b{c}')
    K=ciz(c,116,92,.0222,.985,aa=6,gor=1.35); kaydet(np.hstack(K),f'k{c}')
    n=0
    for k in K: # tahmini RLE boyu (ton 4 bit + tekrar 4 bit)
        for r in k:
            i=0
            while i<len(r):
                j=i
                while j<len(r) and r[j]==r[i] and j-i<16: j+=1
                n+=1;i=j
    print('RLE bayt',n,'ham',116*92//2*len(K))
    kaydet(np.hstack([isle(cek('v',c=c,w=132,h=240,s=.0088,y=1.03,yaw=y)) for y in (0,90,180)]),f'v{c}')
    kaydet(np.hstack([isle(cek('v',c=c,w=132,h=120,s=.0040,y=1.70,yaw=y)) for y in (0,-40,90)]),f'h{c}')
# kart ekranları
o=np.array(Image.open('../../../firmware/onizleme.png').convert('RGB')).astype(float)
ev=o[8:248,336:656].copy(); ay=o[504:744,992:1312].copy()
def boya(a):
    L=a.mean(2); sat=a[...,2]-a[...,0]
    xs=[0,5,16,21,34,53,91,139,201,255]; T=['03040a','04060d','090e1a','0d1424','17233c','25365a','566582','8d9bb8','dfe7f6','ffffff']
    T=np.array([[int(h[i:i+2],16) for i in (0,2,4)] for h in T],float)
    g=np.stack([np.interp(L,xs,T[:,k]) for k in range(3)],2)
    A=np.stack([np.interp(L,[0,60,143,220],[0,24,78,200][0:4]) ,np.interp(L,[0,60,143,220],[0,52,146,226]),np.interp(L,[0,60,143,220],[0,110,240,255])],2)
    m=np.clip((sat-14)/16,0,1)[...,None]; r=g*(1-m)+A*m
    r=np.stack([np.round(np.round(r[...,0]/255*31)/31*255),np.round(np.round(r[...,1]/255*63)/63*255),np.round(np.round(r[...,2]/255*31)/31*255)],2); return r.astype(np.uint8)
y=boya(ev); bg=y[125,300].copy(); y[78:192,:]=bg; y[193:240,0:80]=bg
Image.fromarray(ev.astype(np.uint8)).save('out/ev0.png'); Image.fromarray(y).save('out/ev1.png'); Image.fromarray(ay.astype(np.uint8)).save('out/ay0.png'); Image.fromarray(boya(ay)).save('out/ay1.png'); print('bg',bg)
