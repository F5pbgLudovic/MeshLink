"""Fabrique firmware/radioface/rf_world.c, la carte du monde de MeshLink : cotes, lacs et villes de Natural Earth (domaine public).
Usage : python carte.py <dossier des fichiers geojson> [tolerance en degres]
Il y faut ne_50m_land, ne_50m_lakes et ne_50m_populated_places_simple (https://github.com/nvkelso/natural-earth-vector, dossier geojson)."""
import json, math, os, sys
SRC, TOL = sys.argv[1], float(sys.argv[2]) if len(sys.argv) > 2 else .16
WEST, SOUTH, NORTH = -169, -60.5, 84 # la carte est coupee dans le detroit de Bering ; l'Antarctique n'y est pas
def rings(n):
    for f in json.load(open(f'{SRC}/{n}.geojson', encoding='utf8'))['features']:
        g = f['geometry']
        for p in g['coordinates'] if g['type'] == 'MultiPolygon' else [g['coordinates']]: yield f['properties'], p
def area(r): return sum(a[0] * b[1] - b[0] * a[1] for a, b in zip(r, r[1:] + r[:1])) / 2
def wide(r): return abs(area(r)) * math.cos(math.radians(sum(y for x, y in r) / len(r))) # surface vraie, en degres carres d'equateur
def slim(r): # Douglas et Peucker, sur un anneau coupe en deux a son point le plus loin
    def cut(a, b):
        keep, todo = {a, b}, [(a, b)]
        while todo:
            a, b = todo.pop(); (x, y), (u, v) = r[a], r[b]; n = math.hypot(u - x, v - y); best, at = TOL, -1
            for i in range(a + 1, b):
                p, q = r[i]; d = abs((u - x) * (y - q) - (x - p) * (v - y)) / n if n > 1e-9 else math.hypot(p - x, q - y)
                if d > best: best, at = d, i
            if at >= 0: keep.add(at); todo += [(a, at), (at, b)]
        return keep
    far = max(range(len(r)), key=lambda i: math.hypot(r[i][0] - r[0][0], r[i][1] - r[0][1])); r = r + [r[0]]
    return [r[i] for i in sorted((cut(0, far) | cut(far, len(r) - 1)) - {len(r) - 1})]
def ready(r, way): # le sens du trace dit s'il s'agit d'une terre (1) ou d'une etendue d'eau (-1)
    r = [(x, y) for x, y, *_ in r]
    if sum(x for x, y in r) / len(r) < WEST: r = [(x + 360, y) for x, y in r] # l'ile entiere, meme a cheval sur le bord
    if r[0] == r[-1]: r.pop()
    if max(y for x, y in r) < SOUTH: return None
    r = slim(r)
    return None if len(r) < 3 else r if area(r) * way > 0 else r[::-1]
out = []
for p, poly in rings('ne_50m_land'):
    if max(y for x, y, *_ in poly[0]) < SOUTH: continue
    if wide([q[:2] for q in poly[0]]) >= .035: out.append(ready(poly[0], 1))
    for h in poly[1:]:
        if wide([q[:2] for q in h]) >= .3: out.append(ready(h, -1))
for p, poly in rings('ne_50m_lakes'):
    if wide([q[:2] for q in poly[0]]) >= .55: out.append(ready(poly[0], -1))
out = sorted((r for r in out if r), key=len, reverse=True)
town = []
for f in json.load(open(f'{SRC}/ne_50m_populated_places_simple.geojson', encoding='utf8'))['features']:
    q = f['properties']; x, y = f['geometry']['coordinates'][:2]; n = max(q.get('pop_max') or 0, 1)
    if y > SOUTH: town.append((x + 360 if x < WEST else x, y, max(1, min(9, round((math.log10(n) - 4.3) * 2.6)))))
if __name__ == '__main__':
    n = sum(map(len, out)); print(len(out), 'traces,', n, 'points,', len(town), 'villes ;', n * 4 + len(out) * 2 + len(town) * 5, 'octets')
    here = os.path.dirname(os.path.abspath(__file__))
    with open(here + '/radioface/rf_world.c', 'w', encoding='utf8', newline='\n') as o:
        o.write('// Carte du monde de MeshLink, fabriquee par firmware/carte.py d\'apres Natural Earth (domaine public).\n// Longitudes de -169 a 191 et latitudes, en centiemes de degre. Terres dans un sens, eaux interieures dans l\'autre.\n#include <stdint.h>\n')
        o.write('const uint16_t rf_world_n[] = {' + ', '.join(str(len(r)) for r in out) + ', 0};\n')
        lines, line = [], ''
        for r in out:
            for x, y in r:
                s = f'{round(x * 100)},{round(y * 100)},'
                if len(line) + len(s) > 180: lines.append(line); line = ''
                line += s
        o.write('const int16_t rf_world[] = {\n' + '\n'.join(lines + [line]) + '\n};\n')
        lines, line = [], ''
        for x, y, z in sorted(town, key=lambda t: t[2]):
            s = f'{round(x * 100)},{round(y * 100)},{z},'
            if len(line) + len(s) > 180: lines.append(line); line = ''
            line += s
        o.write(f'const uint16_t rf_towns_n = {len(town)}; // villes : longitude, latitude, importance de 1 a 9\nconst int16_t rf_towns[] = {{\n' + '\n'.join(lines + [line]) + '\n};\n')
