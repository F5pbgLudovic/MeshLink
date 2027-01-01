# Smileys EmojiOne (CC BY 4.0, police EmojiOneColor-SVGinOT 1.3) : une planche PNG transparente par Edge, 160 points par dessin
import re,subprocess,os,sys,json
from fontTools.ttLib import TTFont
f=TTFont('C:/Windows/Fonts/EmojiOneColor-SVGinOT.ttf'); cm=f.getBestCmap(); go=f.getGlyphOrder()
doc={}
for d in f['SVG '].docList:
    for g in range(d.startGlyphID,d.endGlyphID+1): doc[go[g]]=d.data
# drapeaux : ligatures de deux lettres
lig={}
for lk in f['GSUB'].table.LookupList.Lookup:
    for st in lk.SubTable:
        st=getattr(st,'ExtSubTable',st)
        if hasattr(st,'ligatures'):
            for a,l in st.ligatures.items():
                for x in l: lig[(a,)+tuple(x.Component)]=x.LigGlyph
rev={}
for c,g in cm.items(): rev.setdefault(g,c)
items=[]
for c,g in sorted(cm.items()):
    if c<0x80 or g not in doc or 0x1F3FB<=c<=0x1F3FF or 0x1F1E6<=c<=0x1F1FF: continue
    items.append((c,g))
for k in 'FR BE CH LU DE ES IT PT GB IE NL US CA EU'.split():
    a,b=[cm[0x1F1E6+ord(x)-65] for x in k]
    g=lig.get((a,b))
    if g in doc: items.append((0xF0000|ord(k[0])<<8|ord(k[1]),g))
    else: print('pas de drapeau',k)
print(len(items)); T=set()
N=35; html=[]
for c,g in items:
    s=re.sub(r"^<\?xml.*?\?>",'',doc[g]).strip(); T.add(re.search(r'transform="([^"]*)"',s).group(1))
    s=re.sub(r'viewBox="[^"]*"','viewBox="0 -114.4576 131.072 131.072" width="160" height="160"',s,1)
    html.append(re.sub(r'id="[^"]*"','',s,1) if 'url(#' not in s else s)
print(list(T)[:4],len(T))
rows=(len(items)+N-1)//N
P=8
for p in range(P):
    r0=p*rows//P; r1=(p+1)*rows//P; part=html[r0*N:r1*N]
    open(f'p{p}.html','w',encoding='utf8').write('<!doctype html><meta charset=utf8><style>*{margin:0;padding:0}body{width:%dpx;font-size:0;line-height:0;background:transparent}svg{display:inline-block;vertical-align:top;overflow:hidden}</style>'%(N*160)+''.join(part))
    json.dump([r0,r1],open(f'p{p}.json','w'))
json.dump({'n':N,'codes':[c for c,g in items]},open('codes.json','w'))
