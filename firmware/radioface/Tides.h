// MeshLink - (c) 2026 F5PBG - GPL v3
// Marees : hauteur d'eau, pleines et basses mers et coefficient, calcules sur place d'apres les ondes de chaque port (rf_tides.c, fabrique par marees.py).
// Arguments astronomiques de Meeus, corrections nodales de l'OHI. Sans dependance, donc testable sur PC.
#pragma once
#include <math.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

struct TdWave { int8_t k[7]; uint8_t c[3][3]; }; // tau, s, h, p, N', p1, quarts de tour ; corrections : onde de reference, puissance de f, multiple de u + 8
struct TdRule { uint8_t m, w, d; int16_t at; };  // mois, semaine (5 : la derniere), jour (0 : dimanche), minute
struct TdZone { int16_t std, dst; TdRule on, off; }; // minutes a l'est de Greenwich ; debut et fin de l'heure d'ete
struct TdPort { int16_t la, lo; uint16_t name; int16_t z0; uint32_t first; uint8_t land, zone, n, flags; }; // 180es de degre ; niveau moyen au-dessus du zero des cartes, mm ; flags : 1 coefficient, 2 niveau estime
extern "C" {
extern const TdWave rf_td_waves[];
extern const TdZone rf_td_zones[];
extern const char *const rf_td_lands[];
extern const TdPort rf_td_ports[];
extern const uint16_t rf_td_ports_n, rf_td_brest;
extern const char rf_td_names[];
extern const uint32_t rf_td_words[]; // onde (7 bits), amplitude en mm (13), phase en 4096es de tour (12)
}
static inline const char *tdName(int i) { return rf_td_names + rf_td_ports[i].name; }
static inline const char *tdLand(int i) { return rf_td_lands[rf_td_ports[i].land]; }

// ---------------------------------------------------------------- heure locale d'un port
static inline int32_t tdDays(int y, int m, int d) // jours depuis le 1er janvier 1970
{
    y -= m <= 2;
    const int e = (y >= 0 ? y : y - 399) / 400, o = y - e * 400, n = (153 * (m + (m > 2 ? -3 : 9)) + 2) / 5 + d - 1;
    return e * 146097 + o * 365 + o / 4 - o / 100 + n - 719468;
}
static inline int32_t tdSwitch(int y, const TdRule &r) // minute locale du changement d'heure, depuis 1970
{
    const int32_t a = tdDays(y, r.m, 1), end = r.m == 12 ? tdDays(y + 1, 1, 1) : tdDays(y, r.m + 1, 1);
    int32_t d = a + ((int)r.d - (int)((a + 4) % 7) + 7) % 7 + (r.w - 1) * 7; // le 1er janvier 1970 etait un jeudi
    while (d >= end) d -= 7;
    return d * 1440 + r.at;
}
static inline int tdOffset(const TdZone &z, uint32_t t) // minutes a l'est de Greenwich a cet instant
{
    if (z.std == z.dst) return z.std;
    const int32_t m = (int32_t)(t / 60), days = (m + z.std) / 1440;
    int y = 1970 + (int)(days / 365.2425f);
    if (tdDays(y + 1, 1, 1) <= days) y++;
    if (tdDays(y, 1, 1) > days) y--;
    const int32_t on = tdSwitch(y, z.on) - z.std, off = tdSwitch(y, z.off) - z.dst;
    return (on < off ? m >= on && m < off : m >= on || m < off) ? z.dst : z.std;
}
static inline uint32_t tdMidnight(const TdZone &z, uint32_t t, int k) // minuit, heure du port, k jours apres celui de t
{
    const int32_t day = (int32_t)((t + tdOffset(z, t) * 60) / 86400) + k;
    uint32_t r = day * 86400u - z.std * 60;
    for (int i = 0; i < 2; i++) r = day * 86400u - tdOffset(z, r) * 60;
    return r;
}

