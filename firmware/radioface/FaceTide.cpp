// MeshLink - (c) 2026 F5PBG - GPL v3
// Page Marees : pleines et basses mers, courbe du jour, quinze jours a venir ; choix du lieu. Tout est calcule ici (Tides.h), sans Internet ; il ne sert qu'a trouver une ville.
#include "FaceParts.h"

enum { ME = 0, PHONE = 9, KEPT = 8 };        // lieux : position de l'appareil, puis les lieux gardes, et la position du telephone
enum { S_PORTS, S_WAIT, S_TOWNS, S_CUT };    // page Autre lieu : ports, au fil de la frappe ; demande en route ; villes recues ; pas d'Internet
static const int CURVE = 144, GX = 12, GW = 432;      // courbe du jour : un point toutes les dix minutes ; marge et largeur
static const uint32_t WATER = 0x1c5279, PAST = 0x143249, FADED = 0x3f7596; // l'eau, a venir et passee ; bord de l'eau passee

static bool there(uint32_t t, int port, struct tm *b) { return gmt(t + tdOffset(rf_td_zones[rf_td_ports[port].zone], t) * 60, b); } // date et heure du port
static void metres(float h, char *o) // « 6,25 m »
{
    sprintf(o, "%.2f m", fabsf(h) < .005f ? 0.f : h);
    for (; *o; o++) if (*o == '.') *o = ',';
}
static void bare(char *s) // sans ce qui est entre parentheses : l'Etat, le quartier
{
    char *p = strstr(s, " ("), *q = p ? strchr(p, ')') : nullptr;
    if (q) memmove(p, q + 1, strlen(q));
}
static uint32_t rate(int c) { return c >= 95 ? FAIR : c >= 70 ? TXT : SOFT; } // grande maree, vive-eau, morte-eau

// ---------------------------------------------------------------- lieu
void RadioFace::coastLoad(void)
{
    if (!host->load("marees", &co, sizeof(co)) || co.magic != MAGIC || co.n > KEPT) { memset(&co, 0, sizeof(co)); co.magic = MAGIC; }
    if (co.pick > co.n && !(co.pick == PHONE && host->locate(0))) co.pick = ME;
    for (auto &c : co.at) c.name[sizeof(c.name) - 1] = 0;
    tdPort = -1;
}
void RadioFace::coastSave(void) { host->save("marees", &co, sizeof(co)); }
bool RadioFace::coastAt(int k, int16_t &la, int16_t &lo) const // en 180es de degre ; faux : position inconnue
{
    la = k == ME ? co.la : k == PHONE ? co.pla : co.at[k - 1].la;
    lo = k == ME ? co.lo : k == PHONE ? co.plo : co.at[k - 1].lo;
    return la || lo;
}
void RadioFace::coastOwn(void) // derniere position connue de l'appareil : elle sert aussi loin de lui
{
    Node *me = find(own);
    if (!me || (!me->lat && !me->lon)) return;
    const int16_t la = (int16_t)lround(me->lat * 1.8e-5), lo = (int16_t)lround(me->lon * 1.8e-5);
    if (la == co.la && lo == co.lo) return;
    co.la = la;
    co.lo = lo;
    coastSave();
}
void RadioFace::coastAdd(const char *name, int16_t la, int16_t lo) // en tete de la liste ; le neuvieme en sort
{
    int k = 0;
    while (k < co.n && (co.at[k].la != la || co.at[k].lo != lo)) k++;
    if (k == co.n) {
        if (co.n < KEPT) co.n++;
        memmove(&co.at[1], &co.at[0], (co.n - 1) * sizeof(co.at[0]));
        k = 0;
        co.at[0].la = la;
        co.at[0].lo = lo;
        copy8(co.at[0].name, name, sizeof(co.at[0].name));
    }
    co.pick = k + 1;
    coastSave();
}
void RadioFace::coastText(int port, float km, char *o, size_t n) // « Le Havre, à 12 km » ; le port lui-meme : son pays
{
    if (km < 1) snprintf(o, n, "%s", tdLand(port));
    else snprintf(o, n, "%s, à %d km", tdName(port), (int)lroundf(km));
}
void RadioFace::here(double la, double lo, const char *why) // position du telephone ; why : pourquoi elle manque
{
    const bool news = strcmp(hereWhy, why ? why : "") != 0;
    copy8(hereWhy, why ? why : "", sizeof(hereWhy));
    const int16_t a = (int16_t)lround(la * 180), o = (int16_t)lround(lo * 180);
    const bool same = why || (a == co.pla && o == co.plo);
    if (!same) { co.pla = a; co.plo = o; coastSave(); }
    if ((news || !same) && (view == Tides || view == Shores) && pending < 0) pending = A_VIEW + view;
}

