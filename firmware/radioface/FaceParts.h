// MeshLink - (c) 2026 F5PBG - GPL v3
// Ce que partagent RadioFace.cpp, FacePages.cpp, FaceMore.cpp, FaceTide.cpp et FaceVoice.cpp : polices, couleurs, codes d'action, traces et petites fonctions.
#pragma once
#include "RadioFace.h"
#include "RadioData.h"
#include <math.h>
#include <stdio.h>
#include <string.h>
#include <time.h>

LV_FONT_DECLARE(rf_font_18) LV_FONT_DECLARE(rf_font_21) LV_FONT_DECLARE(rf_font_25) LV_FONT_DECLARE(rf_font_35)
LV_FONT_DECLARE(rf_font_150) LV_FONT_DECLARE(rf_icons_28)
#define ICO &rf_icons_28
#define F18 &rf_font_18
#define F21 &rf_font_21
#define F25 &rf_font_25
#define F35 &rf_font_35

extern RadioFace *rfFace;
static RadioFace *&F = rfFace;
static const uint32_t MAGIC = 0x4D4C3130; // "ML10"
static const uint32_t BODY = 0x080c10, DEEP = 0x101418, KEY = 0x202428, CARD = 0x181c20, RULE = 0x283038, TXT = 0xf0f3f5, SOFT = 0x93a0a9;
static const uint32_t GOOD = 0x7be08a, FAIR = 0xffc53a, BAD = 0xff6a4d, RAIN = 0x5cb8f2;
#define C(x) lv_color_hex(x)
#define EXT ((int)lv_display_get_vertical_resolution(nullptr) - 480) // hauteur en plus sur un telephone, 0 sur l'ecran
static const double RAD = 0.017453292519943295;
static const int WEST = -169, NORTH = 84, MAPW = 456, MAPH = 182; // carte : 360 degres sur 144 ; coupee dans le detroit de Bering et avant l'Antarctique

// Codes d'action
enum { A_VIEW = 0, A_READ = 100, A_STATION = 200, A_PHRASE = 600, A_WORD = 610, A_MIC = 616, A_SURE, A_UNSURE, A_ALT = 620, A_CLOSE = 700, A_REPLY, A_CHAN, A_SEND, A_CLASSIC, A_BANNER, A_NIGHT = 790, A_WX = 800, A_AL = 820, A_BAND = 850, A_PLACE = 860, A_FIXED, A_GPS, A_ETH, A_TIM = 870, A_APP = 900, A_OPT = 1000, // A_OPT + menu * 200 + ligne * 40 + choix
       A_PAGE = 2000, A_STAY = 2010, A_DAY = 2020, A_DX = 2040, A_SEEN = 2090, A_GUARD = 2100, // A_GUARD + ligne * 10 + choix
       A_ISS = 2200, A_SKY = 2240, A_ISSET = 2250, A_CT = 2300, A_CTSET = 2350, // passage choisi, carte ou ciel, reglages ; concours choisi, reglages
       A_TIDE = 2400, A_SPOT = 2420, A_DROP = 2430, A_TOWN = 2440, A_ROLL = 2500, A_OMEN = 2550, A_BLUE = 2650, A_VOICE = 2700 }; // marees : jour choisi ; lieu choisi, lieu retire, reponse choisie ; defilement : duree choisie ; A_OMEN + ligne * 10 + choix ; A_BLUE : coupe, en marche, +10 chiffre, +20 effacer, +30 enregistrer ; A_VOICE : pays, 40 et 41 modes, 50 page montree
enum { GD_GUST, GD_STORM, GD_LEAD, GD_HOW, GD_NIGHT, GD_TRY }; // lignes de la page Vent et orage

static const char *const DAYS[7] = {"dimanche", "lundi", "mardi", "mercredi", "jeudi", "vendredi", "samedi"};
static const char *const POINTS[8] = {"N", "NE", "E", "SE", "S", "SO", "O", "NO"};
static const char *const WINDS[8] = {"nord", "nord-est", "est", "sud-est", "sud", "sud-ouest", "ouest", "nord-ouest"};
static const char *const MONTHS[12] = {"janvier", "février", "mars", "avril", "mai", "juin", "juillet", "août", "septembre", "octobre", "novembre", "décembre"};

static inline bool gmt(uint32_t t, struct tm *r)
{
    time_t x = t;
#ifdef _WIN32
    return gmtime_s(r, &x) == 0;
#else
    return gmtime_r(&x, r) != nullptr;
#endif
}
static inline bool loc(uint32_t t, struct tm *r)
{
    time_t x = t;
#ifdef _WIN32
    return localtime_s(r, &x) == 0;
#else
    return localtime_r(&x, r) != nullptr;
#endif
}
// Copie UTF-8 sans couper un caractere
static inline void copy8(char *d, const char *s, size_t n)
{
    size_t l = strlen(s);
    if (l >= n) {
        l = n - 1;
        while (l && ((uint8_t)s[l] & 0xC0) == 0x80) l--;
    }
    memmove(d, s, l);
    d[l] = 0;
}
static inline void setText(lv_obj_t *o, const char *s)
{
    if (o && strcmp(lv_label_get_text(o), s)) lv_label_set_text(o, s);
}
static inline int wide(const char *s, const lv_font_t *f = F18)
{
    lv_point_t z;
    lv_text_get_size(&z, s, f, 0, 0, LV_COORD_MAX, LV_TEXT_FLAG_NONE);
    return z.x;
}
static inline void bar(lv_layer_t *l, float x, float y, float w, float h, uint32_t c, int r = 0, int o = 255)
{
    lv_draw_rect_dsc_t d;
    lv_draw_rect_dsc_init(&d);
    d.bg_color = C(c);
    d.bg_opa = o;
    d.radius = r;
    const lv_area_t a = {(int32_t)lroundf(x), (int32_t)lroundf(y), (int32_t)lroundf(x + w) - 1, (int32_t)lroundf(y + h) - 1};
    if (a.x2 >= a.x1 && a.y2 >= a.y1 && a.y2 >= l->_clip_area.y1 && a.y1 <= l->_clip_area.y2) lv_draw_rect(l, &d, &a); // rien hors de la bande en cours de dessin
}
static inline void line(lv_layer_t *l, float x1, float y1, float x2, float y2, float w, uint32_t c, int o = 255)
{
    lv_draw_line_dsc_t d;
    lv_draw_line_dsc_init(&d);
    d.width = w < 1 ? 1 : (int32_t)lroundf(w);
    d.round_start = d.round_end = 1;
    d.color = C(c);
    d.opa = o;
    d.p1.x = x1; d.p1.y = y1; d.p2.x = x2; d.p2.y = y2;
    lv_draw_line(l, &d);
}
static inline void words(lv_layer_t *l, int x, int y, int w, const lv_font_t *f, uint32_t c, const char *s, lv_text_align_t a = LV_TEXT_ALIGN_CENTER)
{
    lv_draw_label_dsc_t t;
    lv_draw_label_dsc_init(&t);
    t.font = f;
    t.color = C(c);
    t.align = a;
    t.text = s;
    t.text_local = 1; // recopie : le dessin a lieu plus tard
    const lv_area_t b = {x, y, x + w - 1, y + lv_font_get_line_height(f)};
    lv_draw_label(l, &t, &b);
}
void drawSky(lv_layer_t *l, float X, float Y, float z, int kind, bool day, uint32_t back); // soleil, lune ou nuage, 60 x 50 points fois z
