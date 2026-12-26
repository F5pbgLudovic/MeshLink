// MeshLink V1.00 - (c) 2026 F5PBG - GPL v3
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

// Position arrondie au centieme de degre (environ 1 km) avant l'envoi
static inline void wxUrl(int server, double la, double lo, char *o, size_t n)
{
    static const char *M[4] = {"meteofrance_seamless", "ecmwf_ifs025", "icon_seamless", "ukmo_seamless"};
    if (server == WX_METNO) snprintf(o, n, "https://api.met.no/weatherapi/locationforecast/2.0/compact?lat=%.2f&lon=%.2f", la, lo);
    else if (server == WX_METAR)
        snprintf(o, n, "https://aviationweather.gov/api/data/metar?bbox=%.2f,%.2f,%.2f,%.2f&format=json", la - 1, lo - 1.5, la + 1, lo + 1.5);
    else
        snprintf(o, n, "https://api.open-meteo.com/v1/forecast?latitude=%.2f&longitude=%.2f&current=temperature_2m,weather_code&models=%s", la, lo, M[server & 3]);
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
        int w = (int)c; // code OMM
        kind = w <= 1 ? WX_CLEAR : w == 2 ? WX_PARTLY : w == 3 ? WX_CLOUD : w <= 48 ? WX_FOG : w >= 95 ? WX_STORM
               : (w >= 71 && w <= 77) || w == 85 || w == 86 ? WX_SNOW : WX_RAIN;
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
