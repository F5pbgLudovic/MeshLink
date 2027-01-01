// MeshLink - (c) 2026 F5PBG - GPL v3
// Page Ecrire : clavier, lettres accentuees, smileys et mots proposes.
#include "FaceParts.h"
#include "Smile.h"
LV_FONT_DECLARE(rf_font_18) LV_FONT_DECLARE(rf_font_21) LV_FONT_DECLARE(rf_font_25)
extern "C" const char rf_words[]; // mots, du plus courant au plus rare, separes par une espace ; _ : une espace dans le mot

// ---------------------------------------------------------------- touches
#define FACE "\U0001F642" // le smiley qui ouvre leurs pages
#define DEL "\u232B"
#define FN FACE, " ", DEL, "envoyer", ""
enum { K_LEFT, K_MID, K_FACE, K_SPACE, K_DEL, K_SEND }; // les six touches du bas ; pages de smileys : lettres, precedente, suivante, puis pareil
enum { KB_LOW, KB_UP, KB_SIGN, KB_FACES, KB_PAGES = KB_FACES + 4 };
static const char *const KB0[] = {"1", "2", "3", "4", "5", "6", "7", "8", "9", "0", "\n", "a", "z", "e", "r", "t", "y", "u", "i", "o", "p", "\n",
                                  "q", "s", "d", "f", "g", "h", "j", "k", "l", "m", "\n", "w", "x", "c", "v", "b", "n", ",", ".", "?", "'", "\n", "ABC", "éèà", FN};
static const char *const KB1[] = {"1", "2", "3", "4", "5", "6", "7", "8", "9", "0", "\n", "A", "Z", "E", "R", "T", "Y", "U", "I", "O", "P", "\n",
                                  "Q", "S", "D", "F", "G", "H", "J", "K", "L", "M", "\n", "W", "X", "C", "V", "B", "N", ";", ":", "!", "-", "\n", "abc", "éèà", FN};
static const char *const KB2[] = {"é", "è", "ê", "ë", "à", "â", "ç", "ù", "û", "ô", "\n", "î", "ï", "œ", "É", "È", "À", "Ç", "°", "€", "%", "\n",
                                  "+", "-", "*", "/", "=", "(", ")", "@", "#", "&", "\n", "\"", ":", ";", "!", "_", "<", ">", ",", ".", "?", "\n", "abc", "ABC", FN};
#define FACES "\n", "abc", "‹", "›", " ", DEL, "envoyer", ""
static const char *const KB3[] = {"😀", "😁", "😂", "🤣", "😅", "😆", "😉", "😊", "\n", "😋", "😎", "😍", "😘", "🙂", "🤗", "🤔", "😐", "\n",
                                  "🙄", "😏", "😮", "😴", "😜", "😛", "😕", "🙁", "\n", "😢", "😭", "😠", "😡", "😱", "🤒", "😇", "🤞", FACES};
static const char *const KB4[] = {"👍", "👎", "👌", "✌️", "👋", "👏", "🙏", "🤝", "\n", "💪", "👆", "👇", "👈", "👉", "✋", "👀", "💯", "\n",
                                  "❤️", "💙", "💚", "💛", "💜", "💔", "💕", "✨", "\n", "🎉", "🎂", "🎁", "🎄", "🥂", "🍻", "☕", "🍕", FACES};
static const char *const KB5[] = {"☀️", "⛅", "☁️", "🌧️", "⛈️", "⚡", "❄️", "🌈", "\n", "🌙", "⭐", "🌊", "💨", "🌡️", "🔥", "💧", "🌍", "\n",
                                  "🚗", "🚚", "🚲", "✈️", "🚢", "⛵", "🚀", "🚁", "\n", "🏠", "⛺", "🏖️", "⛰️", "🌳", "🌸", "🐶", "🐱", FACES};
static const char *const KB6[] = {"📡", "📻", "🛰️", "🎙️", "📞", "📱", "💻", "🔋", "\n", "🔌", "💡", "🔧", "🔨", "🔦", "🗺️", "📍", "📷", "\n",
                                  "✅", "❌", "⚠️", "❓", "❗", "🆗", "🆘", "🚨", "\n", "⏰", "📅", "✉️", "🔊", "🎵", "🏆", "🚒", "🇫🇷", FACES};