// ---------------------------------------------------------------- calcul
void RadioFace::tideFind(void) // port du lieu, marees de quinze jours, courbe du jour montre ; ne refait que ce qui a change
{
    const uint32_t n = host->now(), tick = lv_tick_get();
    int16_t la, lo;
    coastOwn();
    if (!n || !coastAt(co.pick, la, lo)) { tdPort = -1; tides = tdDay = 0; return; }
    if (tdPort < 0 || la != tdLa || lo != tdLo) {
        tdPort = tdNearest(la / 180., lo / 180., &tdAway);
        tdLa = la;
        tdLo = lo;
        tdFrom[0] = 0;
    }
    const TdPort &q = rf_td_ports[tdPort];
    const TdZone &z = rf_td_zones[q.zone];
    const uint32_t m = tdMidnight(z, n, 0);
    if (m != tdFrom[0]) {
        const uint32_t t0 = m - 25200; // sept heures plus tot : la premiere maree du jour est jugee avec la precedente
        for (int i = 0; i <= TDAYS; i++) tdFrom[i] = tdMidnight(z, n, i);
        const uint32_t span = tdFrom[TDAYS] - t0;
        tdSet.start(tdPort, t0, span);
        tides = tdFind(tdSet, span, tide, MAXTD);
        if (q.flags & 1) tdRef.start(rf_td_brest, t0, span, true);
        for (int i = 0; i < tides; i++) {
            tideCo[i] = q.flags & 1 && tide[i].high ? (uint8_t)tdCoef(tdRef, (float)(tide[i].t - t0) - tdDelay(tdPort)) : 0;
            tide[i].t = (tide[i].t + 30) / 60 * 60;
        }
        tdSmall = 0;
        for (int i = 1; i < tides; i++) tdSmall = LV_MAX(tdSmall, fabsf(tide[i].h - tide[i - 1].h));
        tdDay = 0;
        waveOf = -1;
        char s[60]; // sans le nom du port : il dirait ou se trouve le telephone
        snprintf(s, sizeof(s), "marees : %d ondes, %d en quinze jours, %u ms", tdSet.n, tides, (unsigned)(lv_tick_get() - tick));
        host->note(s);
    }
    if (waveOf == tdDay) return;
    waveOf = tdDay;
    waveLo = 32767;
    waveHi = -32768;
    for (int i = 0; i <= CURVE; i++) {
        wave[i] = (int16_t)lroundf(tdSet.height((float)(tdFrom[tdDay] - tdSet.t0) + (tdFrom[tdDay + 1] - tdFrom[tdDay]) * (i / (float)CURVE)) * 1000);
        waveLo = LV_MIN(waveLo, wave[i]);
        waveHi = LV_MAX(waveHi, wave[i]);
    }
}

