// MeshLink - (c) 2026 F5PBG - GPL v3
// Pages a glisser : meteo des antennes, carte du jour et de la nuit ; ordre des pages. Et l'alerte de vent ou d'orage.
#include "Edge.h"
#include "FaceParts.h"

extern "C" { extern const uint16_t rf_world_n[], rf_towns_n; extern const int16_t rf_world[], rf_towns[]; } // rf_world.c

// ---------------------------------------------------------------- temps qu'il fait
// Soleil, lune ou nuage, dans 60 x 50 points fois z, sur un fond de couleur back
void drawSky(lv_layer_t *l, float X, float Y, float z, int k, bool day, uint32_t back)
{
    auto oval = [&](float x1, float y1, float x2, float y2, uint32_t c) { bar(l, X + x1 * z, Y + y1 * z, (x2 - x1 + 1) * z, (y2 - y1 + 1) * z, c, LV_RADIUS_CIRCLE); };
    auto trait = [&](float x1, float y1, float x2, float y2, int w, uint32_t c) { line(l, X + x1 * z, Y + y1 * z, X + x2 * z, Y + y2 * z, w * z, c); };
    auto star = [&](int x, int y, int q) { // astre du moment, de rayon q
        if (!day) {
            oval(x - q - 2, y - q - 2, x + q + 2, y + q + 2, 0xf3e3a8);
            oval(x - q - q * 3 / 4, y - q - 5, x + q - q * 3 / 4, y + q - 5, back);
            return;
        }
        oval(x - q, y - q, x + q, y + q, 0xffc53a);
        for (int i = 0; i < 8; i++) {
            float n = i * 45 * (float)RAD, s = sinf(n), c = cosf(n);
            trait(x + (q + 5) * s, y + (q + 5) * c, x + (q + 9) * s, y + (q + 9) * c, 3, 0xffc53a);
        }
    };
    auto cloud = [&](int y, uint32_t c) {
        for (int i = k == WX_PARTLY ? 1 : 0; i >= 0; i--) { // lisere sombre devant le soleil
            int g = i * 3;
            uint32_t u = i ? back : c;
            oval(4 - g, y + 13 - g, 27 + g, y + 32 + g, u);
            oval(14 - g, y - g, 39 + g, y + 25 + g, u);
            oval(31 - g, y + 9 - g, 54 + g, y + 32 + g, u);
            oval(8 - g, y + 17 - g, 50 + g, y + 32 + g, u);
        }
    };
    static const uint32_t WHITE = 0xe4eaee, GREY = 0xa9b6bf;
    switch (k) {
    case WX_CLEAR: star(29, 25, 12); break;
    case WX_PARTLY: day ? star(40, 17, 9) : star(39, 15, 11); cloud(16, WHITE); break;
    case WX_CLOUD: cloud(9, WHITE); break;
    case WX_FOG:
        cloud(0, GREY);
        trait(8, 39, 50, 39, 3, SOFT);
        trait(14, 46, 44, 46, 3, SOFT);
        break;
    default:
        cloud(0, GREY);
        if (k == WX_STORM) {
            trait(32, 30, 25, 39, 4, 0xffc53a);
            trait(25, 39, 33, 39, 4, 0xffc53a);
            trait(33, 39, 27, 47, 4, 0xffc53a);
        } else
            for (int i = 0; i < 3; i++) {
                int x = 16 + i * 13;
                if (k == WX_RAIN) trait(x + 2, 38, x - 1, 46, 3, RAIN);
                else oval(x - 2, 38 + (i & 1) * 4, x + 3, 43 + (i & 1) * 4, 0xffffff);
            }
    }
}
void RadioFace::drawWeather(lv_event_t *e)
{
    lv_area_t a;
    lv_obj_get_coords((lv_obj_t *)lv_event_get_target(e), &a);
    drawSky(lv_event_get_layer(e), a.x1, a.y1, 1, F->wx.kind, F->isDaylight(), DEEP);
}

// ---------------------------------------------------------------- pages a glisser
int RadioFace::tour(View *v) const // dans l'ordre ou le doigt les fait defiler
{
    static const struct { View v; uint8_t bit; } T[SHEETS] = {{Home, 0}, {Timer, 1}, {Forecasts, 2}, {Tides, 32}, {World, 4}, {Iss, 8}, {Contests, 16}, {Voices, 0}}; // bit : place dans gd.pages, tous pris ; les stations entendues ont leur propre reglage
    int n = 0;
    for (auto &t : T) if (t.v == Voices ? vc.show : !t.bit || gd.pages & t.bit) v[n++] = t.v;
    return n;
}
void RadioFace::dots(lv_obj_t *p, int y) // un point par page, celui de la page affichee allume
{
    View t[SHEETS];
    const int n = tour(t), x = lv_obj_get_style_width(p, 0) == LV_PCT(100) || p == scr ? 240 : lv_obj_get_style_width(p, 0) / 2;
    for (int i = 0; n > 1 && i < n; i++) lv_obj_set_style_bg_color(box(p, x - (13 * n - 7) / 2 + i * 13, y, 6, 6, 0, 3), t[i] == view ? lum() : C(0x46535d), 0);
}
// Glissement du doigt : vers la droite, la page suivante ; vers la gauche, la precedente ; apres la derniere revient l'horloge.
// Vu aussi au moment ou le doigt se leve : un geste vif tient entre deux lectures de la dalle
void RadioFace::swipe(void)
{
    static lv_indev_t *in = nullptr;
    bool down = false;
    for (lv_indev_t *i = lv_indev_get_next(nullptr); i; i = lv_indev_get_next(i))
        if (lv_indev_get_type(i) == LV_INDEV_TYPE_POINTER && lv_indev_get_state(i) == LV_INDEV_STATE_PRESSED) { in = i; down = true; }
    if (off || (!down && !swiping)) { swiping = 0; return; }
    lv_point_t p;
    lv_indev_get_point(in, &p);
    if (!swiping) {
        swiping = 1; swipeAt = p; pressAt = lv_tick_get();
        if (rollOn) { // un appui arrete le defilement, et rien d'autre
            rollStop();
            if (sheet(view)) { swiping = 2; if (down) lv_indev_wait_release(in); }
        }
        return;
    }
    const int dx = p.x - swipeAt.x, dy = p.y - swipeAt.y;
    const bool go = swiping == 1 && sheet(view) && LV_ABS(dx) >= 36 && LV_ABS(dy) * 3 <= LV_ABS(dx) * 2 && !lv_indev_get_scroll_obj(in);
    if (down && swiping == 1 && sheet(view) && !preview && pending < 0 && lv_tick_get() - pressAt >= 800 && LV_ABS(dx) < 16 && LV_ABS(dy) < 16 && !lv_indev_get_scroll_obj(in)) { // appui long : defilement des pages
        lv_obj_t *o = view == Timer ? lv_indev_search_obj(scr, &p) : nullptr;
        bool step = false; // les quatre touches du minuteur se repetent en gardant le doigt
        for (auto k : tmKey) step |= o && o == k;
        swiping = 2;
        if (step) return;
        lv_indev_wait_release(in);
        pending = A_VIEW + Roll;
        return;
    }
    swiping = !down ? 0 : go ? 2 : swiping;
    if (!go) return;
    if (down) lv_indev_wait_release(in); // le doigt leve ne comptera pas comme un appui
    turn(dx > 0);
}
void RadioFace::turn(bool next) // page suivante ou precedente
{
    if (rollOn) rollStop();
    if (!sheet(view)) return;
    View t[SHEETS];
    const int n = tour(t);
    int at = -1;
    for (int i = 0; i < n; i++) if (t[i] == view) at = i;
    pending = at < 0 ? A_VIEW + Home : n < 2 ? -1 : A_VIEW + t[(at + (next ? 1 : n - 1)) % n]; // page masquee, ouverte autrement : retour a l'horloge
}

// ---------------------------------------------------------------- defilement des pages
void RadioFace::say(const char *s) // petit message, deux secondes, par-dessus la page
{
    if (tip) lv_obj_delete(tip);
    const int w = wide(s, F21) + 44;
    tip = box(lv_layer_top(), 240 - w / 2, 414 + EXT, w, 46, 0x2a333b, 23);
    lv_obj_set_style_border_width(tip, 2, 0);
    lv_obj_set_style_border_color(tip, lum(), 0);
    text(tip, 0, 10, w - 4, F21, C(TXT), s, LV_TEXT_ALIGN_CENTER);
    tipAt = lv_tick_get();
}
void RadioFace::rollGo(int i)
{
    if (i < 0 || i >= ROLLS) return;
    char s[70];
    if (view == Device && host->keep()) return; // un reglage de l'appareil est en cours
    rollOn = i + 1;
    rollNight = isNight();
    rollAt = lv_tick_get();
    snprintf(s, sizeof(s), "defilement des pages : %s", rollName(i));
    host->note(s);
    lv_display_trigger_activity(nullptr);
    if (!sheet(view) && view != Ring && view != Warn) show(rest);
    snprintf(s, sizeof(s), "Défilement : %s. Touchez pour l'arrêter.", rollName(i));
    say(s);
}
void RadioFace::rollStop(void)
{
    if (!rollOn) return;
    rollOn = 0;
    host->note("defilement des pages arrete");
    say("Défilement arrêté");
}
void RadioFace::rollLoop(uint32_t ms) // chaque seconde
{
    if (!rollOn) return;
    if (off || !sheet(view) || banner || alerting || pending >= 0 || (view == Iss && issAuto) || omenDrawn) { rollAt = ms; return; } // message, sonnerie, alerte, nuit ou passage annonce : il reprend ensuite
    if (ms - rollAt + 100 < rollSecs(rollOn - 1) * 1000u) return;
    rollAt = ms;
    View t[SHEETS];
    const int n = tour(t);
    int at = -1;
    for (int i = 0; i < n; i++) if (t[i] == view) at = i;
    at = (at + 1) % n;
    if (t[at] == Timer) at = (at + 1) % n; // le minuteur n'a rien a montrer ; en marche, il se voit sur l'horloge
    if (t[at] == view) return;
    rolled = true;
    show(t[at]);
    rolled = false;
}
void RadioFace::bRoll(void)
{
    View t[SHEETS];
    const int n = tour(t) - (gd.pages & 1), up = EXT / 4; // sans le minuteur, qui ne defile pas
    title("Défilement des pages", rest);
    lv_obj_t *d = panel(66 + up, 306);
    text(d, 0, 24, 454, F25, C(TXT), "Changer de page toutes les", LV_TEXT_ALIGN_CENTER);
    for (int i = 0; i < ROLLS; i++) key(d, i < 2 ? 77 + i * 154 : 20 + (i - 2) * 141, i < 2 ? 74 : 156, i < 2 ? 146 : 133, 72, rollName(i), A_ROLL + i, F25);
    lv_obj_t *l = text(d, 20, 244, 0, F18, C(SOFT), n < 2 ? "Une seule page est affichée : cochez-en d'autres dans Réglages, Horloge." : "Les pages se suivent toutes seules, jusqu'au prochain appui sur l'écran.", LV_TEXT_ALIGN_CENTER);
    lv_label_set_long_mode(l, LV_LABEL_LONG_WRAP);
    lv_obj_set_width(l, 414);
}