static const char *const *const KBS[KB_PAGES] = {KB0, KB1, KB2, KB3, KB4, KB5, KB6};
static const char *const ALT[] = {"aàâæä", "eéèêë", "iîï", "oôœö", "uùûü", "cç", "nñ", "yÿ", "AÀÂÆÄ", "EÉÈÊË", "IÎÏ", "OÔŒÖ", "UÙÛÜ", "CÇ", "NÑ", "YŸ"}; // lettre, puis ses accents : en gardant le doigt
static const char *const *altOf(const char *s)
{
    for (auto &a : ALT) if (s[0] == a[0] && !s[1]) return &a;
    return nullptr;
}
static int keys(int page) { return page < KB_FACES ? 40 : 32; } // avant les touches du bas
static void kbSet(lv_obj_t *k, int p)
{
    static const uint8_t W[2][6] = {{3, 3, 3, 4, 3, 5}, {4, 3, 3, 3, 3, 5}};
    const int n = keys(p);
    lv_buttonmatrix_set_map(k, (const char **)KBS[p]);
    lv_buttonmatrix_set_button_ctrl_all(k, LV_BUTTONMATRIX_CTRL_NO_REPEAT);
    for (int i = 0; i < 6; i++) lv_buttonmatrix_set_button_width(k, n + i, W[p >= KB_FACES][i]);
    lv_buttonmatrix_clear_button_ctrl(k, n + K_DEL, LV_BUTTONMATRIX_CTRL_NO_REPEAT);
    lv_buttonmatrix_set_button_ctrl(k, n + K_SEND, LV_BUTTONMATRIX_CTRL_CHECKED);
    lv_obj_set_style_text_font(k, p < KB_FACES ? F25 : &rf_smile_key, LV_PART_ITEMS);
}
static size_t last(const char *s, size_t l) // debut du dernier caractere
{
    if (l) l--;
    while (l && ((uint8_t)s[l] & 0xC0) == 0x80) l--;
    return l;
}
void RadioFace::erase(void)
{
    size_t l = strlen(buf);
    const char *s;
    do { l = last(buf, l); s = buf + l; } while (l && (!strcmp(s, "\uFE0F") || !strcmp(s, "\u200D"))); // la fin invisible d'un smiley part avec lui
    if (!strcmp(s, "🇷") && l >= 4 && !strncmp(buf + l - 4, "🇫", 4)) l -= 4; // les deux lettres du drapeau
    buf[l] = 0;
}
void RadioFace::put(const char *s)
{
    size_t l = strlen(buf);
    if (sugGap && l && (*s == ',' || *s == '.' || *s == ')') && buf[l - 1] == ' ') buf[--l] = 0; // l'espace mise apres un mot propose
    sugGap = false;
    if (l + strlen(s) < sizeof(buf) - 1) strcat(buf, s);
}
void RadioFace::written(void) // le texte vient de changer
{
    if (view != Write || !lBuf) return;
    lv_label_set_text(lBuf, buf[0] ? buf : toDirect ? "Votre message privé" : "Votre message");
    lv_obj_set_style_text_opa(lBuf, buf[0] ? LV_OPA_COVER : LV_OPA_50, 0);
    lv_obj_scroll_to_y(lv_obj_get_parent(lBuf), LV_COORD_MAX, LV_ANIM_OFF);
    suggest();
}
void RadioFace::onKey(lv_event_t *e)
{
    lv_obj_t *o = (lv_obj_t *)lv_event_get_target(e);
    const uint32_t i = lv_buttonmatrix_get_selected_button(o);
    if (i == LV_BUTTONMATRIX_BUTTON_NONE) return;
    uint8_t &p = F->kbPage;
    const int f = (int)i - keys(p);
    if (lv_event_get_code(e) == LV_EVENT_LONG_PRESSED) { // les accents de cette lettre
        const char *s = lv_buttonmatrix_get_button_text(o, i);
        if (f < 0 && p <= KB_UP && altOf(s)) F->accents(*altOf(s), i);
        return;
    }
    if (f == K_SEND) { if (F->buf[0]) F->pending = A_SURE; return; }
    if (f == K_LEFT || f == K_MID || f == K_FACE) {
        if (p < KB_FACES) p = f == K_FACE ? (int)KB_FACES : f == K_LEFT ? p == KB_LOW ? KB_UP : KB_LOW : p == KB_SIGN ? KB_UP : KB_SIGN;
        else p = f == K_LEFT ? (int)KB_LOW : KB_FACES + (p - KB_FACES + (f == K_MID ? KB_PAGES - KB_FACES - 1 : 1)) % (KB_PAGES - KB_FACES);
        kbSet(o, p);
        return;
    }
    if (f == K_DEL) { F->sugGap = false; F->erase(); }
    else F->put(lv_buttonmatrix_get_button_text(o, i));
    F->written();
}
void RadioFace::kbDraw(lv_event_t *e) // rappel discret : cette lettre a des accents
{
    if (F->kbPage > KB_UP) return;
    lv_area_t a;
    lv_obj_get_coords((lv_obj_t *)lv_event_get_target(e), &a);
    static const struct { uint8_t row, col; const char *s[2]; } H[6] = {{1, 0, {"à", "À"}}, {1, 2, {"é", "É"}}, {1, 6, {"ù", "Ù"}}, {1, 7, {"î", "Î"}}, {1, 8, {"ô", "Ô"}}, {3, 2, {"ç", "Ç"}}};
    for (auto &h : H) words(lv_event_get_layer(e), a.x1 + (int)((h.col + 1) * 46.9f) - 18, a.y1 + (int)(h.row * 60.6f) + 1, 12, F18, SOFT, h.s[F->kbPage]);
}

