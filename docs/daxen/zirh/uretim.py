from poz import *
import json,base64
os.makedirs('out2',exist_ok=True)
def rle(C):
    n=0
    for r in C:
        i=0
        while i<len(r):
            j=i
            while j<len(r) and r[j]==r[i] and j-i<16: j+=1
            n+=1;i=j
    return n
def png(C,ad,say=True):
    P=[4,5,10]+[int(x) for x in PAL.flatten()]; im=Image.fromarray(C.astype(np.uint8),'P'); im.putpalette(P+[0]*(768-len(P)))
    im.save(f'out2/{ad}.png',**({'transparency':0} if say else {}),optimize=True)
# --- karakter kareleri: kırpılmış kutular tek sayfada
kar={}; tablo=[]
for n,L in K.items(): kar[n]=[ciz1(k) for k in L]
for n,L in A.items(): kar[n]=[ciz1(k,c=2) for k in L]
W=512; x=y=yh=0; yer=[]; meta={}
for n,L in kar.items():
    m=[];bw=bh=0;t=0;ham=0
    for C in L:
        ys,xs=np.where(C>0); a,b,c,d=xs.min(),xs.max()+1,ys.min(),ys.max()+1; w,h=int(b-a),int(d-c)
        if x+w>W: x=0;y+=yh;yh=0
        yer.append((x,y,C[c:d,a:b])); m.append([x,y,w,h,int(a-75),int(c)]); x+=w; yh=max(yh,h); t+=rle(C[c:d,a:b]); ham+=(w+1)//2*h; bw=max(bw,w);bh=max(bh,h)
    meta[n]=m; tablo.append((n,len(L),bw,bh,ham,t))
S_=np.zeros((y+yh,W),int)
for a,b,C in yer: S_[b:b+C.shape[0],a:a+C.shape[1]]=C
png(S_,'kareler')
# --- sahne ve yamalar
G=1.6; PK=(66,8,106,46) # iş parçası
isik=dict(wx=-1.60,wy=1.20,wz=.10,wi=.6)
gun=arka(lit=0,parca=0,gor=G); gece=arka(lit=-1,parca=0,gor=G); kay=arka(lit=0,parca=0,gor=G,**isik)
kap=arka(lit=-1,parca=0,kapi=1,gor=G); kapg=arka(lit=0,parca=0,kapi=1,gor=G); dol=arka(lit=0,dolu=1,gor=G); dolg=arka(lit=-1,dolu=1,gor=G)
f=np.where(kay!=gun); KB=(int(f[1].min()),int(f[0].min()),int(f[1].max())+1,int(f[0].max())+1); print('kaynak ışığı alanı',KB)
KB=(0,0,152,92)
def kes(C,r): return C[r[1]:r[3],r[0]:r[2]]
EM=(144,2,202,44); KP=(283,0,320,92); YV=(222,0,276,92)
Y={'gun':gun,'gece':gece,'kaynak':kes(kay,KB),'kapi':kes(kapg,KP),'kapig':kes(kap,KP),'yuva':kes(dol,YV),'yuvag':kes(dolg,YV)}
Y['parca']=np.hstack([kes(arka(lit=0,parca=i,gor=G),PK) for i in range(6)]); Y['parcak']=np.hstack([kes(arka(lit=0,parca=i,gor=G,**isik),PK) for i in range(6)])
Y['amblem']=np.hstack([kes(arka(lit=i,gor=G),EM) for i in range(9)]); pass
for k,C in Y.items(): png(C,k,False); tablo.append((k,1,C.shape[1],C.shape[0],(C.shape[1]+1)//2*C.shape[0],rle(C)))
json.dump(dict(palet=[[0,0,0]]+PAL.astype(int).tolist(),kareler=meta,PK=PK,KB=KB,EM=EM,KP=KP,YV=YV),open('out2/meta.json','w'))
assert min(C.min() for C in Y.values())>=1
# --- kart dosyası: golge.bin (biçim: BICIM.md)
import struct
p565=lambda c:(int(round(c[0]/255*31))<<11)|(int(round(c[1]/255*63))<<5)|int(round(c[2]/255*31))
def nib(C):
    h,w=C.shape; Z=np.zeros((h,(w+1)//2*2),np.uint8); Z[:,:w]=C; return ((Z[:,0::2]<<4)|Z[:,1::2]).astype(np.uint8).tobytes()
RES=[('gun',0,0,1),('gece',0,0,1),('kaynak',KB[0],KB[1],1),('kapi',KP[0],KP[1],1),('kapig',KP[0],KP[1],1),('yuva',YV[0],YV[1],1),('yuvag',YV[0],YV[1],1),('parca',PK[0],PK[1],6),('parcak',PK[0],PK[1],6),('amblem',EM[0],EM[1],9)]
fr=[];an=[]
for n,L in kar.items():
    an.append((n,len(fr),len(L)))
    for C,(_,_,w,h,ox,oy) in zip(L,meta[n]): fr.append((w,h,ox,oy,nib(C[oy:oy+h,ox+75:ox+75+w])))
im=[]
for n,x,y,k in RES:
    C=Y[n]; w=C.shape[1]//k
    im.append((n,x,y,w,C.shape[0],k,b''.join(nib(C[:,i*w:(i+1)*w]) for i in range(k))))
hd=8+32+len(an)*12+len(fr)*8+len(im)*20; off=hd; A_=b'';F_=b'';I_=b'';D_=b''
for n,i,k in an: A_+=n.encode().ljust(8,b'\0')+struct.pack('<HH',i,k)
for w,h,ox,oy,b in fr: F_+=struct.pack('<BBbBI',w,h,ox,oy,off+len(D_)); D_+=b
for n,x,y,w,h,k,b in im: I_+=n.encode().ljust(8,b'\0')+struct.pack('<HHHBBI',x,y,w,h,k,off+len(D_)); D_+=b
G_=b'DXG1'+bytes([1,len(an),len(fr),len(im)])+struct.pack('<16H',*([0]+[p565(c) for c in PAL]))+A_+F_+I_+D_
assert len(G_)==hd+len(D_); open('out2/golge.bin','wb').write(G_); print('golge.bin',len(G_),'kare',len(fr),'başlık',hd)
json.dump(tablo,open('out2/tablo.json','w'))
for t in tablo: print(*t)
print('toplam ham',sum(t[4] for t in tablo),'sıkışık',sum(t[5] for t in tablo))
Image.fromarray(renk(S_)).resize((W*3,S_.shape[0]*3),0).save('/tmp/ka.png')