// ---------------------------------------------------------------- previsions
static const uint8_t GUSTS[8] = {0, 50, 60, 70, 80, 90, 100, 120}, LEADS[4] = {3, 6, 12, 24};
static const char *point(const FcHour &h) { return h.dir > 15 ? "" : POINTS[(h.dir + 1) / 2 % 8]; }
static const char *wind(const FcHour &h) { return h.dir > 15 ? "" : WINDS[(h.dir + 1) / 2 % 8]; }
static uint32_t midnight(uint32_t n, int k) // minuit, heure locale, k jours apres aujourd'hui
{
    struct tm t;
    if (!n || !loc(n, &t)) return 0;
    n += k * 86400 - t.tm_hour * 3600 - t.tm_min * 60 - t.tm_sec;
    if (loc(n, &t) && t.tm_hour) n += t.tm_hour > 12 ? 3600 : -3600; // changement d'heure entre-temps
    return n;
}
static void hour(uint32_t t, char *o)
{
    struct tm b;
    if (!loc(t, &b)) strcpy(o, "–");
    else if (!b.tm_hour) strcpy(o, "minuit");
    else sprintf(o, "%d h", b.tm_hour % 24);
}
void RadioFace::when(uint32_t t, char *o, bool shortly) // « ce soir vers 21 h », « demain vers 9 h », « lundi vers 14 h »
{
    struct tm a, b;
    char h[12];
    const uint32_t n = host->now();
    o[0] = 0;
    if (!n || !loc(n, &a) || !loc(t, &b)) return;
    if (t < n + 60) { strcpy(o, "en ce moment"); return; }
    const int d = (b.tm_wday - a.tm_wday + 7) % 7;
    hour(t, h);
    sprintf(o, shortly ? "%s %s" : "%s vers %s", !d ? b.tm_hour >= 18 ? "ce soir" : b.tm_hour < 6 ? "cette nuit" : "aujourd'hui" : d == 1 && b.tm_hour < 6 && a.tm_hour >= 12 ? "cette nuit" : d == 1 ? "demain" : DAYS[b.tm_wday % 7], h);
}
uint32_t RadioFace::windTone(int g) const
{
    const int l = strong();
    return g >= l ? BAD : g * 4 >= l * 3 ? FAIR : 0x6f8fa3;
}
void RadioFace::forecast(const Forecast &f)
{
    if (f.model != fcModel(cfg.o[1][4])) return; // serveur change entre-temps
    fc = f;
    fcTick = lv_tick_get() | 1;
    fcTries = 0;
    fcAt = host->now();
    watch();
    if ((view == Forecasts || (view == Warn && !warnTest)) && pending < 0) pending = A_VIEW + view;
}
void RadioFace::watch(void)
{
    ahead = {-1, -1, -1, -1, -1, -1};
    const uint32_t n = host->now();
    if (fc.n && n) fcWatch(fc, n, strong(), ahead, fcSlotOf(midnight(n, 4))); // les quatre jours du graphique, pas au-dela
}
bool RadioFace::gustNext(int &top) const // case de la plus forte rafale des 24 heures a venir
{
    const uint32_t n = host->now();
    const int from = n ? fcSlotOf(n) : -1;
    top = -1;
    for (int i = from; from >= 0 && i < from + 24 && i < fc.n; i++)
        if (fc.h[i].gust < 255 && (top < 0 || fc.h[i].gust > fc.h[top].gust)) top = i;
    return top >= 0;
}
bool RadioFace::dawnNext(int &temp) const // le plus froid du prochain matin, de 6 h a 9 h : celui de demain, ou d'aujourd'hui avant 6 h
{
    const uint32_t n = host->now();
    struct tm a, b;
    temp = 127;
    if (!n || !loc(n, &a) || fcSlotOf(n) < 0) return false;
    for (int i = fcSlotOf(n), end = i + 36; i < end && i < fc.n; i++) {
        if (!loc(fcTime(i), &b) || b.tm_hour < 6 || b.tm_hour > 9 || (b.tm_mday == a.tm_mday) != (a.tm_hour < 6) || fc.h[i].temp == -128) continue;
        if (fc.h[i].temp < temp) temp = fc.h[i].temp;
    }
    return temp < 127;
}
struct Span { int lo, hi, top, rain, kind, n; }; // resume de quelques heures ; top : case de la plus forte rafale
static Span span(const Forecast &f, int a, int b, bool days) // days : juger le ciel de jour, de 7 h a 21 h
{
    Span s = {127, -128, -1, 0, 255, 0};
    int c[WX_KINDS] = {};
    struct tm t;
    for (int i = a < 0 ? 0 : a; i < b && i < f.n; i++) {
        const FcHour &h = f.h[i];
        if (h.temp > -128) { if (h.temp < s.lo) s.lo = h.temp; if (h.temp > s.hi) s.hi = h.temp; }
        if (h.gust < 255 && (s.top < 0 || h.gust > f.h[s.top].gust)) s.top = i;
        if (h.rain < 255) s.rain += h.rain;
        s.n++;
        if (h.kind >= WX_KINDS) continue;
        if (days && h.kind <= WX_FOG && loc(f.t0 + i * 3600, &t) && (t.tm_hour < 7 || t.tm_hour >= 21) && b - a > 8) continue;
        c[h.kind]++;
    }
    int best = -1;
    for (int k = 0; k <= WX_FOG; k++) if (c[k] && (best < 0 || c[k] > c[best])) best = k;
    if (c[WX_STORM]) best = WX_STORM;
    else if (c[WX_SNOW] && c[WX_SNOW] >= c[WX_RAIN]) best = WX_SNOW;
    else if (c[WX_RAIN] && (best < 0 || s.rain >= 10 || c[WX_RAIN] * 4 >= s.n)) best = WX_RAIN;
    s.kind = best < 0 ? 255 : best;
    return s;
}
static void rainText(int r, char *o)
{
    if (r < 10) sprintf(o, "0,%d mm", r);
    else sprintf(o, "%d mm", (r + 5) / 10);
}
static const int GX = 12, GW = 432, GY = 34; // graphique : marge, largeur (4 jours de 12 barres, ou 24 heures), haut
static int tall(void) { return EXT > 250 ? 220 : 100; }
const char *RadioFace::fcWait(void)
{
    if (!host->wifiState()) return host->app() ? "Internet coupé : Réglages, Radio." : "Wi-Fi coupé : Réglages, menu 5.";
    if (host->wifiState() == 1) return "Wi-Fi non connecté.";
    Node *me = find(own);
    if (!me || (!me->lat && !me->lon)) return host->app() ? "Position de l'appareil inconnue." : "Position de l'écran inconnue : Réglages, menu 5.";
    return fcTries > 1 ? "Le serveur ne répond pas. Nouvel essai bientôt." : "Elles arrivent dans quelques secondes.";
}
void RadioFace::corner(const char *icon, const char *s, bool on, View v) // en haut a droite : l'heure et la touche des reglages de la page
{
    lNow = text(scr, 210, 13, 98, F25, C(SOFT), "", LV_TEXT_ALIGN_RIGHT);
    lv_obj_t *k = key(scr, 318, 6, 150, 44, s, A_VIEW + v, F18);
    lv_obj_align(lv_obj_get_child(k, 0), LV_ALIGN_LEFT_MID, 46, 0);
    text(k, 10, 8, 30, ICO, on ? lum() : C(SOFT), icon);
}
lv_obj_t *RadioFace::panel(int y, int h) // cadre sombre sur toute la largeur
{
    lv_obj_t *d = box(scr, 12, y, 456, h, DEEP, 14);
    lv_obj_set_style_border_width(d, 1, 0);
    lv_obj_set_style_border_color(d, C(RULE), 0);
    return d;
}
void RadioFace::bForecast(void)
{
    const uint32_t n = host->now();
    char a[90] = "", b[120] = "", s[48], u[48];
    struct tm t;
    watch();
    if (!fc.n || !n) fcDay = -1;
    const bool one = fcDay >= 0;
    fcSlot = n / 3600;
    if (one && loc(midnight(n, fcDay), &t)) snprintf(s, sizeof(s), "%s %d", DAYS[t.tm_wday % 7], t.tm_mday);
    else strcpy(s, "Météo");
    title(s, one ? (int)A_DAY + 9 : (int)Home);
    if (gd.gust) snprintf(s, sizeof(s), "%d km/h", gd.gust);
    else strcpy(s, gd.storm ? "Orage" : "Pas d'alerte");
    corner("\uE05D", s, gd.gust || gd.storm, Guards);
    lv_obj_t *d = panel(58, 64); // une phrase : ce qui attend les antennes
    uint32_t col = GOOD;
    const int now = fcSlotOf(n), first = one ? fcSlotOf(midnight(n, fcDay)) : now, last = LV_MIN(fc.n, fcSlotOf(midnight(n, one ? fcDay + 1 : 4)));
    const Span all = span(fc, first > now ? first : now, last, false);
    fcWhy = nullptr;
    if (!fc.n || !n || all.top < 0) {
        col = SOFT;
        strcpy(a, !n ? "Heure en attente" : "Prévisions en attente");
        strcpy(b, fcWhy = fcWait());
    } else if (one) {
        const FcHour &h = fc.h[all.top];
        hour(fcTime(all.top), u);
        snprintf(a, sizeof(a), "Au plus %d km/h vers %s", h.gust, u);
        col = windTone(h.gust);
        int at = 0;
        if (all.hi > -128) at = snprintf(b, sizeof(b), all.lo == all.hi ? "%d °C" : "De %d à %d °C", all.lo, all.hi);
        if (all.rain) { rainText(all.rain, u); at += snprintf(b + at, sizeof(b) - at, ", %s de pluie", u); }
        else at += snprintf(b + at, sizeof(b) - at, ", pas de pluie");
        if (*wind(h)) snprintf(b + at, sizeof(b) - at, ", vent %s%s", strchr("oe", wind(h)[0]) ? "d'" : "de ", wind(h));
    } else if (ahead.from >= 0) {
        when(fcTime(ahead.top), u);
        snprintf(a, sizeof(a), "Rafales de %d km/h %s", fc.h[ahead.top].gust, u);
        col = BAD;
        warnText(nullptr, b, sizeof(b));
    } else if (ahead.storm >= 0) {
        when(fcTime(ahead.storm), u);
        snprintf(a, sizeof(a), "Orage possible %s", u);
        col = FAIR;
        when(fcTime(ahead.best), u);
        snprintf(b, sizeof(b), "Rafales : au plus %d km/h, %s.", fc.h[ahead.best].gust, u);
    } else {
        when(fcTime(ahead.best), u);
        col = windTone(fc.h[ahead.best].gust);
        if (col != FAIR) col = GOOD;
        snprintf(a, sizeof(a), "Rien au-dessus de %d km/h", strong());
        snprintf(b, sizeof(b), "Au plus %d km/h, %s. Pas d'orage prévu.", fc.h[ahead.best].gust, u);
    }
    lv_obj_set_style_bg_color(box(d, 0, 12, 5, 38, 0, 2), C(col), 0);
    text(d, 18, 5, 428, F25, C(TXT), a);
    text(d, 18, 36, 428, F18, C(SOFT), b);
    // Quatre jours, ou les 24 heures d'un seul
    const int cols = one ? 6 : 4, cw = GW / cols, y = GY + tall() + 26, H = y + 134;
    chart = d = panel(130, H);
    if (fc.n && n) lv_obj_add_event_cb(d, drawChart, LV_EVENT_DRAW_MAIN, nullptr);
    else {
        lv_obj_t *t = text(d, 40, H / 2 - 40, 0, F21, C(SOFT), "Ici, quatre jours de vent, de pluie et d'orages, pour abaisser ou débrancher les antennes à temps.", LV_TEXT_ALIGN_CENTER);
        lv_label_set_long_mode(t, LV_LABEL_LONG_WRAP);
        lv_obj_set_width(t, 374);
    }
    for (int c = 0; c < cols && fc.n && n; c++) {
        const uint32_t from = one ? midnight(n, fcDay) + c * 14400 : midnight(n, c), to = one ? from + 14400 : midnight(n, c + 1);
        const int i = fcSlotOf(from), x = GX + c * cw;
        const Span q = span(fc, i > now ? i : now, fcSlotOf(to) < 0 ? 0 : fcSlotOf(to), !one);
        if (one) sprintf(s, "%d-%d h", c * 4, c * 4 + 4);
        else if (!c) strcpy(s, "aujourd'hui");
        else if (loc(from, &t)) snprintf(s, sizeof(s), "%s %d", DAYS[t.tm_wday % 7], t.tm_mday);
        text(d, x, 7, cw, F18, C(q.n ? TXT : SOFT), s, LV_TEXT_ALIGN_CENTER);
        if (q.top >= 0) {
            const FcHour &h = fc.h[q.top];
            if (q.hi > -128) {
                if (one) sprintf(s, "%d°", (int)lroundf((q.lo + q.hi) / 2.f));
                else sprintf(s, "%d° / %d°", q.lo, q.hi);
                text(d, x, y + 54, cw, F21, C(TXT), s, LV_TEXT_ALIGN_CENTER);
            }
            sprintf(s, "%d km/h", h.gust);
            const uint32_t w = windTone(h.gust);
            text(d, x, y + 79, cw, one ? F18 : F21, C(w == BAD || w == FAIR ? w : TXT), s, LV_TEXT_ALIGN_CENTER);
            rainText(q.rain, s);
            if (one || !q.rain) text(d, x, y + 105, cw, F18, C(q.rain ? RAIN : SOFT), q.rain ? s : point(h), LV_TEXT_ALIGN_CENTER);
            else {
                const int p = wide(point(h)), r = wide(s), z = x + (cw - p - r - 9) / 2; // d'ou vient le vent, puis la pluie
                text(d, z, y + 105, p + 2, F18, C(SOFT), point(h));
                text(d, z + p + 9, y + 105, r + 2, F18, C(RAIN), s);
            }
        }
        lv_obj_t *p = box(d, x, 1, cw, H - 2, 0x9fb4c4, 0); // toucher un jour l'agrandit, toucher encore revient
        lv_obj_set_style_bg_opa(p, 0, 0);
        lv_obj_set_style_bg_opa(p, 26, LV_STATE_PRESSED);
        lv_obj_add_flag(p, LV_OBJ_FLAG_CLICKABLE);
        lv_obj_add_event_cb(p, onClick, LV_EVENT_CLICKED, (void *)(intptr_t)(A_DAY + (one ? 9 : c)));
    }
    int end = 130 + H;
    if (EXT > 250 && fc.n && n) { // telephone : la suite, de trois heures en trois heures
        lv_obj_t *p = box(scr, 0, end + 8, 480, 430 + EXT - end - 8, BODY, 0);
        lv_obj_add_flag(p, (lv_obj_flag_t)(LV_OBJ_FLAG_SCROLLABLE | LV_OBJ_FLAG_CLICKABLE));
        lv_obj_set_scroll_dir(p, LV_DIR_VER);
        int r = 0;
        for (uint32_t f = one && first > now ? fcTime(first) : midnight(n, 0) + (n - midnight(n, 0)) / 10800 * 10800; fcSlotOf(f) < last; f += 10800) {
            const Span q = span(fc, fcSlotOf(f), fcSlotOf(f) + 3, false);
            if (q.top < 0 || !loc(f, &t)) continue;
            lv_obj_t *g = box(p, 12, r++ * 58, 456, 52, CARD, 12);
            snprintf(s, sizeof(s), "%.3s. %d h", DAYS[t.tm_wday % 7], t.tm_hour);
            text(g, 14, 14, 92, F21, C(TXT), s);
            lv_obj_t *o = box(g, 106, 6, 48, 42, CARD, 0);
            lv_obj_set_user_data(o, (void *)(intptr_t)(q.kind | (t.tm_hour >= 7 && t.tm_hour < 20 ? 256 : 0)));
            lv_obj_add_event_cb(o, [](lv_event_t *e) {
                lv_obj_t *o = (lv_obj_t *)lv_event_get_target(e);
                const int v = (int)(intptr_t)lv_obj_get_user_data(o);
                lv_area_t a;
                lv_obj_get_coords(o, &a);
                if ((v & 255) < WX_KINDS) drawSky(lv_event_get_layer(e), a.x1, a.y1, .8f, v & 255, v >> 8, CARD);
            }, LV_EVENT_DRAW_MAIN, nullptr);
            if (q.hi > -128) { sprintf(s, "%d°", (int)lroundf((q.lo + q.hi) / 2.f)); text(g, 160, 14, 56, F21, C(TXT), s, LV_TEXT_ALIGN_RIGHT); }
            if (q.rain) { rainText(q.rain, s); text(g, 226, 16, 72, F18, C(RAIN), s, LV_TEXT_ALIGN_RIGHT); }
            const uint32_t w = windTone(fc.h[q.top].gust);
            sprintf(s, "%d km/h", fc.h[q.top].gust);
            text(g, 306, 14, 96, F21, C(w == BAD || w == FAIR ? w : TXT), s, LV_TEXT_ALIGN_RIGHT);
            text(g, 410, 16, 34, F18, C(SOFT), point(fc.h[q.top]), LV_TEXT_ALIGN_RIGHT);
        }
        keep(p);
        end = 430 + EXT;
    }
    if (fc.n) {
        static const char *const N[4] = {"Météo-France", "ECMWF", "DWD", "Met Office"};
        const bool old = lv_tick_get() - fcTick > 10800000;
        struct tm q;
        if (fcAt && loc(fcAt, &q)) snprintf(s, sizeof(s), " à %02d:%02d", q.tm_hour % 24, q.tm_min % 60);
        else s[0] = 0;
        snprintf(b, sizeof(b), fc.mix ? "%s ; rafales : 4 modèles (Open-Meteo)%s" : "Prévisions %s (Open-Meteo), reçues%s", N[fc.model & 3], s);
        text(scr, 12, end + 6, 456, F18, C(old ? FAIR : SOFT), b, LV_TEXT_ALIGN_CENTER);
    }
    dots(scr, 466 + EXT);
}
void RadioFace::drawChart(lv_event_t *e)
{
    lv_layer_t *l = lv_event_get_layer(e);
    lv_area_t a;
    lv_obj_get_coords((lv_obj_t *)lv_event_get_target(e), &a);
    const Forecast &f = F->fc;
    const uint32_t n = F->host->now();
    const bool one = F->fcDay >= 0;
    const int cols = one ? 6 : 4, cw = GW / cols, per = one ? 4 : 12, hrs = one ? 1 : 2, step = cw / per, w = one ? 14 : 7, H = lv_area_get_height(&a);
    const int x0 = a.x1 + GX, g0 = a.y1 + GY, gh = tall(), base = g0 + gh, limit = F->gd.gust;
    if (!n) return;
    uint32_t start[7];
    for (int c = 0; c <= cols; c++) start[c] = one ? midnight(n, F->fcDay) + c * 14400 : midnight(n, c);
    int top = limit * 5 / 4 > 60 ? limit * 5 / 4 : 60, head = 0, left = 0; // head : place des eclairs au-dessus des barres ; left : rafales derriere le seuil ecrit a gauche
    for (int i = LV_MAX(0, F->fcSlotOf(start[0])); i < f.n && F->fcTime(i) < start[cols]; i++) {
        if (f.h[i].gust < 255 && f.h[i].gust + 6 > top) top = f.h[i].gust + 6;
        if (f.h[i].gust < 255 && F->fcTime(i) < start[0] + hrs * 3 * 3600 && f.h[i].gust > left) left = f.h[i].gust;
        if (f.h[i].kind == WX_STORM) head = 24;
    }
    top = top * gh / (gh - head);
    int bolt = -1;
    for (int c = 0; c < cols; c++)
        for (int b = 0; b <= per; b++) {
            const int k = c * per + b, x = x0 + k * step + (step - w) / 2;
            int g = 0, r = 0, s = 0, seen = 0;
            const uint32_t t = start[c] + b * hrs * 3600;
            for (int h = 0; h < hrs && b < per; h++) {
                const int i = F->fcSlotOf(t + h * 3600);
                if (i < 0 || i >= f.n || f.h[i].gust == 255) continue;
                seen = 1;
                if (f.h[i].gust > g) g = f.h[i].gust;
                if (f.h[i].rain < 255 && f.h[i].rain > r) r = f.h[i].rain;
                s |= f.h[i].kind == WX_STORM;
            }
            if (b < per && s && bolt < 0) bolt = k;
            if (bolt >= 0 && (b == per ? c == cols - 1 : !s)) { // orage : fond violet et un eclair au milieu
                const float u = x0 + bolt * step, v = (k - bolt) * step, m = u + v / 2;
                bolt = -1;
                line(l, m + 3, g0 + 2, m - 4, g0 + 11, 3, 0xffc53a);
                line(l, m - 4, g0 + 11, m + 4, g0 + 11, 3, 0xffc53a);
                line(l, m + 4, g0 + 11, m - 2, g0 + 20, 3, 0xffc53a);
            }
            if (b == per || !seen) continue;
            const int o = t + hrs * 3600 <= n ? 80 : 255; // heures passees : palies
            if (s) bar(l, x0 + k * step, g0, step, gh + 24, 0x4b3f78, 0, o / 2);
            const float z = g * (float)gh / top;
            bar(l, x, base - (z < 2 ? 2 : z), w, z < 2 ? 2 : z, F->windTone(g), 2, o);
            if (r) { const float p = sqrtf(r > 50 ? 1 : r / 50.f) * 20; bar(l, x, base + 24 - (p < 2 ? 2 : p), w, p < 2 ? 2 : p, RAIN, 1, o); }
        }
    for (int c = 1; c < cols; c++) bar(l, x0 + c * cw - 1, a.y1 + 10, 1, H - 20, RULE);
    bar(l, x0, base + 1, GW, 1, 0x3a444c);
    if (limit) { // seuil de l'alerte
        const int y = base - limit * gh / top;
        for (int x = 0; x < GW; x += 9) bar(l, x0 + x, y, 5, 1, BAD);
        char s[8];
        sprintf(s, "%d", limit);
        const int z = wide(s) + 8, x = left * 5 < limit * 4 ? x0 : x0 + GW - z;
        bar(l, x, y - 11, z, 22, DEEP, 4);
        words(l, x, y - 10, z, F18, BAD, s);
    }
    for (int c = 0; c < cols; c++) {
        const int i = LV_MAX(F->fcSlotOf(start[c]), F->fcSlotOf(n));
        const Span q = span(f, i, LV_MAX(0, F->fcSlotOf(start[c + 1])), !one);
        if (q.kind < WX_KINDS) drawSky(l, x0 + c * cw + (cw - 58) / 2, base + 30, 1, q.kind, !one || (c > 1 && c < 5), DEEP);
        if (n >= start[c] && n < start[c + 1]) { // maintenant
            const float x = x0 + (c * cw) + (n - start[c]) / 3600.f * step / hrs;
            bar(l, x - 1, g0 + 2, 2, gh + 23, TXT);
            bar(l, x - 3, g0 - 1, 6, 6, TXT, 3);
        }
    }
}

