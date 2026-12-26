// MeshLink - (c) 2026 F5PBG - GPL v3
#include "Draw.h"
#include "lvgl.h"
#include "src/core/lv_refr_private.h"
#include "src/draw/lv_draw_label_private.h"
#include "src/draw/lv_draw_private.h"
#include <math.h>
#include <string.h>
#include <unordered_map>
#define STB_TRUETYPE_IMPLEMENTATION
#define STBTT_STATIC
#include "stb_truetype.h"

LV_FONT_DECLARE(rf_font_18) LV_FONT_DECLARE(rf_font_21) LV_FONT_DECLARE(rf_font_25) LV_FONT_DECLARE(rf_font_35)
LV_FONT_DECLARE(rf_font_150) LV_FONT_DECLARE(rf_icons_28) LV_FONT_DECLARE(ml_icons_28) LV_FONT_DECLARE(ml_icons_20)
extern "C" const unsigned char font_medium[], font_semibold[], font_icons[]; // app/core/fonts, mis en C par la compilation

Canvas canvas;
static const int UNIT = 7;
static lv_display_t *disp;
static float S = 1;

// ---------------------------------------------------------------- traces : contours remplis, bords lisses
struct Pt { float x, y; };
typedef std::vector<Pt> Loop;
typedef std::vector<Loop> Path;
struct Rect { int x0, y0, x1, y1; }; // x1 et y1 exclus
static std::vector<float> acc;

