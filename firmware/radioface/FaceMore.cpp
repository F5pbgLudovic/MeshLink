// MeshLink - (c) 2026 F5PBG - GPL v3
// Pages a glisser, suite : passages de la Station spatiale internationale, concours du moment. Et leurs reglages.
#include "Contests.h"
#include "FaceParts.h"

static const uint8_t WARNS[5] = {0, 2, 5, 10, 15}, HIGHS[5] = {5, 10, 20, 30, 45}; // minutes avant le lever, degres
static const char *const MOIS[12] = {"janv.", "févr.", "mars", "avr.", "mai", "juin", "juil.", "août", "sept.", "oct.", "nov.", "déc."};
static const char *side(int az) { return POINTS[(az % 360 * 2 + 45) / 90 % 8]; }
static void toward(int az, char *o) // « au sud-ouest », « à l'est »
{
    const char *w = WINDS[(az % 360 * 2 + 45) / 90 % 8];
    sprintf(o, "%s%s", strchr("oe", w[0]) ? "à l'" : "au ", w);
}
static void lasting(uint32_t s, char *o) // duree : « 5 j 22 h », « 1 h 12 min », « 12 min », « 4 min 58 s », « 45 s »
{
    if (s >= 172800) sprintf(o, "%d j %d h", (int)(s / 86400), (int)(s % 86400 / 3600));
    else if (s >= 3600) sprintf(o, "%d h %02d min", (int)(s / 3600), (int)(s % 3600 / 60));
    else if (s >= 600) sprintf(o, "%d min", (int)(s / 60));
    else if (s >= 60) sprintf(o, "%d min %02d s", (int)(s / 60), (int)(s % 60));
    else sprintf(o, "%d s", (int)s);
}
static const char *dayWord(uint32_t t, uint32_t n) // jour d'une heure proche : « ce soir », « demain », « mardi »
{
    struct tm a, b;
    if (!loc(t, &a) || !loc(n, &b)) return "";
    const int d = (a.tm_wday - b.tm_wday + 7) % 7;
    return !d ? a.tm_hour >= 18 ? "ce soir" : "aujourd'hui" : d == 1 ? "demain" : DAYS[a.tm_wday % 7];
}
static bool dateOf(uint32_t t, bool utc, struct tm *b) { return utc ? gmt(t, b) : loc(t, b); }
static void khz(double mhz, char *o) // « 437,806 »
{
    sprintf(o, "%.3f", mhz);
    for (; *o; o++) if (*o == '.') *o = ',';
}

void RadioFace::moreLoad(void)
{
    if (!host->load("pages", &ex, sizeof(ex)) || ex.magic != MAGIC) ex = {MAGIC, 0, 1, 0, 0, 0, 7, 3, 1, 0, {0, 0, 0}, 0};
    if (ex.warn > 4) ex.warn = 0;
    if (ex.high > 4) ex.high = 1;
    if (!(ex.modes &= 7)) ex.modes = 7;
    if (!(ex.bands &= 3)) ex.bands = 3;
    if (!host->load("iss", &orb, sizeof(orb)) || orb.magic != MAGIC || !(orb.mm > 11 && orb.mm < 17)) orb = {};
    else seek.s.init(orb);
}
void RadioFace::moreSave(void) { host->save("pages", &ex, sizeof(ex)); }

