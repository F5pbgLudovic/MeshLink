"""Fabrique firmware/radioface/rf_tides.c, la table des ports de la page Marees : ondes de maree de chaque port, noms, niveaux et heures locales.
Usage : python marees.py <copie de slackwater-database> <data.json des ondes de slackwater> [--liste]
Donnees : https://github.com/openwatersio/slackwater-database (TICON-4 CC BY 4.0, NOAA, LINZ, Kartverket, DMI, JMA, JHOD), voir THIRD-PARTY-NOTICES.md.
Definition des ondes : https://github.com/openwatersio/slackwater (MIT), d'apres la liste de l'OHI. Les stations non reutilisables librement sont ecartees."""
import glob, json, math, os, re, sys, collections, unicodedata, importlib.resources
SRC, WAVES = sys.argv[1].rstrip('/\\'), sys.argv[2]
HERE = os.path.dirname(os.path.abspath(__file__))
# ---------------------------------------------------------------- ondes
DEF = {}
for c in json.load(open(WAVES, encoding='utf-8')):
    for n in [c['name']] + c.get('aliases', []): DEF[n] = c
BASE = ['', 'M2', 'K2', 'K1', 'O1', 'J1', 'Mf', 'Mm', 'M3', 'L2', 'M1', 'M1C', 'gamma2', 'alpha2', 'eta2'] # ondes dont Tides.h connait la correction nodale, dans cet ordre
SAME = {'xi2': 'eta2'}
def flat(n): # sept entiers (tau, s, h, p, N', p1, quarts de tour) et corrections : {onde : [puissance pour f, multiple pour u]}
    c = DEF[n]; names = [c['name']] + c.get('aliases', [])
    own = next((SAME.get(x, x) for x in names if SAME.get(x, x) in BASE), None)
    k, no = [0] * 7, collections.OrderedDict()
    for m, e in c.get('members') or []:
        kk, nn = flat(m)
        k = [a + e * b for a, b in zip(k, kk)]
        for f, (p, q) in nn.items(): o = no.setdefault(f, [0, 0]); o[0] += abs(e) * p; o[1] += e * q
    if c['coefficients'] is not None: k = c['coefficients']
    return k, {own: [1, 1]} if own else no
TABLE, RANK = [], {} # ondes de meme argument et de meme correction : une seule
def rank(n):
    k, no = flat(n)
    w = tuple(k), tuple((BASE.index(f), p, q) for f, (p, q) in no.items() if p or q)
    if w not in RANK: RANK[w] = len(TABLE); TABLE.append((n, w))
    return RANK[w]
for n in ('M2', 'S2', 'N2', 'K2', 'MU2', 'NU2', 'L2', '2N2', 'T2', 'LAMBDA2', '2SM2'): rank(n) # les onze premieres : celles du coefficient de maree
# ---------------------------------------------------------------- stations
good = {}
for f in glob.glob(SRC + '/stations/tide/*/*.yaml'):
    cur = None
    for l in open(f, encoding='utf-8').read().split('computed:', 1)[-1].splitlines():
        m = re.match(r'    (\S+/\S+):$', l)
        if m: cur = m[1]
        m = re.match(r'        accepted: (true|false)', l)
        if m and cur: good[cur] = m[1] == 'true'