// ---------------------------------------------------------------- page Marees
void RadioFace::bTides(void)
{
    tideFind();
    title("Marées");
    lNow = text(scr, 172, 13, 80, F25, C(SOFT), "", LV_TEXT_ALIGN_RIGHT);
    char s[40];
    copy8(s, co.pick && co.pick != PHONE ? co.at[co.pick - 1].name : tdPort >= 0 ? tdName(tdPort) : "Lieu", sizeof(s));
    lv_point_t z;
    lv_text_get_size(&z, s, F18, 0, 0, 156, LV_TEXT_FLAG_NONE);
    if (z.y > 2 * lv_font_get_line_height(F18)) bare(s);
    lv_obj_t *k = key(scr, 262, 6, 206, 44, s, A_VIEW + Shores, F18), *t = lv_obj_get_child(k, 0);
    lv_label_set_long_mode(t, LV_LABEL_LONG_DOT);
    const int w0 = wide(lv_label_get_text(t)) + 2;
    lv_obj_set_size(t, LV_MIN(w0, 156), lv_font_get_line_height(F18) * (w0 > 156 ? 2 : 1)); // un nom long, sur deux lignes
    lv_obj_align(t, LV_ALIGN_LEFT_MID, 44, 0);
    text(k, 9, 8, 30, ICO, lum(), "\uE115");
    lv_obj_t *d = panel(58, 64); // une phrase : la prochaine maree
    lTd[0] = box(d, 0, 12, 5, 38, SOFT, 2);
    lTd[1] = text(d, 18, 5, 428, F25, C(TXT), "");
    lTd[2] = text(d, 18, 36, 428, F18, C(SOFT), "");
    const int H = EXT > 250 ? 300 : 176, y = 130 + H + 5;
    chart = d = panel(130, H);
    dots(scr, 466 + EXT);
    tdMin = 0;
    if (tdPort < 0) {
        t = text(d, 40, H / 2 - 52, 0, F21, C(SOFT), "Ici, les pleines et les basses mers de quinze jours, calculées dans l'appareil pour 2200 ports. Touchez « Lieu » pour en choisir un.", LV_TEXT_ALIGN_CENTER);
        lv_label_set_long_mode(t, LV_LABEL_LONG_WRAP);
        lv_obj_set_width(t, 374);
        tideTexts(true);
        return;
    }
    lTd[3] = text(d, GX, 6, 0, F18, C(TXT), "");
    lTd[4] = text(d, GX, 6, GW, F18, C(SOFT), "", LV_TEXT_ALIGN_RIGHT);
    lv_obj_add_event_cb(d, drawTide, LV_EVENT_DRAW_MAIN, nullptr);
    // Quinze jours, a faire glisser vers le haut ; toucher un jour montre sa courbe
    const bool coef = rf_td_ports[tdPort].flags & 1;
    text(scr, 108, y, 130, F18, C(SOFT), "Pleines mers");
    text(scr, 242, y, 130, F18, C(SOFT), "Basses mers");
    text(scr, 336, y, 120, F18, C(SOFT), coef ? "Coef." : "Au plus", LV_TEXT_ALIGN_RIGHT);
    mover = box(scr, 12, y + 24, 456, 458 + EXT - y - 24, BODY, 0);
    lv_obj_add_flag(mover, (lv_obj_flag_t)(LV_OBJ_FLAG_SCROLLABLE | LV_OBJ_FLAG_CLICKABLE));
    lv_obj_set_scroll_dir(mover, LV_DIR_VER);
    lv_obj_set_scrollbar_mode(mover, LV_SCROLLBAR_MODE_OFF);
    for (int i = 0; i < TDAYS; i++) {
        lv_obj_t *r = box(mover, 0, i * 37, 456, 33, CARD, 9);
        lv_obj_add_flag(r, LV_OBJ_FLAG_CLICKABLE);
        lv_obj_set_style_bg_color(r, C(0x303840), LV_STATE_PRESSED);
        lv_obj_add_event_cb(r, onClick, LV_EVENT_CLICKED, (void *)(intptr_t)(A_TIDE + i));
        text(r, 12, 6, 80, F18, i ? C(SOFT) : lum(), "");
        for (int j = 0; j < 4; j++) text(r, 96 + j * 62 + (j > 1 ? 10 : 0), 4, 60, F21, C(j < 2 ? TXT : SOFT), "");
        text(r, 356, 6, 90, F18, C(SOFT), "", LV_TEXT_ALIGN_RIGHT);
    }
    lv_obj_t *w = lDate = text(mover, 2, TDAYS * 37 + 6, 0, F18, C(SOFT), rf_td_ports[tdPort].flags & 2 ? "Hauteurs au-dessus des plus basses mers, estimées pour ce port. Le vent et la pression changent l'heure et la hauteur : ne pas s'en servir pour naviguer." : "Hauteurs au-dessus du zéro des cartes marines. Le vent et la pression changent l'heure et la hauteur : ne pas s'en servir pour naviguer.", LV_TEXT_ALIGN_CENTER);
    lv_label_set_long_mode(w, LV_LABEL_LONG_WRAP);
    lv_obj_set_width(w, 452);
    tideTexts(true);
    keep(mover);
}
void RadioFace::tideTexts(bool all) // chaque minute, ou au choix d'un jour : seuls les textes et la courbe changent
{
    const uint32_t n = host->now();
    if (!all && tdMin == n / 60) return;
    tdMin = n / 60;
    const int was = tdPort;
    const uint32_t day = tdFrom[0];
    tideFind();
    if (tdPort != was && !all && pending < 0) { pending = A_VIEW + Tides; return; } // position enfin connue, ou changee
    char a[60], b[120], u[24], v[24];
    struct tm t, q;
    if (tdPort < 0) {
        const bool tel = co.pick == PHONE && n;
        setText(lTd[1], !n ? "Heure en attente" : tel ? hereWhy[0] ? "Position du téléphone inconnue" : "Position du téléphone en attente" : "Position inconnue");
        setText(lTd[2], !n ? "Les marées s'afficheront dès qu'elle sera connue." : tel && hereWhy[0] ? hereWhy : tel ? "Elle arrive dans quelques secondes." : "Choisissez un port avec la touche « Lieu ».");
        return;
    }
    if (tdFrom[0] != day) all = true; // un nouveau jour
    // La prochaine maree, ou celle qui vient d'avoir lieu
    int i = 0;
    while (i < tides && tide[i].t + 180 <= n) i++;
    if (i < tides) {
        const bool now = tide[i].t < n + 60, up = tide[i].high;
        const uint32_t s = now ? 0 : tide[i].t - n;
        if (now) snprintf(a, sizeof(a), "%s mer en ce moment", up ? "Pleine" : "Basse");
        else if (s >= 3600) snprintf(a, sizeof(a), "%s mer dans %d h %02d min", up ? "Pleine" : "Basse", (int)(s / 3600), (int)(s % 3600 / 60));
        else snprintf(a, sizeof(a), "%s mer dans %d min", up ? "Pleine" : "Basse", (int)(s / 60));
        metres(tide[i].h, u);
        metres(tdSet.height((float)(n - tdSet.t0)), v);
        b[0] = 0;
        if (there(tide[i].t, tdPort, &t) && there(n, tdPort, &q))
            for (int k = 0; k < 3; k++) { // une ligne : en plus court si besoin
                char c[24] = "";
                if (tideCo[i]) snprintf(c, sizeof(c), k ? ", coef. %d" : ", coefficient %d", tideCo[i]);
                snprintf(b, sizeof(b), k > 1 ? "%s%02d:%02d, %s%s." : "%s%02d:%02d, %s%s. En ce moment %s.", t.tm_mday != q.tm_mday ? "Demain à " : "À ", t.tm_hour % 24, t.tm_min % 60, u, c, v);
                if (wide(b) <= 426) break;
            }
        setText(lTd[1], a);
        setText(lTd[2], b);
        const uint32_t col = up ? RAIN : 0x6f8fa3; // l'eau monte, ou descend
        if (!lv_color_eq(lv_obj_get_style_bg_color(lTd[0], 0), C(col))) lv_obj_set_style_bg_color(lTd[0], C(col), 0);
    }
    if (all || (!tdDay && tdMin % 3 == 0)) lv_obj_invalidate(chart); // un point toutes les trois minutes
    if (!all) return;
    // Le jour dessine, et le port
    const uint32_t noon = tdFrom[tdDay] + 43200;
    u[0] = 0;
    if (there(noon, tdPort, &t)) snprintf(u, sizeof(u), "%s %d", DAYS[t.tm_wday % 7], t.tm_mday);
    const bool port = co.pick && tdAway < 1, away = there(n, tdPort, &t) && loc(n, &q) && (t.tm_hour != q.tm_hour || t.tm_min != q.tm_min);
    if (port && !away && !strcmp(tdLand(tdPort), "France")) a[0] = 0;
    else coastText(tdPort, port ? 0 : LV_MAX(1, tdAway), a, sizeof(a));
    snprintf(b, sizeof(b), "%s%s%s", a, a[0] && away ? ", " : "", away ? "heure locale" : tdSmall < .5f ? a[0] ? ", marée faible" : "marée faible" : "");
    if (co.pick == PHONE && hereWhy[0]) strcpy(b, "dernière position connue");
    if (wide(b) > GW - 14 - wide(u)) bare(b);
    there(noon, tdPort, &t);
    snprintf(a, sizeof(a), "%s %s", u, MONTHS[t.tm_mon % 12]);
    setText(lTd[3], wide(a) + wide(b) > GW - 14 ? u : a);
    setText(lTd[4], b);
    for (int d = 0; d < TDAYS; d++) {
        lv_obj_t *r = lv_obj_get_child(mover, d);
        lv_obj_set_style_bg_color(r, C(d == tdDay ? 0x303840 : CARD), 0);
        a[0] = 0;
        if (there(tdFrom[d] + 43200, tdPort, &t)) snprintf(a, sizeof(a), "%.3s. %d", DAYS[t.tm_wday % 7], t.tm_mday);
        setText(lv_obj_get_child(r, 0), a);
        int h = 0, l = 0, top = 0;
        float most = -99;
        b[0] = 0;
        for (int k = 0; k < tides; k++) {
            if (tide[k].t < tdFrom[d] || tide[k].t >= tdFrom[d + 1]) continue;
            int &c = tide[k].high ? h : l;
            if (tide[k].high && tide[k].h > most) most = tide[k].h;
            if (c > 1 || !there(tide[k].t, tdPort, &t)) continue;
            sprintf(a, "%02d:%02d", t.tm_hour % 24, t.tm_min % 60);
            setText(lv_obj_get_child(r, 1 + c++ + (tide[k].high ? 0 : 2)), a);
            if (!tideCo[k]) continue;
            sprintf(a, b[0] ? "   %d" : "%d", tideCo[k]);
            strcat(b, a);
            top = LV_MAX(top, tideCo[k]);
        }
        for (; h < 2; h++) setText(lv_obj_get_child(r, 1 + h), "");
        for (; l < 2; l++) setText(lv_obj_get_child(r, 3 + l), "");
        if (!top && most > -99) metres(most, b);
        lv_obj_t *o = lv_obj_get_child(r, 5);
        setText(o, b);
        lv_obj_set_style_text_color(o, C(rate(top)), 0);
    }
}
void RadioFace::drawTide(lv_event_t *e) // la hauteur de l'eau pendant un jour du port ; heures et hauteurs ecrites sur la courbe
{
    lv_layer_t *l = lv_event_get_layer(e);
    lv_area_t a;
    lv_obj_get_coords((lv_obj_t *)lv_event_get_target(e), &a);
    if (F->tdPort < 0 || F->waveOf != F->tdDay) return;
    const uint32_t from = F->tdFrom[F->tdDay], to = F->tdFrom[F->tdDay + 1], n = F->host->now();
    const int x0 = a.x1 + GX, base = a.y2 - 24, top = a.y1 + 57, low = base - 25; // l'eau descend jusqu'a base ; la courbe, entre top et low
    const float span = LV_MAX(F->waveHi - F->waveLo, 100), mid = (F->waveHi + F->waveLo) / 2.f, k = (low - top) / span;
    auto X = [&](uint32_t t) { return x0 + (float)(t - from) * GW / (to - from); };
    auto Y = [&](float h) { return (low + top) / 2.f - (h - mid) * k; };
    auto at = [&](float x) { // hauteur a x points du bord
        const float p = x * CURVE / GW;
        const int i = p < 0 ? 0 : p >= CURVE ? CURVE - 1 : (int)p;
        return F->wave[i] + (F->wave[i + 1] - F->wave[i]) * (p - i);
    };
    const float now = n <= from ? 0 : n >= to ? GW : X(n) - x0;
    for (int x = 0; x < GW; x += 2) { const float y = Y(at(x + 1)); bar(l, x0 + x, y, 2, base - y, x < now ? PAST : WATER); }
    for (uint32_t t = from; t <= to; t += 900) { // l'heure du port, de six heures en six heures ; un changement d'heure s'y voit
        struct tm b;
        if (!there(t, F->tdPort, &b) || b.tm_min || b.tm_hour % 6) continue;
        const float x = X(t);
        char s[8];
        sprintf(s, "%d h", t == to ? 24 : b.tm_hour % 24);
        const int w = wide(s);
        if (t != from && t != to) bar(l, x, Y(at(x - x0)), 1, base - Y(at(x - x0)), 0x5b87a5, 0, 110);
        words(l, (int)(t == from ? x0 : t == to ? x0 + GW - w : x - w / 2.f), base + 3, w + 2, F18, SOFT, s, LV_TEXT_ALIGN_LEFT);
    }
    for (int x = 0; x < GW; x += 6) line(l, x0 + x, Y(at(x)), x0 + x + 6, Y(at(x + 6)), 3, x + 3 < now ? FADED : RAIN);
    if (n > from && n < to) { // maintenant
        const float x = x0 + now, y = Y(at(now));
        bar(l, x - 8, y - 8, 16, 16, DEEP, LV_RADIUS_CIRCLE);
        bar(l, x - 5, y - 5, 10, 10, 0xffffff, LV_RADIUS_CIRCLE);
    }
    for (int i = 0; i < F->tides; i++) {
        const Tide &q = F->tide[i];
        struct tm b;
        if (q.t < from || q.t >= to || !there(q.t, F->tdPort, &b)) continue;
        char s[8], u[16], c[8] = "";
        sprintf(s, "%02d:%02d", b.tm_hour % 24, b.tm_min % 60);
        metres(q.h, u);
        if (F->tideCo[i]) sprintf(c, "%d", F->tideCo[i]);
        const int p = wide(s), r = wide(u), z = c[0] ? wide(c) + 9 : 0, w = p + 7 + r + z;
        int x = (int)(X(q.t) - w / 2.f);
        x = x < x0 + 4 ? x0 + 4 : x + w > x0 + GW - 4 ? x0 + GW - 4 - w : x;
        const int y = (int)Y(q.h * 1000) + (q.high ? -26 : 5);
        words(l, x, y, p + 2, F18, TXT, s, LV_TEXT_ALIGN_LEFT);
        words(l, x + p + 7, y, r + 2, F18, q.high ? RAIN : 0xb9d3e4, u, LV_TEXT_ALIGN_LEFT);
        if (z) words(l, x + p + r + 16, y, z, F18, rate(F->tideCo[i]), c, LV_TEXT_ALIGN_LEFT);
    }
}

