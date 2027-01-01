// MeshLink - (c) 2026 F5PBG - GPL v3
#include "Params.h"
#include "App.h"
#include "Setup.h"
#include "Wire.h"
#include "ParamList.h"
#include <atomic>
#include <math.h>
#include <random>
#include <stdlib.h>
#include <time.h>

LV_FONT_DECLARE(rf_font_18) LV_FONT_DECLARE(rf_font_21) LV_FONT_DECLARE(rf_font_25) LV_FONT_DECLARE(rf_icons_28) LV_FONT_DECLARE(ml_icons_28) LV_FONT_DECLARE(ml_icons_20)
#define F18 &rf_font_18
#define F21 &rf_font_21
#define F25 &rf_font_25
#define I28 &ml_icons_28
#define I20 &ml_icons_20
#define C(x) lv_color_hex(x)
#define EXT ((int)lv_display_get_vertical_resolution(nullptr) - 480) // hauteur en plus sur un telephone
static const uint32_t BODY = 0x080c10, DEEP = 0x101418, CARD = 0x181c20, CHIP = 0x2a3138, DOWN = 0x303840, RULE = 0x283038, TXT = 0xf0f3f5, SOFT = 0x93a0a9, DARK = 0x171412, GOOD = 0x7be08a, WARN = 0xffc53a, BAD = 0xff6a4d;
enum { P_MENU, P_FIELDS, P_CHANNELS, P_CHOOSE, P_ENTRY, P_REVIEW, P_CONFIRM, P_BUSY, P_DONE };
enum { K_OPEN, K_BACK, K_REREAD, K_REVIEW, K_SAVE, K_FORGET, K_NEXT, K_RETRY, K_VALID, K_PASTE, K_EYE, K_CLEAR, K_COPY, K_ACT, K_BLUE, K_SECTION = 20, K_CHANNEL = 50, K_ACTION = 60, K_PRESET = 70, K_PICK = 100, K_UNDO = 200, K_FIELD = 1000 }; // K_FIELD + reglage * 64 + choix
enum { J_READ, J_WRITE, J_ORDER };
static_assert(RadioFace::DEVICE + K_BLUE == RadioFace::BLUETOOTH, "touche Bluetooth des reglages");
static const uint64_t PLANT = 123456; // code Bluetooth d'usine, le meme partout
static const int SECTIONS_N = sizeof(SECTIONS) / sizeof(SECTIONS[0]), ACTIONS_N = sizeof(ACTIONS) / sizeof(ACTIONS[0]);

struct Val { uint64_t v = 0; std::string d; bool operator==(const Val &o) const { return v == o.v && d == o.d; } };
struct Edit { int section, number, field; Val was, now; };
struct Choice { std::string name, note; uint64_t v = 0; std::string d; };
static Device dev;
static bool known, demo;
static uint32_t readAt;
static char readHour[8];
static std::vector<Edit> edits;                  // modifications en attente
static int page = P_MENU, section, number, field, action, origin = RadioFace::Set1; // number : canal, sinon numero de la rubrique
static bool direct;                              // ouvert sur la seule rubrique Bluetooth : le retour mene aux reglages, pas au menu
static int menuAt, fieldsAt, channelsAt, chooseAt, reviewAt; // places dans les listes
static std::string entry, entryError;            // saisie en cours
static int unit, letters;                        // duree : 0 s, 1 min, 2 h ; clavier : 0 minuscules, 1 majuscules, 2 signes
static bool replace, clear_;                     // la premiere touche remplace le nombre ; mot de passe montre
static lv_obj_t *lStep, *mover, *lEntry, *caret, *lHint, *lCount, *pad, *toastBox;
static uint32_t toastEnd;
static bool seenDone;
// Echange avec l'appareil, dans sa propre tache ; ces variables lui appartiennent tant que state vaut 1
static std::thread job;
static std::atomic<int> state{0};                // 0 repos, 1 en cours, 2 fini
static int doing;
static std::string result;
static Device got;
static std::vector<Lost> lost;
static std::vector<int> owners;
static std::vector<std::string> notKept, denied; // autre valeur gardee par l'appareil ; refuse par lui
static bool account;                             // serveur Internet ou son compte refuse
static int saved;                                // reglages bien enregistres

struct Params { // briques graphiques de la facade
    static lv_obj_t *scr(void) { return face->scr; }
    static lv_color_t lum(void) { return face->lum(); }
    static lv_obj_t *box(lv_obj_t *p, int x, int y, int w, int h, uint32_t col, int r) { return face->box(p, x, y, w, h, col, r); }
    static lv_obj_t *text(lv_obj_t *p, int x, int y, int w, const lv_font_t *f, lv_color_t c, const std::string &s, lv_text_align_t a = LV_TEXT_ALIGN_LEFT) { return face->text(p, x, y, w, f, c, s.c_str(), a); }
    static lv_obj_t *key(int x, int y, int w, int h, const char *s, int code, const lv_font_t *f, bool on = false) { return face->key(face->scr, x, y, w, h, s, RadioFace::DEVICE + code, f, on); }
    static void tap(lv_obj_t *o, int code, uint32_t down = DOWN)
    {
        lv_obj_add_flag(o, LV_OBJ_FLAG_CLICKABLE);
        lv_obj_set_style_bg_color(o, C(down), LV_STATE_PRESSED);
        lv_obj_add_event_cb(o, RadioFace::onClick, LV_EVENT_CLICKED, (void *)(intptr_t)(RadioFace::DEVICE + code));
    }
    static void ask(int code) { face->pending = RadioFace::DEVICE + code; }
};
typedef Params P;

// ---------------------------------------------------------------- valeurs
static const Field &fieldOf(int s, int i) { return SECTIONS[s].f[i]; }
static uint64_t bitsOf(float x) { uint32_t v = 0; if (x) memcpy(&v, &x, 4); return v; }
static float realOf(uint64_t v) { const uint32_t u = (uint32_t)v; float x; memcpy(&x, &u, 4); return x; }
static int wireOf(const Field &f) { return f.kind == Real || f.kind == Addr ? 5 : f.kind == Text || f.kind == Secret || f.kind == Key || f.kind == Psk || f.kind == Show || f.kind == Renew ? 2 : 0; }
static bool wordy(const Field &f) { return f.kind == Text || f.kind == Secret || f.kind == Key || f.kind == Psk; }
static std::vector<int> pathOf(const Field &f) { std::vector<int> p; for (int n : f.path) if (n) p.push_back(n); return p; }
static std::pair<int, int> homeOf(int s, int n, const Field &f) { return f.other ? std::pair<int, int>(f.other, 0) : std::pair<int, int>(SECTIONS[s].kind, n); }
static Val original(int s, int n, int i)
{
    const Field &f = fieldOf(s, i);
    Val r;
    const auto it = dev.part.find(homeOf(s, n, f));
    if (it == dev.part.end()) return r;
    In m(it->second);
    const std::vector<int> p = pathOf(f);
    for (size_t k = 0; k + 1 < p.size(); k++) m = In(m.d(p[k]));
    if (f.nth >= 0) { int k = 0; for (auto &x : m.f) if (x.n == p.back() && k++ == f.nth) r.d = x.d; }
    else if (wireOf(f) == 2) r.d = m.d(p.back());
    else r.v = m.u(p.back());
    return r;
}
static Edit *edited(int s, int n, int i) { for (auto &e : edits) if (e.section == s && e.number == n && e.field == i) return &e; return nullptr; }
static Val value(int s, int n, int i) { const Edit *e = edited(s, n, i); return e ? e->now : original(s, n, i); }
static void set(int s, int n, int i, const Val &v) // une valeur revenue a celle de l'appareil n'est plus une modification
{
    const Val o = original(s, n, i);
    Edit *e = edited(s, n, i);
    if (v == o) { if (e) edits.erase(edits.begin() + (e - &edits[0])); }
    else if (e) e->now = v;
    else edits.push_back({s, n, i, o, v});
}
static bool find(int kind, int num, int a, int b, int &s, int &i) // reglage par ses numeros
{
    for (s = 0; s < SECTIONS_N; s++) {
        if (SECTIONS[s].kind != kind || (kind != Channel && SECTIONS[s].number != num)) continue;
        for (i = 0; i < SECTIONS[s].n; i++) { const Field &f = fieldOf(s, i); if (!f.other && f.nth <= 0 && f.path[0] == a && f.path[1] == b && !f.path[2]) return true; }
    }
    return false;
}
static Val at(int kind, int num, int a, int b = 0) { int s, i; return find(kind, num, a, b, s, i) ? value(s, num, i) : Val(); }
static void put(int kind, int num, int a, uint64_t v) { int s, i; if (find(kind, num, a, 0, s, i)) { Val x; x.v = v; set(s, num, i, x); } }
static bool hasWifi(void) { return dev.wifi; }
static bool hasCable(void) { return dev.ethernet; }
static bool fixedIp(void) { return at(Config, 4, 7).v == 1; }
static bool preset(void) { return at(Config, 6, 1).v; }
static bool manual(void) { return !preset(); }
static bool fixedPin(void) { return at(Config, 7, 2).v == 1; }
static bool mapped(void) { return at(Module, 1, 10).v; }
static bool smart(void) { return at(Config, 2, 2).v; }
static bool notFirst(void) { return number > 0; }

static bool seen(int s) // rubrique presente sur cet appareil
{
    const Section &q = SECTIONS[s];
    if (dev.excluded & q.bit) return false;
    for (auto &p : dev.part) if (p.first.first == q.kind && (q.kind == Channel || p.first.second == q.number)) return true;
    return false;
}
static bool seen(int s, int n, int i) // reglage a montrer
{
    const Field &f = fieldOf(s, i);
    if (f.since > dev.level || (f.when && !f.when()) || (f.other && !dev.part.count({f.other, 0}))) return false;
    if (f.kind == Renew && original(s, n, i).d.empty()) return false; // appareil qui ne donne pas sa cle : elle serait perdue
    return SECTIONS[s].kind != Channel || !n || !i || value(s, n, 0).v; // canal arrete : rien d'autre a regler
}