// ---------------------------------------------------------------- calcul
struct TdSun { double v[6]; float n, p, pp; }; // tau, s, h, p, N', p1 en degres ; longitudes du noeud, du perigee et du perihelie en radians
static inline TdSun tdSun(uint32_t t)
{
    const double T = (t / 86400. - 10957.5) / 36525, h = 280.46646 + 36000.76983 * T + .0003032 * T * T, s = 218.3164477 + 481267.88123421 * T - .0015786 * T * T;
    const double p = 83.3532465 + 4069.0137287 * T - .01032 * T * T, n = 125.04452 - 1934.136261 * T + .0020708 * T * T, q = 282.93735 + 1.71946 * T;
    const double D = .017453292519943295;
    return {{t % 86400 / 240. + 180 + h - s, s, h, p, -n, q}, (float)(fmod(n, 360) * D), (float)(fmod(p, 360) * D), (float)(q * D)};
}
static inline void tdNode(int w, const TdSun &a, float &f, float &u) // correction nodale d'une onde de reference ; u en degres
{
    const float N = a.n, p = a.p, c1 = cosf(N), c2 = cosf(2 * N), c3 = cosf(3 * N), s1 = sinf(N), s2 = sinf(2 * N), s3 = sinf(3 * N);
    f = 1; u = 0;
    float x = 0, y = 0;
    switch (w) {
    case 1: f = 1.0003f - .0373f * c1 + .0002f * c2; u = -2.14f * s1; return;                                                                      // M2
    case 2: f = 1.0246f + .2863f * c1 + .0083f * c2 - .0015f * c3; u = -17.74f * s1 + .68f * s2 - .04f * s3; return;                                // K2
    case 3: f = 1.006f + .115f * c1 - .0088f * c2 + .0006f * c3; u = -8.86f * s1 + .68f * s2 - .07f * s3; return;                                   // K1
    case 4: f = 1.0089f + .1871f * c1 - .0147f * c2; u = 10.8f * s1 - 1.34f * s2 + .19f * s3; return;                                               // O1
    case 5: f = 1.0129f + .1676f * c1 - .017f * c2 + .0016f * c3; u = -12.94f * s1 + 1.34f * s2 - .19f * s3; return;                                // J1
    case 6: f = 1.043f + .414f * c1 - .004f * c2; u = -23.7f * s1 + 2.7f * s2 - .4f * s3; return;                                                   // Mf
    case 7: f = 1 - .1311f * c1 + .0538f * cosf(2 * p) + .0205f * cosf(2 * p - N); return;                                                          // Mm
    case 8: f = powf(1.0003f - .0373f * c1 + .0002f * c2, 1.5f); u = -3.21f * s1; return;                                                           // M3
    case 9: x = -.2505f * sinf(2 * p) - .1102f * sinf(2 * p - N) - .0156f * sinf(2 * p - 2 * N) - .037f * s1;                                       // L2
        y = 1 - .2505f * cosf(2 * p) - .1102f * cosf(2 * p - N) - .0156f * cosf(2 * p - 2 * N) - .037f * c1; break;
    case 10: case 11: x = sinf(p) + .2f * sinf(p - N); y = 2 * (cosf(p) + .2f * cosf(p - N)); break;                                                // M1
    case 12: x = .147f * sinf(2 * (N - p)); y = 1 + .147f * cosf(2 * (N - p)); break;                                                               // gamma2
    case 13: x = -.0446f * sinf(p - a.pp); y = 1 - .0446f * cosf(p - a.pp); break;                                                                  // alpha2
    case 14: x = -.439f * s1; y = 1 + .439f * c1; break;                                                                                            // eta2
    default: return;
    }
    f = sqrtf(x * x + y * y);
    u = atan2f(x, y) * 57.29578f - (w == 10 ? p * 57.29578f : 0);
}
// Un port, pret pour quelques jours a partir de t0
struct TdSet {
    enum { MAX = 96 };
    uint32_t t0;
    int n;
    float z0, a[MAX], w[MAX], p[MAX]; // niveau moyen, m ; ondes : amplitude, vitesse en radians par seconde, phase a t0
    float c[MAX], q[MAX], dc[MAX], dq[MAX]; // travail de tdFind, hors de la pile
    void start(int port, uint32_t t, uint32_t span, bool coef = false) // coef : les onze ondes du coefficient, avec l'effet du noeud lunaire que montrent les coefficients publies
    {
        const TdPort &q = rf_td_ports[port];
        const TdSun s = tdSun(t), m = tdSun(t + span / 2), e = tdSun(t + 864000);
        t0 = t;
        z0 = q.z0 * .001f;
        n = 0;
        float F[15], U[15];
        for (int i = 0; i < 15; i++) tdNode(i, m, F[i], U[i]);
        for (int i = 0; i < q.n && n < MAX; i++) {
            const uint32_t x = rf_td_words[q.first + i];
            const int k = x >> 25;
            if (coef && k > 10) continue;
            const TdWave &o = rf_td_waves[k];
            double v = o.k[6] * 90. - (x & 4095) * (360. / 4096), r = 0;
            for (int j = 0; j < 6; j++) { v += o.k[j] * s.v[j]; r += o.k[j] * (e.v[j] - s.v[j]); }
            r += o.k[0] * 3600.; // dix jours : dix tours du soleil moyen
            float f = 1, u = 0;
            for (int j = 0; j < 3 && o.c[j][0]; j++) {
                for (int z = o.c[j][1]; z > 0; z--) f *= F[o.c[j][0]];
                u += (o.c[j][2] - 8) * U[o.c[j][0]];
            }
            if (coef && o.c[0][0] && o.c[0][0] != 2) {
                const float R = u * .01745329f, X = 1 + 1.3f * (f * cosf(R) - 1), Y = 1.3f * f * sinf(R);
                f = sqrtf(X * X + Y * Y);
                u = atan2f(Y, X) * 57.29578f;
            }
            a[n] = (x >> 12 & 8191) * .001f * f;
            w[n] = (float)(r * (.017453292519943295 / 864000));
            p[n++] = (float)(fmod(v + u, 360) * .017453292519943295);
        }
    }
    float height(float dt) const // dt : secondes depuis t0
    {
        float h = z0;
        for (int i = 0; i < n; i++) h += a[i] * cosf(w[i] * dt + p[i]);
        return h;
    }
    void slopes(float dt, float &d, float &c) const // montee de l'eau, m/s, et sa variation
    {
        d = c = 0;
        for (int i = 0; i < n; i++) { const float x = w[i] * dt + p[i]; d -= a[i] * w[i] * sinf(x); c -= a[i] * w[i] * w[i] * cosf(x); }
    }
};
struct Tide { uint32_t t; float h; bool high; };
// Pleines et basses mers pendant span secondes apres t0. Un creux ou une bosse de rien du tout, comme pendant la longue etale du Havre, ne compte pas
static inline int tdFind(TdSet &s, uint32_t span, Tide *o, int max)
{
    static const float H = 900;
    float *c = s.c, *q = s.q, *dc = s.dc, *dq = s.dq, total = 0, was = 0;
    for (int i = 0; i < s.n; i++) { c[i] = cosf(s.p[i]); q[i] = sinf(s.p[i]); dc[i] = cosf(s.w[i] * H); dq[i] = sinf(s.w[i] * H); if (s.w[i] > 5e-5f) total += s.a[i]; }
    const float least = total * .03f < .05f ? total * .03f : .05f;
    int n = 0;
    for (uint32_t t = 0; t <= span + 900; t += 900) { // un pas : un quart d'heure ; les cosinus tournent sans etre recalcules
        float d = 0;
        for (int i = 0; i < s.n; i++) {
            d -= s.a[i] * s.w[i] * q[i];
            const float x = c[i] * dc[i] - q[i] * dq[i];
            q[i] = q[i] * dc[i] + c[i] * dq[i];
            c[i] = x;
        }
        if (t && (was > 0) != (d > 0)) {
            float x = t - H * d / (d - was), v, w;
            for (int i = 0; i < 4; i++) { s.slopes(x, v, w); const float k = fabsf(w) > 1e-12f ? v / w : 0; x -= k > 600 ? 600 : k < -600 ? -600 : k; }
            Tide e = {s.t0 + (uint32_t)(x < 0 ? 0 : x + .5f), s.height(x), was > 0};
            if (n > 1 && e.high == o[n - 2].high && e.t - o[n - 2].t < 21600) n--; // pleine mer double de Bournemouth, basse mer double de Hollande : garder la plus marquee des deux
            if (n && (fabsf(e.h - o[n - 1].h) < least || e.high == o[n - 1].high)) { // bosse : l'effacer avec le creux d'a cote, en gardant le plus haut des deux sommets
                if (e.high != o[n - 1].high) { n--; }
                if (n && e.high == o[n - 1].high && (e.high ? e.h > o[n - 1].h : e.h < o[n - 1].h)) o[n - 1] = e;
            } else if (n < max) o[n++] = e;
            else break;
        }
        was = d;
    }
    return n;
}
// Coefficient : amplitude a Brest des seules ondes semi-diurnes, au moment de la pleine mer correspondante, rapportee a l'unite de hauteur de Brest, 3,05 m
static inline float tdDelay(int port) // retard de la maree sur celle de Brest, en secondes
{
    const float d = ((int)(rf_td_words[rf_td_ports[port].first] & 4095) - (int)(rf_td_words[rf_td_ports[rf_td_brest].first] & 4095)) * (360.f / 4096); // M2 est la premiere onde
    return (d < -180 ? d + 360 : d > 180 ? d - 360 : d) * (3600 / 28.984104f); // la pleine mer de Brest la plus proche, avant ou apres : c'est la regle des annuaires
}
static inline int tdCoef(const TdSet &brest, float dt)
{
    float x = 0, y = 0;
    for (int k = 0; k < 3; k++) { // vers la pleine mer de Brest la plus proche
        x = y = 0;
        for (int i = 0; i < brest.n; i++) { const float v = brest.w[i] * dt + brest.p[i]; x += brest.a[i] * cosf(v); y += brest.a[i] * sinf(v); }
        if (k < 2) dt -= atan2f(y, x) / 1.4052e-4f;
    }
    return (int)lroundf(sqrtf(x * x + y * y) * (100 / 3.05f));
}