// ---------------------------------------------------------------- page Lieu
void RadioFace::bShores(void)
{
    title("Lieu des marées", Tides);
    coastOwn();
    mover = box(scr, 12, 58, 456, 336 + EXT, BODY, 0);
    lv_obj_add_flag(mover, (lv_obj_flag_t)(LV_OBJ_FLAG_SCROLLABLE | LV_OBJ_FLAG_CLICKABLE));
    lv_obj_set_scroll_dir(mover, LV_DIR_VER);
    lv_obj_set_scrollbar_mode(mover, LV_SCROLLBAR_MODE_OFF);
    int r = 0;
    for (int i = -1; i <= co.n; i++) {
        const int k = i < 0 ? ME : !i ? PHONE : i;
        if (k == PHONE && !host->locate(0)) continue;
        const bool kept = i > 0, on = co.pick == k;
        int16_t la, lo;
        char s[90] = "", u[60];
        if (k == PHONE && on && hereWhy[0]) copy8(s, hereWhy, sizeof(s));
        else if (coastAt(k, la, lo)) {
            float km;
            const int p = tdNearest(la / 180., lo / 180., &km);
            coastText(p, kept ? km : LV_MAX(1, km), u, sizeof(u));
            if (kept && km < 1) snprintf(s, sizeof(s), "%s", u);
            else if (k == ME) { char q[8]; locatorOf(la / 180., lo / 180., q); snprintf(s, sizeof(s), "%s. Port : %s", q, u); }
            else snprintf(s, sizeof(s), "Port : %s", u);
        } else if (k == PHONE) strcpy(s, on ? "En attente" : "Toucher pour l'utiliser");
        else strcpy(s, host->app() ? "Inconnue : appareil non relié, ou sans position" : "Inconnue : Réglages, menu 5");
        lv_obj_t *o = box(mover, 0, r++ * 59, 456, 53, on ? 0x303840 : CARD, 12);
        lv_obj_add_flag(o, LV_OBJ_FLAG_CLICKABLE);
        lv_obj_set_style_bg_color(o, C(0x36414a), LV_STATE_PRESSED);
        lv_obj_add_event_cb(o, onClick, LV_EVENT_CLICKED, (void *)(intptr_t)(A_SPOT + k));
        if (on) lv_obj_set_style_bg_color(box(o, 0, 10, 5, 33, 0, 2), lum(), 0);
        text(o, 18, 4, kept ? 376 : 428, F21, C(TXT), k == ME ? host->app() ? "Position de l'appareil" : "Position de l'écran" : k == PHONE ? "Position du téléphone" : co.at[k - 1].name);
        text(o, 18, 29, kept ? 376 : 428, F18, C(SOFT), s);
        if (!kept) continue;
        lv_obj_t *x = key(o, 402, 4, 50, 45, "\uE1B2", A_DROP + k, ICO); // retirer
        lv_obj_set_style_text_color(lv_obj_get_child(x, 0), C(SOFT), 0);
        lv_obj_set_style_bg_opa(x, 0, 0);
        lv_obj_set_style_bg_opa(x, 255, LV_STATE_PRESSED);
    }
    lv_obj_t *t = text(mover, 4, r * 59 + 4, 0, F18, C(SOFT), "Marées calculées d'après les relevés de chaque port, base Slackwater (TICON-4, NOAA, JMA, JHOD, LINZ, Kartverket, DMI). Dans un golfe ou un estuaire, l'eau arrive plus tard qu'au port le plus proche.", LV_TEXT_ALIGN_LEFT);
    lv_label_set_long_mode(t, LV_LABEL_LONG_WRAP);
    lv_obj_set_width(t, 446);
    keep(mover);
    key(scr, 12, 402 + EXT, 456, 62, "Autre lieu", A_VIEW + Search, F25, true);
}

