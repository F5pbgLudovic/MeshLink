// MeshLink V1.00 - (c) 2026 F5PBG - GPL v3
// Lecture des donnees radio publiques, sans rien de propre a l'appareil : essayee aussi sur PC.
#pragma once
#include <stdlib.h>
#include <string.h>

// Bande d'une frequence en MHz : 0 HF, 1 50 MHz, 2 144 MHz, 3 UHF, -1 ailleurs (certains spots sont fantaisistes)
inline int hamBand(float f)
{
    if (f >= 1.8f && f <= 29.7f) return 0;
    if (f >= 50 && f <= 54) return 1;
    if (f >= 144 && f <= 148) return 2;
    if ((f >= 430 && f <= 440) || (f >= 1240 && f <= 1300) || (f >= 2300 && f <= 2450)) return 3;
    return -1;
}
// Echelle NOAA du moment (noaa-scales.json, bloc "0") : type G, S ou R, de 0 a 5, -1 si absente
inline int noaaScale(const char *s, char type)
{
    const char *p = strstr(s, "\"0\":");
    char k[5] = {'"', type, '"', ':', 0};
    if (!p || !(p = strstr(p, k)) || !(p = strstr(p, "\"Scale\":"))) return -1;
    p += 8;
    while (*p == ' ' || *p == '"') p++;
    return *p >= '0' && *p <= '5' ? *p - '0' : -1;
}
// Etat calcule d'un groupe de bandes HF (hamqsl.com) : 1 faible, 2 moyen, 3 bon, 0 inconnu
inline int hamCond(const char *s, int group, bool night)
{
    static const char *G[4] = {"80m-40m", "30m-20m", "17m-15m", "12m-10m"};
    char k[48] = "<band name=\"";
    strcat(k, G[group & 3]);
    strcat(k, night ? "\" time=\"night\">" : "\" time=\"day\">");
    const char *p = strstr(s, k);
    if (!p) return 0;
    p += strlen(k);
    return !strncmp(p, "Good", 4) ? 3 : !strncmp(p, "Fair", 4) ? 2 : !strncmp(p, "Poor", 4) ? 1 : 0;
}
// Centre d'un carre locator de six caracteres
static inline void locatorCenter(const char *s, double &lat, double &lon)
{
    lon = (s[0] - 'A') * 20 + (s[2] - '0') * 2 + (s[4] - 'a' + .5) / 12 - 180;
    lat = (s[1] - 'A') * 10 + (s[3] - '0') + (s[5] - 'a' + .5) / 24 - 90;
}
static inline void locatorOf(double lat, double lon, char *o)
{
    double x = lon + 180, y = lat + 90;
    int i = (int)(x / 20), j = (int)(y / 10);
    x -= i * 20; y -= j * 10;
    int k = (int)(x / 2), l = (int)y;
    o[0] = 'A' + i; o[1] = 'A' + j; o[2] = '0' + k; o[3] = '0' + l;
    o[4] = 'a' + (int)((x - k * 2) * 12); o[5] = 'a' + (int)((y - l) * 24); o[6] = 0;
}
// Phrase GGA d'un GPS ; faux si la phrase est abimee ou d'un autre type
struct Gps { double lat, lon; int sats; bool fix; };
static inline bool gpsGga(const char *s, Gps &g)
{
    const char *e = strchr(s, '*'), *f[9];
    if (s[0] != '$' || !e || strncmp(s + 3, "GGA,", 4)) return false;
    unsigned char x = 0;
    for (const char *p = s + 1; p < e; p++) x ^= *p;
    if (strtoul(e + 1, nullptr, 16) != x) return false;
    int n = 0;
    for (const char *p = s; p < e && n < 9; p++) if (*p == ',') f[n++] = p + 1;
    if (n < 8) return false;
    g.sats = atoi(f[6]);
    double a = atof(f[1]), b = atof(f[3]);
    int d = (int)(a / 100), m = (int)(b / 100);
    g.lat = (d + (a - d * 100) / 60) * (*f[2] == 'S' ? -1 : 1);
    g.lon = (m + (b - m * 100) / 60) * (*f[4] == 'W' ? -1 : 1);
    g.fix = atoi(f[5]) > 0 && f[1][0] != ',' && f[3][0] != ',' && g.lat > -90 && g.lat < 90 && g.lon > -180 && g.lon < 180;
    return true;
}
// Trame COBS sans son zero final ; donne la longueur, 0 si elle est abimee
static inline size_t cobsDecode(const unsigned char *in, size_t n, unsigned char *out)
{
    size_t o = 0;
    for (size_t i = 0; i < n;) {
        unsigned char c = in[i];
        if (!c || i + c > n) return 0;
        for (int k = 1; k < c; k++) out[o++] = in[i + k];
        i += c;
        if (c < 255 && i < n) out[o++] = 0;
    }
    return o;
}
// Eruption en cours (NOAA, rayons X) : classe comme « C1,7 » ; rang 0 pour A et B, 1 C, 2 M, 3 X, -1 si illisible
static inline int flareClass(const char *s, char *out)
{
    const char *p = strstr(s, "\"current_class\":");
    if (!p || !(p = strchr(p + 16, '"'))) return -1;
    static const char L[] = "ABCMX";
    const char *k = p[1] ? strchr(L, p[1]) : nullptr;
    if (!k || p[2] < '0' || p[2] > '9') return -1;
    int n = 0;
    for (p++; *p && *p != '"' && n < 5; p++) out[n++] = *p == '.' ? ',' : *p;
    out[n] = 0;
    return k - L < 1 ? 0 : (int)(k - L) - 1;
}