static struct { uint8_t *land, *pix; int w, h; bool deep; lv_image_dsc_t img; } world; // land : part de terre de chaque point ; deep : 32 bits par point

// ---------------------------------------------------------------- alerte de vent ou d'orage
void RadioFace::guardLoad(void)
{
    if (!host->load("guard", &gd, sizeof(gd)) || gd.magic != MAGIC) // par defaut, seul l'ecran previent : inutile que le telephone et le PC sonnent avec lui
        gd = {MAGIC, 255, 0, (uint8_t)(host->app() ? 0 : 80), !host->app(), 1, 0, 0, 0, 0, 0};
    if (!(gd.pages & 64)) gd.pages |= 88; // reglages d'avant l'ISS et les concours : montrer ces deux pages
    if (!(gd.pages & 128)) gd.pages |= 160; // et ceux d'avant les marees
    gd.lead &= 3;
    fcDay = -1;
    ahead = {-1, -1, -1, -1, -1, -1};
    rest = Home;
}
void RadioFace::guardName(char *o) // resume, pour la touche des reglages
{
    if (gd.gust) sprintf(o, gd.storm ? "%d km/h, orage" : "%d km/h", gd.gust);
    else strcpy(o, gd.storm ? "Orage" : "Pas d'alerte");
}
void RadioFace::guardSave(void)
{
    gdDirty = false;
    host->save("guard", &gd, sizeof(gd));
}
uint32_t RadioFace::due(uint32_t t) // moment de prevenir ; s'il tombe la nuit, une heure avant qu'elle commence
{
    const uint32_t d = t - LEADS[gd.lead] * 3600;
    if (gd.night || !isNight(d)) return d;
    t = d;
    for (int i = 0; i < 48 && isNight(t); i++) t -= 1800;
    return t - 1800;
}
void RadioFace::warnText(char *a, char *b, size_t n, bool full) // phrase principale et complement de l'alerte ; full : sur deux lignes
{
    char u[40], v[12], w[12];
    const bool gust = ahead.from >= 0 && (gd.gust || !full);
    if (a && gust) { when(fcTime(ahead.top), u); snprintf(a, n, "Rafales %s", u); }
    else if (a) { when(fcTime(ahead.storm), u); snprintf(a, n, "Orage possible %s", u); }
    if (!b) return;
    if (!gust) {
        when(fcTime(ahead.best), u);
        snprintf(b, n, "Rafales : au plus %d km/h, %s.", fc.h[ahead.best].gust, u);
        return;
    }
    hour(fcTime(ahead.from), v);
    hour(fcTime(ahead.to + 1), w);
    if (host->now() + 60 > fcTime(ahead.from)) snprintf(b, n, "Au moins %d km/h jusqu'à %s", strong(), w);
    else snprintf(b, n, "Au moins %d km/h de %s à %s", strong(), v, w);
    if (ahead.storm < 0) return;
    const size_t k = strlen(b);
    when(fcTime(ahead.storm), u);
    snprintf(b + k, n - k, full ? ", orage possible %s" : ", orage possible", u);
}
// Ce que rappellent l'horloge et la nuit : un episode attendu dans le delai choisi. Faux : rien
bool RadioFace::warnLine(char *o, size_t n, bool shortly)
{
    const uint32_t t = host->now();
    char u[40];
    if (!t || !fc.n) return false;
    if (gd.gust && ahead.from >= 0 && due(fcTime(ahead.from)) <= t) { when(fcTime(ahead.top), u, true); snprintf(o, n, shortly ? "%d km/h, %s" : "Rafales %d km/h, %s", fc.h[ahead.top].gust, u); return true; }
    if (gd.storm && ahead.storm >= 0 && due(fcTime(ahead.storm)) <= t) { when(fcTime(ahead.storm), u, true); snprintf(o, n, shortly ? "Orage %s" : "Orage possible %s", u); return true; }
    return false;
}
void RadioFace::warn(uint8_t what, bool test)
{
    char a[80], s[120];
    warning = what;
    warnTest = test;
    warnAt = lv_tick_get();
    calls = 0;
    if (gd.how == 0 || gd.how == 2) { sirens = 8; sirenAt = warnAt; }
    if (!test) {
        warnText(a, nullptr, sizeof(a), true);
        snprintf(s, sizeof(s), "alerte meteo : %s (%d km/h)", a, ahead.top >= 0 ? fc.h[ahead.top].gust : ahead.best >= 0 ? fc.h[ahead.best].gust : 0);
        host->note(s);
        if (gd.gust && ahead.from >= 0) snprintf(s, sizeof(s), "%d km/h, pensez à vos antennes.", fc.h[ahead.top].gust);
        else strcpy(s, "Pensez à vos antennes.");
        host->tell(a, s);
    }
    if (off || view == Classic) return; // ecran eteint par son bouton : le son seulement ; la page attend
    lv_display_trigger_activity(nullptr);
    show(Warn);
}
void RadioFace::seen(void)
{
    warning = 0;
    warnTest = false;
    sirens = 0;
    host->beep(0, 0, 0);
}
void RadioFace::guardLoop(uint32_t ms) // chaque seconde
{
    if (gdDirty && ms - gdTick > 1500) guardSave();
    const uint32_t n = host->now();
    if ((view == Forecasts || (view == Warn && !warnTest)) && n && n / 3600 != fcSlot && pending < 0) { pending = A_VIEW + view; return; } // l'heure change
    if (view == Forecasts && fcWhy && pending < 0 && fcWhy != fcWait()) { pending = A_VIEW + view; return; } // l'attente a change de raison
    if (view == Warn && !warning) { show(day()); return; }
    if (!world.pix && mapMin != 1 && !host->app() && gd.pages & 12 && view == Home && n && lv_tick_get() > 40000 && lv_display_get_inactive_time(nullptr) > 5000) globeReady(n); // l'ecran prepare la carte pendant son repos : elle s'ouvrira sans attente
    if (!n || !fc.n || warnTest || view == Ring) return;
    watch();
    const bool night = isNight() && !gd.night;
    bool g = gd.gust && ahead.from >= 0 && due(fcTime(ahead.from)) <= n, s = gd.storm && ahead.storm >= 0 && due(fcTime(ahead.storm)) <= n;
    if (warning) { // pas encore vu : rappeler trois fois, puis attendre ; oublier quand c'est passe
        if (!g && !s) { seen(); if (view == Warn) show(night ? Night : day()); return; }
        if (night || off) return;
        if ((view == Home || stays()) && !alerting && pending < 0) { show(Warn); return; }
        if (calls < 3 && ms - warnAt > 600000) { warnAt = ms; calls++; if (gd.how == 0 || gd.how == 2) { sirens = 8; sirenAt = ms; } }
        return;
    }
    if (night || typing() || view == Read) return; // attendre que la main soit libre, ou le matin
    // Le meme episode, meme deplace de quelques heures par une nouvelle prevision, ne sonne pas deux fois ; sauf s'il devient nettement plus fort
    const uint32_t ge = g ? fcTime(ahead.to + 1) : 0, se = s ? fcTime(ahead.stormTo + 1) : 0;
    const int top = g ? fc.h[ahead.top].gust : 0;
    if (g && fcTime(ahead.from) < gd.gustEnd + 10800 && top < gd.top + 15) { g = false; if (ge > gd.gustEnd) { gd.gustEnd = ge; guardSave(); } }
    if (s && fcTime(ahead.storm) < gd.stormEnd + 10800) { s = false; if (se > gd.stormEnd) { gd.stormEnd = se; guardSave(); } }
    if (!g && !s) return;
    if (ge) { gd.gustEnd = ge; gd.top = top; }
    if (se) gd.stormEnd = se;
    guardSave();
    warn((g ? 1 : 0) | (s ? 2 : 0), false);
}
void RadioFace::bWarn(void)
{
    char a[90], b[120], s[16];
    const bool gust = warnTest || (gd.gust && ahead.from >= 0), storm = !warnTest && ahead.storm >= 0 && gd.storm;
    if (!warnTest && ahead.from < 0 && ahead.storm < 0) { pending = A_VIEW + day(); return; } // la nouvelle prevision est rassurante
    fcSlot = host->now() / 3600;
    lv_obj_set_style_bg_color(scr, C(DEEP), 0);
    strip = box(scr, 0, 0, 480, 52, DEEP, 0);
    text(strip, 22, 13, 320, F25, C(BAD), warnTest ? "Essai de l'alerte" : gust && storm ? "Vent et orage" : gust ? "Vent fort prévu" : "Risque d'orage");
    lNow = text(strip, 358, 13, 100, F25, C(BAD), "", LV_TEXT_ALIGN_RIGHT);
    const int up = EXT / 3;
    lWarn = box(scr, 0, 52 + up, 480, 164, DEEP, 0);
    lv_obj_add_event_cb(lWarn, drawWarn, LV_EVENT_DRAW_MAIN, nullptr);
    if (gust) {
        sprintf(s, "%d", warnTest ? 95 : fc.h[ahead.top].gust);
        lv_point_t z;
        lv_text_get_size(&z, s, &rf_font_150, -6, 0, LV_COORD_MAX, LV_TEXT_FLAG_NONE);
        const int x = storm ? 24 : (480 - z.x - 96) / 2;
        digits = text(lWarn, x, 14, z.x + 4, &rf_font_150, C(TXT), s);
        lv_obj_set_style_text_letter_space(digits, -6, 0);
        lv_label_set_long_mode(digits, LV_LABEL_LONG_CLIP);
        text(lWarn, x + z.x + 10, 92, 92, F35, C(TXT), "km/h");
    }
    if (warnTest) { strcpy(a, "Rafales ce soir vers 21 h"); strcpy(b, "Voici ce que montrera une vraie alerte."); }
    else warnText(a, b, sizeof(a), true);
    text(scr, 12, 222 + up, 456, wide(a, F35) > 450 ? F25 : F35, C(TXT), a, LV_TEXT_ALIGN_CENTER);
    lv_obj_t *l = text(scr, 22, 272 + up, 0, F21, C(TXT), b, LV_TEXT_ALIGN_CENTER);
    lv_label_set_long_mode(l, LV_LABEL_LONG_WRAP);
    lv_obj_set_width(l, 436);
    text(scr, 12, 334 + up, 456, F21, C(SOFT), "Pensez à vos antennes.", LV_TEXT_ALIGN_CENTER);
    key(scr, 22, 394 + EXT, 212, 68, "Prévisions", A_SEEN + 1, F25);
    key(scr, 246, 394 + EXT, 212, 68, "Vu", A_SEEN, F25, true);
}
void RadioFace::drawWarn(lv_event_t *e) // l'orage se dessine, en grand
{
    if (F->warnTest || F->ahead.storm < 0 || !F->gd.storm) return;
    lv_area_t a;
    lv_obj_get_coords((lv_obj_t *)lv_event_get_target(e), &a);
    const bool gust = F->gd.gust && F->ahead.from >= 0;
    const float z = gust ? 2.1f : 2.9f;
    drawSky(lv_event_get_layer(e), gust ? 466 - 60 * z : 240 - 29 * z, a.y1 + (164 - 50 * z) / 2 + 4, z, WX_STORM, true, DEEP);
}
void RadioFace::bGuard(void)
{
    title("Vent et orage", guardFrom);
    key(scr, 336, 6, 132, 44, "Horloge", A_VIEW + Omens, F21); // l'autre alerte, sans bruit, a la place de l'heure
    static const char *const L[5] = {"Prévenir si des rafales atteignent, en km/h", "Prévenir si un orage est possible", "Combien de temps avant", "À l'alerte", "Si c'est pendant la nuit"};
    static const char *const T[5][8] = {{"Non", "50", "60", "70", "80", "90", "100", "120"}, {"Oui", "Non"}, {"3 heures", "6 heures", "12 heures", "24 heures"}, {"Son et lumière", "Rien", "Son", "Lumière"}, {"Prévenir la veille au soir", "Sonner la nuit"}};
    for (int l = 0; l < 5; l++) {
        const int y = 58 + l * 68;
        text(scr, 14, y, 450, F18, C(SOFT), L[l]);
        int x = 14;
        for (int i = 0; i < 8 && T[l][i]; i++) {
            const bool on = l == GD_GUST ? gd.gust == GUSTS[i] : l == GD_STORM ? gd.storm == !i : (l == GD_LEAD ? gd.lead : l == GD_HOW ? gd.how : gd.night) == i;
            const int w = wide(T[l][i]) + (l ? 24 : 22);
            key(scr, x, y + 23, w, 38, T[l][i], A_GUARD + l * 10 + i, F18, on);
            x += w + 6;
        }
        box(scr, 14, y + 64, 452, 1, RULE, 0);
    }
    lv_obj_t *t = text(scr, 14, 404, 0, F18, C(SOFT), "Ce sont des prévisions, pas une détection de la foudre. L'orage est jugé d'après la pluie et l'énergie de l'air.");
    lv_label_set_long_mode(t, LV_LABEL_LONG_WRAP);
    lv_obj_set_width(t, 310);
    key(scr, 336, 414, 132, 50, "Essayer", A_GUARD + GD_TRY * 10, F21);
}
void RadioFace::guardAct(int c)
{
    if (c == A_SEEN || c == A_SEEN + 1) {
        const bool test = warnTest;
        seen();
        show(test ? Guards : c == A_SEEN ? day() : Forecasts);
        return;
    }
    if (c >= A_PAGE && c < A_PAGE + 6) gd.pages ^= 1 << (c - A_PAGE);
    else if (c >= A_STAY && c < A_STAY + 2) gd.stay = c - A_STAY;
    else {
        const int l = (c - A_GUARD) / 10, i = (c - A_GUARD) % 10;
        if (l == GD_TRY) { warn(1, true); return; }
        if (l == GD_GUST) { gd.gust = GUSTS[i & 7]; gd.gustEnd = gd.top = 0; }
        if (l == GD_STORM) { gd.storm = !i; gd.stormEnd = 0; }
        if (l == GD_LEAD) { gd.lead = i & 3; gd.gustEnd = gd.stormEnd = gd.top = 0; }
        if (l == GD_HOW) { gd.how = i & 3; if (!(i & 1)) { sirens = 4; sirenAt = lv_tick_get(); } } // le faire entendre
        if (l == GD_NIGHT) gd.night = i & 1;
        watch();
    }
    gdDirty = true;
    gdTick = lv_tick_get();
    build();
}