// ---------------------------------------------------------------- textes
static std::string decimal(double x) // quatre decimales au plus, virgule
{
    char s[40];
    snprintf(s, sizeof(s), "%.4f", x);
    std::string r = s;
    while (r.back() == '0') r.pop_back();
    if (r.back() == '.') r.pop_back();
    for (auto &c : r) if (c == '.') c = ',';
    return r;
}
static std::string duration(uint64_t v)
{
    if (v == 0xffffffff) return "Toujours";
    if (v == 0x7fffffff) return "Jamais";
    const uint64_t n[3] = {v / 3600, v / 60 % 60, v % 60};
    static const char *U[3] = {" h", " min", " s"};
    std::string r;
    for (int i = 0; i < 3; i++) if (n[i]) r += (r.empty() ? "" : " ") + std::to_string(n[i]) + U[i];
    return r.empty() ? "0 s" : r;
}
static std::string address(uint64_t v) { char s[20]; snprintf(s, sizeof(s), "%u.%u.%u.%u", (unsigned)(v & 255), (unsigned)(v >> 8 & 255), (unsigned)(v >> 16 & 255), (unsigned)(v >> 24 & 255)); return s; } // premier octet = poids faible
static const char *B64 = "ABCDEFGHIJKLMNOPQRSTUVWXYZabcdefghijklmnopqrstuvwxyz0123456789+/";
static std::string encode(const std::string &d)
{
    std::string r;
    for (size_t i = 0; i < d.size(); i += 3) {
        uint32_t v = 0;
        for (size_t k = 0; k < 3; k++) v = v << 8 | (i + k < d.size() ? (uint8_t)d[i + k] : 0);
        for (size_t k = 0; k < 4; k++) r += k <= d.size() - i ? B64[v >> (18 - 6 * k) & 63] : '=';
    }
    return r;
}
static bool decode(const std::string &s, std::string &d) // accepte aussi la variante des liens de partage, - et _
{
    d.clear();
    uint32_t v = 0;
    int n = 0;
    for (size_t i = 0; i < s.size(); i++) {
        const char c = s[i] == '-' ? '+' : s[i] == '_' ? '/' : s[i];
        if (c == '=') { for (size_t k = i; k < s.size(); k++) if (s[k] != '=') return false; break; }
        const char *p = strchr(B64, c);
        if (!c || !p) return false;
        v = v << 6 | (uint32_t)(p - B64);
        if (++n % 4 == 0) { d += (char)(v >> 16); d += (char)(v >> 8); d += (char)v; }
    }
    if (n % 4 == 1) return false;
    if (n % 4 == 2) d += (char)(v >> 4);
    if (n % 4 == 3) { d += (char)(v >> 10); d += (char)(v >> 2); }
    return true;
}
static std::vector<Choice> choices(const Field &f)
{
    std::vector<Choice> l;
    for (const char *p = f.choice ? f.choice : ""; *p;) {
        const size_t n = strcspn(p, "|");
        const std::string x(p, n);
        p += n + (p[n] == '|');
        const size_t q = x.find('=');
        Choice c;
        c.name = x.substr(0, q);
        std::string r = x.substr(q + 1);
        int since = 0;
        if (f.kind == Text) c.d = r;
        else if (f.kind == Addr) { unsigned a[4] = {}; sscanf(r.c_str(), "%u.%u.%u.%u", a, a + 1, a + 2, a + 3); c.v = a[0] | a[1] << 8 | a[2] << 16 | a[3] << 24; }
        else {
            const size_t t = r.find(':');
            if (t != std::string::npos) { c.note = r.substr(t + 1); r.resize(t); }
            const size_t a = r.find('@');
            if (a != std::string::npos) since = atoi(r.c_str() + a + 1);
            c.v = f.kind == Real ? bitsOf(strtof(r.c_str(), nullptr)) : (uint64_t)strtoll(r.c_str(), nullptr, 10);
        }
        if (since <= dev.level) l.push_back(c);
    }
    return l;
}
static std::string pskName(const std::string &d)
{
    if (d.empty() || d == std::string(1, 0)) return "Aucune";
    if (d.size() == 1) return d[0] == 1 ? "Par défaut" : "Par défaut, n° " + std::to_string((uint8_t)d[0]);
    return std::to_string(d.size() * 8) + " bits";
}
static std::string shown(int s, int i, const Val &v, bool changed)
{
    const Field &f = fieldOf(s, i);
    switch (f.kind) {
    case Bool: return v.v ? "Oui" : "Non";
    case Not: return v.v ? "Non" : "Oui";
    case Pick: case Num: case Time: case Real:
        for (auto &c : choices(f)) if (c.v == v.v) return c.name;
        if (f.kind == Pick) return v.v ? "Valeur " + std::to_string(v.v) : "Non réglé";
        return f.kind == Time ? duration(v.v) : (f.kind == Real ? decimal(realOf(v.v)) : std::to_string((int64_t)v.v)) + f.unit;
    case Bits: {
        std::string r;
        for (auto &c : choices(f)) if (v.v & c.v) r += (r.empty() ? "" : ", ") + c.name;
        return r.empty() ? "Aucun" : r;
    }
    case Text: return v.d.empty() ? "Aucun" : v.d;
    case Secret: return v.d.empty() ? "Aucun" : changed ? "Nouveau" : "Enregistré";
    case Addr: return v.v ? address(v.v) : "Aucune";
    case Key: return v.d.empty() ? "Aucune" : encode(v.d).substr(0, 12) + "…";
    case Psk: return pskName(v.d) + (changed && v.d.size() > 1 ? ", nouvelle" : "");
    case Show: return v.d.empty() ? "Aucune" : encode(v.d);
    default: return changed ? "Nouvelle" : "Enregistrée"; // Renew
    }
}
static bool plain(int s, int i, const Val &v) // rien de particulier : a montrer discretement
{
    if (!(v == Val())) return false;
    if (fieldOf(s, i).kind != Pick) return true;
    const std::string t = shown(s, i, v, false);
    return t == "Par défaut" || t == "Automatique" || t == "Rien" || t == "Non réglé";
}
static std::string where(int s, int n) { return SECTIONS[s].kind == Channel ? "Canal " + std::to_string(n) : SECTIONS[s].name; }
static std::string summary(int s) // en un mot, dans le menu
{
    const Section &q = SECTIONS[s];
    const Field &f = q.f[0];
    if (q.kind == Owner) return value(s, 0, 1).d;
    if (q.kind == Channel) { int n = 0; for (int i = 0; i < 8; i++) n += value(s, i, 0).v != 0; return n > 1 ? std::to_string(n) + " en service" : "1 en service"; }
    if (q.kind == Config) {
        if (q.number == 1) return shown(s, 0, value(s, 1, 0), false);
        if (q.number == 2) return at(Config, 2, 3).v ? "Fixe" : at(Config, 2, 13).v == 1 ? "GPS" : "";
        if (q.number == 3) return at(Config, 3, 1).v ? "Économie" : "";
        if (q.number == 4) return dev.ethernet && at(Config, 4, 6).v ? "Ethernet" : dev.wifi && at(Config, 4, 1).v ? "Wi-Fi" : "";
        if (q.number == 6) return shown(s, 0, value(s, 6, 0), false);
        if (q.number != 7) return "";
    }
    return f.kind == Bool && f.path[0] == 1 && !f.other ? value(s, q.number, 0).v ? "En marche" : "Arrêt" : "";
}

// ---------------------------------------------------------------- avant d'enregistrer
static bool touched(int kind, int n) { for (auto &e : edits) if (SECTIONS[e.section].kind == kind && e.number == n) return true; return false; }
static std::string problem(void) // ce qui empeche d'enregistrer
{
    if (touched(Config, 4)) {
        if (fixedIp() && !(at(Config, 4, 8, 1).v && at(Config, 4, 8, 2).v && at(Config, 4, 8, 3).v)) return "Adresse fixe : remplissez aussi l'adresse de l'appareil, le masque et l'adresse de la box.";
        if (dev.wifi && at(Config, 4, 1).v && at(Config, 4, 3).d.empty()) return "Wi-Fi : indiquez aussi le nom du réseau.";
    }
    if (touched(Config, 7) && at(Config, 7, 1).v && fixedPin()) {
        const uint64_t c = at(Config, 7, 3).v;
        if (c < 100000) return "Bluetooth : indiquez aussi un mot de passe de six chiffres.";
        if (c == PLANT) return "Bluetooth : choisissez un autre mot de passe. 123456 est celui d'usine, connu de tous.";
    }
    if (touched(Config, 8) && at(Config, 8, 4).v) {
        int s, i, n = 0;
        if (find(Config, 8, 3, 0, s, i)) for (int k = 0; k < 3; k++) n += !value(s, 8, i + k).d.empty();
        if (!n) return "Réglable à distance seulement : ajoutez d'abord une clé d'administration, sinon plus rien ne pourrait régler cet appareil.";
    }
    return "";
}
static std::vector<std::string> risks(void)
{
    std::vector<std::string> l;
    for (auto &e : edits) {
        const Field &f = fieldOf(e.section, e.field);
        if (!f.risk || (f.bad >= 0 && (f.kind == Not ? !e.now.v : e.now.v) != (uint64_t)f.bad)) continue;
        bool had = false;
        for (auto &x : l) had |= x == f.risk;
        if (!had) l.push_back(f.risk);
    }
    return l;
}
static std::vector<Change> changes(std::vector<int> &owner) // owner : modification d'ou vient chaque ordre
{
    std::vector<Change> l;
    owner.clear();
    for (size_t k = 0; k < edits.size(); k++) {
        const Edit &e = edits[k];
        const Field &f = fieldOf(e.section, e.field);
        const auto h = homeOf(e.section, e.number, f);
        Change c = {h.first, h.second, pathOf(f), f.nth, wireOf(f), e.now.v, e.now.d, f.kind == Renew || (e.now == Val() && !wordy(f) && shown(e.section, e.field, e.now, false) == "Par défaut")};
        l.push_back(c);
        owner.push_back((int)k);
        if (f.kind != Renew) continue;
        c.path = {1}; // la cle publique va avec
        l.push_back(c);
        owner.push_back((int)k);
    }
    return l;
}
static void after(int s, int n, int i) // consequences d'un choix
{
    const Field &f = fieldOf(s, i);
    if (SECTIONS[s].kind == Config && n == 6 && f.path[0] == 1) { // modulation choisie a la main : partir des valeurs qu'utilisait la modulation toute prete
        static const int M[10][3] = {{250, 11, 5}, {125, 12, 8}, {62, 12, 8}, {250, 10, 5}, {250, 9, 5}, {250, 8, 5}, {250, 7, 5}, {125, 11, 8}, {500, 7, 5}, {500, 11, 8}};
        const uint64_t m = at(Config, 6, 2).v;
        for (int k = 0; k < 3; k++) {
            int a, b;
            if (!find(Config, 6, 3 + k, 0, a, b)) continue;
            const Val o = original(a, 6, b);
            put(Config, 6, 3 + k, preset() || o.v ? o.v : M[m < 10 ? m : 0][k]);
        }
    }
    if (SECTIONS[s].kind == Channel && f.path[0] == 3 && value(s, n, i).v)
        for (int k = 0; k < SECTIONS[s].n; k++) if (fieldOf(s, k).kind == Psk && value(s, n, k).d.empty() && original(s, n, 0).v == 0) { Val v; v.d = std::string(1, 1); set(s, n, k, v); } // canal neuf : la cle habituelle
}

// ---------------------------------------------------------------- briques
static int wide(const std::string &s, const lv_font_t *f) { lv_point_t z; lv_text_get_size(&z, s.c_str(), f, 0, 0, LV_COORD_MAX, LV_TEXT_FLAG_NONE); return z.x; }
static int line(const lv_font_t *f) { return lv_font_get_line_height(f); }
static int para(lv_obj_t *p, int x, int y, int w, const lv_font_t *f, lv_color_t c, const std::string &s, lv_text_align_t a = LV_TEXT_ALIGN_LEFT) // sur plusieurs lignes, rend la hauteur
{
    lv_point_t z;
    lv_text_get_size(&z, s.c_str(), f, 0, 0, w, LV_TEXT_FLAG_NONE);
    lv_obj_t *o = P::text(p, x, y, 0, f, c, s, a);
    lv_label_set_long_mode(o, LV_LABEL_LONG_WRAP);
    lv_obj_set_width(o, w);
    return z.y;
}
static void lit(lv_obj_t *o) { lv_obj_set_style_bg_color(o, P::lum(), 0); }
static lv_obj_t *chip(lv_obj_t *p, int x, int y, int w, int h, const std::string &s, int code, bool on)
{
    lv_obj_t *o = P::box(p, x, y, w, h, CHIP, h / 2);
    if (on) lit(o);
    P::tap(o, code, on ? 0xffffff : 0x46535d);
    P::text(o, 0, (h - line(F18)) / 2, w, F18, C(on ? DARK : TXT), s, LV_TEXT_ALIGN_CENTER);
    return o;
}
static void toggle(lv_obj_t *p, int x, int y, bool on)
{
    lv_obj_t *o = P::box(p, x, y, 52, 28, 0x3a444c, 14);
    if (on) lit(o);
    P::box(o, on ? 27 : 3, 3, 22, 22, on ? DARK : 0xb4bec5, 11);
}
static void head(const std::string &t, int room, bool back = true)
{
    if (back) P::key(12, 6, 58, 44, "\uE072", K_BACK, &rf_icons_28);
    const int x = back ? 84 : 20, w = room - x;
    const lv_font_t *f = wide(t, F25) <= w ? F25 : wide(t, F21) <= w ? F21 : F18;
    P::text(P::scr(), x, 28 - line(f) / 2, w, f, C(TXT), t);
}
static lv_obj_t *list(int bottom)
{
    lv_obj_t *b = P::box(P::scr(), 0, 58, 480, 422 + EXT - bottom, BODY, 0);
    lv_obj_add_flag(b, (lv_obj_flag_t)(LV_OBJ_FLAG_SCROLLABLE | LV_OBJ_FLAG_CLICKABLE));
    lv_obj_set_scroll_dir(b, LV_DIR_VER);
    lv_obj_set_style_width(b, 4, LV_PART_SCROLLBAR); // repere discret : il y a une suite
    lv_obj_set_style_radius(b, 2, LV_PART_SCROLLBAR);
    lv_obj_set_style_pad_right(b, 3, LV_PART_SCROLLBAR);
    lv_obj_set_style_bg_color(b, C(0x4a555e), LV_PART_SCROLLBAR);
    lv_obj_set_style_bg_opa(b, LV_OPA_COVER, LV_PART_SCROLLBAR);
    return b;
}
static void listEnd(lv_obj_t *b, int y, int &place)
{
    P::box(b, 0, y, 1, 12, BODY, 0); // marge en bas
    lv_obj_update_layout(b);
    lv_obj_scroll_to_y(b, place, LV_ANIM_OFF);
    lv_obj_add_event_cb(b, [](lv_event_t *e) { *(int *)lv_event_get_user_data(e) = lv_obj_get_scroll_y((lv_obj_t *)lv_event_get_target(e)); }, LV_EVENT_SCROLL, &place);
}
static int bar(void) // modifications en attente ; rend sa hauteur
{
    if (edits.empty()) return 0;
    const int y = 418 + EXT;
    P::box(P::scr(), 0, y, 480, 62, DEEP, 0);
    P::box(P::scr(), 0, y, 480, 1, RULE, 0);
    P::text(P::scr(), 20, y + 19, 220, F21, C(TXT), std::to_string(edits.size()) + (edits.size() > 1 ? " modifications" : " modification"));
    P::key(258, y + 9, 210, 44, "Voir et enregistrer", K_REVIEW, F21, true);
    return 62;
}
static void row(lv_obj_t *c, int k, const lv_font_t *f, const std::string &icon, lv_color_t tint, const std::string &name, const std::string &sum, int code, bool changed)
{
    lv_obj_t *r = P::box(c, 0, k * 50, 456, 50, CARD, 14);
    P::tap(r, code);
    if (f == F18) lv_obj_set_style_text_color(P::text(P::box(r, 14, 11, 28, 28, CHIP, 14), 0, 14 - line(F18) / 2, 28, F18, tint, icon, LV_TEXT_ALIGN_CENTER), tint, 0);
    else P::text(r, 13, 25 - line(f) / 2, 30, f, tint, icon, LV_TEXT_ALIGN_CENTER);
    const int w = wide(name, F21);
    P::text(r, 57, 25 - line(F21) / 2, w + 2, F21, C(TXT), name);
    if (changed) lit(P::box(r, 57 + w + 9, 22, 8, 8, 0, 4));
    P::text(r, 57 + w + 24, 25 - line(F18) / 2, 420 - 57 - w - 24, F18, C(SOFT), sum, LV_TEXT_ALIGN_RIGHT);
    P::text(r, 425, 25 - line(I20) / 2, 22, I20, C(SOFT), "\uE073");
    if (k) P::box(c, 57, k * 50, 385, 1, RULE, 0);
}
static void toast(const char *s) // confirmation breve
{
    if (toastBox) lv_obj_delete(toastBox);
    const int w = wide(s, F21) + 48;
    toastBox = P::box(P::scr(), (480 - w) / 2, 400 + EXT, w, 50, 0x39444d, 25);
    P::text(toastBox, 0, 25 - line(F21) / 2, w, F21, C(TXT), s, LV_TEXT_ALIGN_CENTER);
    toastEnd = lv_tick_get() + 1800;
}

