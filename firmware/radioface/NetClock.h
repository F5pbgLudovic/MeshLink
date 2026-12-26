// MeshLink V1.00 - (c) 2026 F5PBG - GPL v3
// Heure apres une coupure de courant. L'ecran n'a pas d'horloge sauvegardee : il la recoit des autres stations.
// Une station mal reglee ne doit pas suffire : il en faut plusieurs du meme avis.
#pragma once
#include <stdint.h>
#include <stdlib.h>

struct NetClock {
    enum { MAX = 12, NEAR = 120, FLOOR = 1767225600 }; // ecart admis en secondes ; rien avant 2026
    struct { uint32_t from; int64_t off; } s[MAX];
    int n, at;
    int64_t held; bool has;

    // t = heure annoncee par la station, up = secondes depuis le demarrage
    void add(uint32_t from, uint32_t t, uint32_t up)
    {
        if (t < FLOOR || t == 0xFFFFFFFF) return;
        int i = 0;
        while (i < n && s[i].from != from) i++;
        if (i == n) {
            if (n < MAX) n++;
            else { i = at; at = (at + 1) % MAX; }
        }
        s[i].from = from;
        s[i].off = (int64_t)t - up;
    }
    // Plus grand groupe de stations d'accord entre elles ; off = heure du milieu du groupe
    int agree(int64_t &off) const
    {
        int best = 0;
        for (int i = 0; i < n; i++) {
            int c = 0, below = 0;
            for (int j = 0; j < n; j++)
                if (llabs(s[i].off - s[j].off) <= NEAR) { c++; below += s[j].off < s[i].off; }
            if (c > best || (c == best && below == c / 2)) { best = c; off = s[i].off; }
        }
        return best;
    }
    // sys = heure du systeme, quality = 0 inconnue, 2 donnee par une station, 3 ou plus sure (PC, telephone, Internet, GPS)
    uint32_t now(uint32_t up, uint32_t sys, int quality)
    {
        if (quality >= 3 && sys >= FLOOR) return sys;
        int64_t o = 0;
        int c = agree(o);
        if (c >= (quality ? 3 : 2) && (!has || llabs(o - held) > NEAR)) { held = o; has = true; } // sinon garder, pour ne pas sautiller
        if (has) return (uint32_t)(held + up);
        return quality && sys >= FLOOR ? sys : 0;
    }
};