COUNTRY = {c.split('=')[0]: c.split('=')[1] for c in '''AG=Antigua;AO=Angola;AQ=Antarctique;AR=Argentine;AS=Samoa américaines;AU=Australie;BB=Barbade;BD=Bangladesh;BH=Bahreïn;BM=Bermudes;BR=Brésil;BS=Bahamas;BZ=Belize;CA=Canada;CG=Congo;CI=Côte d'Ivoire;CK=Îles Cook;CL=Chili;CM=Cameroun;CN=Chine;CO=Colombie;CR=Costa Rica;CU=Cuba;CV=Cap-Vert;CW=Curaçao;DE=Allemagne;DJ=Djibouti;DK=Danemark;DO=République dominicaine;EC=Équateur;EG=Égypte;ES=Espagne;FI=Finlande;FJ=Fidji;FM=Micronésie;FO=Îles Féroé;FR=France;GB=Royaume-Uni;GD=Grenade;GH=Ghana;GL=Groenland;GT=Guatemala;GU=Guam;HK=Hong Kong;HN=Honduras;HR=Croatie;HT=Haïti;ID=Indonésie;IE=Irlande;IN=Inde;IO=Océan Indien;IR=Iran;IS=Islande;IT=Italie;JM=Jamaïque;JP=Japon;KE=Kenya;KI=Kiribati;LK=Sri Lanka;MC=Monaco;MG=Madagascar;MH=Îles Marshall;MM=Birmanie;MP=Mariannes du Nord;MR=Mauritanie;MU=Maurice;MV=Maldives;MX=Mexique;MY=Malaisie;MZ=Mozambique;NA=Namibie;NG=Nigeria;NL=Pays-Bas;NO=Norvège;NR=Nauru;NU=Niue;NZ=Nouvelle-Zélande;OM=Oman;PA=Panama;PE=Pérou;PF=Polynésie française;PG=Papouasie;PH=Philippines;PK=Pakistan;PL=Pologne;PR=Porto Rico;PT=Portugal;PW=Palaos;RU=Russie;SB=Îles Salomon;SC=Seychelles;SE=Suède;SG=Singapour;SH=Sainte-Hélène;SN=Sénégal;ST=Sao Tomé;SV=Salvador;TH=Thaïlande;TO=Tonga;TR=Turquie;TT=Trinité-et-Tobago;TV=Tuvalu;TW=Taïwan;TZ=Tanzanie;US=États-Unis;VC=Saint-Vincent;VE=Venezuela;VI=Îles Vierges;VN=Viêt Nam;VU=Vanuatu;WS=Samoa;YE=Yémen;ZA=Afrique du Sud
Cayenne=Guyane;Guadeloupe=Guadeloupe;Marigot=Saint-Martin;Martinique=Martinique;GMT+7=Clipperton;Kerguelen=Terres australes;Mayotte=Mayotte;Reunion=La Réunion;Gambier=Polynésie française;Marquesas=Polynésie française;Tahiti=Polynésie française;Noumea=Nouvelle-Calédonie;Wallis=Wallis-et-Futuna'''.replace('\n', ';').split(';')}
LANDS_OF = dict(Stanley='Îles Malouines', South_Georgia='Géorgie du Sud', Gibraltar='Gibraltar', Jersey='Jersey', Isle_of_Man='Île de Man', Azores='Açores', Madeira='Madère', Macau='Macao', Canary='Canaries', Ceuta='Ceuta', Easter='Île de Pâques', Galapagos='Galápagos', Cape_Verde='Cap-Vert', St_Helena='Sainte-Hélène') # d'apres le fuseau
NAMES = {} # noms a corriger : marees-noms.txt
for l in open(HERE + '/marees-noms.txt', encoding='utf-8'):
    if l.strip() and l[0] != '#': c, k, v = l.rstrip('\n').split('\t'); NAMES[k if '/' in k and ' ' not in k else (c, k)] = v