// ---------------------------------------------------------------- pages
static int notice(lv_obj_t *b, int y, const char *icon, uint32_t col, uint32_t ground, const std::string &s) // rend le bas
{
    lv_obj_t *c = P::box(b, 12, y, 456, 10, ground, 14);
    int h = 12 + para(c, 56, 12, 384, F18, C(TXT), s) + 12;
    if (h < 52) h = 52;
    P::text(c, 14, 26 - line(I28) / 2, 30, I28, C(col), icon, LV_TEXT_ALIGN_CENTER);
    lv_obj_set_height(c, h);
    return y + h + 8;
}
static const char *model(void) { return dev.hardware == 9 ? "RAK4631" : dev.hardware == 70 ? "SenseCAP Indicator" : "Appareil"; }
static void menuPage(void)
{
    head("Meshtastic", 400);
    P::key(410, 6, 58, 44, "\uE149", K_REREAD, I28);
    lv_obj_t *b = list(bar());
    lv_obj_t *c = P::box(b, 12, 0, 456, 72, CARD, 14), *o = P::box(c, 14, 13, 46, 46, CHIP, 23);
    P::text(o, 0, 23 - line(I28) / 2, 46, I28, P::lum(), dev.hardware == 70 ? "\uE121" : "\uE3C3", LV_TEXT_ALIGN_CENTER);
    P::text(c, 74, 8, 370, F25, C(TXT), value(0, 0, 0).d);
    P::text(c, 74, 40, 370, F18, C(SOFT), std::string(model()) + ", Meshtastic " + dev.version + ", lu à " + readHour);
    int y = 86;
    if (at(Config, 8, 4).v && edits.empty()) y = notice(b, 80, "\uE193", WARN, 0x29210f, "Cet appareil est réglable à distance seulement : ses réglages se lisent ici, sans pouvoir être changés.") + 6;
    for (auto &g : GROUPS) {
        int n = 0;
        for (int s = g.from; s < g.to; s++) n += seen(s);
        if (!n) continue;
        P::text(b, 28, y, 420, F18, C(SOFT), g.title);
        y += 28;
        c = P::box(b, 12, y, 456, n * 50, CARD, 14);
        n = 0;
        for (int s = g.from; s < g.to; s++) {
            if (!seen(s)) continue;
            bool changed = false;
            for (auto &e : edits) changed |= e.section == s;
            row(c, n++, I28, SECTIONS[s].icon, P::lum(), SECTIONS[s].name, summary(s), K_SECTION + s, changed);
        }
        y += n * 50 + 14;
    }
    P::text(b, 28, y, 420, F18, C(SOFT), "Entretien");
    y += 28;
    int n = 0;
    auto offered = [](const Action &a) { return a.since <= dev.level && (a.order != 98 || dev.stops); };
    for (auto &a : ACTIONS) n += offered(a);
    c = P::box(b, 12, y, 456, n * 50, CARD, 14);
    y += n * 50;
    n = 0;
    for (int i = 0; i < ACTIONS_N; i++) if (offered(ACTIONS[i])) row(c, n++, I28, ACTIONS[i].icon, ACTIONS[i].grave ? C(BAD) : P::lum(), ACTIONS[i].name, "", K_ACTION + i, false);
    listEnd(b, y, menuAt);
}
static void channelsPage(void)
{
    head("Canaux", 468);
    lv_obj_t *b = list(bar()), *c = P::box(b, 12, 0, 456, 400, CARD, 14);
    for (int n = 0; n < 8; n++) {
        const uint64_t role = value(CHANNELS, n, 0).v;
        const std::string name = value(CHANNELS, n, 1).d;
        bool changed = false;
        for (auto &e : edits) changed |= e.section == CHANNELS && e.number == n;
        row(c, n, F18, std::to_string(n), role ? P::lum() : C(SOFT), !name.empty() ? name : role ? "Sans nom" : "Libre", !role ? name.empty() ? "" : "Arrêté" : role == 1 ? "Principal" : "", K_CHANNEL + n, changed);
    }
    const int h = para(b, 28, 412, 424, F18, C(SOFT), "Le canal 0 est le principal. Un canal ne sert qu'entre appareils qui portent le même nom et la même clé.");
    listEnd(b, 412 + h, channelsAt);
}
static bool inlined(const Field &f, const std::vector<Choice> &l) // choix courts : des touches dans la page, sans detour
{
    if (f.kind == Bits) return true;
    if (f.kind != Pick) return false;
    int w = 0;
    for (auto &c : l) { if (!c.note.empty()) return false; w += wide(c.name, F18) + 31; }
    return w - 7 <= 424;
}
static int fieldRow(lv_obj_t *c, int y, int i)
{
    const Field &f = fieldOf(section, i);
    const Val v = value(section, number, i);
    const bool changed = edited(section, number, i) != nullptr;
    const int code = K_FIELD + i * 64;
    const std::vector<Choice> l = choices(f);
    lv_obj_t *r = P::box(c, 0, y, 456, 10, CARD, 14);
    std::string note = f.note ? f.note : "";
    int h = 13;
    if (f.kind == Bool || f.kind == Not) {
        P::tap(r, code);
        h += para(r, 16, h, 352, F21, C(TXT), f.name);
        if (!note.empty()) h += 1 + para(r, 16, h + 1, 352, F18, C(SOFT), note);
        h += 13;
        toggle(r, 388, h / 2 - 14, (v.v != 0) != (f.kind == Not));
    } else if (inlined(f, l)) {
        h += para(r, 16, h, 424, F21, C(TXT), f.name);
        if (!note.empty()) h += 1 + para(r, 16, h + 1, 424, F18, C(SOFT), note);
        h += 9;
        int x = 16;
        bool any = f.kind == Bits;
        for (size_t k = 0; k < l.size(); k++) {
            const int w = wide(l[k].name, F18) + 24;
            if (x + w > 440) { x = 16; h += 44; }
            const bool on = f.kind == Bits ? (v.v & l[k].v) != 0 : v.v == l[k].v;
            chip(r, x, h, w, 38, l[k].name, code + (int)k, on);
            any |= on;
            x += w + 7;
        }
        if (!any) P::text(r, x + 4, h + 19 - line(F18) / 2, 440 - x, F18, P::lum(), shown(section, i, v, changed));
        h += 38 + 14;
    } else if (f.kind == Show) {
        h += para(r, 16, h, 360, F21, C(TXT), f.name);
        if (!note.empty()) h += 1 + para(r, 16, h + 1, 360, F18, C(SOFT), note);
        const std::string t = shown(section, i, v, changed);
        h += 6 + para(r, 16, h + 6, 360, F18, P::lum(), t.size() > 22 ? t.substr(0, 22) + "\n" + t.substr(22) : t);
        h += 13;
        if (!v.d.empty()) {
            P::tap(r, code);
            P::text(r, 400, h / 2 - line(I28) / 2, 30, I28, C(SOFT), "\uE0A2");
        }
    } else {
        P::tap(r, code);
        const std::string t = shown(section, i, v, changed);
        for (auto &x : l) if (x.v == v.v && !x.note.empty()) note = x.note;
        const lv_color_t col = plain(section, i, v) ? C(SOFT) : P::lum();
        const int nw = wide(f.name, F21), vw = wide(t, F21);
        if (nw + vw + 22 <= 396) {
            P::text(r, 16, h, nw + 2, F21, C(TXT), f.name);
            P::text(r, 412 - vw - 4, h, vw + 4, F21, col, t, LV_TEXT_ALIGN_RIGHT);
            h += line(F21);
        } else {
            h += para(r, 16, h, 396, F21, C(TXT), f.name);
            P::text(r, 16, h + 2, 396, F21, col, t);
            h += 2 + line(F21);
        }
        if (!note.empty()) h += 1 + para(r, 16, h + 1, 396, F18, C(SOFT), note);
        h += 13;
        P::text(r, 425, h / 2 - line(I20) / 2, 22, I20, C(SOFT), "\uE073");
    }
    if (changed) lit(P::box(r, 5, 13 + line(F21) / 2 - 3, 6, 6, 0, 3));
    lv_obj_set_height(r, h);
    return h;
}
static void fieldsPage(void)
{
    const bool chan = SECTIONS[section].kind == Channel;
    const std::string name = chan ? value(section, number, 1).d : "";
    head(where(section, number) + (name.empty() ? "" : ", " + name), 468);
    lv_obj_t *b = list(bar()), *c = P::box(b, 12, 0, 456, 10, CARD, 14);
    int y = 0;
    for (int i = 0; i < SECTIONS[section].n; i++) {
        if (!seen(section, number, i)) continue;
        const int top = y;
        y += fieldRow(c, y, i);
        if (top) P::box(c, 16, top, 424, 1, RULE, 0);
    }
    lv_obj_set_height(c, y);
    listEnd(b, y, fieldsAt);
}
enum { Z_NONE, Z_DEFAULT, Z_NOW, Z_NEW, Z_TYPE, Z_COPY };
static std::vector<Choice> listed(int &on) // page de choix ; on : celui en cours
{
    const Field &f = fieldOf(section, field);
    const Val v = value(section, number, field), o = original(section, number, field);
    std::vector<Choice> l;
    on = -1;
    if (f.kind == Renew) {
        l = {{"Garder les clés actuelles", "Les stations qui vous connaissent continuent de vous écrire en privé.", 0}, {"Refaire les deux clés", "L'appareil en tire une nouvelle paire au sort. Utile si la clé privée a été vue par quelqu'un.", 1}};
        on = v.d.empty();
    } else if (f.kind == Psk) {
        l.push_back({"Aucune", "Tout le monde peut lire les messages.", Z_NONE});
        l.push_back({"Par défaut", "Celle des canaux publics. Tout le monde la connaît : elle ne cache rien.", Z_DEFAULT});
        if (o.d.size() > 1) l.push_back({"Clé actuelle, " + pskName(o.d), "Celle qui est dans l'appareil.", Z_NOW});
        l.push_back({"Nouvelle clé, 256 bits", "Tirée au sort. À copier ensuite, pour la donner à vos correspondants.", Z_NEW});
        l.push_back({"Saisir ou coller une clé", "En base64 : 24 ou 44 caractères.", Z_TYPE});
        if (v.d.size() > 1) l.push_back({"Copier la clé", "Elle permet de lire ce canal : ne la donnez qu'à vos correspondants.", Z_COPY});
        const uint64_t w = v.d.empty() || v.d == std::string(1, 0) ? Z_NONE : v.d.size() == 1 ? Z_DEFAULT : v.d == o.d ? Z_NOW : Z_NEW;
        for (size_t k = 0; k < l.size(); k++) if (l[k].v == w) on = (int)k;
    } else {
        l = choices(f);
        for (size_t k = 0; k < l.size(); k++) if (l[k].v == v.v) on = (int)k;
        if (on < 0) { Choice c; c.name = shown(section, field, v, false); c.note = "Valeur que cette version de MeshLink ne connaît pas."; c.v = v.v; on = (int)l.size(); l.push_back(c); }
    }
    return l;
}
static void choosePage(void)
{
    int on, y = 0;
    const std::vector<Choice> l = listed(on);
    head(fieldOf(section, field).name, 468);
    lv_obj_t *b = list(0), *c = P::box(b, 12, 0, 456, 10, CARD, 14);
    for (size_t k = 0; k < l.size(); k++) {
        lv_obj_t *r = P::box(c, 0, y, 456, 10, CARD, 14);
        P::tap(r, K_PICK + (int)k);
        const bool me = on == (int)k;
        int h = 12;
        h += para(r, 54, h, 386, F21, me ? P::lum() : C(TXT), l[k].name);
        if (!l[k].note.empty()) h += 1 + para(r, 54, h + 1, 386, F18, C(SOFT), l[k].note);
        h += 12;
        const char *act = fieldOf(section, field).kind != Psk ? nullptr : l[k].v == Z_COPY ? "\uE0A2" : l[k].v == Z_TYPE ? "\uE1F9" : nullptr; // un geste, pas un choix
        if (act) P::text(r, 17, h / 2 - line(I20) / 2, 22, I20, C(SOFT), act, LV_TEXT_ALIGN_CENTER);
        else {
            lv_obj_t *o = P::box(r, 18, h / 2 - 10, 20, 20, CARD, 10);
            lv_obj_set_style_border_width(o, me ? 6 : 2, 0);
            lv_obj_set_style_border_color(o, me ? P::lum() : C(SOFT), 0);
        }
        lv_obj_set_height(r, h);
        if (y) P::box(c, 54, y, 386, 1, RULE, 0);
        y += h;
    }
    lv_obj_set_height(c, y);
    listEnd(b, y, chooseAt);
}