// ---------------------------------------------------------------- accents, au-dessus de la lettre
void RadioFace::accents(const char *s, int i)
{
    lv_obj_t *back = altBox = box(scr, 0, 0, 480, 480 + EXT, BODY, 0); // toucher ailleurs referme
    lv_obj_set_style_bg_opa(back, 110, 0);
    lv_obj_add_flag(back, LV_OBJ_FLAG_CLICKABLE);
    lv_obj_add_event_cb(back, onClick, LV_EVENT_CLICKED, (void *)(intptr_t)(A_ALT + 9));
    int n = 0;
    for (const char *p = altText = s; *p; p++) n += (*p & 0xC0) != 0x80;
    const int w = n * 68 + 8, col = i % 10, row = i / 10;
    int x = 8 + col * 47 + 21 - w / 2;
    x = x < 6 ? 6 : x + w > 474 ? 474 - w : x;
    lv_obj_t *b = box(back, x, 176 + EXT + row * 60 - 84, w, 78, CARD, 12);
    lv_obj_set_style_border_width(b, 1, 0);
    lv_obj_set_style_border_color(b, lum(), 0);
    for (int k = 0; k < n; k++) {
        char c[5] = "";
        const char *q = s;
        do c[strlen(c)] = *q++, c[q - s] = 0; while ((*q & 0xC0) == 0x80);
        key(b, 8 + k * 68, 8, 60, 60, c, A_ALT + k, F25);
        s = q;
    }
}
void RadioFace::writeAct(int c)
{
    if (c >= A_ALT) { // l'accent remplace la lettre, deja ecrite
        c -= A_ALT;
        if (!altBox) return;
        lv_obj_delete(altBox);
        altBox = nullptr;
        const char *p = altText;
        for (; c && *p; c--) do p++; while ((*p & 0xC0) == 0x80);
        const size_t l = strlen(buf);
        if (!*p || p == altText || !l || buf[l - 1] != altText[0]) return;
        char s[5] = "";
        for (int k = 0; !k || (p[k] & 0xC0) == 0x80; k++) s[k] = p[k], s[k + 1] = 0;
        buf[l - 1] = 0;
        put(s);
        written();
        return;
    }
    if (view != Write) return;
    if (c == A_MIC) host->dictate(true);
    else if (c == A_SURE) sure();
    else if (c == A_UNSURE) { if (sureBox) lv_obj_delete(sureBox); sureBox = nullptr; }
    else useWord(c - A_WORD);
}