used = set()
GLYPHS = set(range(0x20, 0x7F)) | set(range(0xA0, 0x180 - 0x80)) | {0x152, 0x153}
def clean(k, d):
    if k in NAMES: used.add(k); return NAMES[k]
    s = re.sub(r'\s+', ' ', d['name'].replace('_', ' ')).strip()
    c = d.get('country_code')
    s = re.sub(r' v\..*$', '', s) if c == 'GL' else s
    if (c, s) in NAMES: used.add((c, s)); return NAMES[(c, s)]
    s = re.sub(r'\s*\(.*?\)|\(.*$', '', s).strip(' ,')
    if s.isupper(): s = s.title()
    if k[:4] == 'tico': # code de l'Etat ou de la province en fin de nom
        s = re.sub(r'\s(BC|Bc|Ontario|Pq|Wa|Wash|Fl|Fla|Florida|Ca|Tx|La|Ms|Al|Ga|Sc|Nc|Va|Md|De|Nj|Ny|Ct|Ri|Ma|Mass|Nh|Me|Maine|Ak|Or|Oregon|Hi)$', '', s)
        s = re.sub(r'\bNr\b.*$|\bNear\b.*$', '', s).strip() or s
    s = re.sub(r', ICWW$|, Massachusetts$|^LAWMA, ', '', s)
    s = re.sub(r'^(\w+), \1\b.*$', r'\1', s)
    if ',' in s and len(s) > (21 if c == 'US' else 26): s = s.split(',')[0]
    for a, b in ((' Hbr', ' Harbour'), (' Is.', ' Islands'), (' Pt.', ' Point'), (' I.', ' Island')): s = s.replace(a, b)
    if (c, s) in NAMES: used.add((c, s)); return NAMES[(c, s)]
    if len(s) > 28: s = s[:28].rsplit(' ', 1)[0].rstrip(' ,-') if ' ' in s[:28] else s[:28]
    r = d.get('region') or ''
    if d.get('country_code') == 'US' and re.fullmatch('[A-Z]{2}', r) and len(s) < 26: s += ' (%s)' % r
    return ''.join(x if ord(x) in GLYPHS else unicodedata.normalize('NFD', x)[0] for x in s)
def far(a, b):
    p, q = math.radians(a[0]), math.radians(b[0]); x = math.radians(b[1] - a[1])
    h = math.sin((q - p) / 2) ** 2 + math.cos(p) * math.cos(q) * math.sin(x / 2) ** 2
    return 12742 * math.asin(math.sqrt(min(1, h)))
MAIN = ('M2', 'S2', 'N2', 'K1', 'O1')
every = []
for k in sorted(good):
    if not good[k]: continue
    p = f'{SRC}/data/{k}.json'
    if not os.path.exists(p): continue
    d = json.load(open(p, encoding='utf-8'))
    if d['type'] != 'reference' or not d['license'].get('commercial_use'): continue
    h = {}
    for x in d['harmonic_constituents']:
        if x['name'] in DEF and x['amplitude'] > 0: h[x['name']] = (x['amplitude'], x['phase'])
    if sum(h.get(n, (0,))[0] for n in MAIN) < .06 or not sum(n in h for n in MAIN[:2]): continue # lac, riviere ou mer sans maree
    if k[:6] == 'ticon/' and d['country_code'] == 'US': continue # rivieres et marais ; la NOAA couvre deja toute la cote
    n = len(used); name = clean(k, d)
    if name != '-': every.append((k, d, h, name, len(used) > n or k in NAMES))
# Une seule station par endroit : la France au complet, ses voisins serres, le reste plus espace
GAP = {'FR': 1.2, 'MC': 1.2, 'GB': 3, 'IE': 3, 'ES': 3, 'PT': 3, 'IT': 3, 'PF': 1.2, 'DE': 7, 'NL': 7, 'US': 11, 'PR': 8, 'VI': 8, 'GL': 15, 'CA': 11, 'DK': 7}
def worth(s): # d'abord les services officiels, puis les series les plus longues
    k, d, h, n, fixed = s
    e = d.get('epoch') or {}
    years = int((e.get('end') or '0')[:4]) - int((e.get('start') or '0')[:4]) if e else 0
    return (fixed, k.split('/')[0] != 'ticon' and d['country_code'] in ('US', 'PR', 'VI', 'JP', 'NO', 'DK', 'GL', 'FO', 'NZ', 'AS', 'GU'), d['datums'].get('MSL', 0) != 0, not re.search(r'\d', n), years)