// ---------------------------------------------------------------- vent ou orage a la place de l'heure, sans bruit
static const uint8_t OM_GUST[8] = {0, 70, 80, 90, 100, 110, 120, 130}, OM_SECS[5] = {5, 10, 20, 30, 60}, OM_EVERY[5] = {1, 5, 15, 30, 60}, OM_LEAD[5] = {0, 3, 6, 12, 24};
enum { OM_GUSTS, OM_STORM, OM_LONG, OM_AGAIN, OM_WHEN, OM_TRY }; // lignes de la page
void RadioFace::omenLoad(void)
{
    if (!host->load("horloge", &om, sizeof(om)) || om.magic != MAGIC || !om.secs || !om.every || om.secs > 60 || om.every > 60 || om.lead > 24) om = {MAGIC, 110, 1, 10, 5, 24};
    omenFrom = Set3;
    omenSeen = -1;
}
void RadioFace::omenName(char *o) const
{
    if (om.gust) sprintf(o, om.storm ? "%d km/h, orage" : "%d km/h", om.gust);
    else strcpy(o, om.storm ? "Orage" : "Pas d'alerte");
}
int RadioFace::omenSlot(int k) const // case a annoncer, -1 : rien. 1, la plus forte rafale si elle atteint le seuil ; 2, le premier orage
{
    const uint32_t n = host->now();
    const int from = n ? fcSlotOf(n) : -1;
    int best = -1;
    if (from < 0 || !(k == 1 ? om.gust : om.storm)) return -1;
    for (int i = from; i < from + (om.lead ? om.lead : 1) && i < fc.n; i++) {
        if (k == 2) { if (fc.h[i].kind == WX_STORM) return i; }
        else if (fc.h[i].gust < 255 && fc.h[i].gust >= om.gust && (best < 0 || fc.h[i].gust > fc.h[best].gust)) best = i;
    }
    return best;
}
void RadioFace::omenGo(int k)
{
    const int i = omenSlot(k);
    char u[40], s[60];
    if (i >= 0) when(fcTime(i), u, true);
    else strcpy(u, "(exemple)"); // essai, rien de prevu
    const int g = k != 1 ? 0 : i >= 0 ? fc.h[i].gust : om.gust ? om.gust : 110;
    if (k == 1) sprintf(omenBig, "%d", g);
    else omenBig[0] = 0;
    snprintf(omenLine, sizeof(omenLine), k == 1 ? view == Night ? "Rafales en km/h, %s" : "Rafales %s" : view == Home && tmBuilt ? "Orage %s" : "Orage possible %s", u);
    omen = k;
    omenAt = lv_tick_get();
    if (omenTest || i < 0 || omenSeen == i * 1000 + g) return;
    omenSeen = i * 1000 + g; // au journal une seule fois
    snprintf(s, sizeof(s), "a la place de l'heure : %s, %d km/h", k == 1 ? "vent" : "orage", fc.h[i].gust);
    host->note(s);
}
void RadioFace::omenLoop(uint32_t ms) // chaque seconde
{
    const bool here = (view == Home || view == Night) && digits;
    if (omen) {
        if (here && !off && ms - omenAt + 100 < om.secs * 1000u) return;
        if (here && !off && omen == 1 && (omenTest ? om.storm != 0 : omenSlot(2) >= 0)) { omenGo(2); return; } // puis l'orage
        const bool test = omenTest;
        omen = 0;
        omenTest = false;
        omenLast = ms | 1;
        if (test && here && pending < 0) show(Omens);
        return;
    }
    if (!here || off || preview || banner || alerting || pending >= 0 || (omenLast && ms - omenLast < om.every * 60000u)) return;
    const int k = omenSlot(1) >= 0 ? 1 : omenSlot(2) >= 0 ? 2 : 0;
    if (k) omenGo(k);
}
void RadioFace::omenDraw(void) // change les chiffres, sans refaire la page
{
    const int k = (view == Home || view == Night) && digits ? omen : 0;
    if (k == omenDrawn) return;
    const bool seg = opt(0, 3, 1);
    const lv_color_t c = view == Night ? lv_obj_get_style_text_color(digits, LV_PART_MAIN) : k ? C(BAD) : lum();
    omenDrawn = k;
    if (omenSky) { lv_obj_delete(omenSky); omenSky = nullptr; }
    if (seg) {
        static char four[8]; // quatre chiffres, comme l'heure
        snprintf(four, sizeof(four), "%4s", omenBig);
        lv_obj_set_user_data(digits, k == 1 ? four : nullptr);
        lv_obj_invalidate(digits);
    } else setText(digits, k == 1 ? omenBig : clockText);
    lv_obj_set_style_text_color(digits, c, 0);
    if (lSec) {
        const bool small = seg && k == 1; // « km/h » a cote des 7 segments, plus larges
        lv_obj_set_style_text_color(lSec, c, 0);
        lv_obj_set_style_text_font(lSec, small ? F25 : F35, 0);
        lv_obj_set_style_translate_y(lSec, small ? 9 : 0, 0);
    }
    if (k != 2) { lv_obj_remove_flag(digits, LV_OBJ_FLAG_HIDDEN); return; }
    lv_obj_add_flag(digits, LV_OBJ_FLAG_HIDDEN);
    omenSky = box(lv_obj_get_parent(digits), view == Night ? 70 : wxBuilt ? 8 : 58, view == Night ? 130 + EXT / 2 : 8, 340, 140, 0, 0); // nuage et eclair, puis le mot
    lv_obj_set_style_bg_opa(omenSky, 0, 0);
    lv_obj_set_style_text_color(omenSky, c, 0);
    lv_obj_add_event_cb(omenSky, drawOmen, LV_EVENT_DRAW_MAIN, nullptr);
    text(omenSky, 186, 50, 150, F35, c, "Orage");
}
void RadioFace::drawOmen(lv_event_t *e)
{
    lv_obj_t *o = (lv_obj_t *)lv_event_get_target(e);
    lv_layer_t *l = lv_event_get_layer(e);
    lv_area_t a;
    lv_obj_get_coords(o, &a);
    if (F->view != Night) { drawSky(l, a.x1 + 26, a.y1 + 9, 2.4f, WX_STORM, true, DEEP); return; }
    static const int8_t T[2][6] = {{40, 0, 0, 68, 34, 68}, {22, 120, 62, 52, 28, 52}}; // la nuit, un eclair seul, dans la couleur de l'heure
    for (auto &t : T) {
        lv_draw_triangle_dsc_t d;
        lv_draw_triangle_dsc_init(&d);
        d.color = lv_obj_get_style_text_color(o, LV_PART_MAIN);
        for (int i = 0; i < 3; i++) { d.p[i].x = a.x1 + 84 + t[i * 2]; d.p[i].y = a.y1 + 10 + t[i * 2 + 1]; }
        lv_draw_triangle(l, &d);
    }
}
void RadioFace::bOmens(void)
{
    title("À la place de l'heure", omenFrom);
    static const char *const G[] = {"Non", "70", "80", "90", "100", "110", "120", "130", nullptr}, *const S[] = {"Oui", "Non", nullptr}, *const D[] = {"5 s", "10 s", "20 s", "30 s", "1 min", nullptr}, *const A[] = {"1 min", "5 min", "15 min", "30 min", "1 heure", nullptr}, *const W[] = {"En cours", "3 h", "6 h", "12 h", "24 h", nullptr};
    auto at = [](const uint8_t *t, int n, int v) { for (int i = 0; i < n; i++) if (t[i] == v) return 1u << i; return 0u; };
    chips(58, "Montrer les rafales d'au moins, en km/h", G, A_OMEN + OM_GUSTS * 10, at(OM_GUST, 8, om.gust));
    chips(126, "Montrer un orage possible", S, A_OMEN + OM_STORM * 10, om.storm ? 1 : 2);
    chips(194, "Pendant", D, A_OMEN + OM_LONG * 10, at(OM_SECS, 5, om.secs));
    chips(262, "Toutes les", A, A_OMEN + OM_AGAIN * 10, at(OM_EVERY, 5, om.every));
    chips(330, "Combien de temps avant", W, A_OMEN + OM_WHEN * 10, at(OM_LEAD, 5, om.lead));
    lv_obj_t *t = text(scr, 14, 404, 0, F18, C(SOFT), "Sans bruit : le vent ou l'orage prévu prend la place de l'heure, puis elle revient.");
    lv_label_set_long_mode(t, LV_LABEL_LONG_WRAP);
    lv_obj_set_width(t, 310);
    if (om.gust || om.storm) key(scr, 336, 414, 132, 50, "Essayer", A_OMEN + OM_TRY * 10, F21);
}
void RadioFace::omenAct(int c)
{
    const int l = c / 10, i = c % 10;
    if (l == OM_TRY) {
        if (!digits && view == Omens && (om.gust || om.storm)) {
            show(Home);
            if (!digits) return; // nuit essayee, ecran eteint
            omenTest = true;
            omenGo(om.gust ? 1 : 2);
            update();
        }
        return;
    }
    if (l == OM_GUSTS) om.gust = OM_GUST[i & 7];
    if (l == OM_STORM) om.storm = !i;
    if (l == OM_LONG) om.secs = OM_SECS[i % 5];
    if (l == OM_AGAIN) om.every = OM_EVERY[i % 5];
    if (l == OM_WHEN) om.lead = OM_LEAD[i % 5];
    omenLast = 0; // au retour sur l'horloge, tout de suite
    host->save("horloge", &om, sizeof(om));
    build();
}