// ---------------------------------------------------------------- page Autre lieu
static const char *const KBT[] = {"a", "z", "e", "r", "t", "y", "u", "i", "o", "p", "\n", "q", "s", "d", "f", "g", "h", "j", "k", "l", "m", "\n",
                                  "w", "x", "c", "v", "b", "n", "'", "-", "effacer", "\n", " ", "chercher", ""};
void RadioFace::bSearch(void)
{
    title("Autre lieu", Shores);
    lv_obj_t *d = box(scr, 12, 58, 456, 46, DEEP, 12);
    lv_obj_set_style_border_width(d, 1, 0);
    lv_obj_set_style_border_color(d, C(RULE), 0);
    lBuf = text(d, 14, 9, 428, F21, lum(), "");
    const int rows = EXT > 250 ? 10 : 4;
    mover = box(scr, 12, 112, 456, rows * 39, BODY, 0);
    for (int i = 0; i < rows; i++) {
        lv_obj_t *r = box(mover, 0, i * 39, 456, 35, CARD, 9);
        lv_obj_add_flag(r, (lv_obj_flag_t)(LV_OBJ_FLAG_CLICKABLE | LV_OBJ_FLAG_HIDDEN));
        lv_obj_set_style_bg_color(r, C(0x303840), LV_STATE_PRESSED);
        lv_obj_add_event_cb(r, onClick, LV_EVENT_CLICKED, (void *)(intptr_t)(A_TOWN + i));
        text(r, 12, 5, 100, F21, C(TXT), "");
        text(r, 246, 7, 100, F18, C(SOFT), "", LV_TEXT_ALIGN_RIGHT);
    }
    lDate = text(mover, 14, 14, 0, F21, C(SOFT), "", LV_TEXT_ALIGN_CENTER);
    lv_label_set_long_mode(lDate, LV_LABEL_LONG_WRAP);
    lv_obj_set_width(lDate, 428);
    kb = lv_buttonmatrix_create(scr);
    lv_obj_remove_style_all(kb);
    lv_obj_set_pos(kb, 8, 276 + EXT);
    lv_obj_set_size(kb, 464, 198);
    lv_obj_set_style_pad_gap(kb, 5, 0);
    lv_obj_set_style_text_font(kb, F25, LV_PART_ITEMS);
    lv_obj_set_style_text_color(kb, C(TXT), LV_PART_ITEMS);
    lv_obj_set_style_bg_color(kb, C(KEY), LV_PART_ITEMS);
    lv_obj_set_style_bg_opa(kb, LV_OPA_COVER, LV_PART_ITEMS);
    lv_obj_set_style_radius(kb, 8, LV_PART_ITEMS);
    lv_obj_set_style_bg_color(kb, C(0x46535d), (lv_style_selector_t)(LV_PART_ITEMS | LV_STATE_PRESSED));
    lv_obj_set_style_bg_color(kb, lum(), (lv_style_selector_t)(LV_PART_ITEMS | LV_STATE_CHECKED));
    lv_obj_set_style_text_color(kb, C(0x171412), (lv_style_selector_t)(LV_PART_ITEMS | LV_STATE_CHECKED));
    lv_buttonmatrix_set_map(kb, (const char **)KBT);
    for (int i = 0; i < 31; i++) lv_buttonmatrix_set_button_width(kb, i, i < 28 ? 2 : i == 28 ? 5 : i == 29 ? 7 : 6);
    lv_buttonmatrix_set_button_ctrl(kb, 30, LV_BUTTONMATRIX_CTRL_CHECKED);
    lv_obj_add_event_cb(kb, [](lv_event_t *e) {
        lv_obj_t *o = (lv_obj_t *)lv_event_get_target(e);
        const uint32_t i = lv_buttonmatrix_get_selected_button(o);
        if (i == LV_BUTTONMATRIX_BUTTON_NONE) return;
        if (i == 30) F->searchGo();
        else F->searchKey(i == 28 ? "\b" : lv_buttonmatrix_get_button_text(o, i));
    }, LV_EVENT_VALUE_CHANGED, nullptr);
    searchTexts();
}
void RadioFace::searchKey(const char *s) // une lettre, ou « \b » : effacer
{
    size_t l = strlen(ask);
    if (*s == '\b') {
        while (l && ((uint8_t)ask[l - 1] & 0xC0) == 0x80) l--;
        ask[l ? l - 1 : 0] = 0;
    } else if (l + strlen(s) < sizeof(ask) && (l || *s != ' ')) strcat(ask, s);
    townMode = S_PORTS;
    searchTexts();
}
void RadioFace::searchGo(void) // une ville, par Internet
{
    if (strlen(ask) < 2) return;
    townMode = host->wifiState() == 2 && host->fetchTown(ask) ? S_WAIT : S_CUT;
    askAt = lv_tick_get();
    char s[60];
    snprintf(s, sizeof(s), "ville demandee par Internet%s", townMode == S_CUT ? " : liaison coupee" : "");
    host->note(s);
    searchTexts();
}
void RadioFace::searchPick(int i)
{
    if (townMode == S_PORTS && i < founds) coastAdd(tdName(found[i]), rf_td_ports[found[i]].la, rf_td_ports[found[i]].lo);
    else if (townMode == S_TOWNS && i < townN) coastAdd(town[i].name, town[i].la, town[i].lo);
    else return;
    tdDay = kept[Tides] = 0;
    show(Tides);
}
void RadioFace::towns(const char *asked, const Town *t, int n) // reponse a fetchTown ; n < 0 : pas de reponse
{
    if (view != Search || !(townMode == S_WAIT || (townMode == S_TOWNS && townN < 0)) || strcmp(asked, ask)) return; // l'utilisateur a repris la frappe ; une reponse tardive au meme nom reste utile
    townN = n > 6 ? 6 : n;
    if (n > 0) memcpy(town, t, townN * sizeof(Town));
    townMode = S_TOWNS;
    searchTexts();
}
void RadioFace::searchTexts(void)
{
    const int rows = (int)lv_obj_get_child_count(mover) - 1;
    int16_t la = 0, lo = 0;
    const bool near = coastAt(ME, la, lo) || coastAt(co.pick, la, lo);
    if (townMode == S_PORTS) {
        if (!near) { la = 8640; lo = -540; } // sans position : au large de la Bretagne
        founds = tdSearch(ask, la / 180., lo / 180., found, rows);
    }
    const int n = townMode == S_PORTS ? founds : townMode == S_TOWNS ? townN : 0;
    char s[80];
    for (int i = 0; i < rows; i++) {
        lv_obj_t *r = lv_obj_get_child(mover, i), *p = lv_obj_get_child(r, 0), *q = lv_obj_get_child(r, 1);
        if (i >= n) { lv_obj_add_flag(r, LV_OBJ_FLAG_HIDDEN); continue; }
        const char *name = townMode == S_PORTS ? tdName(found[i]) : town[i].name;
        if (townMode == S_PORTS) snprintf(s, sizeof(s), near ? "%s, %d km" : "%s", tdLand(found[i]), (int)lroundf(tdKm(la / 180., lo / 180., found[i])));
        else snprintf(s, sizeof(s), "%s", town[i].where);
        const int w = LV_MIN(wide(name, F21) + 4, 280);
        lv_obj_set_width(p, w);
        lv_obj_set_x(q, 12 + w + 10);
        lv_obj_set_width(q, 456 - 12 - w - 10 - 12);
        setText(p, name);
        setText(q, s);
        lv_obj_remove_flag(r, LV_OBJ_FLAG_HIDDEN);
    }
    setText(lDate, townMode == S_WAIT ? "Recherche par Internet…" : townMode == S_CUT ? host->app() ? "Internet coupé : Réglages, Radio." : host->wifiState() ? "Wi-Fi non connecté." : "Wi-Fi coupé : Réglages, menu 5."
        : townMode == S_TOWNS ? townN < 0 ? "Le serveur ne répond pas." : townN ? "" : "Aucune ville de ce nom." : founds ? "" : "Aucun port de ce nom. Touchez « chercher » : la ville sera trouvée par Internet, puis son port le plus proche.");
    setText(lBuf, ask[0] ? ask : "Nom d'un port ou d'une ville");
    lv_obj_set_style_text_opa(lBuf, ask[0] ? LV_OPA_COVER : LV_OPA_50, 0);
}
void RadioFace::tideAct(int c)
{
    if (c >= A_TOWN) { if (view == Search) searchPick(c - A_TOWN); return; }
    if (c >= A_DROP) { // retirer un lieu garde
        c -= A_DROP;
        if (view != Shores || c < 1 || c > co.n) return;
        memmove(&co.at[c - 1], &co.at[c], (co.n - c) * sizeof(co.at[0]));
        co.n--;
        co.pick = co.pick == PHONE || co.pick < c ? co.pick : co.pick == c ? ME : co.pick - 1;
        coastSave();
        build();
        return;
    }
    if (c >= A_SPOT) {
        c -= A_SPOT;
        if (view != Shores || (c > co.n && c != PHONE)) return;
        co.pick = c;
        coastSave();
        if (c == PHONE) { hereWhy[0] = 0; host->locate(2); }
        tdDay = kept[Tides] = 0;
        show(Tides);
        return;
    }
    c -= A_TIDE;
    if (view != Tides || tdPort < 0 || c >= TDAYS) return;
    tdDay = tdDay == c ? 0 : c; // encore : aujourd'hui
    tideTexts(true);
}
