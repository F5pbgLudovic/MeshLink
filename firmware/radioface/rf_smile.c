/* MeshLink - (c) 2026 F5PBG - GPL v3
 * Lit rf_smileys : u16 taille, u16 nombre, u32 codes tries, u32 debuts (nombre + 1), puis par dessin 16 couleurs RVBA et des octets (longueur - 1) << 4 | couleur */
#include "Smile.h"
#include <string.h>
#if defined(ARDUINO_ARCH_ESP32)
#include <esp_heap_caps.h>
#define ROOM(n) heap_caps_calloc(1, n, MALLOC_CAP_SPIRAM | MALLOC_CAP_8BIT) /* hors de la reserve de LVGL */
#define DROP(p) heap_caps_free(p)
#else
#define ROOM(n) lv_malloc_zeroed(n)
#define DROP(p) lv_free(p)
#endif
extern const uint32_t rf_smileys[]; /* 40 points pour l'ecran, 80 pour le PC et le telephone (app/core/fonts.c) */
#define SIDE ((int)(rf_smileys[0] & 0xffff))
#define COUNT ((int)(rf_smileys[0] >> 16))
/* Dessins plus recents que le jeu : le plus proche */
static const uint32_t NEAR[][2] = {{0x1F929, 0x1F60D}, {0x1F92A, 0x1F61C}, {0x1F92D, 0x1F60A}, {0x1F92F, 0x1F632}, {0x1F970, 0x1F60D}, {0x1F973, 0x1F389}, {0x1F976, 0x1F628}, {0x1F97A, 0x1F622}, {0x1F9E1, 0x2764}, {0x1F90D, 0x2764}, {0x1F90E, 0x2764}};
static int seek(uint32_t c)
{
    int a = 0, b = COUNT - 1;
    while (a <= b) {
        const int m = (a + b) / 2;
        if (rf_smileys[1 + m] == c) return m;
        if (rf_smileys[1 + m] < c) a = m + 1; else b = m - 1;
    }
    return -1;
}
int rfSmile(uint32_t c, uint32_t next)
{
    if (c < 0x200D) return -1;
    if (c == 0x200D || c == 0x20E3 || (c >= 0xFE00 && c <= 0xFE0F) || (c >= 0x1F3FB && c <= 0x1F3FF) || (c >= 0xE0020 && c <= 0xE007F)) return -2;
    if (c >= 0x1F1E6 && c <= 0x1F1FF) { /* drapeau : deux lettres, dessine a la place de la premiere */
        static uint32_t first; static int kept; /* LVGL mesure avec la lettre suivante, puis dessine sans elle */
        if (!next && c == first) return kept;
        first = c;
        const int k = next >= 0x1F1E6 && next <= 0x1F1FF ? seek(0xF0000 | (c - 0x1F1E6 + 65) << 8 | (next - 0x1F1E6 + 65)) : -1;
        return kept = k < 0 ? -2 : k;
    }
    for (unsigned i = 0; i < sizeof(NEAR) / sizeof(NEAR[0]); i++) if (NEAR[i][0] == c) c = NEAR[i][1];
    return c >= 0xF0000 ? -1 : seek(c);
}
void rfSmileDraw(int i, int n, uint8_t *out)
{
    const int s = SIDE;
    const uint32_t *at = rf_smileys + 1 + COUNT;
    const uint8_t *p = (const uint8_t *)(at + COUNT + 1) + at[i], *pal = p;
    float sum[4] = {0};
    p += 64;
    uint8_t *px = (uint8_t *)ROOM(s * s);
    memset(out, 0, n * n * 4);
    if (!px) return;
    for (int k = 0; k < s * s; p++) for (int r = *p >> 4; r >= 0 && k < s * s; r--) px[k++] = *p & 15;
    const float z = (float)s / n;
    for (int y = 0; y < n; y++)
        for (int x = 0; x < n; x++, out += 4) { /* moyenne de la surface couverte, ponderee par l'opacite */
            const float x0 = x * z, x1 = x0 + z, y0 = y * z, y1 = y0 + z;
            memset(sum, 0, sizeof(sum));
            for (int v = (int)y0; v < s && v < y1 - 1e-4f; v++) {
                const float h = (v + 1 < y1 ? v + 1 : y1) - (v > y0 ? v : y0);
                for (int u = (int)x0; u < s && u < x1 - 1e-4f; u++) {
                    const uint8_t *c = pal + px[v * s + u] * 4;
                    const float w = h * ((u + 1 < x1 ? u + 1 : x1) - (u > x0 ? u : x0)) * c[3];
                    sum[0] += w * c[2]; sum[1] += w * c[1]; sum[2] += w * c[0]; sum[3] += w;
                }
            }
            if (sum[3] < .5f) continue;
            for (int k = 0; k < 3; k++) out[k] = (uint8_t)(sum[k] / sum[3] + .5f);
            const float a = sum[3] / (z * z) + .5f;
            out[3] = a > 255 ? 255 : (uint8_t)a;
        }
    DROP(px);
}
typedef struct { uint8_t slot, size; int8_t down; } Kind;
static const Kind K18 = {0, 20, -3}, K21 = {1, 24, -4}, K25 = {2, 28, -4}, K35 = {3, 40, -6}, KEY = {3, 40, -10};
static bool dsc(const lv_font_t *f, lv_font_glyph_dsc_t *d, uint32_t c, uint32_t next)
{
    const Kind *k = (const Kind *)f->dsc;
    const int i = rfSmile(c, next);
    if (i == -1) return false;
    d->is_placeholder = false;
    if (i < 0) { d->adv_w = d->box_w = d->box_h = 0; d->format = LV_FONT_GLYPH_FORMAT_NONE; return true; }
    d->adv_w = k->size + 2;
    d->box_w = d->box_h = k->size;
    d->ofs_x = 1;
    d->ofs_y = k->down;
    d->stride = 0;
    d->format = LV_FONT_GLYPH_FORMAT_IMAGE;
    d->gid.index = i;
    return true;
}
static const void *bits(lv_font_glyph_dsc_t *g, lv_draw_buf_t *b) /* calcule une fois, puis garde dans la grande memoire */
{
    static lv_image_dsc_t **kept;
    const Kind *k = (const Kind *)g->resolved_font->dsc;
    (void)b;
    if (!kept && !(kept = (lv_image_dsc_t **)ROOM(4 * COUNT * sizeof(*kept)))) return NULL;
    lv_image_dsc_t **m = &kept[k->slot * COUNT + g->gid.index];
    if (!*m) {
        const int n = k->size;
        lv_image_dsc_t *q = (lv_image_dsc_t *)ROOM(sizeof(lv_image_dsc_t) + n * n * 4);
        if (!q) return NULL;
        q->header.magic = LV_IMAGE_HEADER_MAGIC;
        q->header.cf = LV_COLOR_FORMAT_ARGB8888;
        q->header.w = q->header.h = n;
        q->header.stride = n * 4;
        q->data_size = n * n * 4;
        q->data = (const uint8_t *)(q + 1);
        rfSmileDraw(g->gid.index, n, (uint8_t *)(q + 1));
        *m = q;
    }
    return *m;
}
#define FONT(name, kind, high, low, next) const lv_font_t name = {.get_glyph_dsc = dsc, .get_glyph_bitmap = bits, .line_height = high, .base_line = low, .subpx = LV_FONT_SUBPX_NONE, .dsc = &kind, .fallback = next}
extern const lv_font_t rf_font_25;
FONT(rf_smile_18, K18, 20, 3, NULL);
FONT(rf_smile_21, K21, 26, 5, NULL);
FONT(rf_smile_25, K25, 30, 5, NULL);
FONT(rf_smile_35, K35, 42, 7, NULL);
FONT(rf_smile_key, KEY, 30, 5, &rf_font_25);