// ---------------------------------------------------------------- carte du jour et de la nuit
static bool mapReady(float scale) // cotes et lacs, remplis une fois pour cette taille
{
    const int w = scale > 0 ? (int)lroundf(MAPW * scale) : MAPW, h = scale > 0 ? (int)lroundf(MAPH * scale) : MAPH;
    if (world.pix && world.w == w && world.h == h) return true;
    lv_free(world.land);
    lv_free(world.pix);
    const int band = 32;
    world.deep = scale > 0;
    world.land = (uint8_t *)lv_malloc(w * h);
    world.pix = (uint8_t *)lv_malloc(w * h * (world.deep ? 4 : 2));
    float *acc = (float *)lv_malloc((w + 2) * band * sizeof(float));
    if (!world.land || !world.pix || !acc) { lv_free(world.land); lv_free(world.pix); lv_free(acc); world.land = world.pix = nullptr; return false; }
    world.w = w;
    world.h = h;
    const float k = w / 36000.f;
    for (int y0 = 0; y0 < h; y0 += band) {
        const int n = h - y0 < band ? h - y0 : band;
        memset(acc, 0, (w + 2) * band * sizeof(float));
        const int16_t *p = rf_world;
        for (const uint16_t *c = rf_world_n; *c; p += 2 * *c++)
            for (int i = 0; i < *c; i++) {
                const int16_t *a = p + 2 * i, *b = i + 1 < *c ? a + 2 : p;
                edge(acc, w, n, (a[0] - WEST * 100) * k, (NORTH * 100 - a[1]) * k - y0, (b[0] - WEST * 100) * k, (NORTH * 100 - b[1]) * k - y0);
            }
        for (int y = 0; y < n; y++) {
            const float *a = acc + y * (w + 2);
            uint8_t *o = world.land + (y0 + y) * w;
            float sum = 0;
            for (int x = 0; x < w; x++) { sum += a[x]; const float c = fabsf(sum); o[x] = c >= 1 ? 255 : (uint8_t)(c * 255); }
        }
    }
    lv_free(acc);
    memset(&world.img, 0, sizeof(world.img));
    world.img.header.magic = LV_IMAGE_HEADER_MAGIC;
    world.img.header.cf = world.deep ? LV_COLOR_FORMAT_XRGB8888 : LV_COLOR_FORMAT_RGB565;
    world.img.header.w = w;
    world.img.header.h = h;
    world.img.header.stride = w * (world.deep ? 4 : 2);
    world.img.data_size = w * h * (world.deep ? 4 : 2);
    world.img.data = world.pix;
    return true;
}
static inline uint32_t blend(uint32_t a, uint32_t b, uint32_t k) // k de 0 a 256
{
    return ((((a & 0xff00ff) * (256 - k) + (b & 0xff00ff) * k) >> 8) & 0xff00ff) | ((((a & 0xff00) * (256 - k) + (b & 0xff00) * k) >> 8) & 0xff00);
}
static void tint(int x, int y, uint32_t c, float k)
{
    if (x < 0 || y < 0 || x >= world.w || y >= world.h || k <= 0) return;
    const uint32_t v = (uint32_t)((k > 1 ? 1 : k) * 256);
    const size_t i = (size_t)y * world.w + x;
    if (world.deep) { uint32_t *p = (uint32_t *)world.pix + i; *p = 0xff000000 | blend(*p, c, v); return; }
    uint16_t *p = (uint16_t *)world.pix + i;
    const uint32_t d = blend((*p & 0xf800) << 8 | (*p & 0x7e0) << 5 | (*p & 0x1f) << 3, c, v);
    *p = (uint16_t)((d >> 8 & 0xf800) | (d >> 5 & 0x7e0) | (d >> 3 & 0x1f));
}
// Position du soleil : declinaison en radians, longitude ou il est au plus haut en degres. Formules de la NOAA, a quelques centiemes de degre
static void sunAt(uint32_t t, double &dec, double &lon)
{
    struct tm u;
    if (!gmt(t, &u)) { dec = lon = 0; return; }
    const double h = (t % 86400) / 3600., g = 6.283185307179586 / 365.25 * (u.tm_yday + (h - 12) / 24);
    const double q = 229.18 * (.000075 + .001868 * cos(g) - .032077 * sin(g) - .014615 * cos(2 * g) - .040849 * sin(2 * g)); // equation du temps, minutes
    dec = .006918 - .399912 * cos(g) + .070257 * sin(g) - .006758 * cos(2 * g) + .000907 * sin(2 * g) - .002697 * cos(3 * g) + .00148 * sin(3 * g);
    lon = 180 - h * 15 - q / 4;
    if (lon > 180) lon -= 360;
    if (lon < -180) lon += 360;
}
double RadioFace::sunUp(uint32_t t, double la, double lo) // hauteur du soleil en degres
{
    double d, s;
    sunAt(t, d, s);
    return asin(sin(la * RAD) * sin(d) + cos(la * RAD) * cos(d) * cos((lo - s) * RAD)) / RAD;
}
static void mapPaint(uint32_t now)
{
    double dec, sun;
    sunAt(now, dec, sun);
    const int w = world.w, h = world.h;
    const float deg = 360.f / w;
    float *col = (float *)lv_malloc(w * sizeof(float));
    if (!col) return;
    for (int x = 0; x < w; x++) col[x] = cosf((float)((WEST + (x + .5f) * deg - sun) * RAD));
    static const uint32_t SEA[2] = {0x050b14, 0x1b4a6b}, LAND[2] = {0x17222b, 0x6f9c6c}, GLOW = 0xff9a3c;
    struct Tone { uint32_t sea, land; } *tone = (Tone *)lv_malloc(256 * sizeof(Tone)); // selon le sinus de la hauteur du soleil, de -0,3 a 0,2
    if (!tone) { lv_free(col); return; }
    for (int i = 0; i < 256; i++) {
        const float s = -.3f + i * .5f / 255;
        float d = (s + .2f) / .29f; // nuit noire sous 12 degres, plein jour au-dessus de 5
        d = d < 0 ? 0 : d > 1 ? 1 : d;
        d = d * d * (3 - 2 * d);
        const float g = expf(-(s + .01f) * (s + .01f) / .0028f); // ligne grise
        tone[i].sea = blend(blend(SEA[0], SEA[1], (uint32_t)(d * 256)), GLOW, (uint32_t)(g * 62));
        tone[i].land = blend(blend(LAND[0], LAND[1], (uint32_t)(d * 256)), GLOW, (uint32_t)(g * 92));
    }
    static const uint8_t BAYER[16] = {0, 8, 2, 10, 12, 4, 14, 6, 3, 11, 1, 9, 15, 7, 13, 5}; // trame : pas de bandes dans les degrades en RGB565
    for (int y = 0; y < h; y++) {
        const double la = (NORTH - (y + .5) * deg) * RAD;
        const float A = (float)(sin(la) * sin(dec)), B = (float)(cos(la) * cos(dec));
        const uint8_t *c = world.land + (size_t)y * w;
        uint32_t *o = (uint32_t *)world.pix + (world.deep ? (size_t)y * w : 0);
        uint16_t *q = (uint16_t *)world.pix + (world.deep ? 0 : (size_t)y * w);
        for (int x = 0; x < w; x++) {
            int i = (int)((A + B * col[x] + .3f) * 510);
            i = i < 0 ? 0 : i > 255 ? 255 : i;
            const uint32_t v = blend(tone[i].sea, tone[i].land, c[x] + (c[x] >> 7));
            if (world.deep) { o[x] = 0xff000000 | v; continue; }
            const uint32_t t = BAYER[(y & 3) * 4 + (x & 3)];
            const uint32_t R = (v >> 16 & 255) + t / 2, G = (v >> 8 & 255) + t / 4, b = (v & 255) + t / 2;
            q[x] = (uint16_t)((R > 255 ? 255 : R) >> 3 << 11 | (G > 255 ? 255 : G) >> 2 << 5 | (b > 255 ? 255 : b) >> 3);
        }
    }
    const float z = w / (float)MAPW;
    for (int i = 0; i < rf_towns_n; i++) { // villes eclairees, la ou il fait nuit
        const int16_t *p = rf_towns + 3 * i;
        const float X = (p[0] / 100.f - WEST) / deg, Y = (NORTH - p[1] / 100.f) / deg, la = p[1] / 100.f * (float)RAD;
        const float s = sinf(la) * (float)sin(dec) + cosf(la) * (float)cos(dec) * cosf((p[0] / 100.f - (float)sun) * (float)RAD);
        const float dark = s > -.05f ? 0 : s < -.2f ? 1 : (-.05f - s) / .15f, r = z * (.42f + p[2] * .075f), k = dark * (.38f + p[2] * .06f);
        if (dark <= 0) continue;
        for (int y = (int)(Y - r - 1); y <= (int)(Y + r + 1); y++)
            for (int x = (int)(X - r - 1); x <= (int)(X + r + 1); x++) {
                const float u = r + .5f - sqrtf((x + .5f - X) * (x + .5f - X) + (y + .5f - Y) * (y + .5f - Y));
                tint(x, y, 0xffd27a, k * (u > 1 ? 1 : u));
            }
    }
    const float r = 14 * z; // coins arrondis
    for (int y = 0; y < (int)ceilf(r); y++)
        for (int x = 0; x < (int)ceilf(r); x++) {
            const float u = sqrtf((r - x - .5f) * (r - x - .5f) + (r - y - .5f) * (r - y - .5f)) - r + .5f;
            for (int i = 0; i < 4 && u > 0; i++) tint(i & 1 ? w - 1 - x : x, i & 2 ? h - 1 - y : y, BODY, u);
        }
    lv_free(tone);
    lv_free(col);
}
void RadioFace::spot(int la, int lo, int &x, int &y) const // centiemes de degre vers points, dans la carte
{
    if (lo < WEST * 100) lo += 36000;
    x = (int)lround((lo - WEST * 100) * (double)MAPW / 36000);
    y = (int)lround((NORTH * 100 - la) * (double)MAPW / 36000);
    x = x < 4 ? 4 : x > MAPW - 5 ? MAPW - 5 : x;
    y = y < 4 ? 4 : y > MAPH - 5 ? MAPH - 5 : y;
}
int RadioFace::dxNow(void) // DX choisi, sinon le plus recent dont on connait la place ; -1 : aucun
{
    int best = -1;
    for (int i = 0; i < dxCount; i++) {
        if (!dx[i].lat && !dx[i].lon) continue;
        if (dxPick[0] && !strcmp(dx[i].call, dxPick)) return i;
        if (best < 0) best = i;
    }
    return best;
}
bool RadioFace::globeReady(uint32_t n) // la carte a l'heure n ; repeinte une fois par minute
{
    const uint8_t *had = world.pix;
    const uint32_t t0 = lv_tick_get();
    if (!mapReady(host->scale())) { if (mapMin != 1) host->note("carte : memoire insuffisante"); mapMin = 1; return false; }
    if (had == world.pix && mapMin == n / 60 + 1) return true;
    const uint32_t t1 = lv_tick_get();
    mapMin = n / 60 + 1;
    mapPaint(n ? n : 1774000000); // heure inconnue : un jour d'equinoxe, le texte le dit
    lv_image_cache_drop(&world.img);
    char s[80];
    snprintf(s, sizeof(s), "carte %d x %d : cotes %u ms, jour et nuit %u ms", world.w, world.h, (unsigned)(t1 - t0), (unsigned)(lv_tick_get() - t1));
    if (had != world.pix) host->note(s);
    return true;
}
static void dot(lv_layer_t *l, float x, float y, float r, uint32_t c) // cercle de sombre
{
    bar(l, x - r - 1.5f, y - r - 1.5f, 2 * r + 4, 2 * r + 4, 0x05080b, LV_RADIUS_CIRCLE, 200);
    bar(l, x - r, y - r, 2 * r + 1, 2 * r + 1, c, LV_RADIUS_CIRCLE);
}
bool RadioFace::mapBase(lv_layer_t *l, const lv_area_t &a, uint32_t n) // jour et nuit, meridiens, soleil ; faux : pas assez de memoire
{
    if (!globeReady(n)) return false;
    lv_draw_image_dsc_t d;
    lv_draw_image_dsc_init(&d);
    d.src = &world.img;
    lv_draw_image(l, &d, &a);
    const double k = (double)MAPW / 360;
    for (int i = 1; i < 12; i++) bar(l, a.x1 + (i * 30 - 11) * k, a.y1, 1, MAPH, 0xffffff, 0, i == 6 ? 34 : 14); // meridiens, tous les 30 degres ; Greenwich un peu plus clair
    for (int i = 2; i > -3; i--) bar(l, a.x1, a.y1 + (NORTH - i * 30) * k, MAPW, 1, 0xffffff, 0, i ? 14 : 34);
    int x, y;
    if (n) { // la ou le soleil est au plus haut
        double dec, sun;
        sunAt(n, dec, sun);
        spot((int)(dec / RAD * 100), (int)(sun * 100), x, y);
        x += a.x1; y += a.y1;
        for (int i = 0; i < 8; i++) { const float t = i * 45 * (float)RAD; line(l, x + 7 * sinf(t), y + 7 * cosf(t), x + 9.5f * sinf(t), y + 9.5f * cosf(t), 2, FAIR); }
        bar(l, x - 4, y - 4, 9, 9, FAIR, LV_RADIUS_CIRCLE);
    }
    return true;
}
void RadioFace::mapHome(lv_layer_t *l, const lv_area_t &a) // chez nous : un anneau
{
    Node *me = find(own);
    if (!me || (!me->lat && !me->lon)) return;
    int x, y;
    spot(me->lat / 100000, me->lon / 100000, x, y);
    dot(l, a.x1 + x, a.y1 + y, 5, lv_color_to_u32(lum()) & 0xffffff);
    bar(l, a.x1 + x - 2.5f, a.y1 + y - 2.5f, 6, 6, 0x05080b, LV_RADIUS_CIRCLE);
}
void RadioFace::mapEdge(lv_layer_t *l, const lv_area_t &a) // contour
{
    lv_draw_border_dsc_t b;
    lv_draw_border_dsc_init(&b);
    b.color = C(RULE);
    b.width = 1;
    b.radius = 14;
    lv_draw_border(l, &b, &a);
}
void RadioFace::drawGlobe(lv_event_t *e)
{
    lv_layer_t *l = lv_event_get_layer(e);
    lv_area_t a;
    lv_obj_get_coords((lv_obj_t *)lv_event_get_target(e), &a);
    if (!F->mapBase(l, a, F->host->now())) return;
    const double k = (double)MAPW / 360;
    int x, y;
    Node *me = F->find(F->own);
    const bool here = me && (me->lat || me->lon);
    const int best = F->dxNow();
    const uint32_t lum = lv_color_to_u32(F->lum()) & 0xffffff;
    if (here && best >= 0) { // le plus court chemin sur le globe
        const float R = (float)RAD, K = (float)k, la = me->lat * 1e-7f * R, lo = me->lon * 1e-7f * R, lb = F->dx[best].lat * .01f * R, lp = F->dx[best].lon * .01f * R;
        const float A[3] = {cosf(la) * cosf(lo), cosf(la) * sinf(lo), sinf(la)}, B[3] = {cosf(lb) * cosf(lp), cosf(lb) * sinf(lp), sinf(lb)};
        float w = A[0] * B[0] + A[1] * B[1] + A[2] * B[2];
        w = acosf(w > 1 ? 1 : w < -1 ? -1 : w);
        float px = -999, py = 0;
        for (int i = 0; i <= 120 && w > .01f && w < 3.13f; i++) {
            const float p = sinf((1 - i / 120.f) * w), q = sinf(i / 120.f * w), X = p * A[0] + q * B[0], Y = p * A[1] + q * B[1], Z = p * A[2] + q * B[2];
            float u = atan2f(Y, X) / R - WEST, v = (NORTH - atan2f(Z, sqrtf(X * X + Y * Y)) / R) * K;
            u = (u < 0 ? u + 360 : u) * K;
            v = v < 1 ? 1 : v > MAPH - 2 ? MAPH - 2 : v; // au-dela du bord : le long du bord
            if (fabsf(u - px) < MAPW / 2) {
                if (i < 120 && (u - px) * (u - px) + (v - py) * (v - py) < 81) continue; // traits de 9 points au moins : plus courts, l'arrondi les ferait trembler
                line(l, a.x1 + px, a.y1 + py, a.x1 + u, a.y1 + v, 2, lum);
            }
            px = u; py = v;
        }
    }
    for (int i = F->dxCount - 1; i >= 0; i--) {
        if (i == best || (!F->dx[i].lat && !F->dx[i].lon)) continue;
        F->spot(F->dx[i].lat, F->dx[i].lon, x, y);
        dot(l, a.x1 + x, a.y1 + y, 2.5f, i < 8 ? TXT : 0xaab6be);
    }
    F->mapHome(l, a);
    if (best >= 0) {
        F->spot(F->dx[best].lat, F->dx[best].lon, x, y);
        dot(l, a.x1 + x, a.y1 + y, 4, lum);
        const int w = wide(F->dx[best].call) + 12, X = x + 12 + w > MAPW - 4 ? x - 10 - w : x + 11, Y = y < 14 ? 3 : y > MAPH - 14 ? MAPH - 25 : y - 11; // indicatif a cote du point
        bar(l, a.x1 + X, a.y1 + Y, w, 23, 0x05080b, 6, 170);
        words(l, a.x1 + X, a.y1 + Y + 1, w, F18, lum, F->dx[best].call);
    }
    F->mapEdge(l, a);
}
void RadioFace::onGlobe(lv_event_t *e) // toucher la carte : le DX le plus proche du doigt
{
    lv_point_t p;
    lv_area_t a;
    lv_indev_get_point(lv_indev_active(), &p);
    lv_obj_get_coords((lv_obj_t *)lv_event_get_target(e), &a);
    int best = -1, far = 30 * 30, x, y;
    for (int i = 0; i < F->dxCount; i++) {
        if (!F->dx[i].lat && !F->dx[i].lon) continue;
        F->spot(F->dx[i].lat, F->dx[i].lon, x, y);
        const int d = (a.x1 + x - p.x) * (a.x1 + x - p.x) + (a.y1 + y - p.y) * (a.y1 + y - p.y);
        if (d < far) { far = d; best = i; }
    }
    F->pending = best < 0 ? (int)A_DX + MAXDX : (int)A_DX + best;
}
void RadioFace::bWorld(void)
{
    title("Carte");
    lNow = text(scr, 300, 13, 164, F25, lum(), "", LV_TEXT_ALIGN_RIGHT);
    globe = box(scr, 12, 58, MAPW, MAPH, BODY, 0);
    lv_obj_add_flag(globe, LV_OBJ_FLAG_CLICKABLE);
    lv_obj_add_event_cb(globe, drawGlobe, LV_EVENT_DRAW_MAIN, nullptr);
    lv_obj_add_event_cb(globe, onGlobe, LV_EVENT_CLICKED, nullptr);
    lv_obj_t *c = box(scr, 12, 248, 456, 40, CARD, 12);
    lGrey = text(c, 14, 10, 428, F18, C(TXT), "", LV_TEXT_ALIGN_CENTER);
    // Les derniers DX, a faire glisser vers le haut ; l'arrivee de nouveaux ne change que les textes
    mover = box(scr, 12, 296, 456, 162 + EXT, BODY, 0);
    lv_obj_add_flag(mover, (lv_obj_flag_t)(LV_OBJ_FLAG_SCROLLABLE | LV_OBJ_FLAG_CLICKABLE));
    lv_obj_set_scroll_dir(mover, LV_DIR_VER);
    lv_obj_set_scrollbar_mode(mover, LV_SCROLLBAR_MODE_OFF);
    for (int i = 0; i < MAXDX; i++) {
        lv_obj_t *r = box(mover, 0, i * 37, 456, 33, CARD, 9);
        lv_obj_add_flag(r, LV_OBJ_FLAG_CLICKABLE);
        lv_obj_set_style_bg_color(r, C(0x303840), LV_STATE_PRESSED);
        lv_obj_add_event_cb(r, onClick, LV_EVENT_CLICKED, (void *)(intptr_t)(A_DX + i));
        text(r, 12, 4, 92, F21, C(TXT), "");
        text(r, 106, 4, 134, F21, lum(), "");
        text(r, 240, 6, 156, F18, C(SOFT), "", LV_TEXT_ALIGN_RIGHT);
        text(r, 398, 6, 48, F18, C(SOFT), "", LV_TEXT_ALIGN_RIGHT);
    }
    lDate = text(mover, 2, 4, 452, F21, C(SOFT), "", LV_TEXT_ALIGN_CENTER);
    dots(scr, 466 + EXT);
    worldTexts();
    keep(mover);
}
void RadioFace::worldTexts(void) // liste et soleil ; appele a l'arrivee des donnees, au choix d'un DX et chaque minute
{
    char s[90], d[16], c[16];
    const int best = dxNow();
    for (int i = 0; i < MAXDX; i++) {
        lv_obj_t *r = lv_obj_get_child(mover, i);
        if (i >= dxCount) { lv_obj_add_flag(r, LV_OBJ_FLAG_HIDDEN); continue; }
        lv_obj_remove_flag(r, LV_OBJ_FLAG_HIDDEN);
        lv_obj_set_style_bg_color(r, C(i == best ? 0x303840 : CARD), 0);
        setText(lv_obj_get_child(r, 0), dx[i].freq);
        setText(lv_obj_get_child(r, 1), dx[i].call);
        distance(dx[i].lat * 100000, dx[i].lon * 100000, d, c);
        snprintf(s, sizeof(s), "%s%s%s", d, c[0] ? ", " : "", c);
        setText(lv_obj_get_child(r, 2), s);
        setText(lv_obj_get_child(r, 3), dx[i].at);
    }
    setText(lDate, dxCount ? "" : host->wifiState() == 2 ? dxNone ? "Aucun DX récent sur ces bandes." : "Derniers DX en cours de chargement." : host->app() ? "Internet coupé : Réglages, Radio." : host->wifiState() ? "Wi-Fi non connecté." : "DX : activez le Wi-Fi, Réglages, menu 5.");
    Node *me = find(own);
    const uint32_t n = host->now();
    if (!n) strcpy(s, "Heure en attente : la carte n'est pas encore juste.");
    else if (!me || (!me->lat && !me->lon)) strcpy(s, "Position inconnue.");
    else {
        const double la = me->lat * 1e-7, lo = me->lon * 1e-7, up = sunUp(n, la, lo);
        char a[12], b[12], g[40];
        sun(a, b);
        const bool grey = up > -6 && up < 0.3;
        int m; // ligne grise : du coucher a la fin du crepuscule civil, et l'inverse le matin
        auto turned = [&](int k) { const double u = sunUp(n + k * 60, la, lo); return (u > -6 && u < .3) != grey; };
        for (m = 10; m < 1440 && !turned(m); m += 10) {} // de dix en dix, puis a la minute
        for (int k = m - 9; k < m; k++) if (turned(k)) { m = k; break; }
        if (m >= 1440) strcpy(g, grey ? "ligne grise toute la journée" : "pas de ligne grise");
        else if (grey) snprintf(g, sizeof(g), "ligne grise encore %d min", m);
        else if (m < 60) snprintf(g, sizeof(g), "ligne grise dans %d min", m);
        else snprintf(g, sizeof(g), "ligne grise dans %d h %02d", m / 60, m % 60);
        snprintf(s, sizeof(s), "Lever %s, coucher %s, %s", a, b, g);
        lv_obj_set_style_text_color(lGrey, grey ? C(0xff9a3c) : C(TXT), 0);
    }
    setText(lGrey, s);
}