// ---------------------------------------------------------------- ISS
void RadioFace::orbit(const Orbit &o)
{
    char s[90];
    orb = o;
    orb.magic = MAGIC;
    if (!orb.got) orb.got = host->now();
    host->save("iss", &orb, sizeof(orb));
    snprintf(s, sizeof(s), "ISS : orbite recue, vieille de %d min, %.3f tours par jour", orb.got ? (int)((orb.got - orb.epoch) / 60) : -1, orb.mm);
    host->note(s);
    issTries = 0;
    seeking = false;
    seekAt = arcOf = 0; // tout refaire
    memset(trail, 0, sizeof(trail));
    seek.s.init(orb);
}
bool RadioFace::passFits(const Pass &p) const { return p.high >= HIGHS[ex.high]; }
int RadioFace::passNow(uint32_t n) const // passage en cours, sinon le prochain ; -1 : aucun
{
    for (int i = 0; i < passes; i++) if (pass[i].set > n && passFits(pass[i])) return i;
    return -1;
}
bool RadioFace::issHold(void) // passage en cours, ou annonce a l'instant : ne pas quitter la page
{
    if (view != Iss) return false;
    const uint32_t n = host->now();
    const int i = passNow(n);
    return issAuto || (i >= 0 && pass[i].rise <= n);
}
const char *RadioFace::issWait(void) // ce qui manque encore ; nullptr : rien
{
    if (!host->now()) return "Heure en attente.";
    Node *me = find(own);
    if (!me || (!me->lat && !me->lon)) return host->app() ? "Position de l'appareil inconnue." : "Position de l'écran inconnue : Réglages, menu 5.";
    if (orb.magic) return !seekAt || (seeking && passNow(host->now()) < 0) ? "Calcul en cours…" : nullptr;
    if (!host->wifiState()) return host->app() ? "Internet coupé : Réglages, Radio." : "Wi-Fi coupé : Réglages, menu 5.";
    if (host->wifiState() == 1) return "Wi-Fi non connecté.";
    return issTries > 1 ? "Le serveur ne répond pas. Nouvel essai bientôt." : "L'orbite arrive dans quelques secondes.";
}
// Quelques millisecondes de calcul a chaque passage de la boucle : l'ecran reste fluide
void RadioFace::issLoop(void)
{
    const uint32_t t = lv_tick_get();
    if (view == Iss && liveOk) { // d'abord le trace au sol : dix minutes passees, puis un tour complet
        static bool drawn = true;
        const uint32_t m = host->now() / 60;
        int k = 0;
        for (uint32_t i = m - 10; i < m + 94 && k < 6; i++) {
            auto &q = trail[i & 127];
            if (q.min == i) continue;
            Look o;
            if (!orbitLook(seek.s, i * 60., 0, 0, o)) break;
            q.min = i; q.la = (int16_t)(o.lat * 100); q.lo = (int16_t)(o.lon * 100);
            k++;
        }
        if (!k && !drawn && issMap) lv_obj_invalidate(issMap);
        drawn = !k;
        if (k) return;
    }
    if (!seeking) return;
    bool more;
    while ((more = seek.step()) && lv_tick_get() - t < 8) {}
    seeking = more;
    if (more && !(issFill && seek.n > passes)) return;
    passes = seek.n;
    memcpy(pass, seek.p, sizeof(pass));
    issMin = 0; // refaire la liste
    if (more) return;
    char s[70];
    snprintf(s, sizeof(s), "ISS : %d passages en quatre jours, trouves en %u s", passes, (unsigned)(host->now() - seekAt));
    host->note(s);
}
void RadioFace::issNow(uint32_t n) // ou est-elle ?
{
    Node *me = find(own);
    liveOk = n && orb.magic && me && (me->lat || me->lon) && orbitLook(seek.s, n, me->lat * 1e-7, me->lon * 1e-7, live);
}
void RadioFace::issName(char *o) // resume de l'alerte, pour les touches
{
    if (ex.warn) sprintf(o, "%d min avant", WARNS[ex.warn]);
    else strcpy(o, "Pas d'alerte");
}
void RadioFace::issSecond(uint32_t ms, uint32_t n) // chaque seconde
{
    Node *me = find(own);
    liveOk = false;
    if (!n || !orb.magic || !me || (!me->lat && !me->lon) || !issWanted()) return;
    const double la = me->lat * 1e-7, lo = me->lon * 1e-7;
    const bool moved = fabs(la - seekLa) > .03 || fabs(lo - seekLo) > .03;
    if (moved || (!seeking && (!seekAt || n < seekAt || n - seekAt > 21600))) { // ailleurs, ou toutes les six heures
        if (moved) passes = 0;
        issFill = !passes; // l'ancienne liste sert jusqu'a la fin de la recherche
        seek.start(orb, la, lo, n - 900, n + 345600);
        seekAt = n; seekLa = la; seekLo = lo;
        seeking = true;
        arcOf = 0;
    }
    if (view == Iss) issNow(n);
    if (issAuto && n > issAuto + 60) { // le passage annonce est fini : revenir a la page d'avant
        issAuto = 0;
        if (view == Iss && rest != Iss && lv_display_get_inactive_time(nullptr) > 60000) { show(isNight() ? Night : rest); return; }
    }
    if (!ex.warn || off || alerting || view == Ring || view == Warn || typing() || view == Read || view == Classic || (isNight() && !ex.night) || (!sheet(view) && view != Night && lv_display_get_inactive_time(nullptr) < 15000)) return; // attendre que la main soit libre, ou le matin
    for (int i = 0; i < passes; i++) {
        const Pass &p = pass[i];
        if (p.rise <= n || !passFits(p) || (ex.eye && !p.from)) continue;
        if (p.rise - n > WARNS[ex.warn] * 60u || (p.rise < ex.told + 900 && p.rise + 900 > ex.told)) return; // trop tot, ou deja annonce
        char a[40], b[90], u[24];
        struct tm x, y;
        ex.told = p.rise;
        moreSave();
        const int m = (p.rise - n + 30) / 60;
        snprintf(a, sizeof(a), "ISS dans %d min", m ? m : 1);
        toward(p.azTop, u);
        if (loc(p.rise, &x) && loc(p.set, &y)) snprintf(b, sizeof(b), "Jusqu'à %d° %s, de %02d:%02d à %02d:%02d%s", p.high, u, x.tm_hour % 24, x.tm_min % 60, y.tm_hour % 24, y.tm_min % 60, p.from ? ", visible à l'œil nu" : "");
        host->tell(a, b);
        host->note(a);
        if (!ex.quiet) { chirps = 4; chirpAt = ms; }
        lv_display_trigger_activity(nullptr);
        const View r = rest;
        show(Iss);
        rest = r;
        issAuto = p.set;
        return;
    }
}
static const int SKYR = 76; // rayon de l'horizon dans le ciel dessine
void RadioFace::issArc(const Pass *p)
{
    if (!p || arcOf == p->rise) return;
    arcOf = p->rise;
    for (int i = 0; i < 17; i++) {
        Look k;
        if (!orbitLook(seek.s, p->rise + (p->set - p->rise) * i / 16., seekLa, seekLo, k)) { arcOf = 0; return; }
        const float r = (k.el < 0 ? 90 : 90 - k.el) * SKYR / 90, z = k.az * RAD;
        arc[i].x = (int16_t)lroundf(r * sinf(z) * 8); // huitiemes de point
        arc[i].y = (int16_t)lroundf(-r * cosf(z) * 8);
        arc[i].eye = k.lit && k.sun < -6 && k.el > 0;
    }
    if (issSky) lv_obj_invalidate(issSky);
}
void RadioFace::bIss(void)
{
    const bool both = EXT > 250; // telephone : la carte et le ciel, l'un sous l'autre
    char s[24];
    issNow(host->now());
    title("ISS");
    issName(s);
    corner("\uE05D", s, ex.warn, IssSet);
    lv_obj_t *d = panel(58, 64); // une phrase : le passage en cours ou le prochain
    lIss[0] = box(d, 0, 12, 5, 38, SOFT, 2);
    lIss[1] = text(d, 18, 5, 428, F25, C(TXT), "");
    lIss[2] = text(d, 18, 36, 428, F18, C(SOFT), "");
    issMap = box(scr, 12, 130, MAPW, MAPH, BODY, 0);
    lv_obj_add_event_cb(issMap, drawIssMap, LV_EVENT_DRAW_MAIN, nullptr);
    issSky = d = panel(both ? 320 : 130, MAPH);
    lv_obj_add_event_cb(d, drawIssSky, LV_EVENT_DRAW_MAIN, nullptr);
    for (int i = 0; i < 2 && !both; i++) { // toucher : la carte ou le ciel
        lv_obj_add_flag(i ? issSky : issMap, LV_OBJ_FLAG_CLICKABLE);
        lv_obj_add_event_cb(i ? issSky : issMap, onClick, LV_EVENT_CLICKED, (void *)(intptr_t)A_SKY);
    }
    static const char *const N[7] = {"Lever", "Au plus haut", "Coucher", "À l'œil nu", "Relais", "Émission", "Voix"};
    for (int i = 0; i < 7; i++) {
        const int y = 9 + i * 23 + (i > 3 ? 4 : 0);
        lv_obj_t *t = text(d, 190, y, 106, F18, C(SOFT), N[i]);
        if (i == 3) lIss[10] = t; // sans passage, rien
        lIss[3 + i] = text(d, i < 4 ? 298 : 272, y, i < 4 ? 150 : 176, F18, C(TXT), "");
    }
    box(d, 190, 104, 254, 1, RULE, 0);
    // Les passages a venir, a faire glisser vers le haut
    const int y = both ? 510 : 320;
    mover = box(scr, 12, y, 456, 458 + EXT - y, BODY, 0);
    lv_obj_add_flag(mover, (lv_obj_flag_t)(LV_OBJ_FLAG_SCROLLABLE | LV_OBJ_FLAG_CLICKABLE));
    lv_obj_set_scroll_dir(mover, LV_DIR_VER);
    lv_obj_set_scrollbar_mode(mover, LV_SCROLLBAR_MODE_OFF);
    for (int i = 0; i < PassFinder::MAX; i++) {
        lv_obj_t *r = box(mover, 0, i * 37, 456, 33, CARD, 9);
        lv_obj_add_flag(r, (lv_obj_flag_t)(LV_OBJ_FLAG_CLICKABLE | LV_OBJ_FLAG_HIDDEN));
        lv_obj_set_style_bg_color(r, C(0x303840), LV_STATE_PRESSED);
        lv_obj_add_event_cb(r, onClick, LV_EVENT_CLICKED, (void *)(intptr_t)(A_ISS + i));
        text(r, 12, 4, 162, F21, C(TXT), "");
        text(r, 174, 4, 50, F21, lum(), "", LV_TEXT_ALIGN_RIGHT);
        text(r, 240, 6, 76, F18, C(SOFT), "");
        text(r, 316, 6, 62, F18, C(SOFT), "", LV_TEXT_ALIGN_RIGHT);
        text(r, 386, 6, 62, F18, C(FAIR), "", LV_TEXT_ALIGN_RIGHT);
    }
    lDate = text(mover, 2, 6, 452, F18, C(SOFT), "", LV_TEXT_ALIGN_CENTER);
    dots(scr, 466 + EXT);
    issMin = 0;
    issTexts(true);
    keep(mover);
}
void RadioFace::issTexts(bool all) // chaque seconde : seuls les textes changent
{
    const uint32_t n = host->now();
    char a[60] = "", b[120] = "", u[40], v[20];
    struct tm t, q;
    const char *w = issWait();
    const int cur = w ? -1 : passNow(n);
    const Pass *p = cur < 0 ? nullptr : &pass[cur];
    const bool run = p && p->rise <= n && liveOk;
    uint32_t col = SOFT;
    if (w) {
        strcpy(a, "Passages en attente");
        strcpy(b, w);
    } else if (!p) {
        strcpy(a, "Aucun passage d'ici quatre jours");
        snprintf(b, sizeof(b), "Aucun à plus de %d° de hauteur.", HIGHS[ex.high]);
    } else if (run) {
        const int s = p->set - n;
        snprintf(a, sizeof(a), s < 60 ? "En cours, encore %d s" : "En cours, encore %d min %02d", s < 60 ? s : s / 60, s % 60);
        toward((int)lround(live.az), u);
        if (live.el < 1) strcpy(v, "l'horizon");
        else sprintf(v, "%d°", (int)lround(live.el));
        snprintf(b, sizeof(b), "À %s %s, %d km, %s", v, u, (int)lround(live.km), live.away < 0 ? "elle approche" : "elle s'éloigne");
        col = GOOD;
    } else {
        lasting(p->rise - n, u);
        snprintf(a, sizeof(a), "Passage dans %s", u);
        toward(p->azTop, u);
        if (loc(p->rise, &t) && loc(n, &q)) { // le jour, si ce n'est pas aujourd'hui
            const bool other = t.tm_mday != q.tm_mday;
            for (int i = 0; i < 2; i++) { // une ligne : en plus court si besoin
                snprintf(b, sizeof(b), "%s%s%02d:%02d, jusqu'à %d° %s%s", other ? dayWord(p->rise, n) : "", other ? " à " : "À ", t.tm_hour % 24, t.tm_min % 60, p->high, u, !p->from ? "" : i ? ", visible" : ", visible à l'œil nu");
                if (wide(b) <= 426) break;
            }
            if (other) b[0] -= 32;
        }
        col = p->from ? FAIR : lv_color_to_u32(lum()) & 0xffffff;
    }
    if (!lv_color_eq(lv_obj_get_style_bg_color(lIss[0], 0), C(col))) lv_obj_set_style_bg_color(lIss[0], C(col), 0);
    setText(lIss[1], a);
    setText(lIss[2], b);
    if (run != issRun) { issRun = run; issMin = 0; if (!issPick) issUp = run; } // elle se leve : montrer le ciel ; elle se couche : la carte
    // Passage dessine dans le ciel : celui qu'on a choisi, sinon celui de la phrase
    const Pass *c = p;
    for (int i = 0; i < passes && !w && issPick; i++) if (pass[i].rise + 600 > issPick && pass[i].rise < issPick + 600) c = pass[i].set > n ? &pass[i] : p;
    const bool now = run && c == p;
    if (EXT <= 250) for (int i = 0; i < 2; i++) { lv_obj_t *o = i ? issSky : issMap; if (lv_obj_has_flag(o, LV_OBJ_FLAG_HIDDEN) == (issUp == (i == 1))) issUp == (i == 1) ? lv_obj_remove_flag(o, LV_OBJ_FLAG_HIDDEN) : lv_obj_add_flag(o, LV_OBJ_FLAG_HIDDEN); }
    if (c) {
        issArc(c);
        const uint32_t T[3] = {c->rise, c->top, c->set};
        for (int i = 0; i < 3; i++) {
            if (!loc(T[i], &t)) continue;
            if (i == 1) sprintf(u, "%d° %s", c->high, side(c->azTop));
            else strcpy(u, side(i ? c->azSet : c->azRise));
            snprintf(a, sizeof(a), "%02d:%02d:%02d  %s", t.tm_hour % 24, t.tm_min % 60, t.tm_sec % 60, u);
            setText(lIss[3 + i], a);
        }
        a[0] = 0;
        if (c->from && loc(c->from, &t) && loc(c->to, &q)) snprintf(a, sizeof(a), "%02d:%02d à %02d:%02d", t.tm_hour % 24, t.tm_min % 60, q.tm_hour % 24, q.tm_min % 60);
        if (!lv_color_eq(lv_obj_get_style_text_color(lIss[6], 0), C(a[0] ? FAIR : SOFT))) lv_obj_set_style_text_color(lIss[6], C(a[0] ? FAIR : SOFT), 0);
        setText(lIss[6], a[0] ? a : "pas visible");
        setText(lIss[10], "À l'œil nu");
        Look k0 = live, k1 = live;
        if (!now && (all || issMin != n / 60)) { orbitLook(seek.s, c->rise, seekLa, seekLo, k0); orbitLook(seek.s, c->set, seekLa, seekLo, k1); }
        static const double F0[3] = {437.8, 145.99, 145.8}; // relais ; vers le relais, avec un sous-ton de 67 Hz ; contacts des ecoles et du bord
        for (int i = 0; i < 3 && (now || all || issMin != n / 60); i++) { // effet Doppler : frequence du moment, sinon du lever au coucher
            khz(i == 1 ? F0[i] * 2 - doppler(F0[i], k0.away) : doppler(F0[i], k0.away), u);
            khz(i == 1 ? F0[i] * 2 - doppler(F0[i], k1.away) : doppler(F0[i], k1.away), v);
            if (now) snprintf(a, sizeof(a), i == 1 ? "%s MHz (67 Hz)" : "%s MHz", u);
            else snprintf(a, sizeof(a), "%s à %s", u, v);
            setText(lIss[7 + i], a);
        }
        if (now) lv_obj_invalidate(issSky);
    } else for (int i = 3; i < 11; i++) setText(lIss[i], "");
    if (all || n % 10 == 0) lv_obj_invalidate(issMap); // elle avance d'un point toutes les dix secondes
    if (!all && issMin == n / 60) return;
    issMin = n / 60;
    int r = 0;
    for (int i = 0; i < passes && !w; i++) {
        const Pass &x = pass[i];
        if (x.set <= n || !passFits(x)) continue;
        lv_obj_t *o = lv_obj_get_child(mover, r++);
        lv_obj_remove_flag(o, LV_OBJ_FLAG_HIDDEN);
        lv_obj_set_style_bg_color(o, C(&x == c && (issPick || issUp || EXT > 250) ? 0x303840 : CARD), 0);
        a[0] = 0;
        if (loc(x.rise, &t)) snprintf(a, sizeof(a), "%s %02d:%02d", x.rise <= n ? "en cours" : dayWord(x.rise, n), t.tm_hour % 24, t.tm_min % 60);
        setText(lv_obj_get_child(o, 0), a);
        sprintf(a, "%d°", x.high);
        setText(lv_obj_get_child(o, 1), a);
        sprintf(a, "%s › %s", side(x.azRise), side(x.azSet));
        setText(lv_obj_get_child(o, 2), a);
        sprintf(a, "%d min", (int)((x.set - x.rise + 30) / 60));
        setText(lv_obj_get_child(o, 3), a);
        setText(lv_obj_get_child(o, 4), x.from ? "visible" : "");
    }
    for (int i = r; i < PassFinder::MAX; i++) lv_obj_add_flag(lv_obj_get_child(mover, i), LV_OBJ_FLAG_HIDDEN);
    a[0] = 0;
    if (orb.magic && loc((uint32_t)orb.epoch, &t)) snprintf(a, sizeof(a), n > orb.epoch + 864000 ? "Orbite du %d %s, ancienne : heures à quelques minutes près" : "Orbite relevée le %d %s", t.tm_mday, MONTHS[t.tm_mon % 12]);
    setText(lDate, a);
    lv_obj_set_y(lDate, r * 37 + 6);
}
void RadioFace::drawIssMap(lv_event_t *e)
{
    lv_layer_t *l = lv_event_get_layer(e);
    lv_area_t a;
    lv_obj_get_coords((lv_obj_t *)lv_event_get_target(e), &a);
    const uint32_t n = F->host->now(), lum = lv_color_to_u32(F->lum()) & 0xffffff;
    if (!F->mapBase(l, a, n)) return;
    const float K = MAPW / 360.f;
    auto at = [&](float la, float lo, float &x, float &y) { x = lo - WEST; x = (x < 0 ? x + 360 : x >= 360 ? x - 360 : x) * K; y = (NORTH - la) * K; };
    float x, y;
    if (F->liveOk) {
        // Zone d'ou elle est au-dessus de l'horizon
        const Look &k = F->live;
        const float ro = acosf(6371 / (6371 + (float)k.alt)), s0 = sinf((float)(k.lat * RAD)), c0 = cosf((float)(k.lat * RAD)), cr = cosf(ro);
        for (int i = 0; i < MAPH; i++) {
            const float f = (NORTH - (i + .5f) / K) * (float)RAD, q = (cr - s0 * sinf(f)) / (c0 * cosf(f));
            if (q >= 1) continue;
            const float h = q <= -1 ? 180 : acosf(q) / (float)RAD;
            float u, z;
            at(0, (float)k.lon - h, u, z);
            const float v = u + 2 * h * K;
            bar(l, a.x1 + u, a.y1 + i, (v > MAPW ? MAPW : v) - u, 1, lum, 0, 44);
            if (v > MAPW) bar(l, a.x1, a.y1 + i, v - MAPW, 1, lum, 0, 44);
        }
        float px = 0, py = 0;
        for (int i = 0; i <= 30; i++) { // son contour
            const float t = i * 12 * (float)RAD, la = asinf(s0 * cr + c0 * sinf(ro) * cosf(t)), lo = (float)k.lon + atan2f(sinf(t) * sinf(ro) * c0, cr - s0 * sinf(la)) / (float)RAD;
            at(la / (float)RAD, lo < -180 ? lo + 360 : lo > 180 ? lo - 360 : lo, x, y);
            if (i && fabsf(x - px) < MAPW / 2 && y >= 0 && py >= 0) line(l, a.x1 + px, a.y1 + py, a.x1 + x, a.y1 + y, 1, lum, 170);
            px = x; py = y;
        }
        // Un point par minute : dix minutes passees, puis un tour complet
        const uint32_t m = n / 60;
        for (uint32_t i = m - 10; i < m + 94; i++) {
            const auto &q = F->trail[i & 127];
            if (q.min != i) continue;
            at(q.la / 100.f, q.lo / 100.f, x, y);
            if (i <= m) bar(l, a.x1 + x - 1, a.y1 + y - 1, 2, 2, TXT, 1, 90);
            else bar(l, a.x1 + x - 1.5f, a.y1 + y - 1.5f, 3, 3, lum, 1, 255 - (int)(i - m) * 3 / 2);
        }
    }
    F->mapHome(l, a);
    if (F->liveOk) { // la station : deux panneaux et un corps
        at((float)F->live.lat, (float)F->live.lon, x, y);
        x = a.x1 + (x < 12 ? 12 : x > MAPW - 13 ? MAPW - 13 : x);
        y += a.y1;
        bar(l, x - 12, y - 7, 25, 15, 0x05080b, 5, 190);
        bar(l, x - 5, y - 1, 11, 2, TXT);
        for (int i = 0; i < 2; i++) { bar(l, i ? x + 5 : x - 10, y - 5, 6, 11, 0x8cc4ff, 1); bar(l, i ? x + 5 : x - 10, y - .5f, 6, 1, 0x1b3a5c); }
        bar(l, x - 2, y - 3, 5, 7, 0xffffff, 2);
    }
    F->mapEdge(l, a);
}
void RadioFace::drawIssSky(lv_event_t *e) // le ciel vu d'ici : le bord est l'horizon, le centre le zenith, le nord en haut, l'est a droite
{
    lv_layer_t *l = lv_event_get_layer(e);
    lv_area_t a;
    lv_obj_get_coords((lv_obj_t *)lv_event_get_target(e), &a);
    const float X = a.x1 + 93, Y = a.y1 + 91;
    const uint32_t lum = lv_color_to_u32(F->lum()) & 0xffffff;
    bar(l, X - SKYR, Y - SKYR, 2 * SKYR + 1, 2 * SKYR + 1, 0x0c1a28, LV_RADIUS_CIRCLE);
    for (int i = 0; i < 3; i++) { // horizon, 30 et 60 degres
        const int r = SKYR * (3 - i) / 3;
        const lv_area_t q = {(int32_t)X - r, (int32_t)Y - r, (int32_t)X + r, (int32_t)Y + r};
        lv_draw_border_dsc_t b;
        lv_draw_border_dsc_init(&b);
        b.color = C(i ? 0x2b4256 : 0x5b7488);
        b.width = i ? 1 : 2;
        b.radius = LV_RADIUS_CIRCLE;
        lv_draw_border(l, &b, &q);
    }
    bar(l, X - SKYR + 24, Y, 2 * SKYR - 47, 1, 0x2b4256);
    bar(l, X, Y - SKYR + 24, 1, 2 * SKYR - 47, 0x2b4256);
    static const char *const P[4] = {"N", "E", "S", "O"};
    for (int i = 0; i < 4; i++) words(l, (int)X - 10 + (i == 1 ? SKYR - 12 : i == 3 ? 13 - SKYR : 0), (int)Y - 11 + (i == 0 ? 13 - SKYR : i == 2 ? SKYR - 12 : 0), 21, F18, SOFT, P[i]);
    if (!F->arcOf) return;
    for (int i = 0; i < 16; i++) line(l, X + F->arc[i].x / 8.f, Y + F->arc[i].y / 8.f, X + F->arc[i + 1].x / 8.f, Y + F->arc[i + 1].y / 8.f, 3, F->arc[i].eye && F->arc[i + 1].eye ? FAIR : lum);
    const float ax = F->arc[9].x - F->arc[7].x, ay = F->arc[9].y - F->arc[7].y, z = sqrtf(ax * ax + ay * ay), ux = z ? ax / z : 0, uy = z ? ay / z : 0, mx = X + F->arc[8].x / 8.f + 4 * ux, my = Y + F->arc[8].y / 8.f + 4 * uy; // fleche au milieu
    for (int i = -1; i < 2; i += 2) line(l, mx, my, mx - 9 * ux - 6 * i * uy, my - 9 * uy + 6 * i * ux, 3, F->arc[8].eye ? FAIR : lum);
    const uint32_t n = F->host->now();
    if (F->liveOk && F->live.el > 0 && F->arcOf <= n + 5) { // elle est la
        const float r = (90 - (float)F->live.el) * SKYR / 90, t = (float)(F->live.az * RAD), x = X + r * sinf(t), y = Y - r * cosf(t);
        bar(l, x - 8, y - 8, 17, 17, 0x05080b, LV_RADIUS_CIRCLE, 200);
        bar(l, x - 6, y - 6, 13, 13, 0xffffff, LV_RADIUS_CIRCLE);
    }
}