// ---------------------------------------------------------------- confirmation avant l'envoi
void RadioFace::sure(void) // ses touches sont loin de « envoyer » : deux appuis de suite n'envoient rien
{
    for (size_t l = strlen(buf); l && buf[l - 1] == ' '; l--) buf[l - 1] = 0;
    if (!buf[0] || sureBox) { written(); return; }
    lv_obj_t *back = sureBox = box(scr, 0, 0, 480, 480 + EXT, BODY, 0);
    lv_obj_set_style_bg_opa(back, 170, 0);
    lv_obj_add_flag(back, LV_OBJ_FLAG_CLICKABLE); // rien dessous ne repond
    lv_obj_t *b = box(back, 16, 58 + EXT / 2, 448, 308, CARD, 14);
    lv_obj_set_style_border_width(b, 1, 0);
    lv_obj_set_style_border_color(b, lum(), 0);
    text(b, 18, 14, 412, F25, C(TXT), "Envoyer ce message ?");
    char s[90], n[64];
    if (toDirect) nameOf(toNode, n, sizeof(n));
    else copy8(n, chanName(toCh), sizeof(n));
    snprintf(s, sizeof(s), toDirect ? "En privé, à %s" : "À tous, sur %s", n);
    lv_obj_t *l = text(b, 18, 48, 412, F18, C(SOFT), s);
    lv_label_set_long_mode(l, LV_LABEL_LONG_DOT);
    lv_obj_set_size(l, 412, lv_font_get_line_height(F18));
    lv_obj_t *d = box(b, 14, 80, 420, 138, DEEP, 10); // tout le message, a faire glisser s'il est long
    lv_obj_add_flag(d, LV_OBJ_FLAG_SCROLLABLE);
    lv_obj_set_scroll_dir(d, LV_DIR_VER);
    l = text(d, 12, 8, 0, F21, lum(), buf);
    lv_label_set_long_mode(l, LV_LABEL_LONG_WRAP);
    lv_obj_set_width(l, 396);
    key(b, 14, 230, 204, 64, "Annuler", A_UNSURE, F25);
    key(b, 230, 230, 204, 64, "Envoyer", A_SEND, F25, true);
}

