// MeshLink - (c) 2026 F5PBG - GPL v3
// Derniers DX de DX Summit : adresse a lire et lecture de la reponse. Commun a l'ecran et aux applications, testable sur PC.
#pragma once
#include "RadioFace.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

static inline void dxUrl(uint8_t bands, char *o, size_t n) // bandes : 1 HF, 2 50 MHz, 4 144 MHz, 8 UHF
{
    static const char *B[4] = {"HF", "50MHz", "VHF", "UHF"};
    size_t k = snprintf(o, n, "https://www.dxsummit.fi/api/v1/spots?limit=40&include=");
    for (int i = 0, c = 0; i < 4; i++)
        if (bands >> i & 1 && k < n) k += snprintf(o + k, n - k, "%s%s", c++ ? "," : "", B[i]);
}
// Nombre de DX gardes, du plus recent au plus ancien : bandes choisies seulement, et une station une seule fois par bande
static inline int dxParse(const char *s, uint8_t bands, RadioFace::Dx *d)
{
    int n = 0;
    while (*s && n < RadioFace::MAXDX) {
        if (*s++ != '{') continue;
        RadioFace::Dx x = {};
        float mhz = 0, la = 0, lo = 0;
        auto skip = [&]() { while (*s && *s != '"') s += *s == '\\' && s[1] ? 2 : 1; }; // fin d'un texte
        while (*s && *s != '}') { // couples cle et valeur
            if (*s != '"') { s++; continue; }
            const char *k = ++s;
            skip();
            const size_t kn = s - k;
            if (*s) s++;
            while (*s == ' ' || *s == ':') s++;
            const bool str = *s == '"';
            const char *v = str ? ++s : s;
            if (str) skip();
            else while (*s && *s != ',' && *s != '}') s++;
            const size_t vn = s - v;
            if (str && *s) s++;
            auto is = [&](const char *t) { return kn == strlen(t) && !memcmp(k, t, kn); };
            if (is("frequency")) mhz = strtof(v, nullptr) / 1000;
            else if (is("dx_latitude")) la = strtof(v, nullptr);
            else if (is("dx_longitude")) lo = -strtof(v, nullptr); // DX Summit compte vers l'ouest
            else if (is("dx_call") && str) snprintf(x.call, sizeof(x.call), "%.*s", (int)vn, v);
            else if (is("time") && vn >= 16) memcpy(x.at, v + 11, 5);
        }
        const int b = hamBand(mhz);
        if (!x.call[0] || b < 0 || !(bands >> b & 1)) continue;
        bool again = false;
        for (int i = 0; i < n && !again; i++) again = !strcmp(d[i].call, x.call) && atoi(d[i].freq) == (int)mhz;
        if (again) continue;
        snprintf(x.freq, sizeof(x.freq), "%.3f", mhz);
        for (char *p = x.freq; *p; p++) if (*p == '.') *p = ',';
        if (la >= -90 && la <= 90 && lo >= -180 && lo <= 180) { x.lat = (int16_t)(la * 100); x.lon = (int16_t)(lo * 100); }
        d[n++] = x;
    }
    return n;
}