// ---------------------------------------------------------------- concours
void RadioFace::ctList(uint32_t n) // en cours d'abord, les plus grands en tete, puis a venir
{
    cts = 0;
    for (int i = 0; i < CONTEST_N; i++) {
        const Contest &c = CONTESTS[i];
        const int m = (c.mode & (CM_CW | CM_ANY) ? 1 : 0) | (c.mode & (CM_SSB | CM_ANY) ? 2 : 0) | (c.mode & (CM_RTTY | CM_PSK | CM_FT) ? 4 : 0);
        if (!(ex.modes & m) || !(ex.bands & (c.band >= CB_50 ? 2 : 1)) || (c.rank == 3 && !ex.weekly)) continue;
        uint32_t a, b;
        ctNext(c, n, a, b);
        if (c.rank == 3) { // un rendez-vous de la semaine : seulement sa prochaine seance
            int k = 0;
            while (k < cts && (CONTESTS[ct[k].i].rank != 3 || strcmp(CONTESTS[ct[k].i].name, c.name))) k++;
            if (k < cts) {
                if (ct[k].a <= a) continue;
                memmove(&ct[k], &ct[k + 1], (--cts - k) * sizeof(ct[0]));
            }
        }
        auto before = [&](int k) { // place avant la ligne k ?
            const bool x = a <= n, y = ct[k].a <= n;
            const int r = CONTESTS[ct[k].i].rank;
            return x != y ? x : x ? c.rank != r ? c.rank < r : b < ct[k].b : a < ct[k].a;
        };
        int k = cts;
        while (k && before(k - 1)) k--;
        if (k >= MAXCT) continue;
        if (cts < MAXCT) cts++;
        memmove(&ct[k + 1], &ct[k], (cts - k - 1) * sizeof(ct[0]));
        ct[k].i = (uint8_t)i; ct[k].a = a; ct[k].b = b;
    }
}
void RadioFace::ctName(char *o) // resume du filtre, pour sa touche
{
    static const char *const M[8] = {"", "CW", "SSB", "CW, SSB", "Num.", "CW, num.", "SSB, num.", "Tous"};
    const int m = ex.modes & 7;
    strcpy(o, ex.bands != 3 && (m == 3 || m > 4) && m < 7 ? "2 modes" : M[m]); // la touche est etroite
    if (ex.bands != 3) strcat(o, ex.bands == 1 ? ", HF" : ", THF");
}
void RadioFace::bContests(void)
{
    char s[40];
    title("Concours");
    ctName(s);
    corner("\uE158", s, ex.modes != 7 || ex.bands != 3, ContestSet);
    lv_obj_t *d = panel(58, 152);
    lCt[0] = box(d, 0, 12, 5, 128, SOFT, 2);
    lCt[1] = text(d, 18, 7, 428, F25, C(TXT), "");
    lCt[2] = text(d, 18, 39, 428, F21, lum(), "");
    lCt[3] = text(d, 18, 67, 428, F18, C(SOFT), "");
    lCt[4] = text(d, 18, 90, 428, F18, C(TXT), "");
    lCt[5] = text(d, 18, 113, 428, F18, C(TXT), "");
    lCt[6] = box(box(d, 18, 141, 420, 4, RULE, 2), 0, 0, 1, 4, GOOD, 2);
    mover = box(scr, 12, 218, 456, 240 + EXT, BODY, 0);
    lv_obj_add_flag(mover, (lv_obj_flag_t)(LV_OBJ_FLAG_SCROLLABLE | LV_OBJ_FLAG_CLICKABLE));
    lv_obj_set_scroll_dir(mover, LV_DIR_VER);
    lv_obj_set_scrollbar_mode(mover, LV_SCROLLBAR_MODE_OFF);
    for (int i = 0; i < MAXCT; i++) {
        lv_obj_t *r = box(mover, 0, i * 37, 456, 33, CARD, 9);
        lv_obj_add_flag(r, (lv_obj_flag_t)(LV_OBJ_FLAG_CLICKABLE | LV_OBJ_FLAG_HIDDEN));
        lv_obj_set_style_bg_color(r, C(0x303840), LV_STATE_PRESSED);
        lv_obj_add_event_cb(r, onClick, LV_EVENT_CLICKED, (void *)(intptr_t)(A_CT + i));
        text(r, 12, 6, 98, F18, C(SOFT), "");
        text(r, 112, 4, 214, F21, C(TXT), "");
        text(r, 326, 6, 120, F18, C(SOFT), "", LV_TEXT_ALIGN_RIGHT);
    }
    lDate = text(mover, 2, 6, 0, F18, C(SOFT), "Dates calculées d'après les règlements : à vérifier chez l'organisateur avant de participer.", LV_TEXT_ALIGN_CENTER);
    lv_label_set_long_mode(lDate, LV_LABEL_LONG_WRAP);
    lv_obj_set_width(lDate, 452);
    dots(scr, 466 + EXT);
    ctMin = 0;
    ctTexts(true);
    keep(mover);
}
static void modeText(int m, char *o)
{
    static const char *const N[6] = {"CW", "SSB", "RTTY", "PSK", "FT8, FT4", "tous modes"};
    o[0] = 0;
    for (int i = 0; i < 6; i++) if (m >> i & 1) { if (o[0]) strcat(o, ", "); strcat(o, N[i]); }
}
void RadioFace::ctTexts(bool all)
{
    const uint32_t n = host->now();
    char a[120], b[40], c[40];
    struct tm t, q;
    if (!n) { // sans l'heure, pas de date
        setText(lCt[1], "Heure en attente");
        return;
    }
    const bool full = all || ctMin != n / 60;
    if (full) { ctList(n); ctMin = n / 60; }
    int sel = -1;
    for (int i = 0; i < cts; i++) if (ct[i].i == ctPick - 1) sel = i;
    if (sel < 0) ctPick = 0;
    for (int i = 0; i < cts && sel < 0; i++) if (ct[i].a <= n || CONTESTS[ct[i].i].rank < 3) sel = i; // le plus grand en cours, sinon le prochain ; un rendez-vous de la semaine s'il a lieu en ce moment
    if (sel < 0 && cts) sel = 0;
    if (sel < 0) {
        for (int i = 1; i < 6; i++) setText(lCt[i], i == 1 ? "Aucun concours" : i == 2 ? "avec les modes et les bandes choisis" : "");
        lv_obj_set_style_bg_opa(lCt[6], 0, 0);
        return;
    }
    const auto &s = ct[sel];
    const Contest &k = CONTESTS[s.i];
    const bool run = s.a <= n, utc = ex.utc;
    lasting(run ? s.b > n ? s.b - n : 0 : s.a - n, b);
    snprintf(a, sizeof(a), run ? "En cours, encore %s" : "Dans %s", b);
    setText(lCt[2], a);
    const int w = run ? (int)(420.f * (n - s.a) / (s.b - s.a)) : 0;
    if (lv_obj_get_style_width(lCt[6], 0) != (w ? w : 1)) lv_obj_set_width(lCt[6], w ? w : 1);
    if (!full) return;
    lv_obj_set_style_bg_color(lCt[0], run ? C(GOOD) : lum(), 0);
    lv_obj_set_style_text_color(lCt[2], run ? C(GOOD) : lum(), 0);
    lv_obj_set_style_bg_opa(lCt[6], run ? 255 : 0, 0);
    setText(lCt[1], k.name);
    if (dateOf(s.a, utc, &t) && dateOf(s.b, utc, &q)) {
        const char *u = utc ? " UTC" : "";
        if (t.tm_mday == q.tm_mday) snprintf(a, sizeof(a), "%s %d %s, de %02d:%02d à %02d:%02d%s", DAYS[t.tm_wday % 7], t.tm_mday, MONTHS[t.tm_mon % 12], t.tm_hour % 24, t.tm_min % 60, q.tm_hour % 24, q.tm_min % 60, u);
        else snprintf(a, sizeof(a), "%s %d %s %02d:%02d › %s %d %s %02d:%02d%s", DAYS[t.tm_wday % 7], t.tm_mday, MOIS[t.tm_mon % 12], t.tm_hour % 24, t.tm_min % 60, DAYS[q.tm_wday % 7], q.tm_mday, MOIS[q.tm_mon % 12], q.tm_hour % 24, q.tm_min % 60, u);
        setText(lCt[3], a);
    }
    modeText(k.mode, c);
    if (c[0] == 't') c[0] = 'T';
    snprintf(a, sizeof(a), "%s, %s", c, CT_BANDS[k.band]);
    setText(lCt[4], a);
    snprintf(a, sizeof(a), "À envoyer : %s", k.give);
    setText(lCt[5], a);
    for (int i = 0; i < MAXCT; i++) {
        lv_obj_t *r = lv_obj_get_child(mover, i);
        if (i >= cts) { lv_obj_add_flag(r, LV_OBJ_FLAG_HIDDEN); continue; }
        const auto &x = ct[i];
        const Contest &y = CONTESTS[x.i];
        lv_obj_remove_flag(r, LV_OBJ_FLAG_HIDDEN);
        lv_obj_set_style_bg_color(r, C(i == sel ? 0x303840 : CARD), 0);
        a[0] = 0;
        if (x.a <= n) strcpy(a, "en cours");
        else if (dateOf(x.a, utc, &t)) {
            if (x.a - n < 6 * 86400) snprintf(a, sizeof(a), "%.3s. %02d:%02d", DAYS[t.tm_wday % 7], t.tm_hour % 24, t.tm_min % 60);
            else snprintf(a, sizeof(a), "%d %s", t.tm_mday, MOIS[t.tm_mon % 12]);
        }
        setText(lv_obj_get_child(r, 0), a);
        lv_obj_set_style_text_color(lv_obj_get_child(r, 0), C(x.a <= n ? GOOD : SOFT), 0);
        setText(lv_obj_get_child(r, 1), y.name);
        lv_obj_set_style_text_color(lv_obj_get_child(r, 1), y.rank == 1 ? lum() : C(y.rank == 3 ? SOFT : TXT), 0);
        modeText(y.mode, c);
        if (wide(c) > 118) for (char *p = c, *q = c; (*q = *p); p++) if (*p != ',') q++; // trois modes : sans les virgules
        setText(lv_obj_get_child(r, 2), y.mode != CM_ANY ? c : y.band == CB_THF ? "THF" : y.band == CB_UHF ? "UHF" : y.band == CB_SHF ? "SHF" : CT_BANDS[y.band]);
    }
    lv_obj_set_y(lDate, cts * 37 + 6);
}