// ---------------------------------------------------------------- saisie
#define FOOT(a) a, "#+=", " ", "effacer", "Valider", ""
static const char *K0[] = {"1", "2", "3", "4", "5", "6", "7", "8", "9", "0", "\n", "a", "z", "e", "r", "t", "y", "u", "i", "o", "p", "\n", "q", "s", "d", "f", "g", "h", "j", "k", "l", "m", "\n", "w", "x", "c", "v", "b", "n", ".", "-", "_", "/", "\n", FOOT("ABC")};
static const char *K1[] = {"1", "2", "3", "4", "5", "6", "7", "8", "9", "0", "\n", "A", "Z", "E", "R", "T", "Y", "U", "I", "O", "P", "\n", "Q", "S", "D", "F", "G", "H", "J", "K", "L", "M", "\n", "W", "X", "C", "V", "B", "N", ".", "-", "_", "/", "\n", FOOT("abc")};
static const char *K2[] = {"!", "\"", "#", "$", "%", "&", "'", "(", ")", "*", "\n", "+", ",", "-", ".", "/", ":", ";", "<", "=", ">", "\n", "?", "@", "[", "\\", "]", "^", "_", "`", "{", "|", "\n", "}", "~", "é", "è", "ê", "à", "ç", "ù", "ô", "€", "\n", "abc", "ABC", " ", "effacer", "Valider", ""};
static const char **KB[3] = {K0, K1, K2};
static const char *D_NUM[] = {"7", "8", "9", "\n", "4", "5", "6", "\n", "1", "2", "3", "\n", "effacer", "0", "Valider", ""};
static const char *D_SIGN[] = {"7", "8", "9", "\n", "4", "5", "6", "\n", "1", "2", "3", "\n", "-", "0", "effacer", "\n", "Valider", ""};
static const char *D_REAL[] = {"7", "8", "9", "\n", "4", "5", "6", "\n", "1", "2", "3", "\n", ",", "0", "effacer", "\n", "Valider", ""};
static const char *D_BOTH[] = {"7", "8", "9", "\n", "4", "5", "6", "\n", "1", "2", "3", "\n", "-", ",", "0", "effacer", "\n", "Valider", ""};
static const char *D_ADDR[] = {"7", "8", "9", "\n", "4", "5", "6", "\n", "1", "2", "3", "\n", ".", "0", "effacer", "\n", "Valider", ""};
static const char *D_TIME[] = {"7", "8", "9", "s", "\n", "4", "5", "6", "min", "\n", "1", "2", "3", "h", "\n", "0", "effacer", "\n", "Valider", ""};
static size_t limit(const Field &f) { return f.kind == Text || f.kind == Secret ? f.hi : f.kind == Key || f.kind == Psk ? 44 : f.kind == Addr ? 15 : 10; }
static void padSet(const Field &f)
{
    if (wordy(f)) {
        lv_buttonmatrix_set_map(pad, KB[letters]);
        static const uint8_t W[5] = {3, 3, 5, 4, 4};
        for (int k = 0; k < 5; k++) lv_buttonmatrix_set_button_width(pad, 40 + k, W[k]);
        lv_buttonmatrix_set_button_ctrl(pad, 44, LV_BUTTONMATRIX_CTRL_CHECKED);
        return;
    }
    const char **m = f.kind == Time ? D_TIME : f.kind == Addr ? D_ADDR : f.kind == Real ? f.lo < 0 ? D_BOTH : D_REAL : f.lo < 0 ? D_SIGN : D_NUM;
    lv_buttonmatrix_set_map(pad, m);
    uint32_t i = 0;
    for (const char **p = m; **p; p++) {
        if (**p == '\n') continue;
        const bool on = !strcmp(*p, "Valider") || (f.kind == Time && !strcmp(*p, unit == 2 ? "h" : unit ? "min" : "s"));
        if (on) lv_buttonmatrix_set_button_ctrl(pad, i, LV_BUTTONMATRIX_CTRL_CHECKED);
        if (f.kind == Time && (!strcmp(*p, "0") || !strcmp(*p, "effacer"))) lv_buttonmatrix_set_button_width(pad, i, !strcmp(*p, "0") ? 3 : 1);
        i++;
    }
}
static std::string entryCheck(Val &o) // o : valeur saisie ; rend un texte si elle ne convient pas
{
    const Field &f = fieldOf(section, field);
    o = Val();
    switch (f.kind) {
    case Text:
        if (SECTIONS[section].kind == Owner && entry.find_first_not_of(' ') == std::string::npos) return "Ce nom ne peut pas rester vide.";
        o.d = entry;
        return "";
    case Secret: o.d = entry; return "";
    case Key: case Psk:
        if (entry.empty()) return "";
        if (!decode(entry, o.d)) return "Ce n'est pas une clé en base64.";
        if (f.kind == Key ? o.d.size() != 32 : o.d.size() != 1 && o.d.size() != 16 && o.d.size() != 32) return f.kind == Key ? "Une clé publique fait 44 caractères." : "Une clé de canal fait 24 ou 44 caractères.";
        return "";
    case Addr: {
        if (entry.empty()) return "";
        unsigned a[4];
        char rest;
        if (sscanf(entry.c_str(), "%3u.%3u.%3u.%3u%c", a, a + 1, a + 2, a + 3, &rest) != 4 || a[0] > 255 || a[1] > 255 || a[2] > 255 || a[3] > 255) return "Quatre nombres de 0 à 255, séparés par des points.";
        o.v = a[0] | a[1] << 8 | a[2] << 16 | (uint32_t)a[3] << 24;
        return "";
    }
    default: break;
    }
    std::string s = entry;
    for (auto &c : s) if (c == ',') c = '.';
    char *e = nullptr;
    double x = strtod(s.c_str(), &e);
    if (!s.empty() && (*e || e == s.c_str())) return "Ce n'est pas un nombre.";
    if (f.kind == Time) x *= unit == 2 ? 3600 : unit ? 60 : 1;
    o.v = f.kind == Real ? bitsOf((float)x) : (uint64_t)(int64_t)x;
    for (auto &c : choices(f)) if (c.v == o.v) return "";
    if (x >= f.lo && x <= f.hi) return "";
    if (s.empty()) return "Saisissez une valeur.";
    if (f.kind == Time) return f.hi == ANY ? "Au moins " + duration(f.lo) + "." : "Entre " + duration(f.lo) + " et " + duration(f.hi) + ".";
    return "Entre " + std::to_string(f.lo) + " et " + std::to_string(f.hi) + f.unit + ".";
}
static void entryTexts(void)
{
    if (!lEntry) return;
    const Field &f = fieldOf(section, field);
    std::string t = entry;
    if (f.kind == Secret && !clear_) { t = ""; for (char c : entry) if (((uint8_t)c & 0xC0) != 0x80) t += "•"; }
    if (f.kind == Time && !t.empty()) t += unit == 2 ? " h" : unit ? " min" : " s";
    if (!wordy(f) && f.kind != Time && !t.empty()) t += f.unit;
    const bool empty = t.empty();
    if (empty) t = f.kind == Secret ? original(section, number, field).d.empty() ? "Aucun mot de passe" : "Inchangé" : wordy(f) ? "Votre texte" : f.kind == Addr ? "192.168.0.10" : "0";
    lv_label_set_text(lEntry, t.c_str());
    lv_obj_set_style_text_opa(lEntry, empty ? LV_OPA_40 : LV_OPA_COVER, 0);
    lv_obj_t *z = lv_obj_get_parent(lEntry);
    lv_obj_update_layout(z);
    const int w = lv_obj_get_width(z), tw = wide(t, F25);
    if (caret) { // une ligne : la fin reste visible
        const int x = empty ? 7 : tw + 6 > w ? w - tw - 6 : 0;
        lv_obj_set_x(lEntry, x);
        lv_obj_set_x(caret, empty ? 0 : x + tw + 2);
    } else lv_obj_scroll_to_y(z, LV_COORD_MAX, LV_ANIM_OFF);
    if (lHint) {
        std::string n = f.note ? f.note : f.kind == Num && f.lo > 1 ? "De " + std::to_string(f.lo) + " à " + std::to_string(f.hi) + "." : "";
        lv_label_set_text(lHint, entryError.empty() ? n.c_str() : entryError.c_str());
        lv_obj_set_style_text_color(lHint, C(entryError.empty() ? SOFT : BAD), 0);
    }
    if (lCount) lv_label_set_text(lCount, (std::to_string(entry.size()) + " / " + std::to_string(limit(f))).c_str());
}
static void entryStart(void)
{
    const Field &f = fieldOf(section, field);
    const Val v = value(section, number, field);
    entry = entryError = "";
    clear_ = false;
    replace = true;
    letters = SECTIONS[section].kind == Owner ? 1 : 0;
    unit = v.v && v.v % 60 ? 0 : v.v % 3600 ? 1 : 2;
    if (!v.v && f.lo < 3600) unit = 1;
    switch (f.kind) {
    case Text: entry = v.d; break;
    case Secret: if (edited(section, number, field)) entry = v.d; break;
    case Key: entry = encode(v.d); break;
    case Psk: if (v.d.size() > 1) entry = encode(v.d); break;
    case Addr: if (v.v) entry = address(v.v); break;
    case Real: if (v.v) entry = decimal(realOf(v.v)); break;
    case Time: if (v.v && v.v < 0x7fffffff) entry = std::to_string(v.v / (unit == 2 ? 3600 : unit ? 60 : 1)); break;
    default: if (v.v) entry = std::to_string((int64_t)v.v);
    }
}
static void insert(const std::string &s) // frappe ou texte colle : garde ce qui convient a ce reglage
{
    const Field &f = fieldOf(section, field);
    if (replace && (!wordy(f) || (s.size() > 4 && (f.kind == Key || f.kind == Psk)))) entry = ""; // une cle collee remplace la precedente
    replace = false;
    entryError = "";
    size_t i = 0;
    if (s.size() > 1 && entry.empty()) while (i < s.size() && (uint8_t)s[i] <= 32) i++; // blancs copies avec le texte
    while (i < s.size()) {
        const uint8_t c = s[i];
        const size_t n = c < 0x80 ? 1 : c >> 5 == 6 ? 2 : c >> 4 == 14 ? 3 : c >> 3 == 30 ? 4 : 1;
        const std::string x = s.substr(i, n);
        i += n;
        bool ok = c >= 32 && c != 127;
        const bool digit = c >= '0' && c <= '9';
        if (f.kind == Key || f.kind == Psk) ok = c != ' ' && c < 128 && (strchr(B64, c) || strchr("=-_", c));
        else if (f.kind == Addr) ok = digit || c == '.';
        else if (f.kind == Num || f.kind == Time) ok = digit || (c == '-' && f.lo < 0 && entry.empty());
        else if (f.kind == Real) ok = digit || (c == '-' && f.lo < 0 && entry.empty()) || ((c == ',' || c == '.') && entry.find(',') == std::string::npos);
        if (!ok || !c) continue;
        if (entry.size() + n > limit(f)) { entryError = "Longueur maximale atteinte."; break; }
        entry += f.kind == Real && c == '.' ? "," : x;
    }
}
static void erase(void)
{
    entryError = "";
    replace = false;
    while (entry.size() && ((uint8_t)entry.back() & 0xC0) == 0x80) entry.pop_back();
    if (entry.size()) entry.pop_back();
}
static void onPad(lv_event_t *e)
{
    lv_obj_t *o = (lv_obj_t *)lv_event_get_target(e);
    const uint32_t i = lv_buttonmatrix_get_selected_button(o);
    if (i == LV_BUTTONMATRIX_BUTTON_NONE) return;
    const std::string s = lv_buttonmatrix_get_button_text(o, i);
    const Field &f = fieldOf(section, field);
    if (s == "Valider") { P::ask(K_VALID); return; }
    if (s == "effacer") erase();
    else if (s == "ABC" || s == "abc" || s == "#+=") { letters = s == "ABC" ? 1 : s == "abc" ? 0 : 2; padSet(f); return; }
    else if (f.kind == Time && (s == "s" || s == "min" || s == "h")) { unit = s == "h" ? 2 : s == "min" ? 1 : 0; replace = false; entryError = ""; padSet(f); }
    else insert(s);
    entryTexts();
}
static void entryPage(void)
{
    const Field &f = fieldOf(section, field);
    head(f.name, 468);
    const bool tall = f.kind == Text && f.hi > 64, words = f.kind == Text || f.kind == Secret;
    const int extra = EXT, side = f.kind == Secret ? 100 : 52, h = tall ? 92 + (extra > 260 ? 120 : 0) : 56;
    lv_obj_t *d = P::box(P::scr(), 12, 60, 456, h, DEEP, 12);
    lv_obj_set_style_border_width(d, 2, 0);
    lv_obj_set_style_border_color(d, P::lum(), 0);
    lv_obj_t *z = P::box(d, 14, tall ? 9 : 28 - line(F25) / 2 - 2, 456 - 28 - side, tall ? h - 18 : line(F25) + 4, DEEP, 0);
    lEntry = P::text(z, 0, 2, 0, tall ? F21 : F25, C(TXT), "");
    if (tall) {
        lv_obj_add_flag(z, LV_OBJ_FLAG_SCROLLABLE);
        lv_obj_set_scroll_dir(z, LV_DIR_VER);
        lv_label_set_long_mode(lEntry, LV_LABEL_LONG_WRAP);
        lv_obj_set_width(lEntry, 456 - 28 - side);
    } else {
        lv_label_set_long_mode(lEntry, LV_LABEL_LONG_CLIP);
        lit(caret = P::box(z, 0, 3, 2, line(F25) - 2, 0, 0));
    }
    if (f.kind == Secret) chip(d, 456 - 98, 9, 88, 38, clear_ ? "Cacher" : "Voir", K_EYE, false);
    else {
        lv_obj_t *x = P::box(d, 456 - 50, tall ? 8 : 6, 44, 44, DEEP, 22);
        P::tap(x, K_CLEAR);
        P::text(x, 0, 22 - line(I28) / 2, 44, I28, C(SOFT), "\uE1B2", LV_TEXT_ALIGN_CENTER);
    }
    int y = 60 + h + 7;
    lHint = P::text(P::scr(), 16, y, 0, F18, C(SOFT), "");
    lv_label_set_long_mode(lHint, LV_LABEL_LONG_WRAP);
    lv_obj_set_width(lHint, words ? 350 : 448);
    if (words) lCount = P::text(P::scr(), 376, y, 88, F18, C(SOFT), "", LV_TEXT_ALIGN_RIGHT);
    lv_point_t q;
    lv_text_get_size(&q, f.note ? f.note : " ", F18, 0, 0, words ? 350 : 448, LV_TEXT_FLAG_NONE);
    y += q.y + 8;
    // Raccourcis : coller, puis les valeurs usuelles
    std::vector<std::pair<std::string, int>> l;
    if (wordy(f) || f.kind == Addr) l.push_back({"Coller", K_PASTE});
    if ((f.kind == Secret || f.kind == Key) && !value(section, number, field).d.empty()) l.push_back({"Supprimer", K_PRESET + 29});
    const std::vector<Choice> c = choices(f);
    for (size_t k = 0; k < c.size(); k++) l.push_back({c[k].name, K_PRESET + (int)k});
    const Val v = value(section, number, field);
    int x = 12;
    for (auto &p : l) {
        const int w = wide(p.first, F18) + 24, k = p.second - K_PRESET;
        if (x + w > 468) { x = 12; y += 42; }
        chip(P::scr(), x, y, w, 36, p.first, p.second, k >= 0 && k < (int)c.size() && c[k].v == v.v && c[k].d == v.d);
        x += w + 7;
    }
    if (!l.empty()) y += 46;
    const int full = words || wordy(f) ? 298 : 300, room = 474 + extra - y, high = room < full ? room : full;
    pad = lv_buttonmatrix_create(P::scr());
    lv_obj_remove_style_all(pad);
    lv_obj_set_pos(pad, 8, 474 + extra - high);
    lv_obj_set_size(pad, 464, high);
    lv_obj_set_style_pad_gap(pad, wordy(f) ? 5 : 7, 0);
    lv_obj_set_style_text_font(pad, F25, LV_PART_ITEMS);
    lv_obj_set_style_text_color(pad, C(TXT), LV_PART_ITEMS);
    lv_obj_set_style_bg_color(pad, C(0x202428), LV_PART_ITEMS);
    lv_obj_set_style_bg_opa(pad, LV_OPA_COVER, LV_PART_ITEMS);
    lv_obj_set_style_radius(pad, wordy(f) ? 8 : 12, LV_PART_ITEMS);
    lv_obj_set_style_bg_color(pad, C(0x46535d), (lv_style_selector_t)(LV_PART_ITEMS | LV_STATE_PRESSED));
    lv_obj_set_style_bg_color(pad, P::lum(), (lv_style_selector_t)(LV_PART_ITEMS | LV_STATE_CHECKED));
    lv_obj_set_style_text_color(pad, C(DARK), (lv_style_selector_t)(LV_PART_ITEMS | LV_STATE_CHECKED));
    padSet(f);
    lv_obj_add_event_cb(pad, onPad, LV_EVENT_VALUE_CHANGED, nullptr);
    entryTexts();
}

