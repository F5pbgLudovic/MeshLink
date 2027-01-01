// MeshLink - (c) 2026 F5PBG - GPL v3
// Serveurs meteo publics, sans cle : adresse a lire et lecture de la reponse. Sans dependance, donc testable sur PC.
#pragma once
#include <math.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <time.h>

enum { WX_CLEAR, WX_PARTLY, WX_CLOUD, WX_FOG, WX_RAIN, WX_SNOW, WX_STORM, WX_KINDS };
enum { WX_METNO = 4, WX_METAR = 5, WX_SERVERS = 6 };

// Modeles d'Open-Meteo, pour les quatre premiers serveurs
static inline const char *wxModel(int m)
{
    static const char *M[4] = {"meteofrance_seamless", "ecmwf_ifs025", "icon_seamless", "ukmo_seamless"};
    return M[m & 3];
}
static inline int wxKind(int w) // code OMM
{
    return w <= 1 ? WX_CLEAR : w == 2 ? WX_PARTLY : w == 3 ? WX_CLOUD : w <= 48 ? WX_FOG : w >= 95 ? WX_STORM : (w >= 71 && w <= 77) || w == 85 || w == 86 ? WX_SNOW : WX_RAIN;
}
// Position arrondie au centieme de degre (environ 1 km) avant l'envoi
static inline void wxUrl(int server, double la, double lo, char *o, size_t n)
{
    if (server == WX_METNO) snprintf(o, n, "https://api.met.no/weatherapi/locationforecast/2.0/compact?lat=%.2f&lon=%.2f", la, lo);
    else if (server == WX_METAR)
        snprintf(o, n, "https://aviationweather.gov/api/data/metar?bbox=%.2f,%.2f,%.2f,%.2f&format=json", la - 1, lo - 1.5, la + 1, lo + 1.5);
    else
        snprintf(o, n, "https://api.open-meteo.com/v1/forecast?latitude=%.2f&longitude=%.2f&current=temperature_2m,weather_code&models=%s", la, lo, wxModel(server));
}
static inline bool wxNumber(const char *s, const char *end, const char *k, float &v)
{
    const char *p = s ? strstr(s, k) : nullptr;
    if (!p || (end && p >= end)) return false;
    p += strlen(k);
    char *e;
    v = strtof(p, &e);
    return e != p; // refuse null
}
static inline bool wxParse(int server, const char *s, double la, double lo, uint32_t now, float &temp, int &kind)
{
    if (server < WX_METNO) {
        float c;
        s = strstr(s, "\"current\":{");
        if (!wxNumber(s, nullptr, "\"temperature_2m\":", temp) || !wxNumber(s, nullptr, "\"weather_code\":", c)) return false;
        kind = wxKind((int)c);
        return true;
    }
    if (server == WX_METNO) { // une ligne par heure : prendre l'heure en cours
        const char *p = nullptr;
        time_t t = now;
        struct tm *g = now ? gmtime(&t) : nullptr;
        if (g) {
            char k[40];
            snprintf(k, sizeof(k), "\"time\":\"%04d-%02d-%02dT%02d", g->tm_year + 1900, g->tm_mon + 1, g->tm_mday, g->tm_hour);
            p = strstr(s, k);
        }
        if (!p) p = strstr(s, "\"timeseries\":[");
        if (!wxNumber(p, nullptr, "\"air_temperature\":", temp)) return false;
        p = strstr(p, "\"next_1_hours\"");
        p = p ? strstr(p, "\"symbol_code\":\"") : nullptr;
        if (!p) return false;
        char c[40];
        size_t n = strcspn(p += 15, "\"_");
        if (n >= sizeof(c)) return false;
        memcpy(c, p, n);
        c[n] = 0;
        kind = strstr(c, "thunder") ? WX_STORM : strstr(c, "snow") || strstr(c, "sleet") ? WX_SNOW : strstr(c, "rain") ? WX_RAIN
               : !strcmp(c, "fog") ? WX_FOG : !strcmp(c, "cloudy") ? WX_CLOUD : !strcmp(c, "partlycloudy") ? WX_PARTLY : WX_CLEAR;
        return true;
    }
    float best = 1e9f; // METAR : aerodrome le plus proche ayant un releve recent
    for (const char *p = strstr(s, "\"icaoId\""); p;) {
        const char *e = strstr(p + 8, "\"icaoId\"");
        float t, y, x, o;
        if (wxNumber(p, e, "\"temp\":", t) && wxNumber(p, e, "\"lat\":", y) && wxNumber(p, e, "\"lon\":", x)) {
            const char *q = strstr(p, "\"obsTime\":");
            uint32_t at = q && (!e || q < e) ? strtoul(q + 10, nullptr, 10) : 0;
            o = (float)((y - la) * (y - la) + (x - lo) * (x - lo) * cos(la * 0.0174533) * cos(la * 0.0174533));
            const char *c = strstr(p, "\"cover\":\"");
            if (o < best && !(now && at && now > at + 10800) && c && (!e || c < e)) {
                best = o;
                temp = t;
                c += 9;
                kind = !strncmp(c, "BKN", 3) || !strncmp(c, "OV", 2) ? WX_CLOUD : !strncmp(c, "SCT", 3) ? WX_PARTLY : WX_CLEAR;
                const char *w = strstr(p, "\"wxString\":\"");
                if (w && (!e || w < e)) {
                    char z[40];
                    size_t n = strcspn(w += 12, "\"");
                    if (n >= sizeof(z)) n = sizeof(z) - 1;
                    memcpy(z, w, n);
                    z[n] = 0;
                    if (strstr(z, "TS")) kind = WX_STORM;
                    else if (strstr(z, "SN") || strstr(z, "SG") || strstr(z, "PL")) kind = WX_SNOW;
                    else if (strstr(z, "RA") || strstr(z, "DZ") || strstr(z, "GR") || strstr(z, "GS")) kind = WX_RAIN;
                    else if (strstr(z, "FG")) kind = WX_FOG;
                }
            }
        }
        p = e;
    }
    return best < 1e9f;
}

