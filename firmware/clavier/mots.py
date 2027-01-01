# Liste des mots proposes par le clavier : base.txt dans l'ordre, puis pluriels, feminins et conjugaisons courantes ; tout est controle avec un dictionnaire Hunspell present sur le PC (il ne sert qu'au controle)
import re,sys,os
D="C:/Program Files/ONLYOFFICE/DesktopEditors/dictionaries/fr_FR/fr_FR"
def rules():
    R={}
    for l in open(D+'.aff',encoding='utf8'):
        p=l.split()
        if len(p)>=5 and p[0] in('SFX','PFX') and not (len(p)==4): 
            R.setdefault(p[1],[]).append((p[0],'' if p[2]=='0' else p[2],p[3].split('/')[0].replace('0','') ,re.compile(('(?:%s)$' if p[0]=='SFX' else '^(?:%s)')%p[4])))
    return R
R=rules(); flag='FLAG long' in open(D+'.aff',encoding='utf8').read()
ALL=set()
for l in open(D+'.dic',encoding='utf8').read().split('\n')[1:]:
    w=l.split()[0] if l.split() else ''
    if not w: continue
    b,_,f=w.partition('/'); ALL.add(b)
    F=[f[i:i+2] for i in range(0,len(f),2)] if flag else list(f)
    for k in F:
        for t,cut,add,cond in R.get(k,()):
            if t=='SFX' and cond.search(b) and b.endswith(cut): ALL.add(b[:len(b)-len(cut)]+add)
low={x.lower() for x in ALL}
base=[]; seen=set()
for w in open('base.txt',encoding='utf8').read().split():
    if w not in seen: seen.add(w); base.append(w)
OK=set('qsl qso qrz qrp qro qrm qrn qsb qsy qth cq dx om yl vhf uhf hf cw ssb fm ft8 rtty aprs dmr lora meshtastic gaulix wifi bluetooth stp svp mdr ouah locator ok cool volts ampères watts kilohertz mégahertz gigahertz préampli hamexpo'.split())
bad=[w for w in base if w not in OK and '_' not in w and w.lower() not in low and not all(x in low or x+'e' in low or len(x)<2 or x in('qu','lorsqu','puisqu','jusqu') for x in re.split("['-]",w))]
print('inconnus :',' '.join(bad))
more=[]
def add(w):
    if w not in seen and w in low: seen.add(w); more.append(w)
for w in base:
    if "'" in w or '_' in w or '-' in w or w in OK or len(w)<3: continue
    if w.endswith('er') and len(w)>4 and w[:-2]+'ons' in low|{w[:-2]+'eons'}:
        r=w[:-2]
        for e in 'e es ent ez ons é ée és ées ais ait aient era erai erez eront erait erais'.split(): add(r+e)
    elif w.endswith('ger'):
        for e in 'e ez eons é ée és eait era erai'.split(): add(w[:-2]+e)
    elif w.endswith('ir') and w[:-1]+'ssons' in low:
        for e in 't s ssez ssons ssent ra rai e es'.split(): add(w[:-1]+e)
    elif w.endswith('re') and len(w)>5:
        for e in 's ez ons ent ra rai rez u ue us ait'.split(): add(w[:-2]+e)
    else:
        if w[-1] not in 'sxz': add(w+'s')
        if w[-1] in 'étils' and w not in('merci','salut','tout','sans','dans'): add(w+'e'); add(w+'es')
words=[w for w in base if w not in bad]+more
print(len(base),len(more),len(words),sum(len(w.encode())+1 for w in words))
UP={'cq','dx','qsl','qso','qrz','qrp','qro','qrm','qrn','qsb','qsy','qth','om','yl','vhf','uhf','hf','cw','ssb','fm','ft8','rtty','aprs','dmr'}
CAP={'france','bretagne','brest','quimper','rennes','nantes','paris','lyon','marseille','toulouse','bordeaux','lille','strasbourg','europe','noël','lora','meshtastic','gaulix','hamexpo','vendée','finistère','morbihan','normandie','alsace','corse','provence','savoie','jura','pyrénées','alpes','vosges','auvergne','occitanie','aquitaine','picardie','lorraine','bourgogne','belgique','suisse','luxembourg','allemagne','espagne','italie','portugal','angleterre','irlande','écosse','canada','québec','guadeloupe','martinique','guyane','mayotte','bluetooth'}
out=[w.upper() if w in UP else {'lora':'LoRa'}.get(w,w[0].upper()+w[1:]) if w in CAP else {'wifi':'Wi-Fi'}.get(w,w) for w in words]
t='/* MeshLink - (c) 2026 F5PBG - GPL v3\n * Mots proposes par le clavier, du plus courant au plus rare ; _ : une espace. Fait par firmware/clavier/mots.py */\nconst char rf_words[] =\n'
l=''
for w in out:
    if len(l.encode())+len(w.encode())>180: t+='"%s"\n'%l; l=''
    l+=w+' '
t+='"%s";\n'%l
open('../../firmware/radioface/rf_words.c','w',encoding='utf8',newline='\n').write(t); open('liste.txt','w',encoding='utf8').write(' '.join(more))