// ---------------------------------------------------------------- enregistrement
static void reviewPage(void)
{
    head("Modifications", 468);
    const std::string stop = problem();
    lv_obj_t *b = list(64);
    const int top = stop.empty() ? 0 : notice(b, 0, "\uE07B", BAD, 0x2a1613, stop);
    lv_obj_t *c = P::box(b, 12, top, 456, 10, CARD, 14);
    int y = 0;
    for (size_t k = 0; k < edits.size(); k++) {
        const Edit &e = edits[k];
        const Field &f = fieldOf(e.section, e.field);
        lv_obj_t *r = P::box(c, 0, y, 456, 10, CARD, 14);
        const std::string a = shown(e.section, e.field, e.was, false), z = shown(e.section, e.field, e.now, true);
        int h = 11;
        h += para(r, 16, h, 372, F18, C(SOFT), where(e.section, e.number) + (where(e.section, e.number) == f.name ? "" : ", " + std::string(f.name))) + 1;
        const int wa = wide(a, F21), wz = wide(z, F21);
        const bool one = wa + wz + 34 <= 372;
        P::text(r, 16, h, one ? wa + 2 : 372, F21, C(TXT), a);
        if (!one) h += line(F21) + 1;
        const int x = one ? 16 + wa + 6 : 12;
        P::text(r, x, h + (line(F21) - line(I20)) / 2, 22, I20, C(SOFT), "\uE073");
        P::text(r, x + 24, h, 388 - x - 24, F21, P::lum(), z);
        h += line(F21) + 11;
        lv_obj_t *u = P::box(r, 402, h / 2 - 22, 44, 44, CARD, 22);
        P::tap(u, K_UNDO + (int)k);
        P::text(u, 0, 22 - line(I20) / 2, 44, I20, C(SOFT), "\uE1B2", LV_TEXT_ALIGN_CENTER);
        lv_obj_set_height(r, h);
        if (y) P::box(c, 16, y, 424, 1, RULE, 0);
        y += h;
    }
    lv_obj_set_height(c, y);
    y += top + 10;
    for (auto &s : risks()) y = notice(b, y, "\uE193", WARN, 0x29210f, s);
    y += 4;
    y += para(b, 28, y, 424, F18, C(SOFT), "L'appareil redémarre, puis MeshLink relit ses réglages pour les vérifier : environ 30 secondes.");
    listEnd(b, y, reviewAt);
    P::box(P::scr(), 0, 416 + EXT, 480, 64, DEEP, 0);
    P::box(P::scr(), 0, 416 + EXT, 480, 1, RULE, 0);
    P::key(12, 426 + EXT, 176, 46, "Tout annuler", K_FORGET, F21);
    lv_obj_t *k = P::key(200, 426 + EXT, 268, 46, "Enregistrer", stop.empty() ? K_SAVE : K_REVIEW, F21, stop.empty());
    if (!stop.empty()) lv_obj_set_style_text_color(lv_obj_get_child(k, 0), C(0x5f6a72), 0);
}
static void emblem(int y, const char *icon, lv_color_t col)
{
    lv_obj_t *o = P::box(P::scr(), 204, y, 72, 72, CARD, 36);
    P::text(o, 0, 36 - line(I28) / 2, 72, I28, col, icon, LV_TEXT_ALIGN_CENTER);
}
static void confirmPage(void)
{
    const Action &a = ACTIONS[action];
    head("Meshtastic", 468);
    const int y = 84 + EXT / 4;
    emblem(y, a.icon, a.grave ? C(BAD) : P::lum());
    P::text(P::scr(), 24, y + 88, 432, F25, C(TXT), a.name, LV_TEXT_ALIGN_CENTER);
    para(P::scr(), 34, y + 126, 412, F21, C(SOFT), a.text, LV_TEXT_ALIGN_CENTER);
    P::key(12, 408 + EXT, 150, 60, "Annuler", K_BACK, F21);
    lv_obj_t *k = P::key(174, 408 + EXT, 294, 60, a.button, K_ACT, F21, !a.grave);
    if (a.grave) lv_obj_set_style_bg_color(k, C(0xa8301c), 0);
}
static void busyPage(void)
{
    head("Meshtastic", 468, doing == J_READ);
    const int y = 150 + EXT / 4;
    lStep = P::text(P::scr(), 12, y, 456, F25, C(TXT), gatewayStep(), LV_TEXT_ALIGN_CENTER);
    lv_obj_t *t = P::box(P::scr(), 90, y + 54, 300, 6, CHIP, 3);
    lit(mover = P::box(t, 0, 0, 84, 6, 0, 3));
    para(P::scr(), 34, y + 84, 412, F21, C(SOFT), doing == J_READ ? "Quelques secondes." : doing == J_WRITE ? "Environ 30 secondes. Laissez MeshLink ouvert." : "Laissez MeshLink ouvert.", LV_TEXT_ALIGN_CENTER);
}
static void donePage(void)
{
    const bool ok = result.empty(), all = notKept.empty() && denied.empty() && !account;
    seenDone = true;
    head("Meshtastic", 468);
    const int y = 78 + EXT / 4;
    emblem(y, ok ? all ? "\uE226" : "\uE193" : "\uE07B", C(ok ? all ? GOOD : WARN : BAD));
    std::string t = ok ? doing == J_WRITE ? all ? "Enregistré et vérifié" : saved > 0 ? "Enregistré en partie" : "Non enregistré" : "C'est fait" : doing == J_READ ? "Lecture impossible" : doing == J_WRITE ? "Enregistrement incomplet" : "Ordre non exécuté", s = result;
    if (ok && doing == J_WRITE) {
        size_t left = account ? 2 : 4; // sept lignes au plus, au-dessus de la touche
        auto tell = [&](const char *what, const std::vector<std::string> &l) {
            if (l.empty()) return;
            if (left) s += (s.empty() ? "" : "\n") + std::string(what);
            for (size_t i = 0; i < l.size(); i++) { if (!left) { s += "…"; break; } s += "\n" + l[i]; left--; }
        };
        if (all) s = "L'appareil a redémarré. Ses réglages ont été relus : ils sont conformes.";
        if (account) s = "L'appareil n'a pas pu se relier au serveur Internet avec ces réglages : il les a refusés. Ils restent en attente ici, pour les corriger.";
        tell(account ? "Refusé aussi :" : "Refusé par l'appareil. Ces réglages restent en attente ici, pour les corriger :", denied);
        tell("L'appareil a gardé une autre valeur :", notKept);
    } else if (ok && doing == J_ORDER) s = ACTIONS[action].after;
    P::text(P::scr(), 24, y + 88, 432, F25, C(TXT), t, LV_TEXT_ALIGN_CENTER);
    para(P::scr(), 34, y + 126, 412, F21, C(SOFT), s, LV_TEXT_ALIGN_CENTER);
    if (ok) P::key(12, 408 + EXT, 456, 60, "Continuer", K_NEXT, F21, true);
    else {
        P::key(12, 408 + EXT, 222, 60, "Retour", K_BACK, F21);
        P::key(246, 408 + EXT, 222, 60, "Réessayer", K_RETRY, F21, true);
    }
}
void paramsPage(void)
{
    lStep = mover = lEntry = caret = lHint = lCount = pad = toastBox = nullptr;
    switch (page) {
    case P_FIELDS: fieldsPage(); break;
    case P_CHANNELS: channelsPage(); break;
    case P_CHOOSE: choosePage(); break;
    case P_ENTRY: entryPage(); break;
    case P_REVIEW: reviewPage(); break;
    case P_CONFIRM: confirmPage(); break;
    case P_BUSY: busyPage(); break;
    case P_DONE: donePage(); break;
    default: menuPage();
    }
}