// ---------------------------------------------------------------- previsions heure par heure, par Open-Meteo
// Une case par heure, de 24 h avant a 95 h apres. gust, rain et kind valent pour l'heure qui commence a t0 + case x 3600
enum { FC_MAX = 120 };
struct FcHour { int8_t temp; uint8_t gust, rain, kind, dir; }; // °C ; km/h ; dixiemes de mm ; WX_ ; d'ou vient le vent, en seiziemes de tour. 255, ou -128 pour temp : inconnu
struct Forecast { uint32_t t0; uint8_t n, model; FcHour h[FC_MAX]; bool mix; }; // mix : rafales de plusieurs modeles

static inline int fcModel(int server) { return server < WX_METNO ? server : 1; } // MET Norway et METAR n'annoncent pas les rafales : ECMWF
static inline void fcUrl(int server, double la, double lo, char *o, size_t n) // au moins 330 octets
{
    snprintf(o, n, "https://api.open-meteo.com/v1/forecast?latitude=%.2f&longitude=%.2f&hourly=temperature_2m,precipitation,weather_code,wind_gusts_10m,wind_direction_10m,cape&models=%s&past_hours=24&forecast_hours=97&timeformat=unixtime&wind_speed_unit=kmh", la, lo, wxModel(fcModel(server)));
}
// Les modeles n'annoncent presque jamais l'orage par leur code. Indice retenu : de la pluie, et assez d'energie dans l'air (CAPE, J/kg)
// dans les trois heures d'avant. Seuils cales sur les orages releves par huit aerodromes francais pendant les etes 2025 et 2026. D'octobre a mars, les averses
// sont frequentes et les orages rares : seuils plus severes, cales sur l'hiver 2025-2026 a Brest, Bordeaux, Paris et Marseille, sans le code du modele
static const struct { uint16_t cape; uint8_t rain; } FC_STORM[2][4] = {{{300, 1}, {500, 1}, {150, 1}, {500, 5}}, {{450, 10}, {500, 1}, {250, 1}, {500, 5}}}; // pluie en dixiemes de mm
static inline bool fcCold(uint32_t t, float lat) // saison froide, hors des tropiques
{
    const int n = ((int)(t / 86400) - 19723 + 1461) % 1461, d = n < 366 ? n - 1 : (n - 366) % 365; // 19723 : 1er janvier 2024, bissextile
    const bool cold = d < 90 || d >= 273;
    return lat > 30 ? cold : lat < -30 && !cold;
}
static inline bool fcParse(const char *s, int server, Forecast &f)
{
    static const char *K[6] = {"\"temperature_2m\":[", "\"wind_direction_10m\":[", "\"wind_gusts_10m\":[", "\"precipitation\":[", "\"weather_code\":[", "\"cape\":["};
    const char *l = strstr(s, "\"latitude\":");
    const float lat = l ? strtof(l + 11, nullptr) : 45;
    s = strstr(s, "\"hourly\":{");
    const char *t = s ? strstr(s, "\"time\":[") : nullptr;
    if (!t) return false;
    f.t0 = strtoul(t + 8, nullptr, 10);
    if (f.t0 < 1700000000 || f.t0 % 3600) return false;
    f.model = fcModel(server);
    f.mix = false;
    f.n = 0;
    uint8_t cape[FC_MAX + 1]; // par pas de 25 J/kg
    memset(cape, 0, sizeof(cape));
    for (int i = 0; i < FC_MAX; i++) f.h[i] = {-128, 255, 255, 255, 255};
    for (int k = 0; k < 6; k++) {
        const char *p = strstr(s, K[k]);
        if (!p) { if (k == 5) break; return false; }
        p = strchr(p, '[');
        for (int i = 0; i <= FC_MAX && p && *p != ']'; i++) {
            char *e;
            const float v = strtof(++p, &e);
            const bool ok = e != p && v > -1000 && v < 100000; // null : inconnu
            p = strpbrk(e, ",]");
            if (!ok) continue;
            const float w = v < 0 ? 0 : v;
            if (k == 5) cape[i] = w >= 6350 ? 254 : (uint8_t)(w / 25);
            else if (k < 2) { // valeur au debut de l'heure
                if (i == FC_MAX) break;
                if (k) f.h[i].dir = (uint8_t)((int)(w / 22.5f + .5f) & 15);
                else f.h[i].temp = (int8_t)lroundf(v < -120 ? -120 : v > 120 ? 120 : v);
            } else if (i) { // valeur de l'heure ecoulee
                FcHour &h = f.h[i - 1];
                if (k == 2) { h.gust = w >= 254 ? 254 : (uint8_t)lroundf(w); if (i > f.n) f.n = i; }
                else if (k == 3) h.rain = w >= 25.4f ? 254 : (uint8_t)lroundf(w * 10);
                else h.kind = wxKind((int)w);
            }
        }
    }
    for (int i = 0; i < f.n; i++) {
        const bool cold = fcCold(f.t0 + i * 3600, lat);
        const auto &m = FC_STORM[cold][f.model];
        if (cold && f.h[i].kind == WX_STORM) f.h[i].kind = WX_RAIN;
        if (f.h[i].rain == 255 || f.h[i].rain < m.rain) continue;
        for (int j = i > 2 ? i - 2 : 0; j <= i + 1; j++)
            if (cape[j] * 25 >= m.cape) f.h[i].kind = WX_STORM;
    }
    return f.n > 24;
}
// Ce qui attend les antennes de l'heure now a la case end : premier episode de rafales d'au moins limit km/h, premier orage, rafale la plus forte. Cases, -1 : rien
// Rafales : la valeur du milieu des quatre modeles, heure par heure. Un seul se trompe souvent : le 31 decembre 2026, pour Brest, 117 km/h d'apres Meteo-France, 97, 104 et 89 d'apres les autres
static inline const char *gustModel(int m) { return m == 1 ? "ecmwf_ifs" : wxModel(m); } // ECMWF : grille de 9 km ; celle de 25 km change de 14 km/h d'une case a l'autre au bord de la mer
static inline void fcGustUrl(double la, double lo, char *o, size_t n) // au moins 330 octets
{
    snprintf(o, n, "https://api.open-meteo.com/v1/forecast?latitude=%.2f&longitude=%.2f&hourly=wind_gusts_10m&models=%s,%s,%s,%s&past_hours=24&forecast_hours=97&timeformat=unixtime&wind_speed_unit=kmh", la, lo, gustModel(0), gustModel(1), gustModel(2), gustModel(3));
}
static inline bool fcGusts(const char *s, Forecast &f) // faux : reponse inutilisable, les rafales du serveur choisi restent
{
    s = strstr(s, "\"hourly\":{");
    const char *t = s ? strstr(s, "\"time\":[") : nullptr;
    if (!t) return false;
    const long shift = ((long)strtoul(t + 8, nullptr, 10) - (long)f.t0) / 3600; // l'heure a pu changer entre les deux demandes
    if (shift < -3 || shift > 3) return false;
    uint8_t v[4][FC_MAX];
    memset(v, 255, sizeof(v));
    int models = 0;
    for (int m = 0; m < 4; m++) {
        char k[60];
        snprintf(k, sizeof(k), "\"wind_gusts_10m_%s\":[", gustModel(m));
        const char *p = strstr(s, k);
        if (!p) continue;
        p = strchr(p, '[');
        bool any = false;
        for (int i = 0; i <= FC_MAX + 3 && p && *p != ']'; i++) {
            char *e;
            const float x = strtof(++p, &e);
            const bool ok = e != p && x >= 0 && x < 1000;
            p = strpbrk(e, ",]");
            const int at = i - 1 + shift; // valeur de l'heure ecoulee
            if (!ok || at < 0 || at >= FC_MAX) continue;
            v[m][at] = x >= 254 ? 254 : (uint8_t)lroundf(x);
            any = true;
        }
        models += any;
    }
    if (models < 2) return false;
    for (int i = 0; i < f.n; i++) {
        int a[4], n = 0;
        for (int m = 0; m < 4; m++) {
            if (v[m][i] == 255) continue;
            int j = n++;
            for (; j > 0 && a[j - 1] > v[m][i]; j--) a[j] = a[j - 1];
            a[j] = v[m][i];
        }
        if (n > 1) f.h[i].gust = n & 1 ? a[n / 2] : (a[n / 2 - 1] + a[n / 2] + 1) / 2;
    }
    return f.mix = true;
}
struct FcWatch { int from, to, top, storm, stormTo, best; };
static inline void fcWatch(const Forecast &f, uint32_t now, int limit, FcWatch &w, int end = FC_MAX)
{
    w = {-1, -1, -1, -1, -1, -1};
    for (int i = now > f.t0 ? (int)((now - f.t0) / 3600) : 0; i < f.n && i < end; i++) {
        const int g = f.h[i].gust == 255 ? -1 : f.h[i].gust;
        if (g >= 0 && (w.best < 0 || g > f.h[w.best].gust)) w.best = i;
        if (limit && g >= limit && (w.from < 0 || i - w.to <= 3)) { // un repit de deux heures ne coupe pas l'episode
            if (w.from < 0) w.from = w.top = i;
            w.to = i;
            if (g > f.h[w.top].gust) w.top = i;
        }
        if (f.h[i].kind == WX_STORM && (w.storm < 0 || i - w.stormTo <= 3)) { if (w.storm < 0) w.storm = i; w.stormTo = i; }
    }
}