// ---------------------------------------------------------------- reglages des deux pages
void RadioFace::chips(int y, const char *label, const char *const *t, int code, uint32_t on) // une ligne de choix ; on : bits allumes
{
    text(scr, 14, y, 450, F18, C(SOFT), label);
    for (int i = 0, x = 14; t[i]; i++) {
        const int w = wide(t[i]) + 24;
        key(scr, x, y + 23, w, 38, t[i], code + i, F18, on >> i & 1);
        x += w + 6;
    }
    box(scr, 14, y + 64, 452, 1, RULE, 0);
}
void RadioFace::bIssSet(void)
{
    title("Alerte de passage", issFrom);
    static const char *const W[] = {"Non", "2 min", "5 min", "10 min", "15 min", nullptr}, *const H[] = {"5°", "10°", "20°", "30°", "45°", nullptr}, *const E[] = {"Tous", "Visibles à l'œil nu", nullptr}, *const S[] = {"Avec un son", "Sans son", nullptr}, *const N[] = {"Se taire", "Prévenir aussi", nullptr};
    chips(58, "Prévenir avant un passage", W, A_ISSET, 1 << ex.warn);
    chips(126, "Passages à montrer : hauteur d'au moins", H, A_ISSET + 10, 1 << ex.high);
    chips(194, "Prévenir pour les passages", E, A_ISSET + 20, 1 << ex.eye);
    chips(262, "À l'alerte, la page s'ouvre", S, A_ISSET + 30, 1 << ex.quiet);
    chips(330, "La nuit", N, A_ISSET + 40, 1 << ex.night);
    lv_obj_t *t = text(scr, 14, 402, 0, F18, C(SOFT), "Relais : émettre sur 145,990 MHz (sous-ton 67 Hz), écouter 437,800. Voix : 145,800. Ces radios sont parfois arrêtées : voir ariss.org.");
    lv_label_set_long_mode(t, LV_LABEL_LONG_WRAP);
    lv_obj_set_width(t, 452);
}
void RadioFace::bContestSet(void)
{
    title("Concours à montrer", Contests);
    static const char *const M[] = {"CW", "SSB", "Numérique", nullptr}, *const B[] = {"HF", "50 MHz et plus", nullptr}, *const W[] = {"Oui", "Non", nullptr}, *const U[] = {"Locale", "UTC", nullptr};
    chips(58, "Modes", M, A_CTSET, ex.modes);
    chips(126, "Bandes", B, A_CTSET + 10, ex.bands);
    chips(194, "Rendez-vous de chaque semaine (CWT, MST, OK1WC…)", W, A_CTSET + 20, ex.weekly ? 1 : 2);
    chips(262, "Heure affichée", U, A_CTSET + 30, 1 << ex.utc);
    lv_obj_t *t = text(scr, 14, 338, 0, F18, C(SOFT), "Une centaine de concours, français et internationaux. MeshLink calcule leurs dates d'après la règle fixée par chaque organisateur, sans Internet : elles peuvent changer d'une année à l'autre, vérifiez chez l'organisateur avant de participer.");
    lv_label_set_long_mode(t, LV_LABEL_LONG_WRAP);
    lv_obj_set_width(t, 452);
}
void RadioFace::moreAct(int c)
{
    if (c >= A_TIDE) { tideAct(c); return; }
    const uint32_t n = host->now();
    if (c >= A_CTSET) {
        const int l = (c - A_CTSET) / 10, i = (c - A_CTSET) % 10;
        if (l == 0 && ex.modes != 1 << i) ex.modes ^= 1 << i; // au moins un
        if (l == 1 && ex.bands != 1 << i) ex.bands ^= 1 << i;
        if (l == 2) ex.weekly = !i;
        if (l == 3) ex.utc = i & 1;
        else kept[Contests] = 0; // une autre liste
    } else if (c >= A_CT) {
        c -= A_CT;
        if (view != Contests || c >= cts) return;
        ctPick = ctPick == ct[c].i + 1 ? 0 : ct[c].i + 1; // encore : celui du moment
        ctTexts(true);
        return;
    } else if (c >= A_ISSET) {
        const int l = (c - A_ISSET) / 10, i = (c - A_ISSET) % 10;
        if (l == 0) { ex.warn = i % 5; ex.told = 0; }
        if (l == 1) ex.high = i % 5;
        if (l == 2) ex.eye = i & 1;
        if (l == 1 || l == 2) kept[Iss] = 0; // une autre liste
        if (l == 3) { ex.quiet = i & 1; if (!i) { chirps = 4; chirpAt = lv_tick_get(); } } // le faire entendre
        if (l == 4) ex.night = i & 1;
    } else {
        if (view != Iss) return;
        if (c == A_SKY) issUp = !issUp;
        else {
            int k = -1;
            for (int i = 0, r = 0; i < passes && k < 0; i++) if (pass[i].set > n && passFits(pass[i]) && r++ == c - A_ISS) k = i;
            if (k < 0) return;
            const bool again = issPick == pass[k].rise;
            issPick = again ? 0 : pass[k].rise; // encore : le prochain, et la carte
            issUp = !again;
        }
        issTexts(true);
        return;
    }
    moreSave();
    build();
}