// ---------------------------------------------------------------- mots proposes
static uint32_t next8(const char *&s) // un caractere, en minuscule
{
    uint32_t c = (uint8_t)*s++;
    if (c >= 0xC0) {
        int n = c >= 0xF0 ? 3 : c >= 0xE0 ? 2 : 1;
        c &= 0x3F >> n;
        while (n-- && ((uint8_t)*s & 0xC0) == 0x80) c = c << 6 | ((uint8_t)*s++ & 0x3F);
    }
    if (c == '_') return ' ';
    if (c == 0x2019) return '\'';
    return (c >= 'A' && c <= 'Z') || (c >= 0xC0 && c <= 0xDE && c != 0xD7) ? c + 32 : c == 0x152 ? 0x153 : c == 0x178 ? 0xFF : c;
}
static uint32_t bare8(uint32_t c) // sans accent
{
    return c < 0xE0 || c > 0xFF ? c : (uint8_t)"aaaaaaaceeeeiiiidnooooo/ouuuuypy"[c - 0xE0];
}
static bool begins(const char *w, const char *end, const char *t, bool &same) // le mot commence-t-il par t ? Une lettre tapee sans accent les accepte tous
{
    while (*t) {
        if (w >= end) return false;
        const uint32_t a = next8(w), b = next8(t);
        if (a == 0x153 && b == 'o') { if (*t && next8(t) != 'e') return false; continue; } // oe
        if (a != b && (b > 127 || bare8(a) != b)) return false;
    }
    same = w >= end;
    return true;
}
static void dress(char *o, size_t n, const char *w, const char *end, const char *typed) // la casse de ce qui est tape
{
    int up = 0, low = 0;
    for (const char *p = typed; *p; p++) {
        const uint8_t c = *p, d = p[1];
        if ((c >= 'A' && c <= 'Z') || (c == 0xC3 && d < 0xA0)) up++;
        else if ((c >= 'a' && c <= 'z') || c == 0xC3) low++;
    }
    const uint32_t first = (uint8_t)*typed == 0xC3 ? (uint8_t)typed[1] | 0x100 : (uint8_t)*typed;
    const bool all = up > 1 && !low, one = up && ((first >= 'A' && first <= 'Z') || (first >= 0x180 && first < 0x1A0));
    size_t l = 0;
    for (const char *p = w; p < end && l < n - 1; p++) {
        uint8_t c = *p;
        if (all || (one && (p == w || (p == w + 1 && (uint8_t)*w == 0xC3)))) {
            if (c >= 'a' && c <= 'z') c -= 32;
            else if (p > w && (uint8_t)p[-1] == 0xC3 && c >= 0xA0 && c != 0xBF) c -= 32;
            else if (p > w && (uint8_t)p[-1] == 0xC5 && c == 0x93) c = 0x92;
        }
        o[l++] = c == '_' ? ' ' : c;
    }
    o[l] = 0;
}
void RadioFace::suggest(void)
{
    int n = 0;
    bool full[4] = {}; // ce mot est deja tape en entier
    sugN = 0;
    const size_t l = strlen(buf);
    size_t at = l;
    while (at && !strchr(" \"(),.;:!?/\n", buf[at - 1]) && (uint8_t)buf[at - 1] < 0xE0 && !(((uint8_t)buf[at - 1] & 0xC0) == 0x80 && (uint8_t)buf[last(buf, at)] >= 0xE0)) at--;
    bool number = at < l && buf[at] >= '0' && buf[at] <= '9';
    for (int turn = 0; turn < 2 && at < l && !number && !n; turn++) {
        if (turn) { // apres une apostrophe : le mot qui la suit
            const char *q = strrchr(buf + at, '\'');
            if (!q || !q[1]) break;
            at = q + 1 - buf;
        }
        const char *t = buf + at;
        for (const char *w = rf_words, *e; *w; w = e + 1) {
            e = strchr(w, ' ');
            bool same;
            if (((*w ^ *t) & 0x1F && !((*w | *t) & 0x80)) || !begins(w, e, t, same)) continue;
            char s[40];
            dress(s, sizeof(s), w, e, t);
            if (!strcmp(s, t)) continue;
            bool twice = false;
            for (int k = 0; k < n; k++) {
                const size_t z = strlen(sug[k]);
                twice |= !strcmp(sug[k], s) || (!full[k] && !strncmp(sug[k], s, z) && (!strcmp(s + z, "s") || !strcmp(s + z, "S"))); // un pluriel seulement apres son singulier
            }
            if (twice || (n == 4 && !same)) continue;
            int k = n < 4 ? n++ : 3;
            if (same) for (; k > 0; k--) strcpy(sug[k], sug[k - 1]), full[k] = full[k - 1]; // le mot tape, avec ses accents : le premier
            strcpy(sug[k], s);
            full[k] = same;
        }
        for (int i = 0; i < nodes && l - at >= 2; i++) { // un nom de station : a la derniere place
            const char *w = node[i].ln, *e;
            bool same = false;
            for (; *w; w = *e ? e + 1 : e) {
                e = w + strcspn(w, " ,/");
                if (e - w < 3 || e - w >= (int)sizeof(sug[0]) || !begins(w, e, t, same) || same) continue;
                char s[40];
                memcpy(s, w, e - w);
                s[e - w] = 0;
                const int k = n < 4 ? n++ : 3;
                strcpy(sug[k], s);
                i = nodes;
                break;
            }
        }
    }
    sugAt = at;
    if (!lSug[0]) return;
    int x = 0;
    for (int i = 0; i < 4; i++) {
        const int w = i < n ? LV_MAX(wide(sug[i]) + 30, 52) : 0;
        if (i < n && x + w > 456) n = i; // les suivants ne tiennent pas
        if (i >= n) { lv_obj_add_flag(lSug[i], LV_OBJ_FLAG_HIDDEN); continue; }
        lv_obj_remove_flag(lSug[i], LV_OBJ_FLAG_HIDDEN);
        setText(lv_obj_get_child(lSug[i], 0), sug[i]);
        lv_obj_set_width(lSug[i], w);
        lv_obj_set_x(lSug[i], 12 + x);
        x += w + 7;
    }
    sugN = n;
    lv_obj_t *const rest[] = {lPhrases, lMic}; // cette ligne, sans mot propose
    for (lv_obj_t *o : rest) {
        if (o && n) lv_obj_add_flag(o, LV_OBJ_FLAG_HIDDEN);
        else if (o) lv_obj_remove_flag(o, LV_OBJ_FLAG_HIDDEN);
    }
}
void RadioFace::useWord(int i)
{
    if (i < 0 || i >= sugN || sugAt + strlen(sug[i]) + 2 >= sizeof(buf)) return;
    strcpy(buf + sugAt, sug[i]);
    strcat(buf, " ");
    sugGap = true;
    written();
}