// ---------------------------------------------------------------- choix d'un port
static inline float tdKm(double la, double lo, int i)
{
    const float D = .01745329f, a = (float)la * D, b = rf_td_ports[i].la * (D / 180), l = (rf_td_ports[i].lo / 180.f - (float)lo) * D, x = sinf((b - a) / 2), y = sinf(l / 2);
    const float h = x * x + cosf(a) * cosf(b) * y * y;
    return 12742 * asinf(sqrtf(h > 1 ? 1 : h));
}
static inline int tdNearest(double la, double lo, float *km = nullptr)
{
    int best = 0;
    float d = 1e9f;
    for (int i = 0; i < rf_td_ports_n; i++) {
        if (fabsf(rf_td_ports[i].la / 180.f - (float)la) * 111 >= d) continue; // l'ecart de latitude suffit deja
        const float k = tdKm(la, lo, i);
        if (k < d) { d = k; best = i; }
    }
    if (km) *km = d;
    return best;
}
static inline void tdFold(const char *s, char *o, size_t n) // minuscules sans accents, mots separes par une espace
{
    static const char *const L = "aaaaaa*ceeeeiiiidnooooo ouuuuyts"; // U+00C0 a U+00DF ; puis les memes en minuscules
    size_t k = 0;
    for (const uint8_t *p = (const uint8_t *)s; *p && k + 3 < n; p++) {
        char c = *p < 128 ? (char)*p : 0, d = 0;
        if (*p == 0xC3 && p[1]) { const int i = (*++p & 0x1F); c = L[i]; if (c == '*') { c = 'a'; d = 'e'; } if (*p == 0x9F) d = 's'; if (*p == 0xBF) c = 'y'; }
        else if (*p == 0xC5 && p[1]) { p++; c = 'o'; d = 'e'; if (*p == 0xB8) { c = 'y'; d = 0; } }
        else if (*p > 127) { while (p[1] >= 0x80 && p[1] < 0xC0) p++; c = ' '; }
        if (c >= 'A' && c <= 'Z') c += 32;
        if (!((c >= 'a' && c <= 'z') || (c >= '0' && c <= '9'))) { if (k && o[k - 1] != ' ') o[k++] = ' '; continue; }
        o[k++] = c;
        if (d) o[k++] = d;
    }
    while (k && o[k - 1] == ' ') k--;
    o[k] = 0;
}
static inline int tdMatch(const char *name, const char *ask) // chaque mot demande commence un mot du nom, dans l'ordre ; rang du premier mot trouve, -1 : non
{
    int first = -1, w = 0;
    const char *p = name, *q = ask;
    while (*q) {
        size_t l = strcspn(q, " ");
        for (;; w++) {
            if (!*p) return -1;
            const size_t m = strcspn(p, " ");
            const bool hit = !strncmp(p, q, l) || (l == 2 && !strncmp(q, "st", 2) && m == 5 && !strncmp(p, "saint", 5)) || (l == 3 && !strncmp(q, "ste", 3) && m == 6 && !strncmp(p, "sainte", 6)) || (l == 5 && !strncmp(q, "saint", 5) && m == 2 && !strncmp(p, "st", 2));
            const bool small = m < 2 || !strncmp(p, "le ", 3) || !strncmp(p, "la ", 3) || !strncmp(p, "les ", 4) || !strncmp(p, "ile ", 4); // articles : ils ne comptent pas dans le rang
            p += m + (p[m] == ' ');
            if (hit) { if (first < 0) first = w; break; }
            if (small) w--;
        }
        q += l + (q[l] == ' ');
    }
    return first;
}
// Ports dont le nom contient ce qui est tape : d'abord ceux qui commencent ainsi, puis la France, puis les plus proches ; rien de tape : les plus proches
static inline int tdSearch(const char *typed, double la, double lo, uint16_t *o, int max)
{
    char ask[48], name[48];
    tdFold(typed, ask, sizeof(ask));
    float cost[16];
    if (max > 16) max = 16;
    int n = 0;
    for (int i = 0; i < rf_td_ports_n; i++) {
        int r = 0;
        if (ask[0]) {
            tdFold(tdName(i), name, sizeof(name));
            if ((r = tdMatch(name, ask)) < 0) continue;
        } else if (n == max && fabsf(rf_td_ports[i].la / 180.f - (float)la) * 111 >= cost[n - 1]) continue;
        const float c = (r ? 1e6f : 0) + (ask[0] && strcmp(tdLand(i), "France") ? 1e5f : 0) + tdKm(la, lo, i);
        if (n == max && c >= cost[n - 1]) continue;
        int k = n < max ? n++ : n - 1;
        for (; k && cost[k - 1] > c; k--) { cost[k] = cost[k - 1]; o[k] = o[k - 1]; }
        cost[k] = c;
        o[k] = (uint16_t)i;
    }
    return n;
}

