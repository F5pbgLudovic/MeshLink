// MeshLink - (c) 2026 F5PBG - GPL v3
// Page a glisser : dernieres stations entendues en DMR et en C4FM, et son reglage.
#include "FaceParts.h"

static const int ROW = 40;
void RadioFace::voiceLoad(void)
{
    if (!host->load("voix", &vc, sizeof(vc)) || vc.magic != MAGIC || vc.land >= LANDS_N) vc = {MAGIC, 1, 0, VO_DMR | VO_C4FM, 0};
    if (!(vc.modes &= VO_DMR | VO_C4FM)) vc.modes = VO_DMR | VO_C4FM;
}
void RadioFace::voiceState(int mode, int state)
{
    uint8_t &s = voState[mode == VO_C4FM];
    if (state == 2 && mode == VO_C4FM) voAt = host->now();
    if (s == state) return;
    s = state;
    if (view == Voices) voiceTexts();
}
void RadioFace::heard(const Heard *h, int n) // les plus recentes en haut, une ligne par station et par mode
{
    int above = 0;
    bool changed = false;
    for (int i = 0; i < n; i++) {
        Heard x = h[i];
        if (!(vc.modes & x.mode)) continue;
        int at = 0;
        while (at < voN && (vo[at].mode != x.mode || strcmp(vo[at].call, x.call))) at++;
        if (at < voN && vo[at].t > x.t) continue; // deja entendue depuis
        if (at < voN && vo[at].t == x.t && vo[at].live == x.live) continue;
        if (at < voN && vo[at].t == x.t && !vo[at].live) continue; // un debut arrive apres la fin
        while (x.name[0] && wide(x.name) > 118) { // coupe a la largeur de sa colonne
            size_t l = strlen(x.name) - 1;
            while (l && ((uint8_t)x.name[l] & 0xC0) == 0x80) l--;
            x.name[l] = 0;
        }
        const bool fresh = at == voN;
        if (fresh && voN == MAXVO) { if (x.t <= vo[voN - 1].t) continue; at = voN - 1; } // la plus ancienne sort
        else if (fresh) voN++;
        int to = 0;
        while (to < at && vo[to].t > x.t) to++;
        memmove(vo + to + 1, vo + to, (at - to) * sizeof(Heard));
        vo[to] = x;
        { const int y = kept[Voices] - 1; if (y > 0 && to * ROW <= y && at * ROW >= y) above++; }
        changed = true;
    }
    if (changed && view == Voices) voiceTexts(above);
    else kept[Voices] += above * ROW; // pendant un detour
}
void RadioFace::voiceLoop(uint32_t ms) // chaque seconde
{
    if (view == Voices && !off) voSeen = ms;
    const bool on = vc.show && voSeen && !off && ms - voSeen < 120000 && host->wifiState() == 2; // encore deux minutes apres avoir quitte la page : le defilement y revient
    host->voice(on ? vc.modes : 0, vc.land);
    if (!on) voState[0] = voState[1] = 0;
    const uint32_t n = host->now();
    bool ended = false;
    for (int i = 0; i < voN; i++) if (vo[i].live && (!on || (n && n > vo[i].t + 300))) { vo[i].live = false; ended = true; } // fin jamais recue
    if (view == Voices) { if (ended) voiceTexts(); else if (voWord != host->wifiState() * 4 + (voN > 0)) voiceTexts(); }
}
void RadioFace::voiceTexts(int above)
{
    char a[80], b[90];
    if (!lVo[0]) return;
    const int w = host->wifiState();
    voWord = w * 4 + (voN > 0);
    if (!voN) snprintf(a, sizeof(a), "%s : à l'écoute", LANDS[vc.land].name);
    else snprintf(a, sizeof(a), voN > 1 ? "%s : %d stations entendues" : "%s : une station entendue", LANDS[vc.land].name, voN);
    setText(lVo[0], a);
    b[0] = 0;
    if (w != 2) strcpy(b, !w ? host->app() ? "Internet coupé : Réglages, Radio." : "Wi-Fi coupé : Réglages, menu 5." : "Wi-Fi non connecté.");
    else {
        static const char *const S[4] = {"en attente", "connexion…", "en direct", "sans réponse"};
        struct tm t;
        if (vc.modes & VO_DMR) sprintf(b, "DMR %s", S[voState[0] & 3]);
        if (vc.modes & VO_C4FM) {
            strcat(b, b[0] ? " ; C4FM " : "C4FM ");
            if (voState[1] == 2 && voAt && loc(voAt, &t)) sprintf(b + strlen(b), "lu à %02d:%02d", t.tm_hour % 24, t.tm_min % 60);
            else strcat(b, S[voState[1] == 2 ? 0 : voState[1] & 3]);
        }
    }
    setText(lVo[1], b);
    if (voN) lv_obj_add_flag(lVo[2], LV_OBJ_FLAG_HIDDEN);
    else lv_obj_remove_flag(lVo[2], LV_OBJ_FLAG_HIDDEN);
    if (lv_obj_get_style_height(voList, 0) != voN * ROW) lv_obj_set_height(voList, voN * ROW);
    if (above && kept[Voices] > 1) { // liste deja descendue : la ligne lue ne bouge pas
        lv_obj_update_layout(voList);
        lv_obj_scroll_to_y(lv_obj_get_parent(voList), kept[Voices] - 1 + above * ROW, LV_ANIM_OFF);
    }
    lv_obj_invalidate(voList);
}
void RadioFace::drawVoice(lv_event_t *e) // seules les lignes visibles sont dessinees : pas un objet par ligne
{
    lv_layer_t *l = lv_event_get_layer(e);
    lv_area_t a;
    lv_obj_get_coords((lv_obj_t *)lv_event_get_target(e), &a);
    char s[24];
    struct tm t;
    for (int i = LV_MAX(0, (l->_clip_area.y1 - a.y1) / ROW); i < F->voN && a.y1 + i * ROW <= l->_clip_area.y2; i++) {
        const Heard &h = F->vo[i];
        const int x = a.x1, y = a.y1 + i * ROW;
        if (i) bar(l, x + 12, y, 432, 1, RULE);
        if (loc(h.t, &t)) { sprintf(s, "%02d:%02d", t.tm_hour % 24, t.tm_min % 60); words(l, x + 12, y + 11, 52, F18, h.live ? GOOD : SOFT, s, LV_TEXT_ALIGN_LEFT); }
        const bool slim = wide(h.call, F21) > 112; // indicatif tres long : plus petit, jamais sur deux lignes
        words(l, x + 66, y + (slim ? 11 : 8), slim ? 140 : 114, slim ? F18 : F21, h.live ? GOOD : TXT, h.call, LV_TEXT_ALIGN_LEFT);
        words(l, x + 182, y + 11, 122, F18, h.live ? GOOD : SOFT, h.live ? "en cours" : h.name, LV_TEXT_ALIGN_LEFT); // le nom revient a la fin du passage
        if (h.tg) sprintf(s, h.mode == VO_DMR ? "TG %u" : "DG-ID %u", (unsigned)h.tg);
        else s[0] = 0;
        words(l, x + 304, y + 11, 90, F18, h.live ? GOOD : SOFT, s, LV_TEXT_ALIGN_LEFT);
        words(l, x + 394, y + 11, 50, F18, h.mode == VO_DMR ? RAIN : FAIR, h.mode == VO_DMR ? "DMR" : "C4FM", LV_TEXT_ALIGN_RIGHT);
    }
}
void RadioFace::bVoices(void)
{
    title("DMR, C4FM");
    corner("\uE409", wide(LANDS[vc.land].name) > 102 ? "Roy.-Uni" : LANDS[vc.land].name, true, VoiceSet); // le seul nom trop long pour la touche
    lv_obj_t *d = panel(58, 62);
    lVo[0] = text(d, 18, 4, 428, F25, C(TXT), "");
    lVo[1] = text(d, 18, 35, 428, F18, C(SOFT), "");
    lv_obj_t *p = panel(126, 332 + EXT);
    lVo[2] = text(p, 40, 110, 0, F21, C(SOFT), "Les stations de ce pays apparaissent ici dès qu'elles émettent.", LV_TEXT_ALIGN_CENTER);
    lv_label_set_long_mode(lVo[2], LV_LABEL_LONG_WRAP);
    lv_obj_set_width(lVo[2], 374);
    lv_obj_t *c = box(p, 0, 6, 454, 318 + EXT, DEEP, 0);
    lv_obj_set_style_bg_opa(c, 0, 0);
    lv_obj_add_flag(c, LV_OBJ_FLAG_SCROLLABLE);
    lv_obj_add_flag(c, LV_OBJ_FLAG_CLICKABLE);
    lv_obj_set_scroll_dir(c, LV_DIR_VER);
    lv_obj_set_scrollbar_mode(c, LV_SCROLLBAR_MODE_OFF);
    voList = box(c, 0, 0, 454, voN * ROW, DEEP, 0);
    lv_obj_set_style_bg_opa(voList, 0, 0);
    lv_obj_add_event_cb(voList, drawVoice, LV_EVENT_DRAW_MAIN, nullptr);
    dots(scr, 466 + EXT);
    voiceTexts();
    keep(c);
}
void RadioFace::bVoiceSet(void)
{
    title("Stations DMR et C4FM", Voices);
    text(scr, 14, 58, 450, F18, C(SOFT), "Pays");
    int x = 14, y = 81;
    for (int i = 0; i < LANDS_N; i++) {
        const int w = wide(LANDS[i].name) + 24;
        if (x + w > 468) { x = 14; y += 44; }
        key(scr, x, y, w, 38, LANDS[i].name, A_VOICE + i, F18, vc.land == i);
        x += w + 6;
    }
    y += 50;
    box(scr, 14, y - 6, 452, 1, RULE, 0);
    static const char *const M[] = {"DMR", "C4FM", nullptr};
    chips(y, "Modes", M, A_VOICE + 40, vc.modes);
    lv_obj_t *t = text(scr, 14, y + 72, 0, F18, C(SOFT), "Sources : BrandMeister pour le DMR, réflecteur YSF-France pour le C4FM. Elles ne sont lues que pendant que la page est affichée, et deux minutes après.");
    lv_label_set_long_mode(t, LV_LABEL_LONG_WRAP);
    lv_obj_set_width(t, 452);
}
void RadioFace::voiceAct(int c)
{
    if (c == 50) vc.show = !vc.show; // Reglages 1
    else if (c >= 40) { if (vc.modes != 1 << (c - 40)) vc.modes ^= 1 << (c - 40); } // au moins un
    else if (c < LANDS_N) { if (vc.land == c) return; vc.land = c; }
    if (c < 50) voN = kept[Voices] = 0; // une autre liste commence
    host->save("voix", &vc, sizeof(vc));
    build();
}
