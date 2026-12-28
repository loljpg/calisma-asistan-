
from poz import *
import sys
def dene(L,ad='/tmp/y.png',z=5):
    C=np.hstack([ciz1(k,c=c,w=w) for c,k,w in L]); Image.fromarray(renk(C)).resize((C.shape[1]*z,C.shape[0]*z),0).save(ad)
if __name__=='__main__':
    dene([(1,K['kaynak'][0],76),(1,K['cekic'][1],76),(1,K['dusun'][0],56),(1,K['konus'][1],70),(1,K['yumruk'][0],76)])
    dene([(1,K['gerin'][1],76),(1,K['yuru'][0],60),(1,K['yuru'][3],60),(2,A['ayuru'][0],60),(2,A['adur'][0],50),(1,K['dinle'][1],50)],'/tmp/y2.png')

    dene([(1,k,64) for n in ('selam','islem') for k in K[n]],'/tmp/y.png')
    dene([(1,k,64) for n in ('hata','kapan') for k in K[n]],'/tmp/y2.png')