// ---------------------------------------------------------------- villes : geocoding-api.open-meteo.com, noms de GeoNames
struct Town { int16_t la, lo; char name[30], where[36]; }; // 180es de degre ; where : « Calvados, France »
static inline bool tdLatin(const char *s, const char *end, char *o, size_t n) // texte JSON : echappements defaits, lettres absentes des polices sans leur accent ; faux : ecriture illisible ici
{
    static const char *const X = "AaAaAaCcCcCcCcDdDdEeEeEeEeEeGgGgGgGgHhHhIiIiIiIiIiJjJjKkkLlLlLlLlLlNnNnNnnNnOoOoOoOoRrRrRrSsSsSsSsTtTtTtUuUuUuUuUuUuWwYyYZzZzZzs"; // U+0100 a U+017F
    size_t k = 0;
    while (s < end && *s && k + 4 < n) {
        uint32_t u = (uint8_t)*s++;
        if (u == '\\' && s < end) {
            u = (uint8_t)*s++;
            if (u == 'u' && s + 4 <= end) { char h[5] = {s[0], s[1], s[2], s[3], 0}; u = 0; sscanf(h, "%x", (unsigned *)&u); s += 4; }
        } else if (u >= 0xC0) {
            const int m = u < 0xE0 ? 1 : u < 0xF0 ? 2 : 3;
            u &= 0x3F >> m;
            for (int i = 0; i < m && s < end; i++) u = u << 6 | (*s++ & 63);
        }
        if (u == 0x2019 || u == 0x2018 || u == 0x02BB || u == 0x02BC) u = 39;
        if (u == 0x2010 || u == 0x2011 || u == 0x2013) u = '-';
        if (u >= 0x100 && u < 0x180 && u != 0x152 && u != 0x153) u = (uint8_t)X[u - 0x100];
        if (u < 32 || (u > 126 && u < 0xA0) || (u > 0xFF && u != 0x152 && u != 0x153)) return false;
        if (u < 0x80) o[k++] = (char)u;
        else { o[k++] = (char)(0xC0 | u >> 6); o[k++] = (char)(0x80 | (u & 63)); }
    }
    o[k] = 0;
    return k > 0;
}
static inline void tdTownUrl(const char *name, char *o, size_t n)
{
    size_t k = (size_t)snprintf(o, n, "https://geocoding-api.open-meteo.com/v1/search?count=6&language=fr&format=json&name=");
    for (const uint8_t *p = (const uint8_t *)name; *p && k + 4 < n; p++) {
        const bool plain = (*p >= 'a' && *p <= 'z') || (*p >= 'A' && *p <= 'Z') || (*p >= '0' && *p <= '9') || *p == '-';
        k += (size_t)snprintf(o + k, n - k, plain ? "%c" : "%%%02X", *p);
    }
}
static inline int tdTowns(const char *s, Town *o, int max) // nombre de villes lues, -1 : reponse illisible
{
    static const char *const K[7] = {"\"name\":", "\"latitude\":", "\"longitude\":", "\"country\":", "\"admin1\":", "\"admin2\":", "\"feature_code\":"};
    if (!strstr(s, "\"generationtime_ms\"")) return -1;
    const char *p = strstr(s, "\"results\":[");
    if (!p) return 0;
    p += 11;
    int n = 0, depth = 0;
    const char *v[7] = {}, *e[7] = {};
    for (; *p && n < max; p++) {
        if (*p == '"') { // cle ou texte
            const char *q = p + 1;
            while (*q && *q != '"') q += *q == '\\' && q[1] ? 2 : 1;
            if (!*q) break;
            for (int i = 0; i < 7 && depth == 1; i++) {
                if (strncmp(p, K[i], strlen(K[i]))) continue;
                const char *a = p + strlen(K[i]);
                while (*a == ' ') a++;
                v[i] = *a == '"' ? a + 1 : a;
                const char *z = v[i];
                if (*a == '"') while (*z && *z != '"') z += *z == '\\' && z[1] ? 2 : 1;
                else z = a + strcspn(a, ",}");
                e[i] = z;
                q = *a == '"' ? z : z - 1;
                break;
            }
            p = q;
        } else if (*p == '{') { if (++depth == 1) memset(v, 0, sizeof(v)); }
        else if (*p == '}') {
            if (--depth || !v[0] || !v[1] || !v[2] || (v[6] && !strncmp(v[6], "AIR", 3))) continue; // un aeroport n'est pas une ville
            Town &t = o[n];
            const float la = strtof(v[1], nullptr), lo = strtof(v[2], nullptr);
            if (!(fabsf(la) <= 90 && fabsf(lo) <= 180) || !tdLatin(v[0], e[0], t.name, sizeof(t.name))) continue;
            t.la = (int16_t)lroundf(la * 180);
            t.lo = (int16_t)lroundf(lo * 180);
            char a[36] = "", c[36] = "";
            const int d = v[3] && !strncmp(v[3], "France", 6) && v[5] ? 5 : v[4] ? 4 : 5; // en France, le departement
            if (v[d]) tdLatin(v[d], e[d], a, sizeof(a));
            if (v[3]) tdLatin(v[3], e[3], c, sizeof(c));
            if (strlen(a) + strlen(c) + 3 > sizeof(t.where)) a[0] = 0;
            snprintf(t.where, sizeof(t.where), "%s%s%s", a, a[0] && c[0] ? ", " : "", c);
            bool twin = false;
            for (int i = 0; i < n; i++) twin |= !strcmp(o[i].name, t.name) && !strcmp(o[i].where, t.where);
            if (!twin) n++;
        } else if (*p == ']' && !depth) break;
    }
    return n;
}