// ---------------------------------------------------------------- echanges avec l'appareil
static void go(int p) { page = p; face->show(RadioFace::Device); }
static void launch(int what, std::function<std::string(void)> f)
{
    if (state) return;
    if (job.joinable()) job.join();
    doing = what;
    notKept.clear();
    denied.clear();
    account = false;
    seenDone = false;
    page = P_BUSY;
    if (demo) { result = "Démonstration : rien n'est envoyé à un appareil."; state = 2; return; }
    state = 1;
    job = std::thread([f]() { result = f(); state = 2; });
}
static int blueSection(void) { int s, i; return find(Config, 7, 1, 0, s, i) && seen(s) ? s : -1; }
static int home(void) // page de depart : le menu, ou la rubrique Bluetooth
{
    const int s = direct ? blueSection() : -1;
    if (s < 0) { direct = false; return P_MENU; }
    section = s;
    number = SECTIONS[s].number;
    fieldsAt = 0;
    return P_FIELDS;
}
static void read(void) { launch(J_READ, []() { return deviceRead(mesh, got); }); }
static void adopt(void) // les valeurs lues remplacent les precedentes ; les modifications en attente restent
{
    if (dev.number != got.number) edits.clear();
    dev = got;
    known = true;
    readAt = lv_tick_get();
    const time_t t = time(nullptr);
    strftime(readHour, sizeof(readHour), "%H:%M", localtime(&t));
    if (blueSection() >= 0) mesh.blue = original(blueSection(), 7, 0).v != 0;
    for (size_t i = edits.size(); i--;) {
        Edit &e = edits[i];
        e.was = original(e.section, e.number, e.field);
        if (e.was == e.now) edits.erase(edits.begin() + i);
    }
}
static void finish(void)
{
    if (job.joinable()) job.join();
    state = 0;
    page = P_DONE;
    if (result.empty()) {
        if (doing == J_READ) { adopt(); page = home(); }
        if (doing == J_WRITE) {
            const std::vector<Edit> was = edits;
            edits.clear();
            adopt();
            saved = (int)was.size();
            for (size_t i = 0; i < lost.size(); i++) {
                if (i && owners[lost[i].change] == owners[lost[i - 1].change]) continue;
                Edit e = was[owners[lost[i].change]];
                const Field &f = fieldOf(e.section, e.field);
                e.was = original(e.section, e.number, e.field);
                const std::string name = where(e.section, e.number) + ", " + f.name;
                saved--;
                if (!lost[i].refused) { notKept.push_back(name + " : " + (f.kind == Secret || f.kind == Renew ? "inchangé" : shown(e.section, e.field, e.was, false))); continue; }
                edits.push_back(e);
                if (SECTIONS[e.section].kind == Module && e.number == 1) account = true;
                else denied.push_back(name);
            }
        }
        if (doing == J_ORDER && ACTIONS[action].then) { known = false; edits.clear(); }
    }
    if (face->current() == RadioFace::Device) face->show(RadioFace::Device);
}
static void leave(void) { direct = false; page = P_MENU; menuAt = 0; face->show((RadioFace::View)origin); }
static void open(bool blue)
{
    const int v = face->current();
    if ((v >= RadioFace::Set1 && v <= RadioFace::Set5) || v == RadioFace::App) origin = v;
    direct = blue;
    if (state) page = P_BUSY;
    else if (page == P_DONE && !seenDone) {} // resultat d'un travail fini entre-temps
    else if (known && (!edits.empty() || demo || lv_tick_get() - readAt < 600000)) page = home();
    else { menuAt = 0; read(); }
    face->show(RadioFace::Device);
}
static void back(void)
{
    switch (page) {
    case P_MENU: if (edits.empty()) leave(); else { reviewAt = 0; go(P_REVIEW); } break; // ne pas quitter sans avoir choisi
    case P_FIELDS:
        if (direct) { if (edits.empty()) leave(); else { reviewAt = 0; go(P_REVIEW); } }
        else go(SECTIONS[section].kind == Channel ? P_CHANNELS : P_MENU);
        break;
    case P_CHOOSE: go(P_FIELDS); break;
    case P_ENTRY: go(fieldOf(section, field).kind == Psk ? P_CHOOSE : P_FIELDS); break;
    case P_BUSY: if (doing == J_READ) leave(); break; // la lecture continue
    case P_DONE: if (known) go(home()); else leave(); break;
    default: go(home());
    }
}
static void pick(int k)
{
    const Field &f = fieldOf(section, field);
    int on;
    const std::vector<Choice> l = listed(on);
    if (k >= (int)l.size()) return;
    Val v = value(section, number, field);
    if (f.kind == Renew) v = l[k].v ? Val() : original(section, number, field);
    else if (f.kind == Psk) switch (l[k].v) {
        case Z_NONE: v.d = ""; break;
        case Z_DEFAULT: if (v.d.size() != 1 || !v.d[0]) v.d = std::string(1, 1); break;
        case Z_NOW: v = original(section, number, field); break;
        case Z_NEW: { std::random_device r; v.d = ""; for (int i = 0; i < 32; i++) v.d += (char)r(); break; }
        case Z_TYPE: entryStart(); go(P_ENTRY); return;
        default: appCopy(encode(v.d), true); toast("Clé copiée"); return;
    } else v.v = l[k].v;
    set(section, number, field, v);
    after(section, number, field);
    go(P_FIELDS);
}
static void touch(int i, int k)
{
    const Field &f = fieldOf(section, i);
    Val v = value(section, number, i);
    const std::vector<Choice> l = choices(f);
    field = i;
    if (f.kind == Show) { appCopy(encode(v.d), false); toast("Clé copiée"); return; }
    if (f.kind == Bool || f.kind == Not) v.v = v.v ? 0 : SECTIONS[section].kind == Channel && f.path[0] == 3 ? 2 : 1;
    else if (inlined(f, l)) { if (k >= (int)l.size()) return; v.v = f.kind == Bits ? v.v ^ l[k].v : l[k].v; }
    else if (f.kind == Pick || f.kind == Psk || f.kind == Renew) { chooseAt = 0; go(P_CHOOSE); return; }
    else { entryStart(); go(P_ENTRY); return; }
    set(section, number, i, v);
    after(section, number, i);
    if (SECTIONS[section].kind == Config && number == 7 && f.path[0] == 1 && v.v && fixedPin() && (at(Config, 7, 3).v < 100000 || at(Config, 7, 3).v == PLANT)) { // en marche : demander tout de suite un mot de passe
        int s;
        if (find(Config, 7, 3, 0, s, field)) { entryStart(); entry = ""; go(P_ENTRY); return; }
    }
    go(P_FIELDS);
}
void paramsPress(int c)
{
    if (c == K_OPEN || c == K_BLUE) { open(c == K_BLUE); return; }
    if (state && c != K_BACK) return;
    if (c >= K_FIELD) { if ((c - K_FIELD) / 64 < SECTIONS[section].n) touch((c - K_FIELD) / 64, (c - K_FIELD) % 64); return; }
    if (c >= K_UNDO) {
        if (c - K_UNDO < (int)edits.size()) edits.erase(edits.begin() + (c - K_UNDO));
        go(edits.empty() ? home() : P_REVIEW);
        return;
    }
    if (c >= K_PICK) { pick(c - K_PICK); return; }
    if (c >= K_PRESET) { // valeur usuelle : prise tout de suite
        const std::vector<Choice> l = choices(fieldOf(section, field));
        Val v;
        if (c - K_PRESET < (int)l.size()) { v.v = l[c - K_PRESET].v; v.d = l[c - K_PRESET].d; }
        set(section, number, field, v);
        go(P_FIELDS);
        return;
    }
    if (c >= K_ACTION) { action = c - K_ACTION; go(P_CONFIRM); return; }
    if (c >= K_CHANNEL) { section = CHANNELS; number = c - K_CHANNEL; fieldsAt = 0; go(P_FIELDS); return; }
    if (c >= K_SECTION) {
        section = c - K_SECTION;
        number = SECTIONS[section].number;
        fieldsAt = channelsAt = 0;
        go(section == CHANNELS ? P_CHANNELS : P_FIELDS);
        return;
    }
    switch (c) {
    case K_BACK: back(); break;
    case K_REREAD: read(); face->show(RadioFace::Device); break;
    case K_REVIEW: if (page != P_REVIEW) { reviewAt = 0; go(P_REVIEW); } break;
    case K_SAVE:
        if (edits.empty() || !problem().empty()) break;
        { const std::vector<Change> l = changes(owners); const uint32_t who = dev.number; launch(J_WRITE, [l, who]() { return deviceWrite(mesh, who, l, got, lost); }); }
        face->show(RadioFace::Device);
        break;
    case K_FORGET: edits.clear(); go(home()); break;
    case K_NEXT:
        if (doing == J_ORDER && ACTIONS[action].then == 1) { read(); face->show(RadioFace::Device); }
        else if (direct) leave();
        else if (known) go(P_MENU);
        else leave();
        break;
    case K_RETRY:
        if (doing == J_WRITE) go(P_REVIEW);
        else if (doing == J_ORDER) go(P_CONFIRM);
        else { read(); face->show(RadioFace::Device); }
        break;
    case K_VALID: {
        if (page != P_ENTRY) break;
        Val v;
        entryError = entryCheck(v);
        if (!entryError.empty()) { entryTexts(); break; }
        if (fieldOf(section, field).kind == Secret && entry.empty()) v = original(section, number, field); // rien de saisi : garder le mot de passe
        set(section, number, field, v);
        go(P_FIELDS);
        break;
    }
    case K_PASTE: appPaste(); break;
    case K_EYE: clear_ = !clear_; go(P_ENTRY); break;
    case K_CLEAR: entry = entryError = ""; replace = false; entryTexts(); break;
    case K_ACT: { const Action &a = ACTIONS[action]; const uint32_t who = dev.number; launch(J_ORDER, [&a, who]() { return deviceOrder(mesh, who, a.order, a.value, a.restarts); }); face->show(RadioFace::Device); break; }
    }
}
void paramsTyped(const char *s)
{
    if (page != P_ENTRY) return;
    if (*s == '\r') { P::ask(K_VALID); return; }
    if (!*s) entryError = "Le presse-papiers est vide.";
    else if (*s == '\b') erase();
    else insert(s);
    entryTexts();
}
void paramsLoop(void)
{
    if (state == 2) finish();
    if (face->current() != RadioFace::Device) return;
    const uint32_t t = lv_tick_get();
    if (page == P_BUSY && mover) {
        lv_obj_set_x(mover, (int)(108 - 108 * cosf(t % 2400 * 6.2831853f / 2400)));
        const std::string s = gatewayStep();
        if (s != lv_label_get_text(lStep)) lv_label_set_text(lStep, s.c_str());
    }
    if (caret) { const lv_opa_t o = t % 1100 < 600 ? LV_OPA_COVER : LV_OPA_TRANSP; if (lv_obj_get_style_bg_opa(caret, LV_PART_MAIN) != o) lv_obj_set_style_bg_opa(caret, o, 0); }
    if (toastBox && (int32_t)(t - toastEnd) > 0) { lv_obj_delete(toastBox); toastBox = nullptr; }
}
int paramsState(void) { return state ? 2 : !edits.empty() || (page == P_ENTRY && face && face->current() == RadioFace::Device) ? 1 : 0; }
void paramsClose(void)
{
    deviceLeave();
    if (job.joinable()) job.join();
}