// ---------------------------------------------------------------- dictee du telephone
bool RadioFace::spoken(const char *s)
{
    lv_display_trigger_activity(nullptr);
    if (sureBox) lv_obj_delete(sureBox); // le message change : a confirmer de nouveau
    sureBox = nullptr;
    while (*s == ' ') s++;
    size_t l = strlen(buf), n = strlen(s);
    if (!n) return true;
    if (l && !strchr(" '(", buf[l - 1]) && !strchr(",.)", *s)) { if (l + 2 < sizeof(buf)) buf[l++] = ' ', buf[l] = 0; }
    size_t e = l;
    while (e && buf[e - 1] == ' ') e--;
    const bool start = !e || strchr(".!?", buf[e - 1]); // une majuscule au debut d'une phrase
    const size_t room = sizeof(buf) - 2 - l; // l'espace finale comprise
    const bool whole = n < room;
    if (!whole) { // trop long : s'arreter a la fin d'un mot
        for (n = room - 1; n && s[n] != ' '; n--) {}
        if (!n) return false;
    }
    memcpy(buf + l, s, n);
    buf[l + n] = 0;
    char *c = buf + l;
    if (start) {
        if (*c >= 'a' && *c <= 'z') *c -= 32;
        else if ((uint8_t)*c == 0xC3 && (uint8_t)c[1] >= 0xA0 && (uint8_t)c[1] != 0xBF && (uint8_t)c[1] != 0xB7) c[1] -= 32;
    }
    strcat(buf, " "); // la suite peut etre dictee ou tapee ; une virgule la reprend
    sugGap = true;
    written();
    return whole;
}

