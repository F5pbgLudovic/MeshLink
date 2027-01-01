# Range les smileys : 40 points pour l'ecran (rf_smileys.c), 80 pour le PC et le telephone (app/core/fonts/smileys.bin)
# Format : u16 taille, u16 nombre, u32 codes tries, u32 debuts (nombre + 1), puis par dessin 16 couleurs RVBA et des octets (longueur - 1) << 4 | couleur
import json,struct,sys,os
import numpy as np
from PIL import Image,ImageDraw,ImageFont
from concurrent.futures import ProcessPoolExecutor
R='../../'
def bad(c):
    if c in (0x1f197,0x1f198): return False
    return c in (0xa9,0xae,0x2122,0x3030,0x303d,0x3297,0x3299,0x24c2,0x1f004,0x1f0cf,0x1f520,0x1f521,0x1f522,0x1f523,0x1f524,0x1f519,0x1f51a,0x1f51b,0x1f51c,0x1f51d,0x1f532,0x1f533,0x1f52f,0x1f549,0x1f54e,0x267f,0x1f4b1,0x1f4b2,0x1f4f3,0x1f4f4,0x1f51e,0x1f51f,0x1f530,0x1f531,0x1f500,0x1f501,0x1f502,0x1f503,0x1f504,0x1f3e7,0x1f6c2,0x1f6c3,0x1f6c4,0x1f6c5,0x1f6ae,0x1f6b0,0x1f6b1,0x1f6b3,0x1f6af,0x1f6b7,0x1f6b8,0x1f6bb,0x1f6bc,0x1f6be,0x1f3b4,0x1f38e,0x1f38f,0x1f390,0x1f391,0x1f38d,0x1f38b) or 0x1f191<=c<=0x1f251 or 0x1f170<=c<=0x1f190 or 0x1f550<=c<=0x1f567 or 0x2648<=c<=0x2653 or 0x25aa<=c<=0x25fe or 0x2b05<=c<=0x2b1c or 0x1f538<=c<=0x1f53d or 0x231a>c>0x80 or 0x23cf<=c<=0x23fa and c not in(0x23f0,0x23f3,0x23f1) or 0x27a0<=c<=0x27bf or 0x2934<=c<=0x2935 or c in range(0x2720,0x2760) and c not in(0x2728,0x2733,0x2744,0x274c,0x2753,0x2757) or c in(0x262a,0x262e,0x262f,0x2638,0x2626,0x2694,0x2697,0x269b,0x269c,0x26ce,0x271d)
def pack(im):
    a=np.asarray(im).copy(); a[a[...,3]<8]=0
    q=Image.fromarray(a,'RGBA').quantize(16,method=Image.FASTOCTREE,dither=Image.NONE)
    # couleurs affinees : k-moyennes ponderees par l'opacite
    x=a.reshape(-1,4).astype(float); w=x[:,3:]/255; y=np.hstack([x[:,:3]*w,x[:,3:]])
    p=np.array(q.getpalette('RGBA'),float).reshape(-1,4)[:16]; p=np.vstack([p,np.zeros((16-len(p),4))]); c=np.hstack([p[:,:3]*p[:,3:]/255,p[:,3:]]); c[0]=0
    for it in range(14):
        i=((y[:,None]-c[None])**2).sum(2).argmin(1)
        for k in range(1,16):
            m=i==k
            if m.any(): c[k]=y[m].mean(0)
            else: c[k]=y[((y-c[i])**2).sum(1).argmax()]
    i=((y[:,None]-c[None])**2).sum(2).argmin(1); al=np.clip(c[:,3],1,255)
    pal=np.hstack([np.clip(c[:,:3]*255/al[:,None],0,255),c[:,3:]]).round().astype(np.uint8); pal[0]=0
    out=bytearray(pal.tobytes()); r=0; n=len(i)
    while r<n:
        l=1
        while r+l<n and l<16 and i[r+l]==i[r]: l+=1
        out.append((l-1)<<4|int(i[r])); r+=l
    return bytes(out)
def job(a): return pack(a)
def main():
    J=json.load(open('codes.json')); N=J['n']; S={}; dark=[]
    strips=[]
    for p in range(8):
        r0,r1=json.load(open(f'p{p}.json')); strips.append((r0,r1,Image.open(f's{p}.png').convert('RGBA')))
    for i,c in enumerate(J['codes']):
        if bad(c): continue
        r=i//N
        for r0,r1,im in strips:
            if r0<=r<r1: S[c]=im.crop((i%N*160,(r-r0)*160,i%N*160+160,(r-r0)*160+160))
    for c in S: # dessins presque noirs : eclaircis, les touches et les messages sont sur fond sombre
        a=np.asarray(S[c]).astype(float); o=a[...,3]/255; v=a[...,:3].max(2); g=(v-a[...,:3].min(2)<45)&(v<150)
        if (o*g).sum()>.42*o.sum(): a[...,:3]=np.where(g[...,None],np.clip(105+a[...,:3]*.85,0,255),a[...,:3]); S[c]=Image.fromarray(a.round().astype(np.uint8),'RGBA'); dark.append(c)
    print(len(dark),'eclaircis',''.join(chr(c) for c in dark))
    f=ImageFont.truetype(R+'app/core/fonts/lucide.ttf',150); im=Image.new('RGBA',(160,160)); g=DEL
    ImageDraw.Draw(im).text((5,5),chr(g),font=f,fill=(232,236,239,255)); S[0x232b]=im
    codes=sorted(S); print(len(codes),'dessins')
    for size in (40,80):
        def small(im):
            a=np.asarray(im).astype(float); a[...,:3]*=a[...,3:]/255; k=160//size; a=a.reshape(size,k,size,k,4).mean((1,3)); al=np.maximum(a[...,3:],1e-6)
            return Image.fromarray(np.dstack([np.clip(a[...,:3]*255/al,0,255),a[...,3:]]).round().astype(np.uint8),'RGBA')
        with ProcessPoolExecutor(10) as ex: D=list(ex.map(job,[small(S[c]) for c in codes],chunksize=16))
        off=[0]
        for d in D: off.append(off[-1]+len(d))
        b=struct.pack('<HH',size,len(codes))+struct.pack('<%dI'%len(codes),*codes)+struct.pack('<%dI'%len(off),*off)+b''.join(D)
        print(size,len(b))
        if size==80: open(R+'app/core/fonts/smileys.bin','wb').write(b)
        else:
            open('smileys40.bin','wb').write(b)
            t='/* Smileys EmojiOne, (c) Ranks.com Inc., CC BY 4.0 ; police EmojiOneColor-SVGinOT de Brad Erickson, CC BY 4.0. Reduits a 40 points et 16 couleurs par firmware/clavier/paquet.py. Format : voir rf_smile.c */\n#ifndef FONT_DIR /* le PC et le telephone ont les leurs, plus grands */\n#include <stdint.h>\nconst uint32_t rf_smileys[] = {\n'
            b+=b'\0'*(-len(b)%4); w=struct.unpack('<%dI'%(len(b)//4),b)
            t+=''.join(','.join(hex(x) for x in w[k:k+24])+',\n' for k in range(0,len(w),24))+'};\n#endif\n'
            open(R+'firmware/radioface/rf_smileys.c','w',newline='\n').write(t)
from fontTools.ttLib import TTFont
_f=TTFont(R+'app/core/fonts/lucide.ttf'); DEL=[c for c,g in _f.getBestCmap().items() if g=='delete'][0]
if __name__=='__main__': main()