// ---------------------------------------------------------------- appareil fictif, images et controles
void paramsDemo(bool all)
{
    demo = known = true;
    dev = Device();
    dev.version = all ? "2.7.26" : "2.6.11";
    dev.level = all ? 20726 : 20611;
    dev.number = 1;
    dev.hardware = 9;
    dev.excluded = all ? 0 : 0x40 | 0x80 | 0x100 | 0x1000; // ceux qui manquent au RAK4631
    dev.ethernet = dev.bluetooth = dev.stops = true;
    dev.wifi = all;
    strcpy(readHour, "10:42");
    std::string key;
    for (int i = 0; i < 32; i++) key += (char)(i * 37 + 91);
    auto p = [](int k, int n, const In &m) { dev.part[{k, n}] = m.bytes(); };
    p(Owner, 0, In().str(2, "F0ABC").str(3, "ABCG"));
    static const char *N[3] = {"Fr_Balise", "Fr_EMCOM", "Fr_BlaBla"};
    for (int i = 0; i < 8; i++) {
        In c = In().set(1, i);
        if (i < 3) c.msg(2, In().str(2, std::string(1, 1)).str(3, N[i]).set(5, 1).set(6, 1).msg(7, In().set(1, i ? 0 : 13))).set(3, i ? 2 : 1);
        p(Channel, i, c);
    }
    p(Config, 1, In().set(7, 10800).str(11, "CET-1CEST,M3.5.0,M10.5.0/3"));
    p(Config, 2, In().set(1, 43200).set(2, 1).set(3, 1).set(7, 811).set(13, 2));
    p(Config, 3, In());
    p(Config, 4, In().set(6, 1).str(5, "meshtastic.pool.ntp.org"));
    p(Config, 5, In().set(1, 60));
    p(Config, 6, In().set(1, 1).set(2, 7).set(7, 3).set(8, 3).set(9, 1).set(10, 27).set(13, 1).real(14, 869.4625f).set(105, 1));
    p(Config, 7, In().set(1, 1).set(2, 1).set(3, 123456));
    p(Config, 8, In().str(1, key).str(2, "*").set(5, 1));
    p(Module, 1, In().set(1, 1).str(2, "mqtt.gaulix.fr").str(3, "f0abc").str(4, "*").str(8, "msh/EU_868").set(10, 1).msg(11, In().set(1, 3600).set(2, 13).set(3, 1)));
    for (int i = 2; i <= (all ? 16 : 13); i++) p(Module, i, In());
    p(Module, 6, In().set(1, 3600));
    p(Module, 10, In().set(1, 1).set(2, 14400));
    if (all) { p(Canned, 0, In().str(1, "Bonjour|Bien reçu|73")); p(Ringtone, 0, In().str(1, "essai:d=4,o=5,b=120:c,e,g")); }
}
static void visit(int s, int n = -1) { section = s; number = n < 0 ? SECTIONS[s].number : n; fieldsAt = 0; page = P_FIELDS; }
static bool visit(int kind, int num, int a, int b, int p) // sur un reglage precis
{
    int s, i;
    if (!find(kind, num, a, b, s, i)) return false;
    visit(s, num);
    field = i;
    page = p;
    chooseAt = 0;
    if (p == P_ENTRY) entryStart();
    return true;
}
bool paramsPhoto(int i, std::string &name)
{
    static std::vector<std::pair<std::string, std::function<void(void)>>> l;
    if (l.empty()) {
        auto add = [](const std::string &n, std::function<void(void)> f) { l.push_back({n, f}); };
        add("menu", []() { page = P_MENU; menuAt = 0; });
        add("menu-suite", []() { page = P_MENU; menuAt = 360; });
        add("menu-fin", []() { page = P_MENU; menuAt = 5000; });
        for (int s = 0; s < SECTIONS_N; s++) {
            if (!seen(s)) continue;
            char n[40];
            snprintf(n, sizeof(n), "rubrique%02d", s);
            if (s == CHANNELS) { add(std::string(n) + "-liste", []() { section = CHANNELS; page = P_CHANNELS; }); add(n, [s]() { visit(s, 0); }); add(std::string(n) + "-2", [s]() { visit(s, 2); }); add(std::string(n) + "-5", [s]() { visit(s, 5); }); continue; }
            add(n, [s]() { visit(s); });
            add(std::string(n) + "-fin", [s]() { visit(s); fieldsAt = 5000; });
        }
        add("choix-role", []() { visit(Config, 1, 1, 0, P_CHOOSE); });
        add("choix-region", []() { visit(Config, 6, 7, 0, P_CHOOSE); });
        add("choix-cles", []() { visit(Config, 8, 2, 0, P_CHOOSE); });
        add("choix-canal", []() { visit(Channel, 1, 2, 2, P_CHOOSE); });
        add("saisie-nom", []() { visit(Owner, 0, 2, 0, P_ENTRY); });
        add("saisie-fuseau", []() { visit(Config, 1, 11, 0, P_ENTRY); });
        add("saisie-duree", []() { visit(Config, 2, 1, 0, P_ENTRY); });
        add("saisie-nombre", []() { visit(Config, 6, 10, 0, P_ENTRY); });
        add("saisie-frequence", []() { visit(Config, 6, 14, 0, P_ENTRY); });
        add("saisie-correction", []() { visit(Config, 6, 6, 0, P_ENTRY); });
        add("saisie-secret", []() { visit(Module, 1, 4, 0, P_ENTRY); insert("abcdef"); });
        add("saisie-adresse", []() { visit(Config, 4, 8, 1, P_ENTRY); });
        add("saisie-cle", []() { visit(Config, 8, 3, 0, P_ENTRY); insert("abc"); entryError = "Une clé publique fait 44 caractères."; });
        add("saisie-longue", []() { section = 13; number = 7; field = 0; page = P_ENTRY; entryStart(); });
        add("rubrique-modifiee", []() { put(Config, 6, 7, 2); put(Config, 6, 1, 0); int s, i; find(Config, 6, 1, 0, s, i); after(s, 6, i); visit(s); });
        add("menu-modifie", []() { put(Module, 1, 1, 0); put(Config, 1, 1, 5); page = P_MENU; menuAt = 0; });
        add("modifications", []() { page = P_REVIEW; reviewAt = 0; });
        add("modifications-fin", []() { page = P_REVIEW; reviewAt = 5000; });
        add("modifications-refus", []() { put(Config, 4, 7, 1); page = P_REVIEW; reviewAt = 0; });
        for (int a = 0; a < ACTIONS_N; a++) add("ordre" + std::to_string(a), [a]() { edits.clear(); action = a; page = P_CONFIRM; });
        add("attente", []() { doing = J_WRITE; page = P_BUSY; });
        add("fait", []() { doing = J_WRITE; result = ""; page = P_DONE; });
        add("fait-en-partie", []() { saved = 3; notKept = {"Position, Envoi de la position : 1 h", "LoRa, Puissance d'émission : 22 dBm"}; });
        add("refuse-compte", []() { saved = 0; notKept.clear(); account = true; });
        add("refuse-tout", []() { saved = 2; notKept = {"Position, Envoi de la position : 1 h"}; denied = {"Affichage, Unités"}; });
        add("echec", []() { notKept.clear(); denied.clear(); account = false; doing = J_READ; result = "Boîtier introuvable. Vérifiez qu'il est alimenté et que ce téléphone est sur le même réseau Wi-Fi."; });
    }
    if (i >= (int)l.size()) return false;
    name = l[i].first;
    l[i].second();
    face->show(RadioFace::Device);
    return true;
}
void paramsTests(const std::function<void(bool, const char *)> &ok)
{
    paramsDemo(true);
    // La table : numeros, choix, textes
    bool paths = true, names = true, values = true, drawn = true, bounds = true, codes = true;
    std::string bad;
    auto glyphs = [&](const std::string &s, const lv_font_t *f) {
        for (size_t i = 0; i < s.size();) {
            const uint8_t c = s[i];
            const int n = c < 0x80 ? 1 : c >> 5 == 6 ? 2 : c >> 4 == 14 ? 3 : 4;
            uint32_t u = n == 1 ? c : c & (0xFF >> (n + 1));
            for (int k = 1; k < n; k++) u = u << 6 | (s[i + k] & 63);
            i += n;
            lv_font_glyph_dsc_t g;
            if (u >= 32 && (!lv_font_get_glyph_dsc(f, &g, u, 0) || g.is_placeholder)) { drawn = false; if (bad.size() < 200) bad += " " + s; return; }
        }
    };
    int rows = 0;
    for (int s = 0; s < SECTIONS_N; s++) {
        const Section &q = SECTIONS[s];
        glyphs(q.icon, I28);
        glyphs(q.name, F21);
        codes &= q.n <= 20;
        for (int i = 0; i < q.n; i++, rows++) {
            const Field &f = q.f[i];
            paths &= f.path[0] > 0 && (!f.path[2] || f.path[1]);
            glyphs(f.name, F21);
            for (const char *t : {f.note, f.risk, f.unit}) if (t) glyphs(t, F18);
            const std::vector<Choice> l = choices(f);
            codes &= l.size() <= 60;
            if ((f.kind == Pick || f.kind == Bits) && l.size() < 2) values = false;
            if ((f.kind == Text || f.kind == Secret) && !f.hi) bounds = false;
            for (size_t a = 0; a < l.size(); a++) {
                glyphs(l[a].name, F21);
                glyphs(l[a].note, F18);
                values &= !l[a].name.empty();
                if (f.kind == Text) bounds &= (int)l[a].d.size() <= f.hi;
                for (size_t b = 0; b < a; b++) values &= !(l[a].v == l[b].v && l[a].d == l[b].d) && l[a].name != l[b].name;
            }
            for (int k = 0; k < i; k++) names &= strcmp(f.name, q.f[k].name) != 0 || (f.kind == Num && !strcmp(q.name, "?"));
            for (int k = 0; k < i; k++) paths &= !(f.other == q.f[k].other && f.nth == q.f[k].nth && !memcmp(f.path, q.f[k].path, 3));
        }
    }
    for (auto &a : ACTIONS) { glyphs(a.icon, I28); for (const char *t : {a.name, a.text, a.button, a.after}) glyphs(t, F21); }
    ok(paths && rows > 200, "reglages : numeros des champs");
    ok(names && codes, "reglages : noms distincts");
    ok(values && bounds, "reglages : choix et limites");
    ok(drawn, ("reglages : caracteres presents dans les polices" + bad).c_str());
    // Textes des valeurs
    ok(duration(43200) == "12 h" && duration(5400) == "1 h 30 min" && duration(90) == "1 min 30 s" && duration(0x7fffffff) == "Jamais", "durees");
    ok(decimal(869.4625f) == "869,4625" && decimal(-0.5) == "-0,5" && decimal(3) == "3", "nombres a virgule");
    std::string d;
    ok(encode("") == "" && encode("a") == "YQ==" && encode("ab") == "YWI=" && encode("abc") == "YWJj" && decode("YWJjZA==", d) && d == "abcd" && decode("YWJjZA", d) && d == "abcd" && !decode("YW?j", d) && !decode("YWJjZ", d), "base64");
    std::string k32(32, 7);
    ok(decode(encode(k32), d) && d == k32 && encode(k32).size() == 44, "cle de 32 octets");
    ok(address(0x0a00a8c0) == "192.168.0.10", "adresse reseau");
    // Saisies : valeur attendue, ou refus
    struct T { int kind, num, a, b; const char *typed; int unit; const char *want; };
    static const T L[] = {{Owner, 0, 2, 0, "F0ABC Paris", 0, "F0ABC Paris"}, {Owner, 0, 2, 0, "", 0, nullptr}, {Config, 2, 1, 0, "2", 2, "2 h"}, {Config, 2, 1, 0, "10", 0, nullptr}, {Config, 2, 1, 0, "0", 0, "Par défaut"}, {Config, 1, 7, 0, "30", 1, nullptr},
        {Config, 6, 10, 0, "20", 0, "20 dBm"}, {Config, 6, 10, 0, "15", 0, "15 dBm"}, {Config, 6, 10, 0, "31", 0, nullptr}, {Config, 6, 14, 0, "869,525", 0, "869,525 MHz"}, {Config, 6, 6, 0, "-0,01", 0, "-0,01 MHz"}, {Config, 6, 6, 0, "2", 0, nullptr},
        {Config, 7, 3, 0, "1234", 0, nullptr}, {Config, 7, 3, 0, "654321", 0, "654321"}, {Config, 4, 8, 1, "192.168.0.10", 0, "192.168.0.10"}, {Config, 4, 8, 1, "192.168.0", 0, nullptr}, {Config, 4, 8, 1, "192.168.0.300", 0, nullptr},
        {Config, 8, 3, 0, "BwcHBwcHBwcHBwcHBwcHBwcHBwcHBwcHBwcHBwcHBwc=", 0, "BwcHBwcHBwcH…"}, {Config, 8, 3, 0, "BwcH", 0, nullptr}, {Channel, 1, 2, 2, "AQ==", 0, "Par défaut"}, {Channel, 1, 2, 2, "BwcHBwcHBwcHBwcHBwcHBw==", 0, "128 bits, nouvelle"}, {Channel, 1, 2, 2, "BwcHBw==", 0, nullptr},
        {Module, 13, 3, 0, "-75", 0, "-75 dBm"}, {Module, 13, 3, 0, "5", 0, nullptr}};
    for (auto &t : L) {
        edits.clear();
        const bool found = visit(t.kind, t.num, t.a, t.b, P_ENTRY);
        entry = "";
        insert(t.typed);
        unit = t.unit;
        Val v;
        const std::string e = entryCheck(v), got_ = e.empty() ? shown(section, field, v, true) : "";
        ok(found && (t.want ? got_ == t.want : !e.empty()), (std::string("saisie ") + t.typed + (e.empty() ? " donne " + got_ : " refusee")).c_str());
    }
    entry = "";
    visit(Owner, 0, 3, 0, P_ENTRY);
    entry = "";
    insert("éaéa");
    ok(entry == "éaé" || entry == "éa" || entry == "éaa" ? entry.size() <= 4 : false, "limite en octets, sans couper une lettre");
    entry = "";
    insert(" \t F0AB");
    ok(entry == "F0AB" || entry == "F0A", "texte colle, sans ses premiers blancs");
    visit(Channel, 1, 2, 2, P_ENTRY);
    entry = encode(k32);
    replace = true;
    insert(encode(std::string(16, 9)));
    ok(entry == encode(std::string(16, 9)), "cle collee a la place de la precedente");
    // Modifications : ajout, retour, consequences, avertissements, refus
    edits.clear();
    put(Config, 6, 8, 5);
    ok(edits.size() == 1 && at(Config, 6, 8).v == 5, "une modification");
    put(Config, 6, 8, 3);
    ok(edits.empty(), "revenir a la valeur de l'appareil l'annule");
    int s, i;
    find(Config, 6, 1, 0, s, i);
    put(Config, 6, 1, 0);
    after(s, 6, i);
    ok(edits.size() == 4 && at(Config, 6, 3).v == 125 && at(Config, 6, 4).v == 11 && at(Config, 6, 5).v == 8, "modulation a la main : part des valeurs en cours");
    ok(risks().size() == 1, "un seul avertissement pour la radio");
    put(Config, 6, 1, 1);
    after(s, 6, i);
    ok(edits.empty(), "retour a la modulation toute prete");
    Val v;
    v.v = 2;
    set(CHANNELS, 5, 0, v);
    after(CHANNELS, 5, 0);
    ok(edits.size() == 2 && value(CHANNELS, 5, 2).d == std::string(1, 1), "canal neuf : cle par defaut");
    edits.clear();
    put(Config, 4, 7, 1);
    ok(!problem().empty() && risks().size() == 1, "adresse fixe incomplete refusee");
    edits.clear();
    put(Config, 8, 4, 1);
    ok(!problem().empty(), "reglage a distance sans cle refuse");
    edits.clear();
    put(Config, 7, 1, 0);
    ok(problem().empty(), "Bluetooth coupe, code d'usine ou non");
    edits.clear();
    put(Config, 7, 2, 0);
    put(Config, 7, 2, 1);
    ok(edits.empty() && problem().empty(), "Bluetooth inchange");
    dev.part[{Config, 7}] = In().set(1, 0).set(2, 1).set(3, 123456).bytes();
    put(Config, 7, 1, 1);
    ok(!problem().empty(), "Bluetooth en marche avec le code d'usine refuse");
    put(Config, 7, 3, 482915);
    ok(problem().empty() && risks().empty(), "Bluetooth en marche avec un autre code");
    put(Config, 7, 2, 2);
    ok(risks().size() == 1, "Bluetooth sans code signale");
    ok(home() == P_MENU, "menu"); direct = true; ok(home() == P_FIELDS && number == 7 && section == blueSection(), "rubrique Bluetooth ouverte directement"); direct = false;
    edits.clear();
    put(Module, 1, 1, 0);
    ok(problem().empty() && risks().size() == 1, "arret d'Internet signale");
    find(Config, 8, 2, 0, s, i);
    set(s, 8, i, Val());
    const std::vector<Change> l = changes(owners);
    ok(l.size() == 3 && owners.size() == 3 && owners[2] == 1 && l[1].open && l[2].path == std::vector<int>{1}, "nouvelles cles : les deux ensemble");
    edits.clear();
    dev.part.erase({Module, 13});
    dev.excluded = 1;
    find(Module, 13, 1, 0, s, i);
    ok(!seen(s) && !seen(10) && seen(11), "rubriques absentes de l'appareil");
    dev = Device();
    edits.clear();
    known = demo = false;
    page = P_MENU;
}
int paramsTrial(std::string &r, bool all)
{
    int bad = 0;
    auto say = [&](const std::string &s) { r += s + "\r\n"; };
    auto check = [&](bool v, const std::string &s) { say((v ? "OK     " : "ECHEC  ") + s); bad += !v; };
    std::string e = deviceRead(mesh, got);
    check(e.empty(), "lecture " + e);
    if (!e.empty()) return bad;
    adopt();
    const Device first = dev;
    int rows = 0;
    for (int s = 0; s < SECTIONS_N; s++) if (seen(s)) { number = SECTIONS[s].number; int n = 0; for (int i = 0; i < SECTIONS[s].n; i++) n += seen(s, number, i); say("       " + std::string(SECTIONS[s].name) + " : " + std::to_string(n)); rows += n; }
    say("       Meshtastic " + dev.version + ", " + std::to_string(rows) + " reglages montres");
    auto same = [&](const Device &d) { std::string x; for (auto &p : first.part) { const auto q = d.part.find(p.first); if (q == d.part.end() || q->second != p.second) x += " " + std::to_string(p.first.first) + "/" + std::to_string(p.first.second); } return x; };
    if (!all) { // vrai appareil : une valeur reecrite telle quelle, tout doit rester identique
        e = deviceWrite(mesh, dev.number, {{Config, 6, {8}, -1, 0, at(Config, 6, 8).v}}, got, lost);
        check(e.empty() && lost.empty(), "reecriture a l'identique " + e);
        check(same(got).empty(), "tout est reste pareil" + same(got));
        return bad;
    }
    for (int s = 0; s < SECTIONS_N; s++) {
        if (!seen(s)) continue;
        for (int n = SECTIONS[s].kind == Channel ? 0 : SECTIONS[s].number; n < (SECTIONS[s].kind == Channel ? 8 : SECTIONS[s].number + 1); n++)
            for (int i = 0; i < SECTIONS[s].n; i++) {
                const Field &f = fieldOf(s, i);
                if (f.since > dev.level || (f.other && !dev.part.count({f.other, 0})) || f.kind == Show || f.kind == Renew || (SECTIONS[s].kind == Channel && !n && !i) || (SECTIONS[s].kind == Config && n == 8 && f.path[0] == 4)) continue; // verrouille, il refuserait la suite
                Val v = original(s, n, i);
                if (f.kind == Secret && !v.d.empty()) continue; // jamais garde en clair ici : on ne saurait pas le remettre
                const std::vector<Choice> l = choices(f);
                switch (f.kind) {
                case Bool: case Not: v.v = v.v ? 0 : SECTIONS[s].kind == Channel && !i ? 2 : 1; break;
                case Pick: case Num: case Time: case Real: v.v = l.empty() ? 5 : v.v == l.back().v ? l[0].v : l.back().v; if (v == original(s, n, i)) v.v = 7; break;
                case Bits: v.v ^= l[1].v; break;
                case Addr: v.v = 0x0a00a8c0 + ((uint32_t)i << 24); break;
                case Key: v.d = std::string(32, (char)(i + 1)); break;
                case Psk: v.d = std::string(32, (char)(n + 60)); break;
                default: v.d = "essai" + std::string(f.hi > 8 ? "é|1" : "");  v.d.resize(v.d.size() > (size_t)f.hi ? f.hi : v.d.size());
                }
                set(s, n, i, v);
            }
    }
    say("       " + std::to_string(edits.size()) + " modifications");
    const std::vector<Edit> made = edits;
    e = deviceWrite(mesh, dev.number, changes(owners), got, lost);
    check(e.empty(), "ecriture de tout " + e);
    for (auto &k : lost) { const Edit &x = edits[owners[k.change]]; say("       non garde : " + where(x.section, x.number) + ", " + fieldOf(x.section, x.field).name); }
    check(lost.empty(), "tout est garde");
    edits.clear();
    adopt();
    int wrong = 0;
    for (auto &m : made) if (fieldOf(m.section, m.field).kind != Secret && !(original(m.section, m.number, m.field) == m.now)) wrong++;
    check(!wrong, "tout est relu a sa nouvelle valeur");
    for (auto &m : made) set(m.section, m.number, m.field, m.was);
    e = deviceWrite(mesh, dev.number, changes(owners), got, lost);
    check(e.empty() && lost.empty(), "retour aux valeurs de depart " + e);
    check(same(got).empty(), "tout est revenu comme avant" + same(got));
    for (auto &a : ACTIONS) if (a.since <= dev.level) { e = deviceOrder(mesh, dev.number, a.order, a.value, a.restarts); check(e.empty(), std::string("ordre ") + a.name + " " + e); }
    return bad;
}