// ---------------------------------------------------------------- page
void RadioFace::typed(const char *s)
{
    if (off || pending >= 0) return;
    rollStop();
    if (view == Device) { if (*s != '\t') host->write(s); return; }
    if (view == Search) { // Entree : le premier port, sinon la ville par Internet ; ou la premiere ville trouvee
        if (*s == '\t') return;
        if (*s != '\r') searchKey(s);
        else if (ask[0] && (townMode ? townN > 0 && townMode == 2 : founds > 0)) pending = A_TOWN;
        else searchGo();
        return;
    }
    const bool del = *s == '\b', enter = *s == '\r', tab = *s == '\t'; // Tab : le premier mot propose
    if (view != Write) { // taper ouvre la page Ecrire, ou repond au message affiche
        if (del || enter || tab || (view != Home && view != Messages && view != Read)) return;
        act(view == Read ? (int)A_REPLY : A_VIEW + Write);
    }
    if (sureBox) { if (enter) pending = A_SEND; return; } // Entree confirme, Echap annule
    if (enter) { if (buf[0]) pending = A_SURE; return; }
    if (tab) { useWord(0); return; }
    if (del) { sugGap = false; erase(); }
    else put(s);
    written();
}
void RadioFace::bWrite(void)
{
    title("Écrire", writeFrom);
    char s[64];
    if (toDirect) nameOf(toNode, s, sizeof(s));
    else copy8(s, chanName(toCh), sizeof(s));
    lv_obj_t *k = key(scr, 196, 6, 272, 44, s, A_CHAN, F21);
    lv_obj_t *l = lv_obj_get_child(k, 0);
    lv_label_set_long_mode(l, LV_LABEL_LONG_DOT);
    lv_obj_set_size(l, lv_obj_get_self_width(l) > 250 ? 250 : lv_obj_get_self_width(l) + 2, lv_font_get_line_height(F21));
    if (toDirect) lv_obj_set_style_text_color(l, lum(), 0);
    lv_obj_t *d = box(scr, 12, 58, 456, 66 + EXT, DEEP, 12);
    lv_obj_set_style_border_width(d, 1, 0);
    lv_obj_set_style_border_color(d, C(RULE), 0);
    lv_obj_add_flag(d, LV_OBJ_FLAG_SCROLLABLE);
    lv_obj_set_scroll_dir(d, LV_DIR_VER);
    lBuf = text(d, 12, 6, 0, F21, lum(), "");
    lv_label_set_long_mode(lBuf, LV_LABEL_LONG_WRAP);
    lv_obj_set_width(lBuf, 430);
    // Une seule ligne : les phrases toutes faites, ou les mots proposes pendant la frappe
    lv_obj_t *f = lPhrases = box(scr, 12, 131 + EXT, 456, 40, BODY, 0);
    lv_obj_add_flag(f, LV_OBJ_FLAG_SCROLLABLE);
    lv_obj_set_scroll_dir(f, LV_DIR_HOR);
    lv_obj_set_scrollbar_mode(f, LV_SCROLLBAR_MODE_OFF);
    int x = 0;
    for (int i = 0; i < 4; i++) {
        const int w = wide(cfg.phrase[i]);
        lv_obj_add_event_cb(key(f, x, 0, w + 26, 38, cfg.phrase[i], A_PHRASE + i, F18), onHold, LV_EVENT_LONG_PRESSED, (void *)(intptr_t)i);
        x += w + 33;
    }
    if (host->dictate(false)) { // le micro, a droite des phrases ; toujours visible, meme si elles sont longues
        x = LV_MIN(x, 456 - 54);
        lv_obj_set_width(f, x - 7);
        lMic = key(scr, 12 + x, 131 + EXT, 54, 38, "\uE11C", A_MIC, ICO);
        lv_obj_set_style_text_color(lv_obj_get_child(lMic, 0), lum(), 0);
    }
    keep(f);
    for (int i = 0; i < 4; i++) {
        lSug[i] = key(scr, 12, 131 + EXT, 60, 38, "", A_WORD + i, F18);
        lv_obj_set_style_text_color(lv_obj_get_child(lSug[i], 0), lum(), 0);
    }
    kb = lv_buttonmatrix_create(scr);
    lv_obj_remove_style_all(kb);
    lv_obj_set_pos(kb, 8, 176 + EXT);
    lv_obj_set_size(kb, 464, 298);
    lv_obj_set_style_pad_gap(kb, 5, 0);
    lv_obj_set_style_text_color(kb, C(TXT), LV_PART_ITEMS);
    lv_obj_set_style_bg_color(kb, C(KEY), LV_PART_ITEMS);
    lv_obj_set_style_bg_opa(kb, LV_OPA_COVER, LV_PART_ITEMS);
    lv_obj_set_style_radius(kb, 8, LV_PART_ITEMS);
    lv_obj_set_style_bg_color(kb, C(0x46535d), (lv_style_selector_t)(LV_PART_ITEMS | LV_STATE_PRESSED));
    lv_obj_set_style_bg_color(kb, lum(), (lv_style_selector_t)(LV_PART_ITEMS | LV_STATE_CHECKED));
    lv_obj_set_style_text_color(kb, C(0x171412), (lv_style_selector_t)(LV_PART_ITEMS | LV_STATE_CHECKED));
    kbSet(kb, kbPage);
    lv_obj_add_event_cb(kb, onKey, LV_EVENT_VALUE_CHANGED, nullptr);
    lv_obj_add_event_cb(kb, onKey, LV_EVENT_LONG_PRESSED, nullptr);
    lv_obj_add_event_cb(kb, kbDraw, LV_EVENT_DRAW_POST, nullptr);
    written();
}