kept, grid = [], collections.defaultdict(list)
for s in sorted(every, key=worth, reverse=True):
    d = s[1]; at = (d['latitude'], d['longitude']); cell = (int(at[0] // 1), int(at[1] // 1))
    near = [o for i in (-1, 0, 1) for j in (-1, 0, 1) for o in grid[(cell[0] + i, cell[1] + j)]]
    if any(far(at, (o[1]['latitude'], o[1]['longitude'])) < min(GAP.get(d['country_code'], 5), GAP.get(o[1]['country_code'], 5)) for o in near): continue
    kept.append(s); grid[cell].append(s)
# ---------------------------------------------------------------- heure locale : regle POSIX lue a la fin de chaque fichier de zoneinfo
def posix(z):
    b = importlib.resources.files('tzdata').joinpath('zoneinfo/' + z).read_bytes()
    return b.rstrip(b'\n').rsplit(b'\n', 1)[1].decode()
def rule(z): # (heure normale, heure d'ete, debut et fin : mois, semaine, jour, minutes), decalages en minutes a l'est
    s = posix(z); N = r'(?:<[^>]+>|[A-Za-z]+)'; H = r'([+-]?\d+(?::\d+)*)'
    m = re.fullmatch(rf'{N}{H}(?:{N}{H}?(?:,(.+),(.+))?)?', s)
    def mins(x):
        v = x.lstrip('+-').split(':'); return (-1 if x[0] == '-' else 1) * (int(v[0]) * 60 + (int(v[1]) if len(v) > 1 else 0))
    std = -mins(m[1])
    if not m[3]: return (std, std) + (0,) * 8
    dst = -mins(m[2]) if m[2] else std + 60
    o = [std, dst]
    for x in (m[3], m[4]):
        q = re.fullmatch(r'M(\d+)\.(\d+)\.(\d+)(?:/(\S+))?', x); assert q, s
        o += [int(q[1]), int(q[2]), int(q[3]), mins(q[4]) if q[4] else 120]
    return tuple(o)
ZONES, LANDS = [], []
def index(l, v):
    if v not in l: l.append(v)
    return l.index(v)
# ---------------------------------------------------------------- table
COAST = [(51.2, 2.6), (43.2, -1.9)] # ports a coefficient : France, de Dunkerque a Saint-Jean-de-Luz
ports, words, blob, seen = [], [], b'', collections.Counter()
key = lambda s: ''.join(c for c in unicodedata.normalize('NFD', s.replace('œ', 'oe').lower()) if not unicodedata.combining(c))
kept.sort(key=lambda s: (s[1]['country_code'] not in ('FR', 'MC', 'PF'), key(s[3])))
for k, d, h, name, _ in kept:
    cc, tz = d['country_code'], d['timezone']
    land = COUNTRY[tz.split('/')[-1]] if cc == 'FR' and tz != 'Europe/Paris' else 'Antarctique' if tz[:10] == 'Antarctica' and 'Macquarie' not in tz else LANDS_OF.get(tz.split('/')[-1], COUNTRY[cc])
    main = sum(sorted((a for a, g in h.values()), reverse=True)[:6])
    near_us = cc in ('FR', 'MC', 'GB', 'IE', 'ES', 'PT', 'NL', 'IT') # ondes gardees en plus : 1 cm et 1 minute pres du calcul complet
    w = {}
    for n, (a, g) in h.items():
        if a < (max(.002, .001 * main) if near_us else max(.004, .003 * main)): continue
        i = rank(n)
        if i not in w or a > w[i][0]: w[i] = (a, g)
    q = d['datums']; msl = q.get('MSL'); gauge = bool(msl)
    chart = q.get(d['chart_datum'], q.get('LAT', 0))
    if cc in ('FR', 'MC') and gauge and -.7 < q.get('LAT', 0) < (1.5 if tz == 'Europe/Paris' else .75): chart = 0 # maregraphes francais : leur zero est celui des cartes
    z0 = (msl or 0) - chart
    coef = cc == 'FR' and tz == 'Europe/Paris' and (d['longitude'] < 2.6 and not (d['latitude'] < 43.7 and d['longitude'] > 2))
    ports.append((round(d['latitude'] * 180), round(d['longitude'] * 180), len(blob), round(z0 * 1000), len(words), index(LANDS, land), index(ZONES, rule(tz)), len(w), int(coef) | (0 if gauge else 2)))
    blob += name.encode() + b'\0'
    for i, (a, g) in sorted(w.items(), key=lambda x: (x[0] != 0, -x[1][0])): words.append(i << 25 | min(8191, round(a * 1000)) << 12 | round(g * 4096 / 360) % 4096)
    seen[cc] += 1
assert len(TABLE) < 128 and len(blob) < 65536, (len(TABLE), len(blob))
brest = next(i for i, s in enumerate(kept) if s[3] == 'Brest' and s[1]['country_code'] == 'FR')
size = len(ports) * 18 + len(words) * 4 + len(blob) + len(TABLE) * 16
print(len(every), 'stations utiles,', len(ports), 'retenues ;', len(words), 'ondes ;', len(ZONES), 'fuseaux,', len(LANDS), 'pays ;', size, 'octets ; Brest', brest)
print(seen.most_common(25))
if set(NAMES) - used: print('corrections sans objet :', sorted(map(str, set(NAMES) - used)))
if '--liste' in sys.argv:
    for (k, d, h, name, _), p in zip(kept, ports): print('%s\t%s\t%s\t%.3f\t%.3f\t%d\t%d ondes%s' % (k, name, d['country_code'], d['latitude'], d['longitude'], p[3], p[7], ' coef' if p[8] & 1 else ''))
def rows(it, width=190):
    out, line = [], ''
    for s in it:
        if len(line) + len(s) > width: out.append(line); line = ''
        line += s
    return '\n'.join(out + [line])
cstr = lambda s: s.replace('\\', '\\\\').replace('"', '\\"')
with open(HERE + '/radioface/rf_tides.c', 'w', encoding='utf8', newline='\n') as o:
    o.write('// Ports de la page Marees, fabriques par firmware/marees.py : ne pas modifier a la main. Structures : Tides.h\n')
    o.write('// Slackwater database (https://github.com/openwatersio/slackwater-database), dont TICON-4 (Hart-Davis, Dettmering, Seitz 2025, SEANOE, https://doi.org/10.17882/109129, CC BY 4.0), modifie :\n// ondes les plus faibles retirees, valeurs arrondies, noms corriges. Autres sources et mentions : THIRD-PARTY-NOTICES.md\n#include <stdint.h>\n')
    o.write('const struct { int8_t k[7]; uint8_t c[3][3]; } rf_td_waves[] = { // tau, s, h, p, N\', p1, quarts de tour ; corrections : onde de reference, puissance de f, multiple de u + 8\n')
    o.write(rows('{{%s},{%s}},' % (','.join(map(str, w[0])), ','.join('{%d,%d,%d}' % (b, p, q + 8) for b, p, q in w[1]) or '{0}') for n, w in TABLE) + '\n};\n')
    o.write('const uint8_t rf_td_waves_n = %d;\n' % len(TABLE))
    o.write('const struct { int16_t std, dst; struct { uint8_t m, w, d; int16_t at; } on, off; } rf_td_zones[] = { // minutes a l\'est de Greenwich ; debut et fin de l\'heure d\'ete : mois, semaine, jour, minute\n')
    o.write(rows('{%d,%d,{%d,%d,%d,%d},{%d,%d,%d,%d}},' % z for z in ZONES) + '\n};\n')
    o.write('const char *const rf_td_lands[] = {' + ', '.join('"%s"' % cstr(l) for l in LANDS) + '};\n')
    o.write('const struct { int16_t la, lo; uint16_t name; int16_t z0; uint32_t first; uint8_t land, zone, n, flags; } rf_td_ports[] = { // 180es de degre ; niveau moyen au-dessus du zero des cartes, mm ; flags : 1 coefficient, 2 niveau estime\n')
    o.write(rows('{%d,%d,%d,%d,%d,%d,%d,%d,%d},' % (a, b, c, z, f, l, t, n, g) for a, b, c, z, f, l, t, n, g in ports) + '\n};\n')
    o.write('const uint16_t rf_td_ports_n = %d, rf_td_brest = %d;\n' % (len(ports), brest))
    o.write('const char rf_td_names[] =\n' + rows(('"%s\\0"' % cstr(x) for x in blob.decode()[:-1].split('\0')), 170) + ';\n')
    o.write('const uint32_t rf_td_words[] = { // onde (7 bits), amplitude en mm (13), phase en 4096es de tour (12)\n' + rows('0x%x,' % x for x in words) + '\n};\n')
