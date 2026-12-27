// MeshLink - (c) 2026 F5PBG - GPL v3
// Remplissage a bords lisses : chaque arete d'un contour ajoute la surface qu'elle couvre a droite d'elle, cumulee ensuite le long de chaque ligne.
// acc : h lignes de w + 2 valeurs, a zero au depart. Le cumul vaut 1 a l'interieur, 0 dehors, entre les deux au bord ; son signe suit le sens du contour.
#pragma once
#include <math.h>

static inline void edge(float *acc, int w, int h, float ax, float ay, float bx, float by)
{
    if (ay == by) return;
    float dir = 1;
    if (ay > by) { const float x = ax, y = ay; ax = bx; ay = by; bx = x; by = y; dir = -1; }
    if (by <= 0 || ay >= h) return;
    const float k = (bx - ax) / (by - ay);
    float x = ax;
    if (ay < 0) x -= ay * k;
    const int y0 = ay > 0 ? (int)ay : 0, y1 = (int)fminf((float)h, ceilf(by));
    for (int y = y0; y < y1; y++) {
        float *line = &acc[y * (w + 2)];
        const float dy = fminf((float)(y + 1), by) - fmaxf((float)y, ay), next = x + k * dy, d = dy * dir;
        float l = fminf(x, next), r = fmaxf(x, next);
        x = next;
        if (l >= w) continue;
        if (r <= 0) { line[0] += d; continue; }
        if (l < 0 || r > w) { // bord de la zone : par petits pas, les parties hors zone sont rabattues
            const int n = 8;
            for (int i = 0; i < n; i++) {
                float c = l + (r - l) * (i + .5f) / n;
                if (c < 0) c = 0;
                if (c >= w) continue;
                int q = (int)c;
                float f = c - q;
                line[q] += d / n * (1 - f);
                line[q + 1] += d / n * f;
            }
            continue;
        }
        const float lf = floorf(l);
        const int i0 = (int)lf, i1 = (int)ceilf(r);
        if (i1 <= i0 + 1) {
            const float m = .5f * (l + r) - lf;
            line[i0] += d - d * m;
            line[i0 + 1] += d * m;
        } else {
            const float s = 1 / (r - l), f0 = l - lf, a0 = .5f * s * (1 - f0) * (1 - f0), f1 = r - i1 + 1, am = .5f * s * f1 * f1;
            line[i0] += d * a0;
            if (i1 == i0 + 2) line[i0 + 1] += d * (1 - a0 - am);
            else {
                const float a1 = s * (1.5f - f0);
                line[i0 + 1] += d * (a1 - a0);
                for (int i = i0 + 2; i < i1 - 1; i++) line[i] += d * s;
                const float a2 = a1 + (i1 - i0 - 3) * s;
                line[i1 - 1] += d * (1 - a2 - am);
            }
            line[i1] += d * am;
        }
    }
}