static void edge(int w, int h, Pt a, Pt b) // surface signee couverte a droite de l'arete, cumulee ensuite par ligne
{
    if (a.y == b.y) return;
    float dir = 1;
    if (a.y > b.y) { std::swap(a, b); dir = -1; }
    if (b.y <= 0 || a.y >= h) return;
    const float k = (b.x - a.x) / (b.y - a.y);
    float x = a.x;
    if (a.y < 0) x -= a.y * k;
    const int y0 = a.y > 0 ? (int)a.y : 0, y1 = (int)fminf((float)h, ceilf(b.y));
    for (int y = y0; y < y1; y++) {
        float *line = &acc[y * (w + 2)];
        const float dy = fminf((float)(y + 1), b.y) - fmaxf((float)y, a.y), next = x + k * dy, d = dy * dir;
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
static inline uint32_t mix(uint32_t d, uint32_t c, uint32_t a) // a de 0 a 256
{
    const uint32_t rb = ((d & 0xff00ff) * (256 - a) + (c & 0xff00ff) * a) >> 8 & 0xff00ff, g = ((d & 0xff00) * (256 - a) + (c & 0xff00) * a) >> 8 & 0xff00;
    return 0xff000000 | rb | g;
}
static void fill(const Path &p, float ox, float oy, const Rect &clip, uint32_t col, float opa)
{
    float x0 = 1e9f, y0 = 1e9f, x1 = -1e9f, y1 = -1e9f;
    for (auto &l : p) for (auto &q : l) { x0 = fminf(x0, q.x); y0 = fminf(y0, q.y); x1 = fmaxf(x1, q.x); y1 = fmaxf(y1, q.y); }
    if (x1 <= x0) return;
    Rect r = {(int)floorf(x0 + ox), (int)floorf(y0 + oy), (int)ceilf(x1 + ox), (int)ceilf(y1 + oy)};
    if (r.x0 < clip.x0) r.x0 = clip.x0;
    if (r.y0 < clip.y0) r.y0 = clip.y0;
    if (r.x1 > clip.x1) r.x1 = clip.x1;
    if (r.y1 > clip.y1) r.y1 = clip.y1;
    const int w = r.x1 - r.x0, h = r.y1 - r.y0;
    if (w <= 0 || h <= 0) return;
    acc.assign((size_t)(w + 2) * h, 0.f);
    for (auto &l : p)
        for (size_t i = 0; i < l.size(); i++) {
            const Pt &a = l[i], &b = l[i + 1 < l.size() ? i + 1 : 0];
            edge(w, h, {a.x + ox - r.x0, a.y + oy - r.y0}, {b.x + ox - r.x0, b.y + oy - r.y0});
        }
    for (int y = 0; y < h; y++) {
        const float *a = &acc[y * (w + 2)];
        uint32_t *d = &canvas.px[(r.y0 + y) * canvas.size + r.x0];
        float sum = 0;
        for (int x = 0; x < w; x++) {
            sum += a[x];
            float c = fabsf(sum);
            if (c < .004f) continue;
            if (c > 1) c = 1;
            const uint32_t v = (uint32_t)(c * opa * 256 + .5f);
            d[x] = v >= 255 ? col : mix(d[x], col, v);
        }
    }
    canvas.dirty = true;
}
static void solid(Rect r, const Rect &c, uint32_t col, float opa)
{
    if (r.x0 < c.x0) r.x0 = c.x0;
    if (r.y0 < c.y0) r.y0 = c.y0;
    if (r.x1 > c.x1) r.x1 = c.x1;
    if (r.y1 > c.y1) r.y1 = c.y1;
    const uint32_t v = (uint32_t)(opa * 256 + .5f);
    for (int y = r.y0; y < r.y1; y++) {
        uint32_t *d = &canvas.px[y * canvas.size];
        for (int x = r.x0; x < r.x1; x++) d[x] = v >= 255 ? col : mix(d[x], col, v);
    }
    canvas.dirty = true;
}
static void turn(Loop &l, float cx, float cy, float r, float a0, float a1) // angles en radians, sens horaire a l'ecran
{
    int n = (int)ceilf(fabsf(a1 - a0) / (2 * acosf(1 - fminf(.9f, .08f / fmaxf(r, .1f)))));
    if (n < 1) n = 1;
    for (int i = 0; i <= n; i++) { const float a = a0 + (a1 - a0) * i / n; l.push_back({cx + r * cosf(a), cy + r * sinf(a)}); }
}
static const float PI = 3.14159265f;
static Loop rounded(float x0, float y0, float x1, float y1, float r)
{
    r = fminf(r, fminf(x1 - x0, y1 - y0) / 2);
    Loop l;
    if (r < .3f) return {{x0, y0}, {x1, y0}, {x1, y1}, {x0, y1}};
    turn(l, x0 + r, y0 + r, r, PI, 1.5f * PI);
    turn(l, x1 - r, y0 + r, r, 1.5f * PI, 2 * PI);
    turn(l, x1 - r, y1 - r, r, 0, .5f * PI);
    turn(l, x0 + r, y1 - r, r, .5f * PI, PI);
    return l;
}

// ---------------------------------------------------------------- caracteres : contours des vraies polices
struct Face { stbtt_fontinfo f; const lv_font_t *lv; float px; std::unordered_map<uint32_t, uint32_t> code; std::unordered_map<uint32_t, Path> shape; float at; };
static Face faces[8];
static void faceInit(Face &f, const lv_font_t *lv, const unsigned char *ttf, float px)
{
    f.lv = lv; f.px = px; f.at = 0;
    stbtt_InitFont(&f.f, ttf, 0);
    for (uint32_t c = 0x20; c < 0xF000; c++) { // numero de dessin dans la police LVGL -> caractere
        lv_font_glyph_dsc_t g;
        if (lv_font_get_glyph_dsc(lv, &g, c, 0) && !g.is_placeholder) f.code[g.gid.index] = c;
    }
}
static const Path &shape(Face &f, uint32_t code)
{
    if (f.at != S) { f.shape.clear(); f.at = S; }
    auto it = f.shape.find(code);
    if (it != f.shape.end()) return it->second;
    Path &p = f.shape[code];
    stbtt_vertex *v = nullptr;
    const float k = stbtt_ScaleForMappingEmToPixels(&f.f, f.px * S);
    const int n = stbtt_GetCodepointShape(&f.f, code, &v), parts = f.px * S > 60 ? 16 : 6;
    for (int i = 0; i < n; i++) {
        const Pt q = {v[i].x * k, -v[i].y * k};
        if (v[i].type == STBTT_vmove) { p.push_back({q}); continue; }
        Loop &l = p.back();
        const Pt a = l.back(), c = {v[i].cx * k, -v[i].cy * k}, e = {v[i].cx1 * k, -v[i].cy1 * k};
        if (v[i].type == STBTT_vline) l.push_back(q);
        else
            for (int j = 1; j <= parts; j++) {
                const float t = (float)j / parts, u = 1 - t;
                if (v[i].type == STBTT_vcurve) l.push_back({u * u * a.x + 2 * u * t * c.x + t * t * q.x, u * u * a.y + 2 * u * t * c.y + t * t * q.y});
                else l.push_back({u * u * u * a.x + 3 * u * u * t * c.x + 3 * u * t * t * e.x + t * t * t * q.x, u * u * u * a.y + 3 * u * u * t * c.y + 3 * u * t * t * e.y + t * t * t * q.y});
            }
    }
    stbtt_FreeShape(&f.f, v);
    return p;
}

// ---------------------------------------------------------------- taches de LVGL
static int px(int v) { return (int)lroundf(v * S); }
static Rect area(const lv_area_t &a) { return {px(a.x1), px(a.y1), px(a.x2 + 1), px(a.y2 + 1)}; }
static uint32_t rgb(lv_color_t c) { return 0xff000000 | c.red << 16 | c.green << 8 | c.blue; }
static Rect clipNow;
static void letter(lv_draw_task_t *, lv_draw_glyph_dsc_t *d, lv_draw_fill_dsc_t *, const lv_area_t *)
{
    if (!d || !d->g || !d->g->resolved_font) return;
    const lv_area_t &a = *d->letter_coords;
    for (auto &f : faces) {
        if (f.lv != d->g->resolved_font) continue;
        auto it = f.code.find(d->g->gid.index);
        if (d->g->is_placeholder || it == f.code.end()) break;
        fill(shape(f, it->second), (a.x1 - d->g->ofs_x) * S, (float)px(a.y1 + d->g->box_h + d->g->ofs_y), clipNow, rgb(d->color), d->opa / 255.f);
        return;
    }
    if (d->g->is_placeholder) { // caractere absent de la police
        const Rect r = area(a);
        Path p = {rounded(r.x0 + 1, r.y0 + 1, r.x1 - 1, r.y1 - 1, 0)};
        fill(p, 0, 0, clipNow, rgb(d->color), d->opa / 1000.f);
    }
}
static void run(lv_draw_task_t *t)
{
    lv_area_t c = t->clip_area;
    clipNow = area(c);
    if (clipNow.x0 < 0) clipNow.x0 = 0;
    if (clipNow.y0 < 0) clipNow.y0 = 0;
    if (clipNow.x1 > canvas.size) clipNow.x1 = canvas.size;
    if (clipNow.y1 > canvas.height) clipNow.y1 = canvas.height;
    if (clipNow.x0 >= clipNow.x1 || clipNow.y0 >= clipNow.y1) return;
    const Rect r = area(t->area);
    switch (t->type) {
    case LV_DRAW_TASK_TYPE_FILL: {
        auto *d = (lv_draw_fill_dsc_t *)t->draw_dsc;
        if (!d->radius) solid(r, clipNow, rgb(d->color), d->opa / 255.f);
        else fill({rounded(r.x0, r.y0, r.x1, r.y1, d->radius * S)}, 0, 0, clipNow, rgb(d->color), d->opa / 255.f);
        break;
    }
    case LV_DRAW_TASK_TYPE_BORDER: {
        auto *d = (lv_draw_border_dsc_t *)t->draw_dsc;
        const float w = fmaxf(1, roundf(d->width * S));
        Path p = {rounded(r.x0, r.y0, r.x1, r.y1, d->radius * S)};
        Loop in = rounded(r.x0 + w, r.y0 + w, r.x1 - w, r.y1 - w, fmaxf(0, fminf(d->radius * S, fminf(r.x1 - r.x0, r.y1 - r.y0) / 2.f) - w));
        p.push_back(Loop(in.rbegin(), in.rend()));
        fill(p, 0, 0, clipNow, rgb(d->color), d->opa / 255.f);
        break;
    }
    case LV_DRAW_TASK_TYPE_LABEL: lv_draw_label_iterate_characters(t, (const lv_draw_label_dsc_t *)t->draw_dsc, &t->area, letter); break;
    case LV_DRAW_TASK_TYPE_LINE: {
        auto *d = (lv_draw_line_dsc_t *)t->draw_dsc;
        const Pt a = {((float)d->p1.x + .5f) * S, ((float)d->p1.y + .5f) * S}, b = {((float)d->p2.x + .5f) * S, ((float)d->p2.y + .5f) * S};
        const float h = d->width * S / 2, an = atan2f(b.y - a.y, b.x - a.x);
        Loop l;
        if (d->round_end) turn(l, b.x, b.y, h, an - PI / 2, an + PI / 2);
        else { l.push_back({b.x + h * sinf(an), b.y - h * cosf(an)}); l.push_back({b.x - h * sinf(an), b.y + h * cosf(an)}); }
        if (d->round_start) turn(l, a.x, a.y, h, an + PI / 2, an + 1.5f * PI);
        else { l.push_back({a.x - h * sinf(an), a.y + h * cosf(an)}); l.push_back({a.x + h * sinf(an), a.y - h * cosf(an)}); }
        fill({l}, 0, 0, clipNow, rgb(d->color), d->opa / 255.f);
        break;
    }
    case LV_DRAW_TASK_TYPE_ARC: {
        auto *d = (lv_draw_arc_dsc_t *)t->draw_dsc;
        float a0 = (float)d->start_angle, a1 = (float)d->end_angle;
        while (a1 < a0) a1 += 360;
        if (a1 - a0 > 360) a1 = a0 + 360;
        a0 *= PI / 180; a1 *= PI / 180;
        const float R = d->radius * S, q = fmaxf(0, R - d->width * S), x = d->center.x * S, y = d->center.y * S;
        Path p(1);
        turn(p[0], x, y, R, a0, a1);
        if (d->rounded) turn(p[0], x + (R + q) / 2 * cosf(a1), y + (R + q) / 2 * sinf(a1), (R - q) / 2, a1, a1 + PI);
        if (a1 - a0 > 6.283f) { p.push_back({}); turn(p[1], x, y, q, a1, a0); }
        else turn(p[0], x, y, q, a1, a0);
        if (d->rounded) turn(p[0], x + (R + q) / 2 * cosf(a0), y + (R + q) / 2 * sinf(a0), (R - q) / 2, a0 + PI, a0 + 2 * PI);
        fill(p, 0, 0, clipNow, rgb(d->color), d->opa / 255.f);
        break;
    }
    case LV_DRAW_TASK_TYPE_TRIANGLE: {
        auto *d = (lv_draw_triangle_dsc_t *)t->draw_dsc;
        Loop l;
        for (int i = 0; i < 3; i++) l.push_back({((float)d->p[i].x + .5f) * S, ((float)d->p[i].y + .5f) * S});
        fill({l}, 0, 0, clipNow, rgb(d->color), d->opa / 255.f);
        break;
    }
    default: break; // la facade n'utilise ni image, ni ombre, ni calque
    }
}
static int32_t evaluate(lv_draw_unit_t *, lv_draw_task_t *t)
{
    t->preference_score = 0;
    t->preferred_draw_unit_id = UNIT;
    return 0;
}
static int32_t dispatch(lv_draw_unit_t *, lv_layer_t *layer)
{
    lv_draw_task_t *t = lv_draw_get_available_task(layer, nullptr, UNIT);
    if (!t) return LV_DRAW_UNIT_IDLE;
    if (!lv_draw_layer_alloc_buf(layer)) return LV_DRAW_UNIT_IDLE;
    t->state = LV_DRAW_TASK_STATE_IN_PROGRESS;
    run(t);
    t->state = LV_DRAW_TASK_STATE_READY;
    lv_draw_dispatch_request();
    return 1;
}
void drawInit(void)
{
    auto *u = (lv_draw_unit_t *)lv_draw_create_unit(sizeof(lv_draw_unit_t));
    u->dispatch_cb = dispatch;
    u->evaluate_cb = evaluate;
    u->name = "MeshLink";
    static uint8_t buf[480 * 1200 * 2]; // demande par LVGL, jamais lu
    disp = lv_display_create(480, 480);
    lv_display_set_buffers(disp, buf, nullptr, sizeof(buf), LV_DISPLAY_RENDER_MODE_DIRECT);
    lv_display_set_flush_cb(disp, [](lv_display_t *d, const lv_area_t *, uint8_t *) { lv_display_flush_ready(d); });
    // Zones redessinees par pas de 8 : leurs bords tombent toujours sur un point entier de la fenetre
    lv_display_add_event_cb(disp, [](lv_event_t *e) {
        auto *a = (lv_area_t *)lv_event_get_param(e);
        a->x1 &= ~7; a->y1 &= ~7; a->x2 |= 7; a->y2 |= 7;
    }, LV_EVENT_INVALIDATE_AREA, nullptr);
    faceInit(faces[0], &rf_font_18, font_medium, 18); faceInit(faces[1], &rf_font_21, font_medium, 21); faceInit(faces[2], &rf_font_25, font_semibold, 25);
    faceInit(faces[3], &rf_font_35, font_medium, 35); faceInit(faces[4], &rf_font_150, font_medium, 150); faceInit(faces[5], &rf_icons_28, font_icons, 28);
    faceInit(faces[6], &ml_icons_28, font_icons, 28); faceInit(faces[7], &ml_icons_20, font_icons, 20);
    drawResize(8);
}
void drawResize(int step, int tall)
{
    if (step < 4) step = 4;
    tall = tall < 480 ? 480 : tall > 1200 ? 1200 : tall & ~7;
    if (step == canvas.step && canvas.height == tall / 8 * step) return;
    canvas.step = step;
    canvas.size = 60 * step;
    canvas.height = tall / 8 * step;
    if (lv_display_get_vertical_resolution(disp) != tall) lv_display_set_resolution(disp, 480, tall);
    S = step / 8.f;
    canvas.px.assign((size_t)canvas.size * canvas.height, 0xff080c10);
    canvas.dirty = true;
    if (lv_screen_active()) lv_obj_invalidate(lv_screen_active());
    lv_obj_invalidate(lv_layer_top());
}
