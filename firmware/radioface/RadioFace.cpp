// MeshLink - (c) 2026 F5PBG - GPL v3
#include "RadioFace.h"
#include "Weather.h"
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

static RadioFace *F = nullptr;
static const uint32_t MAGIC = 0x4D4C3130; // "ML10"
static const uint32_t BODY = 0x080c10, DEEP = 0x101418, KEY = 0x202428, CARD = 0x181c20, RULE = 0x283038, TXT = 0xf0f3f5, SOFT = 0x93a0a9;
#define C(x) lv_color_hex(x)
#define EXT ((int)lv_display_get_vertical_resolution(nullptr) - 480) // hauteur en plus sur un telephone, 0 sur l'ecran
static const double RAD = 0.017453292519943295;

// Codes d'action
enum { A_VIEW = 0, A_READ = 100, A_STATION = 200, A_PHRASE = 600, A_CLOSE = 700, A_REPLY, A_CHAN, A_SEND, A_CLASSIC, A_BANNER, A_NIGHT = 790, A_WX = 800, A_AL = 820, A_BAND = 850, A_PLACE = 860, A_FIXED, A_GPS, A_ETH, A_APP = 900, A_OPT = 1000 }; // A_OPT + menu * 200 + ligne * 40 + choix
enum { AL_ON = 2, AL_DAY = 3, AL_SOUND = 10, AL_SNOOZE = 14, AL_TRY = 17, AL_LATER, AL_STOP, AL_END };

struct Line { const char *label; const char *choice[8]; uint8_t max; }; // max > 0 : cases a cocher
struct Menu { const char *name; Line line[5]; };
static const Menu MENU[5] = {
    {"Horloge", {{"Format", {"24 h", "12 h"}}, {"Secondes", {"Oui", "Non"}}, {"Heure principale", {"Locale", "UTC"}},
                 {"Chiffres", {"Modernes", "7 segments"}}, {"Sous l'heure", {"Date", "Soleil", "Dernier message"}}}},
    {"Style", {{"Couleur de l'afficheur", {"Ambre", "Vert", "Glace", "Blanc", "Rouge", "Bleu"}}, {"S-mètre", {"Aiguille", "Barres", "Les deux"}},
               {"Cadran", {"Moderne", "Clair", "Sombre"}}, {"Le S-mètre indique", {"Signal", "Rapport S/B", "Trafic"}}}},
    {"Alertes", {{"Messages affichés", {"Tous", "BlaBla + privés", "Privés"}}, {"Présentation", {"Plein écran", "Bandeau"}},
                 {"Reste affiché", {"15 s", "1 min", "5 min", "Jusqu'à lecture"}}, {"Réponses des robots", {"Afficher", "Masquer"}},
                 {"À l'arrivée", {"Son et lumière", "Rien", "Son", "Lumière"}}}},
    {"Nuit", {{"La nuit", {"Faible", "Rouge", "Bleu", "Éteint", "Comme le jour"}}, {"Commence à", {}}, // 0 a 23 h, en ligne glissante
              {"Finit à", {}}, {"Luminosité de l'heure la nuit", {}},
              {"Un message rallume l'écran", {"Oui", "Non", "30 s", "1 min", "2 min", "5 min", "10 min"}}}},
    {"Radio", {{"Sur l'accueil (3 au plus)", {"UTC", "Locator", "Soleil", "Indices", "Stations"}, 3},
               {"Page radio (2 au plus)", {"Propagation", "Balises", "DX", "Code Q"}, 2}, {"Distances", {"km", "milles"}},
               {"Wi-Fi (indices, DX et météo)", {"Oui", "Non"}}, {"Météo à droite de l'heure", {"Oui", "Non"}}}}};
static const char *WXS[WX_SERVERS][3] = {{"Météo-France", "Météo-France", "Modèles AROME et ARPEGE, par Open-Meteo"},
    {"ECMWF", "ECMWF (Europe)", "Modèle IFS, par Open-Meteo"}, {"DWD", "DWD (Allemagne)", "Modèle ICON, par Open-Meteo"},
    {"Met Office", "Met Office (Royaume-Uni)", "Modèle UM, par Open-Meteo"}, {"MET Norway", "MET Norway (yr.no)", "Service météo norvégien, en direct"},
    {"METAR", "METAR (aviation)", "Relevé de l'aérodrome le plus proche, NOAA"}};
static const char *WXK[WX_KINDS] = {"ciel clair", "éclaircies", "nuageux", "brouillard", "pluie", "neige", "orage"};
static const uint8_t DEF[5][5] = {{0, 0, 0, 0, 0}, {0, 0, 0, 0, 0}, {0, 0, 1, 0, 0}, {0, 22, 7, 14, 0}, {7, 3, 0, 0, 0}};
static const char *BANDS[4] = {"HF", "50 MHz", "144 MHz", "UHF"};
// Nuit, niveaux 1 a 20 : retroeclairage sur 255 (jamais 0) et intensite du dessin
static const uint8_t NL[20][2] = {{1, 20}, {1, 28}, {1, 36}, {1, 44}, {1, 52}, {1, 60}, {1, 68}, {1, 76}, {1, 84}, {1, 92}, {1, 110}, {2, 150}, {3, 200}, {5, 255}, {8, 255}, {13, 255}, {26, 255}, {40, 255}, {55, 255}, {77, 255}};
static const char *PHR[4] = {"Bonjour", "Bien reçu", "73", "QSL ?"};
static const char *DAYS[7] = {"dimanche", "lundi", "mardi", "mercredi", "jeudi", "vendredi", "samedi"};
static const char *MONTHS[12] = {"janvier", "février", "mars", "avril", "mai", "juin", "juillet", "août", "septembre", "octobre", "novembre", "décembre"};

static bool gmt(uint32_t t, struct tm *r)
{
    time_t x = t;
#ifdef _WIN32
    return gmtime_s(r, &x) == 0;
#else
    return gmtime_r(&x, r) != nullptr;
#endif
}
static bool loc(uint32_t t, struct tm *r)
{
    time_t x = t;
#ifdef _WIN32
    return localtime_s(r, &x) == 0;
#else
    return localtime_r(&x, r) != nullptr;
#endif
}
// Copie UTF-8 sans couper un caractere
static void copy8(char *d, const char *s, size_t n)
{
    size_t l = strlen(s);
    if (l >= n) {
        l = n - 1;
        while (l && ((uint8_t)s[l] & 0xC0) == 0x80) l--;
    }
    memmove(d, s, l);
    d[l] = 0;
}

static_assert(sizeof(RadioFace::Settings) == 192, "les reglages deja enregistres ne seraient plus relus");
void RadioFace::upgrade(Settings &c) // reglages d'avant le 26/12/2026
{
    if (c.ver) return;
    c.ver = 1;
    c.dxBands = 15;
    uint8_t *n = c.o[3];
    if (n[0] > 1) n[0]++; // Bleu s'intercale avant Eteint
    n[1] = 20 + (n[1] & 3);
    n[2] = 6 + (n[2] & 3);
    if (n[3] < 11 || n[3] > 20) n[3] = 14; // 11 a 20 : dix niveaux ajoutes en dessous
}
RadioFace *RadioFace::create(Host *h)
{
    if (F) return F;
    F = (RadioFace *)lv_malloc_zeroed(sizeof(RadioFace));
    F->host = h;
    F->pending = -1;
    F->reading = -1;
    if (!h->load("cfg", &F->cfg, sizeof(Settings)) || F->cfg.magic != MAGIC) {
        F->cfg.magic = MAGIC;
        memcpy(F->cfg.o, DEF, sizeof(DEF));
        for (int i = 0; i < 4; i++) copy8(F->cfg.phrase[i], PHR[i], sizeof(F->cfg.phrase[i]));
        F->cfg.ver = 1;
        F->cfg.dxBands = 15;
    }
    upgrade(F->cfg);
    if (!h->load("alarm", &F->al, sizeof(Alarms)) || F->al.magic != MAGIC)
        F->al = {MAGIC, {{0, 7, 0, 0x3E}, {0, 9, 0, 0x41}}, 1, 0}; // semaine 7 h, week-end 9 h, eteints
    uint8_t dark = 0;
    F->off = h->load("off", &dark, 1) && dark == 1; // eteint avant une coupure : le rester
    F->scr = lv_obj_create(nullptr);
    lv_obj_remove_style_all(F->scr);
    lv_obj_set_style_bg_opa(F->scr, LV_OPA_COVER, 0);
    lv_obj_remove_flag(F->scr, LV_OBJ_FLAG_SCROLLABLE);
    // Onglet de retour, visible seulement dans l'interface Meshtastic
    F->tab = F->box(lv_layer_top(), 452, 200, 34, 80, KEY, 8);
    lv_obj_add_flag(F->tab, (lv_obj_flag_t)(LV_OBJ_FLAG_CLICKABLE | LV_OBJ_FLAG_HIDDEN));
    lv_obj_set_ext_click_area(F->tab, 10);
    lv_obj_add_event_cb(F->tab, onClick, LV_EVENT_CLICKED, (void *)(intptr_t)(A_VIEW + Home));
    F->text(F->tab, 3, 26, 28, ICO, C(0xffb03a), "\uE072");
    return F;
}

// ---------------------------------------------------------------- donnees
RadioFace::Node *RadioFace::find(uint32_t n)
{
    for (int i = 0; i < nodes; i++)
        if (node[i].num == n) return &node[i];
    return nullptr;
}
void RadioFace::setNode(uint32_t n, const char *sn, const char *ln, uint32_t heard, uint8_t via)
{
    Node *d = find(n);
    if (!d) {
        if (nodes < MAXN) d = &node[nodes++];
        else { // remplace la station entendue il y a le plus longtemps
            d = &node[0];
            for (int i = 1; i < nodes; i++)
                if (node[i].num != own && (d->num == own || node[i].heard < d->heard)) d = &node[i];
        }
        memset(d, 0, sizeof(Node));
        d->num = n;
    }
    if (sn && *sn) copy8(d->sn, sn, sizeof(d->sn));
    if (ln && *ln) copy8(d->ln, ln, sizeof(d->ln));
    if (heard > d->heard) d->heard = heard;
    if (via) d->via = via;
}
void RadioFace::setPosition(uint32_t n, int32_t lat, int32_t lon)
{
    if (!lat && !lon) return;
    if (!find(n)) setNode(n, nullptr, nullptr, 0);
    Node *d = find(n);
    d->lat = lat;
    d->lon = lon;
}
void RadioFace::removeNode(uint32_t n)
{
    Node *d = find(n);
    if (d) *d = node[--nodes];
}
void RadioFace::setChannel(uint8_t i, const char *name, bool active)
{
    if (i > 7) return;
    copy8(chan[i], name && *name ? name : "Public", sizeof(chan[i]));
    chanOn[i] = active;
}
void RadioFace::packet(uint32_t from, int32_t rssi, float snr, bool mqtt)
{
    if (from == own) return;
    uint32_t t = host->now();
    if (!find(from)) setNode(from, nullptr, nullptr, t);
    Node *d = find(from);
    if (t) d->heard = t;
    d->via = mqtt ? 2 : 1;
    if (traffic[trafficPos] < 255) traffic[trafficPos]++;
    if (rssi || snr != 0) {
        lastRssi = rssi;
        lastSnr = snr;
        sigTick = lv_tick_get() | 1;
    }
}
void RadioFace::message(uint32_t from, uint32_t to, uint8_t ch, uint32_t t, const char *s, bool restore)
{
    if (msgs == MAXM) {
        memmove(&msg[0], &msg[1], sizeof(Msg) * (MAXM - 1));
        msgs--;
        if (reading >= 0) reading--;
    }
    Msg &m = msg[msgs++];
    memset(&m, 0, sizeof(m));
    m.mine = from == own;
    m.direct = to != 0xFFFFFFFF;
    m.from = m.mine && m.direct ? to : from; // pour un prive envoye : le correspondant
    m.ch = ch & 7;
    m.time = t == 0xFFFFFFFF ? 0 : t;
    copy8(m.text, s, sizeof(m.text));
    if (restore || m.mine) return;
    m.unread = !(isRobot(m) && cfg.o[2][3] == 1);
    bool wanted = m.unread && (opt(2, 0, 0) || m.direct || (opt(2, 0, 1) && strstr(chanName(m.ch), "laBla")));
    if (wanted && view != Ring && !trying && !chirps && (opt(2, 4, 0) || opt(2, 4, 2)) && !isNight()) { // la nuit : seul le reveil sonne
        chirps = 2;
        chirpAt = lv_tick_get();
    }
    if (!wanted || off || view == Classic || view == Ring || (isNight() && opt(3, 4, 1) && view == Night)) return;
    flashes = opt(2, 4, 0) || opt(2, 4, 3) ? 6 : 0;
    static const uint32_t D[4] = {15, 60, 300, 0};
    static const uint16_t W[5] = {30, 60, 120, 300, 600};
    uint32_t stay = isNight() && cfg.o[3][4] >= 2 ? W[(cfg.o[3][4] - 2) % 5] : D[cfg.o[2][2] & 3];
    alertEnd = stay ? (lv_tick_get() + stay * 1000) | 1 : 0;
    light(host->dayBrightness());
    lv_display_trigger_activity(nullptr);
    if (opt(2, 1, 1) || view == Write || view == Device) { // ne jamais interrompre une saisie
        if (view == Night) show(Home);
        pending = A_BANNER;
    } else {
        reading = msgs - 1;
        alerting = true;
        if (view != Read) before = view == Night ? Home : view;
        show(Read);
    }
}
void RadioFace::sentStatus(bool ok)
{
    for (int i = msgs - 1; i >= 0; i--)
        if (msg[i].mine && !msg[i].st) {
            msg[i].st = ok ? 1 : 2;
            if (view == Messages) pending = A_VIEW + Messages;
            return;
        }
}
const char *RadioFace::nameOf(uint32_t n, char *out, size_t len)
{
    Node *d = find(n);
    if (d && d->ln[0]) copy8(out, d->ln, len);
    else if (d && d->sn[0]) copy8(out, d->sn, len);
    else snprintf(out, len, "Station %04x", (unsigned)(n & 0xffff));
    return out;
}
const char *RadioFace::chanName(uint8_t c) { return chan[c & 7][0] ? chan[c & 7] : "Public"; }
int RadioFace::unread(void)
{
    int n = 0;
    for (int i = 0; i < msgs; i++) n += msg[i].unread;
    return n;
}
bool RadioFace::isRobot(const Msg &m)
{
    Node *d = find(m.from);
    if (!d) return false;
    char s[48];
    snprintf(s, sizeof(s), "%s %s", d->ln, d->sn);
    for (char *p = s; *p; p++) *p = *p >= 'A' && *p <= 'Z' ? *p + 32 : *p;
    return strstr(s, "bot") || strstr(s, "bbs") || strstr(s, "\xF0\x9F\xA4\x96"); // robot en emoji
}
// Bleu : envoye par nous ; jaune : pour nous (prive, ou notre indicatif dans le texte)
lv_color_t RadioFace::tone(const Msg &m)
{
    if (m.mine) return C(0x6db3ff);
    Node *me = find(own);
    bool us = m.direct;
    char call[40] = "";
    if (me) copy8(call, me->ln, sizeof(call));
    call[strcspn(call, " -/_")] = 0;
    const size_t n = strlen(call);
    for (const char *p = m.text; n > 2 && !us && *p; p++) {
        size_t i = 0;
        while (i < n && p[i] && (p[i] | 32) == (call[i] | 32)) i++;
        us = i == n;
    }
    return C(us ? 0xffd23f : TXT);
}
bool RadioFace::isNight(void)
{
    struct tm t;
    uint32_t n = host->now();
    if (!n || !loc(n, &t) || opt(3, 0, 4)) return false;
    int a = cfg.o[3][1] % 24, b = cfg.o[3][2] % 24, h = t.tm_hour;
    return a < b ? h >= a && h < b : a > b && (h >= a || h < b); // memes heures : pas de nuit
}
lv_color_t RadioFace::faint(lv_color_t c) { return lv_color_mix(c, C(0), NL[nightLevel() - 1][1]); }
lv_color_t RadioFace::lum(void)
{
    static const uint32_t L[6] = {0xffb03a, 0x7be08a, 0x8fd8f5, 0xf3f1e6, 0xff5b45, 0x4a90ff};
    return C(L[cfg.o[1][0] % 6]);
}
void RadioFace::distance(int32_t la, int32_t lo, char *d, char *c)
{
    Node *me = find(own);
    d[0] = c[0] = 0;
    if (!me || (!me->lat && !me->lon) || (!la && !lo)) return;
    double a = me->lat * 1e-7 * RAD, b = la * 1e-7 * RAD, l = (lo - (double)me->lon) * 1e-7 * RAD;
    double h = sin((b - a) / 2) * sin((b - a) / 2) + cos(a) * cos(b) * sin(l / 2) * sin(l / 2);
    double k = 12742 * asin(sqrt(h > 1 ? 1 : h));
    int z = (int)lround(atan2(sin(l) * cos(b), cos(a) * sin(b) - sin(a) * cos(b) * cos(l)) / RAD + 360) % 360;
    if (cfg.o[4][2]) k /= 1.609344;
    sprintf(d, k < 10 ? "%.1f %s" : "%.0f %s", k, cfg.o[4][2] ? "mi" : "km");
    for (char *p = d; *p; p++) if (*p == '.') *p = ',';
    if (k >= 0.1) sprintf(c, "cap %d°", z);
}
void RadioFace::locator(char *o)
{
    Node *me = find(own);
    if (!me || (!me->lat && !me->lon)) { strcpy(o, "–"); return; }
    locatorOf(me->lat * 1e-7, me->lon * 1e-7, o);
}
void RadioFace::sun(char *r, char *s)
{
    strcpy(r, "–"); strcpy(s, "–");
    Node *me = find(own);
    struct tm t;
    uint32_t n = host->now();
    if (!me || (!me->lat && !me->lon) || !n || !gmt(n, &t)) return;
    double la = me->lat * 1e-7, lo = me->lon * 1e-7, g = 6.283185307179586 / 365 * t.tm_yday;
    double q = 229.18 * (.000075 + .001868 * cos(g) - .032077 * sin(g) - .014615 * cos(2 * g) - .040849 * sin(2 * g));
    double d = .006918 - .399912 * cos(g) + .070257 * sin(g) - .006758 * cos(2 * g) + .000907 * sin(2 * g);
    double c = cos(90.833 * RAD) / (cos(la * RAD) * cos(d)) - tan(la * RAD) * tan(d);
    if (c > 1 || c < -1) return; // nuit ou jour polaire
    double h = acos(c) / RAD;
    uint32_t day = n - n % 86400;
    for (int i = 0; i < 2; i++)
        if (loc(day + (int32_t)((720 - 4 * (lo + (i ? -h : h)) - q) * 60), &t)) sprintf(i ? s : r, "%02d:%02d", t.tm_hour, t.tm_min);
}

bool RadioFace::isDaylight(void)
{
    Node *me = find(own);
    struct tm t;
    uint32_t n = host->now();
    if (!me || !n || !gmt(n, &t)) return true;
    double la = me->lat * 1e-7 * RAD, g = 6.283185307179586 / 365 * t.tm_yday;
    double d = .006918 - .399912 * cos(g) + .070257 * sin(g) - .006758 * cos(2 * g) + .000907 * sin(2 * g);
    double h = ((n % 86400) / 240. + me->lon * 1e-7 - 180) * RAD; // a quelques minutes pres
    return sin(la) * sin(d) + cos(la) * cos(d) * cos(h) > -.0145;
}
void RadioFace::weather(const Wx &w)
{
    if (w.server != cfg.o[1][4]) return; // serveur change entre-temps
    wx = w;
    wxTick = lv_tick_get();
    if (view == Weather && pending < 0) pending = A_VIEW + Weather;
}
bool RadioFace::weatherOn(void) { return opt(4, 4, 0) && wx.ok && lv_tick_get() - wxTick < 10800000; }

// ---------------------------------------------------------------- reveil
static const uint8_t SNOOZE[3] = {5, 10, 15};
uint32_t RadioFace::nextAlarm(int *which)
{
    uint32_t n = host->now(), best = 0;
    struct tm t;
    if (!n || !loc(n, &t)) return 0;
    if (which) *which = -1;
    for (int i = 0; i < 2; i++) {
        if (!al.a[i].on) continue;
        int32_t d = (al.a[i].hour * 60 + al.a[i].min - t.tm_hour * 60 - t.tm_min) * 60 - t.tm_sec;
        for (int k = 0; k < 8; k++, d += 86400)
            if (d > 0 && (!al.a[i].days || al.a[i].days >> ((t.tm_wday + k) % 7) & 1)) {
                if (!best || n + d < best) { best = n + d; if (which) *which = i; }
                break;
            }
    }
    if (snoozeAt > n && (!best || snoozeAt < best)) best = snoozeAt;
    return best;
}
void RadioFace::bell(char *o) // sonnerie dans les 24 heures : son heure, sinon rien
{
    uint32_t a = nextAlarm(), n = host->now();
    struct tm t;
    o[0] = 0;
    if (a && a - n <= 86400 && loc(a, &t)) sprintf(o, "%02d:%02d", t.tm_hour % 24, t.tm_min % 60);
}
void RadioFace::ring(void)
{
    ringStart = nextNote = lv_tick_get();
    note = 0;
    pending = -1;
    trying = alerting = false;
    rings++;
    lv_display_trigger_activity(nullptr);
    show(Ring);
}
void RadioFace::ringEnd(bool again)
{
    host->beep(0, 0, 0);
    if (again) snoozeAt = host->now() + SNOOZE[al.snooze % 3] * 60;
    else snoozeAt = rings = 0;
    lv_display_trigger_activity(nullptr);
    show(Home);
}
// Son en cours. t = temps ecoule ; donne la duree du bip et du silence qui suit
static void sound(int kind, uint32_t t, int k, const char *call, uint16_t &on, uint16_t &off, uint8_t &duty)
{
    static const char *M[36] = {".-", "-...", "-.-.", "-..", ".", "..-.", "--.", "....", "..", ".---", "-.-", ".-..", "--", "-.", "---", ".--.", "--.-", ".-.", "...", "-", "..-", "...-", ".--", "-..-", "-.--", "--..",
                                "-----", ".----", "..---", "...--", "....-", ".....", "-....", "--...", "---..", "----."};
    duty = 127;
    if (kind == 2) { // morse : CQ DE et l'indicatif, point de 80 ms
        char s[32];
        snprintf(s, sizeof(s), "CQ DE %.20s", call);
        for (int turn = 0; turn < 2; turn++) {
            int c = 0;
            for (char *p = s; *p; p++) {
                char x = *p >= 'a' && *p <= 'z' ? *p - 32 : *p;
                int i = x >= 'A' && x <= 'Z' ? x - 'A' : x >= '0' && x <= '9' ? x - '0' + 26 : -1;
                if (i < 0) continue;
                for (const char *m = M[i]; *m; m++, c++)
                    if (c == k) {
                        on = *m == '-' ? 240 : 80;
                        off = m[1] ? 80 : !p[1] ? 1600 : p[1] == ' ' ? 560 : 240;
                        return;
                    }
            }
            k %= c;
        }
    }
    on = 90;
    if (kind == 0 && t < 20000) { duty = 6; off = 1900; }
    else if (kind == 0 && t < 40000) { duty = 25; off = k & 1 ? 1200 : 110; }
    else off = k % 4 == 3 ? 550 : 90;
}
void RadioFace::ringLoop(uint32_t ms)
{
    if (view != Ring && !trying) return;
    uint32_t t = ms - ringStart;
    if (trying && t > 6000) { trying = false; host->beep(0, 0, 0); return; }
    if (view == Ring && t > 300000) { ringEnd(rings < 4); return; } // personne : reessaie 3 fois
    const int kind = al.sound == 3 && off ? 0 : al.sound; // ecran eteint : la lumiere seule ne reveillerait personne
    if (kind == 3 || (int32_t)(ms - nextNote) < 0) return;
    uint16_t on, off;
    uint8_t duty;
    char call[40] = "MESHLINK";
    Node *me = find(own);
    if (me && me->ln[0]) copy8(call, me->ln, sizeof(call));
    call[strcspn(call, " -/_")] = 0;
    sound(kind, trying ? t * 10 : t, note++, call, on, off, duty);
    host->beep(on, 2700, duty);
    nextNote += on + off;
    if ((int32_t)(ms - nextNote) > 500) nextNote = ms; // retard : ne pas rattraper
}

// ---------------------------------------------------------------- briques graphiques
lv_obj_t *RadioFace::box(lv_obj_t *p, int x, int y, int w, int h, uint32_t col, int r)
{
    lv_obj_t *o = lv_obj_create(p);
    lv_obj_remove_style_all(o);
    lv_obj_set_pos(o, x, y);
    lv_obj_set_size(o, w, h);
    lv_obj_set_style_bg_color(o, C(col), 0);
    lv_obj_set_style_bg_opa(o, LV_OPA_COVER, 0);
    lv_obj_set_style_radius(o, r, 0);
    lv_obj_remove_flag(o, (lv_obj_flag_t)(LV_OBJ_FLAG_SCROLLABLE | LV_OBJ_FLAG_CLICKABLE));
    return o;
}
lv_obj_t *RadioFace::text(lv_obj_t *p, int x, int y, int w, const lv_font_t *f, lv_color_t c, const char *s, lv_text_align_t a)
{
    lv_obj_t *o = lv_label_create(p);
    lv_obj_remove_style_all(o);
    lv_obj_set_style_text_font(o, f, 0);
    lv_obj_set_style_text_color(o, c, 0);
    lv_obj_set_style_text_align(o, a, 0);
    lv_label_set_long_mode(o, LV_LABEL_LONG_DOT);
    lv_obj_set_pos(o, x, y);
    if (w) lv_obj_set_size(o, w, lv_font_get_line_height(f));
    lv_label_set_text(o, s);
    return o;
}
lv_obj_t *RadioFace::key(lv_obj_t *p, int x, int y, int w, int h, const char *s, int code, const lv_font_t *f, bool on)
{
    lv_obj_t *o = box(p, x, y, w, h, KEY, h < 40 ? h / 2 : 12);
    if (on) lv_obj_set_style_bg_color(o, lum(), 0);
    lv_obj_set_style_bg_color(o, C(on ? 0xffffff : 0x36414a), LV_STATE_PRESSED);
    lv_obj_add_flag(o, LV_OBJ_FLAG_CLICKABLE);
    lv_obj_add_event_cb(o, onClick, LV_EVENT_CLICKED, (void *)(intptr_t)code);
    lv_obj_t *l = lv_label_create(o);
    lv_obj_remove_style_all(l);
    lv_obj_set_style_text_font(l, f, 0);
    lv_obj_set_style_text_color(l, C(on ? 0x171412 : TXT), 0);
    lv_label_set_text(l, s);
    lv_obj_center(l);
    return o;
}
lv_obj_t *RadioFace::title(const char *t, View back)
{
    key(scr, 12, 6, 58, 44, "\uE072", A_VIEW + back, ICO);
    return text(scr, 84, 13, 250, F25, C(TXT), t);
}
void RadioFace::onClick(lv_event_t *e) { F->pending = (int)(intptr_t)lv_event_get_user_data(e); }
void RadioFace::onStep(lv_event_t *e) // un pas par appui, defilement en gardant le doigt
{
    int k = (int)(intptr_t)lv_event_get_user_data(e), rep = lv_event_get_code(e) == LV_EVENT_LONG_PRESSED_REPEAT, s = k & 1 ? 1 : -1;
    auto &a = F->al.a[F->alTab];
    if (k < 2) a.hour = (a.hour + 24 + s) % 24;
    else {
        int m = a.min + s;
        if (rep) m = s > 0 ? a.min / 5 * 5 + 5 : (a.min + 4) / 5 * 5 - 5;
        a.min = (m + 60) % 60;
    }
    F->alDirty = true;
    F->alTick = lv_tick_get();
    F->update();
}
// Une page de jour a la luminosite de nuit ; le voile montre aussi les niveaux ou seul le dessin s'assombrit
void RadioFace::veil(void)
{
    light(NL[nightLevel() - 1][0]);
    if (!shade) shade = box(lv_layer_top(), 0, 0, 480, 480 + EXT, 0, 0);
    lv_obj_set_style_bg_opa(shade, 255 - NL[nightLevel() - 1][1], 0);
}
void RadioFace::onLevel(lv_event_t *e) // luminosite de nuit : montree tout de suite, puis retour au jour quoi qu'il arrive
{
    int v = F->nightLevel() + (int)(intptr_t)lv_event_get_user_data(e);
    F->cfg.o[3][3] = v < 1 ? 1 : v > 20 ? 20 : v;
    char s[16];
    snprintf(s, sizeof(s), "%d sur 20", F->nightLevel());
    lv_label_set_text(F->lLevel, s);
    F->veil();
    F->cfgTick = lv_tick_get();
    if (!F->preview) F->dimEnd = (F->cfgTick + 2500) | 1;
    F->cfgDirty = true;
}
void RadioFace::onPlace(lv_event_t *e)
{
    int k = (int)(intptr_t)lv_event_get_user_data(e), i = k / 2;
    static const char L[3] = {'A', '0', 'a'};
    static const int N[3] = {18, 10, 24};
    const char b = L[i / 2];
    const int n = N[i / 2];
    F->place[i] = b + (F->place[i] - b + (k & 1 ? 1 : n - 1)) % n;
    F->placeTexts();
}
void RadioFace::onHold(lv_event_t *e)
{
    // Appui long sur une phrase : y enregistrer le texte en cours
    int i = (int)(intptr_t)lv_event_get_user_data(e);
    if (!F->buf[0]) return;
    copy8(F->cfg.phrase[i], F->buf, sizeof(F->cfg.phrase[i]));
    F->host->save("cfg", &F->cfg, sizeof(Settings));
    lv_indev_wait_release(lv_indev_active());
    F->pending = A_VIEW + Write;
}

// Segment : corps rectangulaire et deux pointes
static void seg(lv_layer_t *l, float x1, float y1, float x2, float y2, float t, lv_color_t c, lv_opa_t o)
{
    bool h = y1 == y2;
    lv_draw_rect_dsc_t r;
    lv_draw_rect_dsc_init(&r);
    r.bg_color = c;
    r.bg_opa = o;
    float p = t / 2;
    lv_area_t a = h ? lv_area_t{(int32_t)lroundf(x1 + p), (int32_t)lroundf(y1 - p), (int32_t)lroundf(x2 - p) - 1, (int32_t)lroundf(y1 + p) - 1}
                    : lv_area_t{(int32_t)lroundf(x1 - p), (int32_t)lroundf(y1 + p), (int32_t)lroundf(x1 + p) - 1, (int32_t)lroundf(y2 - p) - 1};
    lv_draw_rect(l, &r, &a);
    lv_draw_triangle_dsc_t d;
    lv_draw_triangle_dsc_init(&d);
    d.color = c;
    d.opa = o;
    for (int i = 0; i < 2; i++) {
        if (h) {
            float bx = i ? a.x2 + 1 : a.x1;
            d.p[0].x = i ? x2 : x1; d.p[0].y = y1;
            d.p[1].x = bx; d.p[1].y = a.y1;
            d.p[2].x = bx; d.p[2].y = a.y2 + 1;
        } else {
            float by = i ? a.y2 + 1 : a.y1;
            d.p[0].x = x1; d.p[0].y = i ? y2 : y1;
            d.p[1].x = a.x1; d.p[1].y = by;
            d.p[2].x = a.x2 + 1; d.p[2].y = by;
        }
        lv_draw_triangle(l, &d);
    }
}
void RadioFace::drawDigits(lv_event_t *e)
{
    static const uint8_t S[10] = {0x3F, 0x06, 0x5B, 0x4F, 0x66, 0x6D, 0x7D, 0x07, 0x7F, 0x6F};
    lv_obj_t *o = (lv_obj_t *)lv_event_get_target(e);
    lv_layer_t *l = lv_event_get_layer(e);
    lv_area_t a;
    lv_obj_get_coords(o, &a);
    float h = lv_area_get_height(&a) - 2, w = h * .5f, t = h * .092f, gap = h * .15f, g = 1.5f, x = a.x1 + t / 2, y0 = a.y1 + t / 2 + 1, y2 = a.y2 - t / 2, ym = (y0 + y2) / 2;
    lv_color_t c = lv_obj_get_style_text_color(o, LV_PART_MAIN);
    w -= t;
    for (const char *p = F->clockText; *p; p++) {
        if (*p == ':') {
            lv_draw_rect_dsc_t r;
            lv_draw_rect_dsc_init(&r);
            r.bg_color = c;
            r.radius = LV_RADIUS_CIRCLE;
            for (int i = 0; i < 2; i++) {
                int cy = (int)(i ? ym + h * .18f : ym - h * .18f), k = (int)(h * .05f), cx = (int)(x + h * .045f);
                lv_area_t b = {cx - k, cy - k, cx + k, cy + k};
                lv_draw_rect(l, &r, &b);
            }
            x += h * .09f + gap;
            continue;
        }
        uint8_t m = *p >= '0' && *p <= '9' ? S[*p - '0'] : 0;
        for (int k = 0; k < 7; k++) {
            lv_opa_t op = m >> k & 1 ? LV_OPA_COVER : 16;
            float X = x + w;
            switch (k) {
            case 0: seg(l, x + g, y0, X - g, y0, t, c, op); break;
            case 1: seg(l, X, y0 + g, X, ym - g, t, c, op); break;
            case 2: seg(l, X, ym + g, X, y2 - g, t, c, op); break;
            case 3: seg(l, x + g, y2, X - g, y2, t, c, op); break;
            case 4: seg(l, x, ym + g, x, y2 - g, t, c, op); break;
            case 5: seg(l, x, y0 + g, x, ym - g, t, c, op); break;
            default: seg(l, x + g, ym, X - g, ym, t, c, op);
            }
        }
        x += w + t + gap;
    }
}
static int digitsWidth(int h) { return (int)(4 * (h - 2) * .5f + 4 * (h - 2) * .15f + (h - 2) * .09f) + 2; }

float RadioFace::meterPos(void)
{
    uint32_t age = sigTick ? lv_tick_get() - sigTick : 0xFFFFFFFF;
    float r = 0;
    if (cfg.o[1][3] == 2) {
        int n = 0;
        for (int i = 0; i < 60; i++) n += traffic[i];
        r = n / 5.f;
    } else if (age < 12000) { // l'aiguille tient, puis retombe
        // S9 = -93 dBm au-dessus de 30 MHz, 6 dB par point
        if (cfg.o[1][3] == 1) r = (lastSnr + 15) / 5;
        else r = lastRssi <= -93 ? ((lastRssi + 93) / 6.f + 8) / 2 : 4 + (lastRssi + 93) / 20.f;
        if (age > 8000) r *= (12000 - age) / 4000.f;
    }
    return r < 0 ? 0 : r > 6.15f ? 6.15f : r;
}
void RadioFace::drawMeter(lv_event_t *e)
{
    static const char *G[3][7] = {{"1", "3", "5", "7", "9", "+20", "+40"}, {"-15", "-10", "-5", "0", "5", "10", "15"}, {"0", "5", "10", "15", "20", "25", "30"}};
    lv_layer_t *l = lv_event_get_layer(e);
    lv_area_t a;
    lv_obj_get_coords((lv_obj_t *)lv_event_get_target(e), &a);
    int mode = F->cfg.o[1][3] % 3, kind = F->cfg.o[1][1];
    bool light = F->cfg.o[1][2] == 1;
    lv_color_t ink = C(light ? 0x26221b : TXT), red = C(light ? 0xb3261a : 0xff6a4d), face = C(light ? 0xf1e8cf : DEEP);
    lv_draw_label_dsc_t t;
    lv_draw_label_dsc_init(&t);
    t.font = F18;
    t.align = LV_TEXT_ALIGN_CENTER;
    auto label = [&](float x, float y, const char *s, lv_color_t c) {
        lv_area_t b = {(int32_t)(x - 30), (int32_t)(y - 11), (int32_t)(x + 30), (int32_t)(y + 13)};
        t.color = c;
        t.text = s;
        lv_draw_label(l, &t, &b);
    };
    lv_draw_rect_dsc_t r;
    lv_draw_rect_dsc_init(&r);
    auto bars = [&](int y, int h) {
        for (int i = 0; i < 24; i++) {
            lv_area_t b = {a.x1 + 15 + i * 87 / 10, a.y1 + y, a.x1 + 15 + i * 87 / 10 + 5, a.y1 + y + h - 1};
            bool on = i / 24.f < F->needle / 6;
            r.bg_color = on ? (i > 15 && mode == 0 ? red : light ? ink : F->lum()) : C(light ? 0xd8cdb0 : 0x262b2e);
            r.radius = 1;
            lv_draw_rect(l, &r, &b);
        }
    };
    static const char *UN[3] = {"S", "S/B dB", "paquets/min"};
    if (kind == 1) {
        for (int i = 0; i < 7; i++) label(a.x1 + 20 + i * 33, a.y1 + 38, G[mode][i], ink);
        bars(56, 44);
        label(a.x1 + 119, a.y1 + 120, UN[mode][0] == 'p' ? "" : UN[mode], ink);
        if (mode == 2) {
            lv_area_t b = {a.x1 + 30, a.y1 + 109, a.x1 + 208, a.y1 + 134};
            t.text = UN[2]; t.color = ink;
            lv_draw_label(l, &t, &b);
        }
        return;
    }
    if (F->cfg.o[1][2] == 0) {
        const float mx = a.x1 + 119, my = a.y1 + 160, R = 118;
        float nd = F->needle, full = -50 + nd / 6 * 100;
        if (full > 50) full = 50;
        lv_draw_arc_dsc_t c;
        lv_draw_arc_dsc_init(&c);
        c.center.x = (int32_t)mx;
        c.center.y = (int32_t)my;
        c.radius = (uint16_t)R;
        lv_draw_line_dsc_t d;
        lv_draw_line_dsc_init(&d);
        if (kind == 2) { // segments rayonnants
            d.width = 4;
            for (int i = 0; i <= 40; i++) {
                float n = (-50 + i * 2.5f) * (float)RAD;
                bool on = nd > .05f && i / 40.f <= nd / 6;
                d.color = on ? (!mode && i > 26 ? C(0xff6a4d) : F->lum()) : C(0x303840);
                d.p1.x = mx + (R - 14) * sinf(n); d.p1.y = my - (R - 14) * cosf(n);
                d.p2.x = mx + R * sinf(n); d.p2.y = my - R * cosf(n);
                lv_draw_line(l, &d);
            }
        } else {
            c.width = 9;
            c.rounded = 1;
            c.color = C(0x303840);
            c.start_angle = 220;
            c.end_angle = 320;
            lv_draw_arc(l, &c);
            if (nd > .05f) {
                c.color = F->lum();
                c.end_angle = 270 + (full > 16 && !mode ? 16.f : full);
                lv_draw_arc(l, &c);
                if (!mode && full > 16) {
                    c.color = C(0xff6a4d);
                    c.start_angle = 286;
                    c.end_angle = 270 + full;
                    c.rounded = 0;
                    lv_draw_arc(l, &c);
                }
            }
        }
        float n = full * (float)RAD; // repere
        d.width = 4;
        d.round_start = d.round_end = 1;
        d.color = C(TXT);
        d.p1.x = mx + (R - 20) * sinf(n); d.p1.y = my - (R - 20) * cosf(n);
        d.p2.x = mx + (R + 3) * sinf(n); d.p2.y = my - (R + 3) * cosf(n);
        lv_draw_line(l, &d);
        for (int i = 0; i < 7; i++) {
            float q = (-50 + i * 100 / 6.f) * (float)RAD;
            label(mx + 134 * sinf(q), my - 134 * cosf(q), G[mode][i], C(!mode && i > 4 ? 0xff6a4d : SOFT));
        }
        static char v[16], u[20]; // lus au moment du dessin
        bool live = F->sigTick && lv_tick_get() - F->sigTick < 12000;
        if (mode == 2) { snprintf(v, sizeof(v), "%d", (int)lroundf(nd * 5)); strcpy(u, "paquets/min"); }
        else if (!live) { strcpy(v, "–"); if (F->sigTick) snprintf(u, sizeof(u), mode ? "dernier %.0f dB" : "dernier %.0f dBm", mode ? F->lastSnr : (float)F->lastRssi); else strcpy(u, "en attente"); }
        else if (mode) { snprintf(v, sizeof(v), "%+.1f", F->lastSnr); strcpy(u, "dB, signal/bruit"); }
        else {
            int x = F->lastRssi + 93, sp = 9 + (x - 5) / 6;
            if (x >= 5) snprintf(v, sizeof(v), "S9+%d", x / 5 * 5); else snprintf(v, sizeof(v), "S%d", x >= 0 ? 9 : sp < 0 ? 0 : sp);
            snprintf(u, sizeof(u), "%d dBm", (int)F->lastRssi);
        }
        t.font = F35; t.color = C(TXT); t.text = v;
        lv_area_t b = {a.x1 + 40, a.y1 + 71, a.x1 + 198, a.y1 + 112};
        lv_draw_label(l, &t, &b);
        t.font = F18; t.color = C(SOFT); t.text = u;
        b = {a.x1 + 30, a.y1 + 112, a.x1 + 208, a.y1 + 138};
        lv_draw_label(l, &t, &b);
        return;
    }
    const float cx = a.x1 + 119, cy = a.y1 + 166;
    auto P = [&](float i, float q, lv_point_precise_t &p) {
        float n = (-48 + 16 * i) * (float)RAD;
        p.x = cx + q * sinf(n);
        p.y = cy - q * cosf(n);
    };
    lv_draw_line_dsc_t d;
    lv_draw_line_dsc_init(&d);
    lv_draw_arc_dsc_t c;
    lv_draw_arc_dsc_init(&c);
    c.center.x = (int32_t)cx;
    c.center.y = (int32_t)cy;
    c.radius = 113;
    c.width = 3;
    c.color = ink;
    c.start_angle = 222;
    c.end_angle = mode ? 318 : 286;
    lv_draw_arc(l, &c);
    if (!mode) {
        c.color = red;
        c.start_angle = 286;
        c.end_angle = 318;
        lv_draw_arc(l, &c);
    }
    lv_point_precise_t p;
    for (int i = 0; i < 13; i++) {
        lv_color_t k = !mode && i > 8 ? red : ink;
        d.color = k;
        d.width = i & 1 ? 2 : 3;
        P(i / 2.f, 111, d.p1);
        P(i / 2.f, i & 1 ? 118 : 123, d.p2);
        lv_draw_line(l, &d);
        if (!(i & 1)) {
            P(i / 2.f, 136, p);
            label(p.x, p.y, G[mode][i / 2], k);
        }
    }
    lv_area_t u = {a.x1 + 50, a.y1 + (kind == 2 ? 72 : 78), a.x1 + 188, a.y1 + (kind == 2 ? 96 : 102)};
    t.text = UN[mode];
    t.color = ink;
    lv_draw_label(l, &t, &u);
    d.color = red;
    d.width = 3;
    P(F->needle, 24, d.p1);
    P(F->needle, 118, d.p2);
    lv_draw_line(l, &d);
    r.bg_color = C(light ? 0x26221b : KEY);
    r.radius = LV_RADIUS_CIRCLE;
    lv_area_t hub = {(int32_t)cx - 34, (int32_t)cy - 42, (int32_t)cx + 34, (int32_t)cy + 26};
    lv_draw_rect(l, &r, &hub);
    if (kind == 2) {
        lv_area_t b = {a.x1 + 8, a.y1 + 116, a.x2 - 8, a.y2};
        r.radius = 0;
        r.bg_color = face;
        lv_draw_rect(l, &r, &b);
        bars(121, 13);
    }
}

// Soleil, lune ou nuage, dessine dans 60 x 50 points sur le fond de l'afficheur
void RadioFace::drawWeather(lv_event_t *e)
{
    lv_layer_t *l = lv_event_get_layer(e);
    lv_area_t a;
    lv_obj_get_coords((lv_obj_t *)lv_event_get_target(e), &a);
    const int X = a.x1, Y = a.y1, k = F->wx.kind;
    const bool day = F->isDaylight();
    lv_draw_rect_dsc_t r;
    lv_draw_rect_dsc_init(&r);
    r.radius = LV_RADIUS_CIRCLE;
    auto oval = [&](int x1, int y1, int x2, int y2, uint32_t c) {
        lv_area_t b = {X + x1, Y + y1, X + x2, Y + y2};
        r.bg_color = C(c);
        lv_draw_rect(l, &r, &b);
    };
    auto line = [&](float x1, float y1, float x2, float y2, int w, uint32_t c) {
        lv_draw_line_dsc_t d;
        lv_draw_line_dsc_init(&d);
        d.width = w;
        d.round_start = d.round_end = 1;
        d.color = C(c);
        d.p1.x = X + x1; d.p1.y = Y + y1; d.p2.x = X + x2; d.p2.y = Y + y2;
        lv_draw_line(l, &d);
    };
    auto star = [&](int x, int y, int q) { // astre du moment, de rayon q
        if (!day) {
            oval(x - q - 2, y - q - 2, x + q + 2, y + q + 2, 0xf3e3a8);
            oval(x - q - q * 3 / 4, y - q - 5, x + q - q * 3 / 4, y + q - 5, DEEP);
            return;
        }
        oval(x - q, y - q, x + q, y + q, 0xffc53a);
        for (int i = 0; i < 8; i++) {
            float n = i * 45 * (float)RAD, s = sinf(n), c = cosf(n);
            line(x + (q + 5) * s, y + (q + 5) * c, x + (q + 9) * s, y + (q + 9) * c, 3, 0xffc53a);
        }
    };
    auto cloud = [&](int y, uint32_t c) {
        for (int i = k == WX_PARTLY ? 1 : 0; i >= 0; i--) { // lisere sombre devant le soleil
            int g = i * 3;
            uint32_t z = i ? DEEP : c;
            oval(4 - g, y + 13 - g, 27 + g, y + 32 + g, z);
            oval(14 - g, y - g, 39 + g, y + 25 + g, z);
            oval(31 - g, y + 9 - g, 54 + g, y + 32 + g, z);
            oval(8 - g, y + 17 - g, 50 + g, y + 32 + g, z);
        }
    };
    static const uint32_t WHITE = 0xe4eaee, GREY = 0xa9b6bf;
    switch (k) {
    case WX_CLEAR: star(29, 25, 12); break;
    case WX_PARTLY: day ? star(40, 17, 9) : star(39, 15, 11); cloud(16, WHITE); break;
    case WX_CLOUD: cloud(9, WHITE); break;
    case WX_FOG:
        cloud(0, GREY);
        line(8, 39, 50, 39, 3, SOFT);
        line(14, 46, 44, 46, 3, SOFT);
        break;
    default:
        cloud(0, GREY);
        if (k == WX_STORM) {
            line(32, 30, 25, 39, 4, 0xffc53a);
            line(25, 39, 33, 39, 4, 0xffc53a);
            line(33, 39, 27, 47, 4, 0xffc53a);
        } else
            for (int i = 0; i < 3; i++) {
                int x = 16 + i * 13;
                if (k == WX_RAIN) line(x + 2, 38, x - 1, 46, 3, 0x5cb8f2);
                else oval(x - 2, 38 + (i & 1) * 4, x + 3, 43 + (i & 1) * 4, 0xffffff);
            }
    }
}

// Sigle Wi-Fi : un point et trois arcs selon le niveau ; barre s'il n'est pas connecte
void RadioFace::drawWifi(lv_event_t *e)
{
    lv_layer_t *l = lv_event_get_layer(e);
    lv_area_t a;
    lv_obj_get_coords((lv_obj_t *)lv_event_get_target(e), &a);
    const int cx = a.x1 + 15, cy = a.y1 + 22, n = F->wifiLevel;
    if (F->host->app()) { // liaison avec l'appareil : voyant vert ou rouge
        lv_draw_rect_dsc_t v;
        lv_draw_rect_dsc_init(&v);
        v.radius = LV_RADIUS_CIRCLE;
        v.bg_color = C(n > 0 ? 0x7be08a : 0xff6a4d);
        lv_area_t q = {a.x1 + 13, a.y1 + 8, a.x1 + 24, a.y1 + 19};
        lv_draw_rect(l, &v, &q);
        return;
    }
    auto tone = [&](int i) { return n > i ? F->lum() : C(n > 0 ? 0x3a444c : 0x5a666f); };
    lv_draw_rect_dsc_t r;
    lv_draw_rect_dsc_init(&r);
    r.radius = LV_RADIUS_CIRCLE;
    r.bg_color = tone(0);
    lv_area_t p = {cx - 2, cy - 3, cx + 2, cy + 1};
    lv_draw_rect(l, &r, &p);
    lv_draw_arc_dsc_t c;
    lv_draw_arc_dsc_init(&c);
    c.center.x = cx;
    c.center.y = cy;
    c.width = 3;
    c.start_angle = 225;
    c.end_angle = 315;
    for (int i = 1; i < 4; i++) {
        c.radius = 2 + i * 6;
        c.color = tone(i);
        lv_draw_arc(l, &c);
    }
    if (n > 0) return;
    lv_draw_line_dsc_t d;
    lv_draw_line_dsc_init(&d);
    d.p1.x = a.x1 + 4; d.p1.y = a.y1 + 2;
    d.p2.x = a.x1 + 26; d.p2.y = a.y1 + 24;
    d.color = C(BODY); d.width = 7;
    lv_draw_line(l, &d);
    d.color = C(n < 0 ? SOFT : 0xff6a4d); d.width = 3; // gris : coupe ; rouge : ne se connecte pas
    lv_draw_line(l, &d);
}

// ---------------------------------------------------------------- ecrans
static void setText(lv_obj_t *o, const char *s)
{
    if (o && strcmp(lv_label_get_text(o), s)) lv_label_set_text(o, s);
}
void RadioFace::clockTexts(void)
{
    struct tm t;
    uint32_t n = host->now();
    bool ok = n && (opt(0, 2, 1) ? gmt(n, &t) : loc(n, &t));
    if (!ok) { strcpy(clockText, "--:--"); return; }
    int h = t.tm_hour;
    if (opt(0, 0, 1)) h = h % 12 ? h % 12 : 12;
    snprintf(clockText, sizeof(clockText), "%02d:%02d", h % 24, t.tm_min % 60);
}
void RadioFace::infoText(int k, char *a, char *v)
{
    char x[12], y[12];
    struct tm t;
    uint32_t n = host->now();
    switch (k) {
    case 0: strcpy(a, "UTC"); if (n && gmt(n, &t)) sprintf(v, "%02d:%02d", t.tm_hour, t.tm_min); else strcpy(v, "–"); break;
    case 1: strcpy(a, "Locator"); locator(v); break;
    case 2: strcpy(a, "Soleil"); sun(x, y); if (x[0] >= '0' && x[0] <= '9') sprintf(v, "%s – %s", x, y); else strcpy(v, "–"); break;
    case 3: strcpy(a, "SFI / K"); if (solar.ok) sprintf(v, "%d / %d", solar.sfi, solar.k); else strcpy(v, host->wifiState() ? "attente" : host->app() ? "coupés" : "Wi-Fi coupé"); break;
    default: {
        int c = 0;
        for (int i = 0; i < nodes; i++) c += node[i].num != own && n && node[i].heard && n - node[i].heard < 7200;
        strcpy(a, "Entendues");
        sprintf(v, "%d", c);
    }
    }
}
static const uint32_t HUE[4] = {0x7be08a, 0xff8a1f, 0xffe03a, 0xff4d3d}; // choix de l'utilisateur : calme vert, C orange, M jaune, X rouge
void RadioFace::bHome(void)
{
    // En haut : nom et cloche a gauche, indices solaires au centre, Wi-Fi a droite
    Node *me = find(own);
    lv_point_t z;
    lv_text_get_size(&z, me && me->ln[0] ? me->ln : "MeshLink", F25, 0, 0, LV_COORD_MAX, LV_TEXT_FLAG_NONE);
    bell(bellText);
    const int most = bellText[0] ? 140 : 172, nw = z.x + 2 > most ? most : z.x + 2;
    lName = text(scr, 16, 6, nw, F25, C(TXT), "");
    if (bellText[0]) {
        text(scr, 16 + nw + 6, 5, 30, ICO, lum(), "\uE05D");
        if (nw <= 92) text(scr, 16 + nw + 35, 10, 52, F18, lum(), bellText);
    }
    lv_obj_t *sun = box(scr, 194, 0, 94, 40, BODY, 0);
    lv_obj_add_flag(sun, LV_OBJ_FLAG_CLICKABLE);
    lv_obj_add_event_cb(sun, onClick, LV_EVENT_CLICKED, (void *)(intptr_t)(A_VIEW + Help));
    lKp = text(sun, 0, 10, 44, F18, C(SOFT), "", LV_TEXT_ALIGN_RIGHT);
    lFlare = text(sun, 51, 10, 43, F18, C(SOFT), "");
    lHead = text(scr, 294, 10, 134, F18, C(SOFT), "", LV_TEXT_ALIGN_RIGHT);
    wifiIcon = box(scr, 435, 6, 31, 26, BODY, 0);
    lv_obj_add_event_cb(wifiIcon, drawWifi, LV_EVENT_DRAW_MAIN_END, nullptr);
    lv_obj_t *d = box(scr, 12, 40, 456, 196, DEEP, 14);
    lv_obj_set_style_border_width(d, 1, 0);
    lv_obj_set_style_border_color(d, C(RULE), 0);
    lv_obj_add_flag(d, LV_OBJ_FLAG_CLICKABLE); // toucher l'heure : reveil
    lv_obj_add_event_cb(d, onClick, LV_EVENT_CLICKED, (void *)(intptr_t)(A_VIEW + Alarm));
    wxBuilt = weatherOn();
    int sec = opt(0, 1, 0) || wxBuilt ? 48 : 0; // place a droite des chiffres
    if (opt(0, 3, 1)) {
        int h = 128, w = digitsWidth(h), x = (452 - w - sec) / 2;
        digits = box(d, x, 17, w, h, DEEP, 0);
        lv_obj_set_style_text_color(digits, lum(), 0);
        lv_obj_add_event_cb(digits, drawDigits, LV_EVENT_DRAW_MAIN, nullptr);
        lSec = text(d, x + w + 2, 107, 60, F35, lum(), "");
    } else {
        digits = text(d, sec ? 5 : 42, 20, 372, &rf_font_150, lum(), "", LV_TEXT_ALIGN_CENTER);
        lv_obj_set_style_text_letter_space(digits, -6, 0); // la plus large, 04:44, tient ainsi en entier
        lv_label_set_long_mode(digits, LV_LABEL_LONG_CLIP); // jamais de points de suspension
        lSec = text(d, 367, 97, 60, F35, lum(), "");
    }
    if (wxBuilt) {
        int x = opt(0, 3, 1) ? 377 : 371;
        lv_obj_add_event_cb(box(d, x, 12, 60, 50, DEEP, 0), drawWeather, LV_EVENT_DRAW_MAIN, nullptr);
        lTemp = text(d, x - 10, 66, 78, F21, lum(), "", LV_TEXT_ALIGN_CENTER);
    }
    lDate = text(d, 16, 155, 340, F21, lum(), "");
    lZone = text(d, 356, 155, 78, F21, lum(), opt(0, 2, 1) ? "UTC" : "Locale", LV_TEXT_ALIGN_RIGHT);
    meter = box(scr, 12, 248, 238, 142, cfg.o[1][2] == 1 ? 0xf1e8cf : DEEP, 14);
    lv_obj_add_event_cb(meter, drawMeter, LV_EVENT_DRAW_MAIN, nullptr);
    int n = 0;
    for (int k = 0; k < 5; k++)
        if (cfg.o[4][0] >> k & 1 && n < 3) {
            char a[24], v[24];
            infoText(k, a, v);
            text(scr, 262, 253 + n * 34, 90, F18, C(SOFT), a);
            info[n] = text(scr, 346, 253 + n * 34, 122, F18, C(TXT), v, LV_TEXT_ALIGN_RIGHT);
            lv_obj_set_user_data(info[n], (void *)(intptr_t)(k + 1));
            n++;
        }
    text(scr, 262, 253 + n * 34, 100, F18, C(SOFT), "Non lus");
    info[3] = text(scr, 366, 253 + n * 34, 102, F18, C(TXT), "", LV_TEXT_ALIGN_RIGHT);
    static const char *K[5] = {"Messages", "Écrire", "Stations", "Radio", "Réglages"};
    static const View W[5] = {Messages, Write, Stations, Radio, Set1};
    static const char *I[5] = {"\uE11B", "\uE176", "\uE1A4", "\uE409", "\uE158"};
    for (int i = msgs - 1, y = 402; i >= 0 && y + 93 <= 402 + EXT; i--) // telephone : derniers messages
        if (!(opt(2, 3, 1) && isRobot(msg[i]))) { card(scr, y, i); y += 93; }
    if (EXT > 90 && !msgs) text(scr, 24, 416, 430, F21, C(SOFT), "Aucun message pour l'instant.");
    for (int i = 0; i < 5; i++) {
        lv_obj_t *k = key(scr, 12 + i * 93, 402 + EXT, 84, 68, K[i], A_VIEW + W[i], F18);
        lv_obj_set_style_bg_color(k, C(CARD), 0);
        lv_obj_align(lv_obj_get_child(k, 0), LV_ALIGN_CENTER, 0, 19);
        text(k, 0, 9, 84, ICO, lum(), I[i], LV_TEXT_ALIGN_CENTER);
        if (!i && unread()) lv_obj_set_style_bg_color(box(k, 54, 8, 10, 10, 0, 5), C(0xff5b45), 0);
    }
}
void RadioFace::bNight(void)
{
    lv_obj_set_style_bg_color(scr, C(0), 0);
    lv_obj_add_flag(scr, LV_OBJ_FLAG_CLICKABLE);
    if (opt(3, 0, 3)) return; // ecran eteint
    lv_color_t c = opt(3, 0, 1) ? C(0xff3b26) : opt(3, 0, 2) ? C(0x3f86ff) : lum();
    c = faint(c);
    if (opt(0, 3, 1)) {
        int h = 136, w = digitsWidth(h);
        digits = box(scr, (480 - w) / 2 + 8, 140 + EXT / 2, w, h, 0, 0);
        lv_obj_set_style_text_color(digits, c, 0);
        lv_obj_add_event_cb(digits, drawDigits, LV_EVENT_DRAW_MAIN, nullptr);
    } else
    {
        digits = text(scr, 40, 120 + EXT / 2, 400, &rf_font_150, c, "", LV_TEXT_ALIGN_CENTER);
        lv_label_set_long_mode(digits, LV_LABEL_LONG_CLIP);
    }
    info[3] = text(scr, 40, 310 + EXT / 2, 400, F25, c, "", LV_TEXT_ALIGN_CENTER);
    bell(bellText);
    if (bellText[0]) {
        text(scr, 192, 360 + EXT / 2, 30, ICO, c, "\uE05D");
        text(scr, 226, 363 + EXT / 2, 80, F21, c, bellText);
    }
}
static void hhmm(uint32_t t, char *o)
{
    struct tm x;
    if (t > 1000000 && loc(t, &x)) sprintf(o, "%02d:%02d", x.tm_hour % 24, x.tm_min % 60);
    else o[0] = 0;
}
void RadioFace::bRead(void)
{
    if (reading < 0 || reading >= msgs) { pending = A_VIEW + Home; return; }
    Msg &m = msg[reading];
    lv_obj_set_style_bg_color(scr, C(DEEP), 0);
    char s[96], h[8], d[16] = "", c[16] = "";
    strip = box(scr, 0, 0, 480, 52, DEEP, 0);
    text(strip, 22, 13, 300, F25, lum(), alerting ? "Nouveau message" : m.mine ? "Message envoyé" : "Message");
    hhmm(m.time, h);
    text(strip, 358, 13, 100, F25, lum(), h, LV_TEXT_ALIGN_RIGHT);
    if (m.mine && !m.direct) strcpy(s, "Vous");
    else nameOf(m.from, s, sizeof(s));
    text(scr, 22, 54, 436, F35, C(TXT), s);
    Node *n = find(m.from);
    if (n && !m.mine) distance(n->lat, n->lon, d, c);
    snprintf(s, sizeof(s), "%s%s%s%s%s", m.direct ? "Privé" : chanName(m.ch), d[0] ? ", " : "", d, c[0] ? ", " : "", c);
    text(scr, 22, 98, 436, F21, C(SOFT), s);
    lv_obj_t *b = box(scr, 22, 138, 436, 240 + EXT, DEEP, 0);
    lv_obj_add_flag(b, (lv_obj_flag_t)(LV_OBJ_FLAG_SCROLLABLE | LV_OBJ_FLAG_CLICKABLE));
    lv_obj_set_scroll_dir(b, LV_DIR_VER);
    size_t z = strlen(m.text);
    lv_obj_t *l = text(b, 0, 0, 0, z < 90 ? F35 : z < 170 ? F25 : F21, tone(m), m.text);
    lv_label_set_long_mode(l, LV_LABEL_LONG_WRAP);
    lv_obj_set_width(l, 436);
    key(scr, 22, 394 + EXT, 212, 68, "Fermer", A_CLOSE, F25);
    key(scr, 246, 394 + EXT, 212, 68, m.mine ? "Écrire" : "Répondre", A_REPLY, F25, true);
}
void RadioFace::card(lv_obj_t *p, int y, int i)
{
    Msg &m = msg[i];
    lv_obj_t *c = box(p, 12, y, 456, 86, CARD, 12);
    lv_obj_add_flag(c, LV_OBJ_FLAG_CLICKABLE);
    lv_obj_set_style_bg_color(c, C(0x303840), LV_STATE_PRESSED);
    lv_obj_add_event_cb(c, onClick, LV_EVENT_CLICKED, (void *)(intptr_t)(A_READ + i));
    if (m.unread) lv_obj_set_style_bg_color(box(c, 0, 10, 5, 66, 0, 2), lum(), 0);
    char s[80], h[8], n[48];
    hhmm(m.time, h);
    nameOf(m.from, n, sizeof(n));
    if (m.mine) snprintf(s, sizeof(s), m.direct ? "Vous à %s" : "Vous", n);
    else copy8(s, n, sizeof(s));
    text(c, 14, 6, 340, F21, tone(m), s);
    text(c, 360, 8, 84, F18, C(SOFT), h, LV_TEXT_ALIGN_RIGHT);
    snprintf(s, sizeof(s), "%s%s", m.direct ? "Privé" : chanName(m.ch), !m.mine ? "" : m.st == 1 ? ", envoyé" : m.st == 2 ? ", échec" : "");
    text(c, 14, 32, 400, F18, C(m.st == 2 ? 0xff6a4d : SOFT), s);
    text(c, 14, 56, 430, F21, tone(m), m.text);
}
void RadioFace::bMessages(void)
{
    title("Messages");
    key(scr, 378, 6, 90, 44, "Écrire", A_VIEW + Write, F18);
    lv_obj_t *b = box(scr, 0, 58, 480, 422 + EXT, BODY, 0);
    lv_obj_add_flag(b, (lv_obj_flag_t)(LV_OBJ_FLAG_SCROLLABLE | LV_OBJ_FLAG_CLICKABLE));
    lv_obj_set_scroll_dir(b, LV_DIR_VER);
    int y = 0;
    for (int i = msgs - 1; i >= 0; i--) {
        if (opt(2, 3, 1) && isRobot(msg[i])) continue;
        card(b, y, i);
        y += 93;
    }
    if (!y) text(b, 24, 20, 430, F21, C(SOFT), "Aucun message pour l'instant.");
}
static int order[40];
void RadioFace::bStations(void)
{
    title("Stations");
    lv_obj_t *b = box(scr, 0, 58, 480, 422 + EXT, BODY, 0);
    lv_obj_add_flag(b, (lv_obj_flag_t)(LV_OBJ_FLAG_SCROLLABLE | LV_OBJ_FLAG_CLICKABLE));
    lv_obj_set_scroll_dir(b, LV_DIR_VER);
    int n = 0;
    for (int i = 0; i < nodes; i++) { // les 30 plus recentes
        if (node[i].num == own) continue;
        int j = n < 30 ? n++ : 30;
        if (j == 30 && node[order[29]].heard >= node[i].heard) continue;
        if (j == 30) j = 29;
        while (j > 0 && node[order[j - 1]].heard < node[i].heard) { order[j] = order[j - 1]; j--; }
        order[j] = i;
    }
    uint32_t t = host->now();
    for (int k = 0; k < n; k++) {
        Node &d = node[order[k]];
        lv_obj_t *c = box(b, 12, k * 67, 456, 60, CARD, 12);
        lv_obj_add_flag(c, LV_OBJ_FLAG_CLICKABLE);
        lv_obj_set_style_bg_color(c, C(0x303840), LV_STATE_PRESSED);
        lv_obj_add_event_cb(c, onClick, LV_EVENT_CLICKED, (void *)(intptr_t)(A_STATION + order[k]));
        char s[64], a[16], z[16];
        text(c, 14, 6, 320, F21, C(TXT), nameOf(d.num, s, sizeof(s)));
        uint32_t m = t && d.heard && t > d.heard ? (t - d.heard) / 60 : 0;
        const char *v = d.via == 2 ? "Par Internet" : d.via ? "Par radio" : "Entendue";
        if (!d.heard) snprintf(s, sizeof(s), "Pas encore entendue");
        else if (m < 1) snprintf(s, sizeof(s), "%s, à l'instant", v);
        else if (m < 60) snprintf(s, sizeof(s), "%s, il y a %u min", v, (unsigned)m);
        else if (m < 2880) snprintf(s, sizeof(s), "%s, il y a %u h", v, (unsigned)(m / 60));
        else snprintf(s, sizeof(s), "%s, il y a %u jours", v, (unsigned)(m / 1440));
        text(c, 14, 33, 320, F18, C(SOFT), s);
        distance(d.lat, d.lon, a, z);
        text(c, 340, 6, 104, F21, lum(), a, LV_TEXT_ALIGN_RIGHT);
        text(c, 340, 33, 104, F18, lum(), z, LV_TEXT_ALIGN_RIGHT);
    }
    if (!n) text(b, 24, 20, 430, F21, C(SOFT), "Aucune station entendue.");
}

#define FN "éèà", " ", "effacer", "envoyer", ""
static const char *KB0[] = {"1", "2", "3", "4", "5", "6", "7", "8", "9", "0", "\n", "a", "z", "e", "r", "t", "y", "u", "i", "o", "p", "\n",
                            "q", "s", "d", "f", "g", "h", "j", "k", "l", "m", "\n", "w", "x", "c", "v", "b", "n", ",", ".", "?", "'", "\n", "ABC", FN};
static const char *KB1[] = {"1", "2", "3", "4", "5", "6", "7", "8", "9", "0", "\n", "A", "Z", "E", "R", "T", "Y", "U", "I", "O", "P", "\n",
                            "Q", "S", "D", "F", "G", "H", "J", "K", "L", "M", "\n", "W", "X", "C", "V", "B", "N", ";", ":", "!", "-", "\n", "abc", FN};
static const char *KB2[] = {"é", "è", "ê", "ë", "à", "â", "ç", "ù", "û", "ô", "\n", "î", "ï", "œ", "É", "È", "À", "Ç", "°", "€", "%", "\n",
                            "+", "-", "*", "/", "=", "(", ")", "@", "#", "&", "\n", "\"", ":", ";", "!", "_", "<", ">", ",", ".", "?", "\n", "abc", "ABC", " ", "effacer", "envoyer", ""};
static const char **KBS[3] = {KB0, KB1, KB2};
static void kbSet(lv_obj_t *k, int p)
{
    lv_buttonmatrix_set_map(k, KBS[p]);
    lv_buttonmatrix_set_button_width(k, 40, 3);
    lv_buttonmatrix_set_button_width(k, 41, 3);
    lv_buttonmatrix_set_button_width(k, 42, 5);
    lv_buttonmatrix_set_button_width(k, 43, 4);
    lv_buttonmatrix_set_button_width(k, 44, 4);
    lv_buttonmatrix_set_button_ctrl(k, 44, LV_BUTTONMATRIX_CTRL_CHECKED);
}
void RadioFace::onKey(lv_event_t *e)
{
    lv_obj_t *o = (lv_obj_t *)lv_event_get_target(e);
    uint32_t i = lv_buttonmatrix_get_selected_button(o);
    if (i == LV_BUTTONMATRIX_BUTTON_NONE) return;
    const char *s = lv_buttonmatrix_get_button_text(o, i);
    size_t l = strlen(F->buf);
    if (i == 44) { if (l) F->pending = A_SEND; return; }
    if (i == 43) {
        while (l && ((uint8_t)F->buf[l - 1] & 0xC0) == 0x80) l--;
        if (l) l--;
        F->buf[l] = 0;
    } else if (i == 40 || i == 41) {
        F->kbPage = !strcmp(s, "ABC") ? 1 : !strcmp(s, "abc") ? 0 : 2;
        kbSet(o, F->kbPage);
        return;
    } else if (l + strlen(s) < sizeof(F->buf) - 1)
        strcat(F->buf, s);
    lv_label_set_text(F->lBuf, F->buf);
    lv_obj_scroll_to_y(lv_obj_get_parent(F->lBuf), LV_COORD_MAX, LV_ANIM_OFF);
}
void RadioFace::typed(const char *s)
{
    if (off || pending >= 0) return;
    if (view == Device) { host->write(s); return; }
    size_t l = strlen(buf);
    const bool erase = *s == '\b', enter = *s == '\r';
    if (view != Write) { // taper ouvre la page Ecrire, ou repond au message affiche
        if (erase || enter || (view != Home && view != Messages && view != Read)) return;
        act(view == Read ? (int)A_REPLY : A_VIEW + Write);
        l = strlen(buf);
    }
    if (enter) { if (l) pending = A_SEND; return; }
    if (erase) {
        while (l && ((uint8_t)buf[l - 1] & 0xC0) == 0x80) l--;
        buf[l ? l - 1 : 0] = 0;
    } else if (l + strlen(s) < sizeof(buf) - 1) strcat(buf, s);
    if (!lBuf) return;
    lv_label_set_text(lBuf, buf[0] ? buf : toDirect ? "Votre message privé" : "Votre message");
    lv_obj_set_style_text_opa(lBuf, buf[0] ? LV_OPA_COVER : LV_OPA_50, 0);
    lv_obj_scroll_to_y(lv_obj_get_parent(lBuf), LV_COORD_MAX, LV_ANIM_OFF);
}
void RadioFace::back(void)
{
    if (view == Ring || view == Home || pending >= 0) return;
    if (view == Read) pending = A_CLOSE;
    else if (view == Device) pending = DEVICE + 1;
    else pending = A_VIEW + (view == Place || view == Weather ? Set5 : Home);
}
void RadioFace::bWrite(void)
{
    title("Écrire");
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
    lBuf = text(d, 12, 6, 0, F21, lum(), buf[0] ? buf : toDirect ? "Votre message privé" : "Votre message");
    lv_label_set_long_mode(lBuf, LV_LABEL_LONG_WRAP);
    lv_obj_set_width(lBuf, 430);
    lv_obj_set_style_text_opa(lBuf, buf[0] ? LV_OPA_COVER : LV_OPA_50, 0);
    lv_obj_t *f = box(scr, 12, 131 + EXT, 456, 40, BODY, 0);
    lv_obj_add_flag(f, LV_OBJ_FLAG_SCROLLABLE);
    lv_obj_set_scroll_dir(f, LV_DIR_HOR);
    lv_obj_set_scrollbar_mode(f, LV_SCROLLBAR_MODE_OFF);
    int x = 0;
    for (int i = 0; i < 4; i++) {
        lv_point_t z;
        lv_text_get_size(&z, cfg.phrase[i], F18, 0, 0, LV_COORD_MAX, LV_TEXT_FLAG_NONE);
        lv_obj_t *p = key(f, x, 0, z.x + 26, 38, cfg.phrase[i], A_PHRASE + i, F18);
        lv_obj_add_event_cb(p, onHold, LV_EVENT_LONG_PRESSED, (void *)(intptr_t)i);
        x += z.x + 33;
    }
    kb = lv_buttonmatrix_create(scr);
    lv_obj_remove_style_all(kb);
    lv_obj_set_pos(kb, 8, 176 + EXT);
    lv_obj_set_size(kb, 464, 298);
    lv_obj_set_style_pad_gap(kb, 5, 0);
    lv_obj_set_style_text_font(kb, F25, LV_PART_ITEMS);
    lv_obj_set_style_text_color(kb, C(TXT), LV_PART_ITEMS);
    lv_obj_set_style_bg_color(kb, C(KEY), LV_PART_ITEMS);
    lv_obj_set_style_bg_opa(kb, LV_OPA_COVER, LV_PART_ITEMS);
    lv_obj_set_style_radius(kb, 8, LV_PART_ITEMS);
    lv_obj_set_style_bg_color(kb, C(0x46535d), (lv_style_selector_t)(LV_PART_ITEMS | LV_STATE_PRESSED));
    lv_obj_set_style_bg_color(kb, lum(), (lv_style_selector_t)(LV_PART_ITEMS | LV_STATE_CHECKED));
    lv_obj_set_style_text_color(kb, C(0x171412), (lv_style_selector_t)(LV_PART_ITEMS | LV_STATE_CHECKED));
    kbSet(kb, kbPage);
    lv_obj_add_event_cb(kb, onKey, LV_EVENT_VALUE_CHANGED, nullptr);
}
void RadioFace::bRadio(void)
{
    title("Radioamateur");
    int y = 58;
    char s[64], a[12], b[12];
    static const char *Q[5][2] = {{"QTH", "Position"}, {"QSL", "Bien reçu"}, {"QRM", "Brouillage"}, {"QSB", "Évanouissement"}, {"QSY", "Changer de fréquence"}};
    static const char *BF[5] = {"14,100", "18,110", "21,150", "24,930", "28,200"};
    for (int k = 0; k < 4; k++) {
        if (!(cfg.o[4][1] >> k & 1)) continue;
        const int H = k ? 172 : 140;
        lv_obj_t *c = box(scr, 12, y, 456, H, CARD, 12);
        const char *T[4] = {"Propagation", "", s, "Code Q"};
        if (k == 2) {
            strcpy(s, "Derniers DX");
            for (int i = 0, n = 0; i < 4 && cfg.dxBands != 15; i++)
                if (cfg.dxBands >> i & 1) { strcat(s, n++ ? ", " : " : "); strcat(s, BANDS[i]); }
        }
        lUtc = k == 1 ? text(c, 14, 6, 428, F18, C(SOFT), "") : (text(c, 14, 6, 428, F18, C(SOFT), T[k]), lUtc);
        if ((k == 0 && !solar.ok) || (k == 2 && !dxCount))
            text(c, 14, 38, 428, F21, C(TXT), host->wifiState() == 2 ? k == 2 && dxNone ? "Aucun DX récent sur ces bandes." : "Données en cours de chargement." : host->app() ? "Internet coupé : Réglages, Radio." : host->wifiState() ? "Wi-Fi non connecté." : "Activez le Wi-Fi : Réglages, menu 5.");
        else if (k == 0) {
            static const char *N[4] = {"SFI", "Taches", "A", "K"}, *E[4] = {"flux solaire", "sur le Soleil", "magnét. 24 h", "magnét. 3 h"};
            lv_obj_add_flag(c, LV_OBJ_FLAG_CLICKABLE);
            lv_obj_set_style_bg_color(c, C(0x303840), LV_STATE_PRESSED);
            lv_obj_add_event_cb(c, onClick, LV_EVENT_CLICKED, (void *)(intptr_t)(A_VIEW + Help));
            text(c, 242, 6, 200, F18, lum(), "Explications", LV_TEXT_ALIGN_RIGHT);
            for (int i = 0; i < 4; i++) {
                info[i] = text(c, 8 + i * 110, 23, 110, F35, lum(), "", LV_TEXT_ALIGN_CENTER);
                text(c, 8 + i * 110, 62, 110, F18, C(TXT), N[i], LV_TEXT_ALIGN_CENTER);
                text(c, 6 + i * 111, 83, 112, F18, C(SOFT), E[i], LV_TEXT_ALIGN_CENTER);
                info[4 + i] = text(c, 5 + i * 111, 111, 114, F18, C(SOFT), "", LV_TEXT_ALIGN_CENTER);
            }
        } else if (k == 2) { // deux fois cinq lignes dans une fenetre de cinq : les anciennes descendent sans rien redessiner d'autre
            mover = box(box(c, 14, 31, 428, 135, CARD, 0), 0, 0, 428, 270, CARD, 0);
            shownN = dxCount;
            memcpy(shown, dx, sizeof(shown));
            for (int i = 0; i < 10; i++) {
                snprintf(s, sizeof(s), "%s MHz", dx[i % 5].freq);
                dxRow[i][0] = text(mover, 0, i * 27, 180, F21, C(TXT), i < dxCount ? s : "");
                dxRow[i][1] = text(mover, 186, i * 27, 242, F21, lum(), i < dxCount ? dx[i].call : "", LV_TEXT_ALIGN_RIGHT);
            }
        } else
            for (int i = 0; i < 5; i++) {
                if (k == 3) strcpy(s, Q[i][0]);
                else sprintf(s, "%s MHz", BF[i]);
                text(c, 14, 31 + i * 27, 180, F21, C(TXT), s);
                lv_obj_t *r = text(c, 200, 31 + i * 27, 242, F21, lum(), k == 1 ? "" : Q[i][1], LV_TEXT_ALIGN_RIGHT);
                if (k == 1) beacon[i] = r;
            }
        y += H + 8;
    }
    lv_obj_t *c = box(scr, 12, y, 456, 40, CARD, 12);
    lv_obj_add_flag(c, LV_OBJ_FLAG_CLICKABLE);
    lv_obj_set_style_bg_color(c, C(0x303840), LV_STATE_PRESSED);
    lv_obj_add_event_cb(c, onClick, LV_EVENT_CLICKED, (void *)(intptr_t)(A_VIEW + Help));
    text(c, 14, 10, 140, F18, C(SOFT), "Tempête solaire");
    lStorm = text(c, 150, 8, 292, F21, C(TXT), "", LV_TEXT_ALIGN_RIGHT);
    radioTexts();
    y += 48;
    if (y > 436) return; // plus de place : le locator et le soleil sont aussi sur l'accueil
    c = box(scr, 12, y, 456, 40, CARD, 12);
    locator(s);
    text(c, 14, 8, 110, F21, C(TXT), s);
    sun(a, b);
    snprintf(s, sizeof(s), "Lever %s", a);
    text(c, 130, 8, 140, F21, C(TXT), s, LV_TEXT_ALIGN_CENTER);
    snprintf(s, sizeof(s), "Coucher %s", b);
    text(c, 282, 8, 160, F21, C(TXT), s, LV_TEXT_ALIGN_RIGHT);
}
static const uint32_t GOOD = 0x7be08a, FAIR = 0xffc53a, BAD = 0xff6a4d;
void RadioFace::stormText(char *s, uint32_t &col)
{
    static const char *N[6] = {"", "mineure", "modérée", "forte", "sévère", "extrême"};
    col = SOFT;
    if (!storm.ok) { strcpy(s, host->wifiState() == 2 ? "en attente" : host->app() ? "Internet coupé" : host->wifiState() ? "Wi-Fi non connecté" : "Wi-Fi coupé"); return; }
    const int v[3] = {storm.g, storm.s, storm.r};
    static const char *T[3] = {"magnétique G%d", "radiations S%d", "coupure radio R%d"}, *U = "GSR";
    int n = 0, top = 0;
    for (int i = 0; i < 3; i++) { n += v[i] > 0; if (v[i] > top) top = v[i]; }
    col = !top ? GOOD : top < 3 ? FAIR : BAD;
    if (!n) { strcpy(s, "aucune"); return; }
    s[0] = 0;
    for (int i = 0; i < 3; i++)
        if (v[i] > 0) {
            char *e = s + strlen(s);
            if (n == 1) { sprintf(e, T[i], v[i]); strcat(s, ", "); strcat(s, N[v[i]]); }
            else sprintf(e, "%s%c%d%s%s", e == s ? "" : ", ", U[i], v[i], n == 2 ? " " : "", n == 2 ? N[v[i]] : "");
        }
}
void RadioFace::radioTexts(void)
{
    char s[80];
    uint32_t col;
    if (info[0] && solar.ok) {
        const int V[4] = {solar.sfi, solar.spots, solar.a, solar.k};
        static const char *B[4] = {"80-40 m", "30-20 m", "17-15 m", "12-10 m"}, *Q[4] = {"–", "faible", "moyen", "bon"};
        const bool night = !isDaylight();
        for (int i = 0; i < 4; i++) {
            sprintf(s, "%d", V[i]);
            setText(info[i], s);
            int q = solar.cond[night][i] & 3;
            sprintf(s, "%.5s %s", B[i], Q[q]);
            setText(info[4 + i], s);
            lv_obj_set_style_text_color(info[4 + i], C(q == 3 ? GOOD : q == 2 ? FAIR : q ? BAD : SOFT), 0);
        }
    }
    if (lStorm) {
        stormText(s, col);
        setText(lStorm, s);
        lv_obj_set_style_text_color(lStorm, C(col), 0);
    }
}
// Nouvelles donnees : ne changer que les textes, et faire descendre les lignes DX
void RadioFace::radioFresh(void)
{
    const bool wantS = cfg.o[4][1] & 1 && solar.ok, wantD = cfg.o[4][1] & 4 && dxCount;
    if (wantS != (info[0] != nullptr) || wantD != (mover != nullptr) || (cfg.o[4][1] & 4 && !dxCount) || (mover && (dxCount != 5 || shownN != 5))) {
        if (!(mover && dxCount == shownN && !memcmp(dx, shown, sizeof(shown)))) { build(); return; }
    }
    radioTexts();
    if (!mover) return;
    auto same = [&](int k) { // la nouvelle liste est l'ancienne, decalee de k lignes
        for (int i = k; i < 5; i++)
            if (strcmp(dx[i].freq, shown[i - k].freq) || strcmp(dx[i].call, shown[i - k].call)) return false;
        return true;
    };
    int k = 0;
    while (k < 5 && !same(k)) k++;
    if (!k) return;
    for (int i = 0; i < 10; i++) {
        const Dx *d = i < 5 ? &dx[i] : i < 5 + k ? &shown[i - k] : nullptr;
        char s[24] = "";
        if (d) snprintf(s, sizeof(s), "%s MHz", d->freq);
        setText(dxRow[i][0], s);
        setText(dxRow[i][1], d ? d->call : "");
    }
    memcpy(shown, dx, sizeof(shown));
    lv_obj_set_y(mover, -27 * k);
    lv_anim_t a;
    lv_anim_init(&a);
    lv_anim_set_var(&a, mover);
    lv_anim_set_exec_cb(&a, [](void *o, int32_t v) { lv_obj_set_y((lv_obj_t *)o, v); });
    lv_anim_set_values(&a, -27 * k, 0);
    lv_anim_set_duration(&a, 400 + 150 * k);
    lv_anim_set_path_cb(&a, lv_anim_path_ease_in_out);
    lv_anim_start(&a);
}
void RadioFace::bHelp(void)
{
    title("Comprendre", Radio);
    static const char *N[6] = {"SFI", "Taches", "A", "K", "Tempête", "Éruption"};
    static const char *E[6] = {"Flux solaire, de 65 à 300. Plus il est haut, plus les bandes hautes (15 à 10 m) s'ouvrent.",
        "Nombre de taches sur le Soleil. Plus il y en a, plus le flux monte.",
        "Agitation magnétique sur 24 h. Sous 10, c'est calme. Au-dessus de 30, la HF souffre.",
        "Agitation des 3 dernières heures, de 0 à 9. Jusqu'à 2, tout va bien. À partir de 5, tempête.",
        "G : champ magnétique. S : radiations. R : coupure radio en HF. De 1 (mineure) à 5 (extrême).",
        "Rayons X du Soleil. A et B : calme. C : petite, sans effet. M : moyenne. X : forte, coupe la HF de jour."};
    const int V[4] = {solar.sfi, solar.spots, solar.a, solar.k};
    static const int L[4][2] = {{80, 120}, {30, 100}, {10, 30}, {3, 5}}; // seuils usuels
    static const char *W[4][3] = {{"faible", "moyen", "bon"}, {"peu", "moyen", "beaucoup"}, {"calme", "agité", "perturbé"}, {"calme", "agité", "tempête"}};
    for (int i = 0; i < 6; i++) {
        lv_obj_t *c = box(scr, 12, 56 + i * 70, 456, 67, CARD, 10);
        char s[80];
        uint32_t col = SOFT;
        text(c, 14, 1, 120, F21, lum(), N[i]);
        if (i == 5) {
            const bool on = flareTick && lv_tick_get() - flareTick < 3600000;
            strcpy(s, on ? flare.cls : "en attente");
            if (on) col = HUE[flare.rank & 3];
        } else if (i == 4) stormText(s, col);
        else if (!solar.ok) strcpy(s, "en attente");
        else {
            int q = V[i] < L[i][0] ? 0 : V[i] < L[i][1] ? 1 : 2;
            snprintf(s, sizeof(s), "%d, %s", V[i], W[i][q]);
            col = q == 1 ? FAIR : (q == 2) == (i < 2) ? GOOD : BAD;
        }
        text(c, 130, 1, 312, F21, C(col), s, LV_TEXT_ALIGN_RIGHT);
        lv_obj_t *l = text(c, 14, 25, 0, F18, C(TXT), E[i]);
        lv_label_set_long_mode(l, LV_LABEL_LONG_WRAP);
        lv_obj_set_width(l, 430);
    }
}
void RadioFace::bAlarm(void)
{
    title("Réveil");
    auto &a = al.a[alTab];
    for (int i = 0; i < 2; i++) key(scr, 184 + i * 62, 6, 56, 44, i ? "2" : "1", A_AL + i, F21, i == alTab);
    key(scr, 322, 6, 146, 44, a.on ? "Activé" : "Désactivé", A_AL + AL_ON, F21, a.on);
    lv_obj_t *d = box(scr, 12, 58, 456, 180, DEEP, 14);
    lv_obj_set_style_border_width(d, 1, 0);
    lv_obj_set_style_border_color(d, C(RULE), 0);
    lv_color_t c = a.on ? lum() : C(SOFT);
    lHour = text(d, 14, 4, 200, &rf_font_150, c, "", LV_TEXT_ALIGN_CENTER);
    lMin = text(d, 242, 4, 200, &rf_font_150, c, "", LV_TEXT_ALIGN_CENTER);
    lv_label_set_long_mode(text(d, 203, 0, 50, &rf_font_150, c, ":", LV_TEXT_ALIGN_CENTER), LV_LABEL_LONG_CLIP);
    for (int i = 0; i < 4; i++) {
        static const int X[4] = {28, 118, 256, 346};
        lv_obj_t *k = key(d, X[i], 126, 82, 46, i & 1 ? "+" : "-", -1, F35);
        lv_obj_add_event_cb(k, onStep, LV_EVENT_SHORT_CLICKED, (void *)(intptr_t)i);
        lv_obj_add_event_cb(k, onStep, LV_EVENT_LONG_PRESSED_REPEAT, (void *)(intptr_t)i);
    }
    static const char *J[7] = {"L", "M", "M", "J", "V", "S", "D"};
    for (int i = 0; i < 7; i++) key(scr, 12 + i * 66, 246, 60, 42, J[i], A_AL + AL_DAY + (i + 1) % 7, F21, a.days >> ((i + 1) % 7) & 1);
    lDate = text(scr, 14, 296, 452, F21, lum(), "");
    static const char *S[4] = {"Progressive", "Forte", "Morse", "Lumière seule"}, *R[3] = {"5 min", "10 min", "15 min"};
    text(scr, 14, 326, 200, F18, C(SOFT), "Sonnerie");
    text(scr, 14, 398, 200, F18, C(SOFT), "Répéter après");
    for (int r = 0; r < 2; r++)
        for (int i = 0, x = 14; i < (r ? 3 : 4); i++) {
            lv_point_t z;
            const char *s = r ? R[i] : S[i];
            lv_text_get_size(&z, s, F18, 0, 0, LV_COORD_MAX, LV_TEXT_FLAG_NONE);
            key(scr, x, 350 + r * 72, z.x + 24, 39, s, A_AL + (r ? AL_SNOOZE : AL_SOUND) + i, F18, (r ? al.snooze : al.sound) == i);
            x += z.x + 30;
        }
    key(scr, 336, 414, 132, 47, trying ? "Silence" : "Essayer", A_AL + AL_TRY, F21);
}
void RadioFace::bRing(void)
{
    text(scr, 0, 24, 480, F35, C(TXT), "Réveil", LV_TEXT_ALIGN_CENTER);
    digits = text(scr, 30, 96, 420, &rf_font_150, lum(), "", LV_TEXT_ALIGN_CENTER);
    lv_label_set_long_mode(digits, LV_LABEL_LONG_CLIP);
    lDate = text(scr, 20, 262, 440, F25, C(TXT), "", LV_TEXT_ALIGN_CENTER);
    char s[24];
    sprintf(s, "Encore %d min", SNOOZE[al.snooze % 3]);
    key(scr, 16, 330 + EXT, 218, 132, s, A_AL + AL_LATER, F25);
    key(scr, 246, 330 + EXT, 218, 132, "Arrêter", A_AL + AL_STOP, F35, true);
}
void RadioFace::bWeather(void)
{
    title("Serveur météo", Set5);
    for (int i = 0; i < WX_SERVERS; i++) {
        bool on = cfg.o[1][4] == i;
        lv_obj_t *c = box(scr, 12, 58 + i * 63, 456, 57, CARD, 12);
        lv_obj_add_flag(c, LV_OBJ_FLAG_CLICKABLE);
        lv_obj_set_style_bg_color(c, C(0x303840), LV_STATE_PRESSED);
        lv_obj_add_event_cb(c, onClick, LV_EVENT_CLICKED, (void *)(intptr_t)(A_WX + i));
        lv_obj_t *o = box(c, 16, 18, 20, 20, CARD, 10);
        lv_obj_set_style_border_width(o, on ? 6 : 2, 0);
        lv_obj_set_style_border_color(o, on ? lum() : C(SOFT), 0);
        text(c, 52, 5, 390, F21, on ? lum() : C(TXT), WXS[i][1]);
        text(c, 52, 31, 390, F18, C(SOFT), WXS[i][2]);
    }
    char s[80];
    Node *me = find(own);
    if (!host->wifiState()) strcpy(s, host->app() ? "Internet coupé : Réglages, Radio." : "Wi-Fi coupé : activez-le dans Réglages, menu 5.");
    else if (host->wifiState() == 1) strcpy(s, "Wi-Fi non connecté.");
    else if (!me || (!me->lat && !me->lon)) strcpy(s, host->app() ? "Position de l'appareil inconnue." : "Position de l'écran inconnue.");
    else if (opt(4, 4, 1)) strcpy(s, "Météo masquée sur l'accueil.");
    else if (weatherOn()) snprintf(s, sizeof(s), "En ce moment : %d °C, %s", (int)lroundf(wx.temp), WXK[wx.kind]);
    else strcpy(s, "En attente de la réponse du serveur.");
    text(scr, 16, 444, 448, F21, C(TXT), s);
}
void RadioFace::placeTexts(void)
{
    char s[64], cur[8];
    double la, lo;
    if (cfg.gps) {
        const bool eth = cfg.gps == 2;
        const int st = source(la, lo);
        const bool live = st > 0, fix = st == 2;
        locator(cur);
        if (fix) locatorOf(la, lo, s);
        if (eth) setText(lPlace[0], fix ? s : live ? "Position demandée" : "Passerelle inconnue");
        else setText(lPlace[0], fix ? s : live ? "Attente des satellites" : "Aucun GPS détecté");
        lv_obj_set_style_text_color(lPlace[0], fix ? lum() : C(TXT), 0);
        const bool moving = fix && strcmp(s, cur);
        if (eth) strcpy(s, fix ? "Position de la passerelle" : live ? "La passerelle n'a pas encore répondu" : "Elle doit porter votre indicatif");
        else if (live) snprintf(s, sizeof(s), gps.sats > 1 ? "%d satellites" : "%d satellite", gps.sats);
        else strcpy(s, "Recherche toutes les 30 secondes");
        setText(lPlace[1], s);
        snprintf(s, sizeof(s), moving ? "%s transmis, nouveau carré à confirmer" : fix ? "%s est transmis" : "%s reste transmis", cur);
        setText(lPlace[2], s);
        return;
    }
    for (int i = 0; i < 6; i++) { s[0] = place[i]; s[1] = 0; setText(lPlace[i], s); }
    locatorCenter(place, la, lo);
    snprintf(s, sizeof(s), "Centre du carré : %.3f° %c, %.3f° %c", fabs(la), la < 0 ? 'S' : 'N', fabs(lo), lo < 0 ? 'O' : 'E');
    for (char *p = s; *p; p++) if (*p == '.') *p = ',';
    setText(lPlace[6], s);
    locator(cur);
    const bool same = !strcmp(cur, place);
    snprintf(s, sizeof(s), same ? "%s est transmis" : "Transmettre %s", place);
    setText(lPlace[7], s);
    lv_obj_set_style_bg_color(lv_obj_get_parent(lPlace[7]), same ? C(KEY) : lum(), 0);
    lv_obj_set_style_text_color(lPlace[7], C(same ? SOFT : 0x171412), 0);
}
void RadioFace::bPlace(void)
{
    title("Position", Set5);
    static const char *T[3] = {"Locator fixe", "GPS", "Ethernet"};
    if (host->app()) text(scr, 16, 70, 448, F21, C(TXT), "Locator transmis par l'appareil relié");
    else for (int i = 0; i < 3; i++) key(scr, 12 + i * 154, 58, 148, 44, T[i], A_FIXED + i, F21, cfg.gps == i);
    lv_obj_t *d = box(scr, 12, 112, 456, 180, DEEP, 14), *l;
    lv_obj_set_style_border_width(d, 1, 0);
    lv_obj_set_style_border_color(d, C(RULE), 0);
    if (cfg.gps) {
        lPlace[0] = text(d, 8, 24, 440, F35, lum(), "", LV_TEXT_ALIGN_CENTER);
        lPlace[1] = text(d, 8, 84, 440, F21, C(TXT), "", LV_TEXT_ALIGN_CENTER);
        lPlace[2] = text(d, 8, 124, 440, F21, C(SOFT), "", LV_TEXT_ALIGN_CENTER);
        l = text(scr, 14, 308, 0, F18, C(SOFT), cfg.gps == 2 ? "L'écran suit la passerelle. Elle peut recevoir sa position par Ethernet, de l'application Meshtastic : à choisir dans le programme MeshLink, page Réglages.\n\nElle arrive à 3 km près : le carré peut être celui d'à côté. Un nouveau carré part après une minute, et au plus toutes les dix minutes." : "Pour un récepteur GPS Grove, branché sur la prise Grove I2C de l'écran.\n\nSeul le centre du carré est transmis, jamais votre position exacte. Un nouveau carré part après une minute, et au plus toutes les dix minutes.");
        lv_label_set_long_mode(l, LV_LABEL_LONG_WRAP);
        lv_obj_set_width(l, 452);
        placeTexts();
        return;
    }
    for (int i = 0; i < 6; i++) {
        const int x = 14 + i * 72;
        for (int k = 0; k < 2; k++) {
            lv_obj_t *b = key(d, x, k ? 10 : 124, 66, 46, k ? "+" : "-", -1, F35);
            lv_obj_add_event_cb(b, onPlace, LV_EVENT_SHORT_CLICKED, (void *)(intptr_t)(i * 2 + k));
            lv_obj_add_event_cb(b, onPlace, LV_EVENT_LONG_PRESSED_REPEAT, (void *)(intptr_t)(i * 2 + k));
        }
        lPlace[i] = text(d, x, 69, 66, F35, lum(), "", LV_TEXT_ALIGN_CENTER);
    }
    lPlace[6] = text(scr, 14, 302, 452, F21, C(TXT), "", LV_TEXT_ALIGN_CENTER);
    lPlace[7] = lv_obj_get_child(key(scr, 12, 336, 456, 54, "", A_PLACE, F25), 0);
    l = text(scr, 14, 402, 0, F18, C(SOFT), host->app() ? "Position publique : le centre du carré, pas votre adresse." : "Position publique : le centre du carré, pas votre adresse. Celle de la passerelle se règle dans le programme MeshLink.");
    lv_label_set_long_mode(l, LV_LABEL_LONG_WRAP);
    lv_obj_set_width(l, 452);
    placeTexts();
}
void RadioFace::bApp(void) // application Windows ou Android : reglages propres a l'ordinateur
{
    title("Application");
    key(scr, 226, 6, 104, 44, "Réveil", A_VIEW + Alarm, F21);
    key(scr, 336, 6, 132, 44, "Meshtastic", DEVICE, F21);
    tabs(5);
    const int tall = 324 + EXT;
    int y = 56;
    Host::Option o = {};
    int lines = 0;
    while (lines < 9 && host->option(lines, o)) lines++;
    const int step = lines * 63 > tall ? 68 : 63; // plus haut : la derniere ligne visible est coupee, on voit qu'il y a une suite
    o = {};
    lv_obj_t *b = box(scr, 0, 56, 480, tall, BODY, 0);
    if (lines * step > tall) { // la suite en glissant
        lv_obj_add_flag(b, (lv_obj_flag_t)(LV_OBJ_FLAG_SCROLLABLE | LV_OBJ_FLAG_CLICKABLE));
        lv_obj_set_scroll_dir(b, LV_DIR_VER);
    }
    y = 0;
    for (int l = 0; l < lines && host->option(l, o); l++, y += step) {
        text(b, 14, y, 450, F18, C(SOFT), o.label);
        int x = 14;
        for (int i = 0; i < 5 && o.choice[i]; i++) {
            lv_point_t z;
            lv_text_get_size(&z, o.choice[i], F18, 0, 0, LV_COORD_MAX, LV_TEXT_FLAG_NONE);
            key(b, x, y + 22, z.x + 24, 36, o.choice[i], A_APP + l * 10 + i, F18, o.on == i);
            x += z.x + 30;
        }
        o = {};
    }
    lv_obj_update_layout(b);
    lv_obj_scroll_to_y(b, appScroll, LV_ANIM_OFF);
    lv_obj_add_event_cb(b, [](lv_event_t *e) { F->appScroll = lv_obj_get_scroll_y((lv_obj_t *)lv_event_get_target(e)); }, LV_EVENT_SCROLL, nullptr);
    box(scr, 14, 381 + EXT, 452, 1, RULE, 0);
    lDate = text(scr, 14, 386 + EXT, 452, F18, C(TXT), "");
}
void RadioFace::tabs(int m) // menus en bas ; sur le PC et le telephone, un de plus pour l'application
{
    static const char *I[5] = {"\uE08B", "\uE1DD", "\uE05D", "\uE122", "\uE409"};
    const int n = host->app() ? 6 : 5, w = n == 6 ? 71 : 86, step = n == 6 ? 77 : 92;
    for (int i = 0; i < n; i++) {
        const char *s = I[i % 5];
        const lv_font_t *f = i < 5 ? ICO : host->icon(&s);
        lv_obj_t *k = key(scr, 12 + i * step, 414 + EXT, w, 60, i < 5 ? MENU[i].name : "Appli", A_VIEW + (i < 5 ? Set1 + i : App), F18, i == m);
        lv_obj_align(lv_obj_get_child(k, 0), LV_ALIGN_CENTER, 0, 16);
        text(k, 0, 6, w, f, i == m ? C(0x171412) : lum(), s, LV_TEXT_ALIGN_CENTER);
    }
}
void RadioFace::bSettings(int m)
{
    char s[40];
    snprintf(s, sizeof(s), "Réglages %d", m + 1);
    title(s);
    key(scr, 336, 6, 132, 44, "Meshtastic", host->app() ? (int)DEVICE : (int)A_CLASSIC, F21);
    key(scr, 226, 6, 104, 44, "Réveil", A_VIEW + Alarm, F21);
    for (int l = 0; l < 5 && MENU[m].line[l].label; l++) {
        const Line &q = MENU[m].line[l];
        int y = 56 + l * 71;
        text(scr, 14, y, 450, F18, C(SOFT), m == 4 && l == 3 && host->app() ? "Internet (indices, DX, météo)" : q.label);
        int x = 14;
        if (m == 3 && l == 3) {
            snprintf(s, sizeof(s), "%d sur 20", nightLevel());
            for (int i = 0; i < 2; i++) {
                lv_obj_t *k = key(scr, i ? 208 : 14, y + 24, 72, 39, i ? "+" : "-", -1, F25);
                lv_obj_add_event_cb(k, onLevel, LV_EVENT_SHORT_CLICKED, (void *)(intptr_t)(i ? 1 : -1));
                lv_obj_add_event_cb(k, onLevel, LV_EVENT_LONG_PRESSED_REPEAT, (void *)(intptr_t)(i ? 1 : -1));
            }
            lv_label_set_long_mode(lLevel = text(scr, 92, y + 31, 110, F21, lum(), s, LV_TEXT_ALIGN_CENTER), LV_LABEL_LONG_CLIP);
            if (!opt(3, 0, 4)) key(scr, 292, y + 24, 172, 39, preview ? "Arrêter l'essai" : "Essayer 2 min", A_NIGHT, F18, preview != 0);
        }
        const bool hours = m == 3 && (l == 1 || l == 2);
        const int total = hours ? 24 : 8;
        char h[8];
        auto name = [&](int i) -> const char * { if (!hours) return q.choice[i]; sprintf(h, "%d h", i); return h; };
        auto wide = [&](const char *c) { lv_point_t z; lv_text_get_size(&z, c, F18, 0, 0, LV_COORD_MAX, LV_TEXT_FLAG_NONE); return (int)z.x; };
        int sum = 0, count = 0;
        for (; count < total && name(count); count++) sum += wide(name(count)) + 30;
        int pad = 24, gap = 6;
        if (sum - gap > 454) { sum -= count * 8; pad = 17; gap = 5; } // serre un peu
        lv_obj_t *row = scr;
        int rx = x, ry = y + 24, mid = 0;
        if (sum - gap > 454) { // ne tient pas : ligne qui glisse sous le doigt
            row = box(scr, 0, ry, 480, 39, BODY, 0);
            lv_obj_add_flag(row, LV_OBJ_FLAG_SCROLLABLE);
            lv_obj_set_scroll_dir(row, LV_DIR_HOR);
            lv_obj_set_scrollbar_mode(row, LV_SCROLLBAR_MODE_OFF);
            lv_obj_set_style_pad_right(row, 14, 0);
            ry = 0; pad = 26; gap = 7;
        }
        for (int i = 0; i < count; i++) {
            const char *c = name(i);
            int w = wide(c) + pad;
            bool on = q.max ? cfg.o[m][l] >> i & 1 : cfg.o[m][l] == i;
            if (m == 4 && l == 3) on = (host->wifiState() != 0) == (i == 0);
            key(row, rx, ry, w, 39, c, A_OPT + m * 200 + l * 40 + i, F18, on);
            if (on) mid = rx + w / 2;
            rx += w + gap;
        }
        if (row != scr) { // l'heure choisie au milieu
            lv_obj_update_layout(row);
            int to = mid - 240, end = rx + 14 - gap - 480;
            lv_obj_scroll_to_x(row, to < 0 ? 0 : to > end ? end : to, LV_ANIM_OFF);
        } else x = rx;
        if (m == 4 && l == 2 && cfg.o[4][1] & 4) { // bandes, si la page DX est cochee
            x = 178;
            text(scr, x, y, 280, F18, C(SOFT), "Bandes DX");
            for (int i = 0; i < 4; i++) {
                int w = wide(BANDS[i]) + 22;
                key(scr, x, y + 24, w, 39, BANDS[i], A_BAND + i, F18, cfg.dxBands >> i & 1);
                x += w + 6;
            }
        }
        if (m == 4 && l == 3) {
            text(scr, 262, y, 204, F18, C(SOFT), "Position transmise");
            locator(s);
            if (cfg.gps) strcat(s, cfg.gps == 1 ? ", GPS" : ", Ethernet");
            key(scr, 262, y + 24, cfg.gps ? 90 + cfg.gps * 50 : 120, 39, s, A_VIEW + Place, F18);
        }
        if (m == 4 && l == 4) {
            snprintf(s, sizeof(s), "Serveur : %s", WXS[cfg.o[1][4] % WX_SERVERS][0]);
            key(scr, x, y + 24, 230, 39, s, A_VIEW + Weather, F18);
        }
        if (l < 4 && MENU[m].line[l + 1].label) box(scr, 14, y + 67, 452, 1, RULE, 0);
    }
    tabs(m);
}

// ---------------------------------------------------------------- vie de la facade
void RadioFace::build(void)
{
    lv_obj_clean(scr);
    digits = meter = lSec = lDate = lZone = lHead = lName = lBuf = banner = kb = lUtc = strip = lTemp = lHour = lMin = lLevel = mover = lStorm = wifiIcon = lKp = lFlare = nullptr;
    memset(info, 0, sizeof(info));
    memset(beacon, 0, sizeof(beacon));
    lv_obj_set_style_bg_color(scr, C(BODY), 0);
    lv_obj_remove_flag(scr, LV_OBJ_FLAG_CLICKABLE);
    switch (view) {
    case Home: bHome(); break;
    case Night: bNight(); break;
    case Read: bRead(); break;
    case Messages: bMessages(); break;
    case Write: bWrite(); break;
    case Stations: bStations(); break;
    case Radio: bRadio(); break;
    case Weather: bWeather(); break;
    case Alarm: bAlarm(); break;
    case Ring: bRing(); break;
    case Help: bHelp(); break;
    case Place: bPlace(); break;
    case App: bApp(); break;
    case Device: host->page(); break;
    case Classic: break;
    default: bSettings(view - Set1);
    }
    update();
}
void RadioFace::show(View v)
{
    if (v == Read || v == Ring || v == Classic) { // un message, le reveil ou Meshtastic arretent l'essai de la nuit
        if (preview && v == Classic) light(host->dayBrightness());
        preview = 0;
    }
    if (preview && v == Home) v = Night;
    if (v == Night) nightAt = lv_tick_get();
    if (v != view) {
        char s[60];
        snprintf(s, sizeof(s), "vue %d vers %d, sans appui depuis %u ms", (int)view, (int)v, (unsigned)lv_display_get_inactive_time(nullptr));
        host->note(s);
    }
    if (v == Place && view != Place) {
        locator(place);
        if (place[0] < 'A') strcpy(place, "JN18aa"); // position encore inconnue
    }
    view = v;
    dimEnd = 0;
    if (shade) { lv_obj_delete(shade); shade = nullptr; }
    if (v == Classic) {
        lv_obj_remove_flag(tab, LV_OBJ_FLAG_HIDDEN);
        return;
    }
    lv_obj_add_flag(tab, LV_OBJ_FLAG_HIDDEN);
    if (trying && v != Alarm) { trying = false; host->beep(0, 0, 0); }
    light(v == Ring ? 255 : v == Night ? (opt(3, 0, 3) ? 0 : NL[nightLevel() - 1][0]) : host->dayBrightness());
    if (preview && v != Night) veil();
    build();
    if (lv_screen_active() != scr) lv_screen_load(scr);
}
// Bouton du dessus : rien d'autre ne rallume l'ecran, et la dalle tactile est coupee pendant ce temps
void RadioFace::power(bool on)
{
    off = !on;
    uint8_t dark = off;
    host->save("off", &dark, 1);
    host->note(on ? "ecran allume par le bouton" : "ecran eteint par le bouton");
    for (lv_indev_t *i = lv_indev_get_next(nullptr); i; i = lv_indev_get_next(i))
        if (lv_indev_get_type(i) == LV_INDEV_TYPE_POINTER) { lv_indev_reset(i, nullptr); lv_indev_enable(i, on); }
    lv_display_trigger_activity(nullptr);
    if (!on && view == Ring) { ringEnd(false); return; } // eteindre pendant la sonnerie l'arrete
    if (view == Classic) light(host->dayBrightness());
    else show(on && (view == Night || view == Read) ? Home : view);
}
void RadioFace::apply(void)
{
    host->save("cfg", &cfg, sizeof(cfg));
    if (view != Classic) build();
}
void RadioFace::update(void)
{
    char a[64], b[64];
    struct tm t;
    uint32_t n = host->now();
    if (view == Home || view == Night || view == Ring) {
        char old[8];
        strcpy(old, clockText);
        clockTexts();
        if (digits) {
            if (!opt(0, 3, 1) || view == Ring) setText(digits, clockText);
            else if (strcmp(old, clockText)) lv_obj_invalidate(digits);
        }
        int u = unread();
        if (view == Night) {
            if (!u) strcpy(a, "");
            else sprintf(a, u > 1 ? "%d messages non lus" : "1 message non lu", u);
        } else sprintf(a, "%d", u);
        setText(info[3], a);
    }
    if (view == Home || view == Night) { // cloche : apparait, change ou disparait
        bell(b);
        if (strcmp(bellText, b) && !(view == Night && opt(3, 0, 3)) && !banner && pending < 0) pending = A_VIEW + view;
    }
    if (view == Alarm) {
        auto &q = al.a[alTab];
        sprintf(a, "%02d", q.hour % 24); setText(lHour, a);
        sprintf(a, "%02d", q.min % 60); setText(lMin, a);
        int w = 0;
        uint32_t x = nextAlarm(&w);
        if (!q.on) strcpy(a, "Ce réveil est désactivé.");
        else if (!x || !loc(x, &t)) strcpy(a, "Heure inconnue : il ne peut pas encore sonner.");
        else snprintf(a, sizeof(a), "Prochaine sonnerie : %s %02d:%02d", DAYS[t.tm_wday % 7], t.tm_hour % 24, t.tm_min % 60);
        setText(lDate, a);
    }
    if (view == App) { host->linkState(a, sizeof(a)); setText(lDate, a); }
    if (view == Ring && n && loc(n, &t)) {
        snprintf(a, sizeof(a), "%s %d %s", DAYS[t.tm_wday % 7], t.tm_mday, MONTHS[t.tm_mon % 12]);
        setText(lDate, a);
    }
    if (view == Home) {
        Node *me = find(own);
        setText(lName, me && me->ln[0] ? me->ln : "MeshLink");
        if (opt(0, 1, 0) && n) sprintf(a, "%02d", (int)(n % 60));
        else a[0] = 0;
        setText(lSec, a);
        if (!n) strcpy(a, "Heure en attente du réseau");
        else if (opt(0, 4, 1)) {
            char r[12], s[12];
            sun(r, s);
            snprintf(a, sizeof(a), "Lever %s, coucher %s", r, s);
        } else if (opt(0, 4, 2)) copy8(a, msgs ? msg[msgs - 1].text : "Aucun message", sizeof(a));
        else {
            opt(0, 2, 1) ? gmt(n, &t) : loc(n, &t);
            snprintf(a, sizeof(a), "%s %d %s %d", DAYS[t.tm_wday % 7], t.tm_mday, MONTHS[t.tm_mon % 12], t.tm_year + 1900);
        }
        setText(lDate, a);
        if (lTemp) { sprintf(a, "%d °C", (int)lroundf(wx.temp)); setText(lTemp, a); }
        if (wxBuilt != weatherOn() && !banner && pending < 0) pending = A_VIEW + Home;
        for (int i = 0; i < 3; i++)
            if (info[i]) {
                infoText((int)(intptr_t)lv_obj_get_user_data(info[i]) - 1, b, a);
                setText(info[i], a);
            }
        const uint32_t ms = lv_tick_get();
        a[0] = b[0] = 0;
        if (solar.ok && solarTick && ms - solarTick < 10800000) sprintf(a, "Kp %d", solar.k);
        if (flareTick && ms - flareTick < 3600000) strcpy(b, flare.cls);
        setText(lKp, a);
        setText(lFlare, b);
        lv_obj_set_style_text_color(lKp, C(HUE[solar.k < 4 ? 0 : solar.k < 5 ? 1 : solar.k < 7 ? 2 : 3]), 0);
        lv_obj_set_style_text_color(lFlare, C(HUE[flare.rank & 3]), 0);
        int w = host->wifiState() || host->app() ? host->wifi(a, sizeof(a)) : -1; // -1 : coupe
        if (w < 0) a[0] = 0;
        setText(lHead, a);
        lv_obj_set_style_text_color(lHead, C(w > 0 ? TXT : SOFT), 0);
        if (w != wifiLevel) { wifiLevel = w; lv_obj_invalidate(wifiIcon); }
    }
    if (view == Radio && lUtc && beacon[0]) {
        static const char *B[18] = {"4U1UN", "VE8AT", "W6WX", "KH6RS", "ZL6B", "VK6RBP", "JA2IGY", "RR9O", "VR2B", "4S7B", "ZS6DN", "5Z4B", "4X6TU", "OH2B", "CS3B", "LU4AA", "OA4B", "YV5B"};
        if (n && gmt(n, &t)) {
            snprintf(a, sizeof(a), "Balises NCDXF en émission, à %02d:%02d:%02d UTC", t.tm_hour, t.tm_min, t.tm_sec);
            setText(lUtc, a);
            for (int i = 0; i < 5; i++) setText(beacon[i], B[(n % 180 / 10 - i + 18) % 18]);
        } else setText(lUtc, "Balises NCDXF, heure en attente");
    }
}
void RadioFace::transmit(double la, double lo)
{
    const int32_t a = (int32_t)lround(la * 1e7), o = (int32_t)lround(lo * 1e7);
    host->setPlace(a, o);
    setPosition(own, a, o);
    lastWx = 0; // la meteo suit
}
// La passerelle porte le meme indicatif que l'ecran ; s'il y en a plusieurs, la derniere entendue
RadioFace::Node *RadioFace::gateway(void)
{
    Node *me = find(own), *g = nullptr;
    const size_t n = me ? strcspn(me->ln, " -/_") : 0;
    if (n < 3) return nullptr;
    for (int i = 0; i < nodes; i++) {
        Node &d = node[i];
        if (d.num != own && strcspn(d.ln, " -/_") == n && !strncmp(d.ln, me->ln, n) && (!g || d.heard > g->heard)) g = &d;
    }
    return g;
}
int RadioFace::source(double &la, double &lo)
{
    if (cfg.gps == 1) {
        la = gps.lat; lo = gps.lon;
        return !gpsLive() ? 0 : gps.fix ? 2 : 1;
    }
    Node *g = gateway();
    if (!g) return 0;
    la = g->lat * 1e-7; lo = g->lon * 1e-7;
    return g->lat || g->lon ? 2 : 1;
}
// Toutes les secondes : le locator suit le GPS ou la passerelle, sans osciller entre deux carres voisins
void RadioFace::gpsLoop(uint32_t ms)
{
    const uint8_t st = !gpsLive() ? 0 : gps.fix ? 2 : 1;
    if (st != gpsState) {
        char s[60];
        snprintf(s, sizeof(s), "GPS : %s, %d satellites", st == 0 ? "perdu" : st == 1 ? "attente des satellites" : "position relevee", gps.sats);
        host->note(s);
        gpsState = st;
    }
    if (!cfg.gps) return;
    double la, lo;
    const int have = source(la, lo);
    if (cfg.gps == 2) { // demande toutes les heures, toutes les cinq minutes sans reponse
        Node *g = gateway();
        if (g && (!gpsAsk || ms - gpsAsk > (have == 2 ? 3600000u : 300000u))) { gpsAsk = ms | 1; host->askPosition(g->num); }
    } else if (!have && (!gpsAsk || ms - gpsAsk > 30000)) { gpsAsk = ms | 1; host->gpsSearch(); }
    char l[8], cur[8];
    locator(cur);
    if (have == 2) locatorOf(la, lo, l);
    if (have != 2 || !strcmp(l, cur)) { gpsNew = 0; return; }
    if (!gpsNew || strcmp(l, gpsSeen)) { gpsNew = ms | 1; strcpy(gpsSeen, l); return; }
    if (ms - gpsNew < 60000 || (gpsSent && ms - gpsSent < 600000)) return;
    locatorCenter(l, la, lo);
    transmit(la, lo);
    gpsSent = ms | 1;
    gpsNew = 0;
}
void RadioFace::act(int c)
{
    if (c >= DEVICE) host->press(c - DEVICE);
    else if (c == A_NIGHT) { // apercu
        preview = preview ? 0 : lv_tick_get() | 1;
        show(preview ? Night : Set4);
    } else if (c == A_PLACE) {
        char cur[8];
        locator(cur);
        if (view != Place || !strcmp(cur, place)) return;
        double la, lo;
        locatorCenter(place, la, lo);
        transmit(la, lo);
        build();
    } else if (c >= A_FIXED && c <= A_ETH) {
        cfg.gps = c - A_FIXED;
        gpsAsk = gpsNew = gpsSent = 0;
        locator(place);
        if (place[0] < 'A') strcpy(place, "JN18aa");
        apply();
    } else if (c >= A_APP && c < A_APP + 90) {
        host->setOption((c - A_APP) / 10, (c - A_APP) % 10);
        if (view == App) build();
    } else if (c >= A_BAND && c < A_BAND + 4) {
        uint8_t v = cfg.dxBands ^ (1 << (c - A_BAND));
        if (!v) return; // au moins une bande
        cfg.dxBands = v;
        dxCount = 0;
        dxNone = false;
        lastDx = 0;
        apply();
    } else if (c >= A_OPT) {
        c -= A_OPT;
        int m = c / 200, l = c % 200 / 40, i = c % 40;
        uint8_t &o = cfg.o[m][l];
        if (m == 4 && l == 3) { // le Wi-Fi est un reglage de Meshtastic
            if ((host->wifiState() != 0) != (i == 0)) {
                host->wifiToggle();
                show(host->app() ? view : Classic);
            }
            return;
        }
        int max = MENU[m].line[l].max;
        if (max) {
            uint8_t v = o ^ (1 << i);
            if (__builtin_popcount(v) <= max) o = v;
        } else o = i;
        lastFetch = lastDx = 0;
        if (m == 4 && l == 4) lastWx = 0;
        if (m == 3 && l == 0 && i == 4 && preview) { preview = 0; host->save("cfg", &cfg, sizeof(cfg)); show(view); return; }
        if (m == 2 && l == 4 && (i == 0 || i == 2)) { chirps = 2; chirpAt = lv_tick_get(); } // le faire entendre
        apply();
    } else if (c >= A_READ && c < A_READ + MAXM) {
        reading = c - A_READ;
        alerting = false;
        before = Messages;
        if (reading < msgs) msg[reading].unread = false;
        show(Read);
    } else if (c >= A_STATION && c < A_STATION + MAXN) {
        toDirect = true;
        toNode = node[c - A_STATION].num;
        show(Write);
    } else if (c >= A_AL && c < A_AL + AL_END) {
        c -= A_AL;
        auto &q = al.a[alTab];
        if (c == AL_LATER || c == AL_STOP) { if (view == Ring) ringEnd(c == AL_LATER); return; }
        if (c < AL_ON) alTab = c;
        else if (c == AL_ON) q.on = !q.on;
        else if (c < AL_SOUND) { q.days ^= 1 << (c - AL_DAY); q.on = 1; }
        else if (c < AL_SNOOZE) al.sound = c - AL_SOUND;
        else if (c < AL_TRY) al.snooze = c - AL_SNOOZE;
        else {
            trying = !trying;
            ringStart = nextNote = lv_tick_get();
            note = 0;
            if (!trying) host->beep(0, 0, 0);
        }
        if (c >= AL_ON && c < AL_TRY) { alDirty = true; alTick = lv_tick_get(); }
        if (c >= AL_SOUND && c < AL_SNOOZE && trying) { ringStart = nextNote = lv_tick_get(); note = 0; host->beep(0, 0, 0); }
        build();
    } else if (c >= A_WX && c < A_WX + WX_SERVERS) {
        cfg.o[1][4] = c - A_WX;
        wx.ok = false;
        lastWx = 0;
        apply();
    } else if (c >= A_PHRASE && c < A_PHRASE + 4) {
        const char *p = cfg.phrase[c - A_PHRASE];
        if (strlen(buf) + strlen(p) + 2 < sizeof(buf)) {
            if (buf[0] && buf[strlen(buf) - 1] != ' ') strcat(buf, " ");
            strcat(buf, p);
        }
        build();
    } else
        switch (c) {
        case A_CLOSE:
            if (reading >= 0 && reading < msgs) msg[reading].unread = false;
            alerting = false;
            show(before == Read ? Home : before);
            break;
        case A_REPLY:
            if (reading >= 0 && reading < msgs) {
                msg[reading].unread = false;
                toDirect = msg[reading].direct;
                toNode = msg[reading].from;
                toCh = msg[reading].ch;
            }
            alerting = false;
            show(Write);
            break;
        case A_CHAN:
            if (toDirect) toDirect = false;
            else
                for (int i = 0; i < 8; i++) {
                    toCh = (toCh + 1) & 7;
                    if (chanOn[toCh]) break;
                }
            build();
            break;
        case A_SEND: {
            char out[sizeof(buf)];
            strcpy(out, buf);
            if (host->send(toDirect, toNode, toCh, out)) {
                message(own, toDirect ? toNode : 0xFFFFFFFF, toCh, host->now(), buf, false);
                buf[0] = 0;
                show(Messages);
            } else if (host->app() && lBuf) {
                lv_label_set_text(lBuf, "Appareil non relié : message gardé, réessayez.");
                lv_obj_set_style_text_opa(lBuf, LV_OPA_50, 0);
            }
            break;
        }
        case A_CLASSIC: host->classic(false); show(Classic); break;
        case A_BANNER: {
            if (banner || !msgs) break;
            Msg &m = msg[msgs - 1];
            char n[48], s[80];
            banner = box(scr, 12, 6, 456, 68, 0, 8);
            lv_obj_set_style_bg_color(banner, lum(), 0);
            lv_obj_add_flag(banner, LV_OBJ_FLAG_CLICKABLE);
            lv_obj_add_event_cb(banner, onClick, LV_EVENT_CLICKED, (void *)(intptr_t)(view == Write || view == Device ? A_VIEW + view : A_READ + msgs - 1));
            snprintf(s, sizeof(s), "%s, %s", nameOf(m.from, n, sizeof(n)), m.direct ? "privé" : chanName(m.ch));
            text(banner, 14, 6, 428, F21, C(0x171412), s);
            text(banner, 14, 34, 428, F21, C(0x171412), m.text);
            alerting = true;
            break;
        }
        default:
            if (c >= Home && c < Classic) {
                if (c == Write && view != Write && !buf[0] && view != Messages) {
                    toDirect = false;
                    if (!chanOn[toCh] || !toCh) // canal de discussion par defaut
                        for (int i = 0; i < 8; i++)
                            if (chanOn[i] && strstr(chan[i], "laBla")) toCh = i;
                }
                show((View)c);
            }
        }
}
void RadioFace::loop(void)
{
    uint32_t ms = lv_tick_get(), idle = lv_display_get_inactive_time(nullptr);
    if (pending >= 0) {
        int p = pending;
        pending = -1;
        act(p);
    }
    if (chirps && (view == Ring || trying)) chirps = 0; // le reveil passe avant
    if (chirps && (int32_t)(ms - chirpAt) >= 0) { // deux notes montantes a l'arrivee d'un message
        host->beep(chirps == 2 ? 90 : 160, chirps == 2 ? 2100 : 2700, 127);
        chirps--;
        chirpAt = ms + 150;
    }
    if (host->button() & 1) power(off);
    if (dimEnd && (int32_t)(ms - dimEnd) > 0) {
        dimEnd = 0;
        light(host->dayBrightness());
        if (shade) { lv_obj_delete(shade); shade = nullptr; }
    }
    if (preview && ms - preview >= 120000) { // fin de l'essai
        preview = 0;
        lv_display_trigger_activity(nullptr);
        if (view == Night) show(Home);
        else { light(host->dayBrightness()); if (shade) { lv_obj_delete(shade); shade = nullptr; } if (view == Set4) build(); }
    } else if (preview && view == Night && !off && ms - nightAt > 800 && idle < 300) show(Set4); // toucher : reglages, toujours a la luminosite de nuit
    bool was = trying;
    ringLoop(ms);
    if (was && !trying && view == Alarm) build();
    if (alDirty && ms - alTick > 1500) { // ne pas user la memoire a chaque appui
        alDirty = false;
        host->save("alarm", &al, sizeof(al));
    }
    if (cfgDirty && ms - cfgTick > 1500) { cfgDirty = false; host->save("cfg", &cfg, sizeof(cfg)); }
    if (view == Night && !preview && !off && idle < 300) show(Home); // toucher l'ecran le rallume
    if (meter && ms - lastNeedle > 60) {
        lastNeedle = ms;
        target = meterPos();
        float d = target - needle;
        if (fabsf(d) > .01f) {
            needle += d * (d > 0 ? .45f : .15f);
            lv_obj_invalidate(meter);
        }
    }
    if (ms - lastSec < 1000) return;
    lastSec = ms - lastSec > 3000 ? ms : lastSec + 1000;
    trafficPos = (trafficPos + 1) % 60;
    if (off) light(0); // l'interface d'origine peut avoir change la luminosite
    traffic[trafficPos] = 0;
    if (alerting && flashes > 0) {
        flashes--;
        if (strip) {
            bool on = flashes & 1;
            lv_obj_set_style_bg_color(strip, on ? lum() : C(DEEP), 0);
            for (int i = 0; i < 2; i++) lv_obj_set_style_text_color(lv_obj_get_child(strip, i), on ? C(DEEP) : lum(), 0);
        }
    }
    if (alerting && alertEnd && (int32_t)(ms - alertEnd) > 0) { // reste non lu
        alerting = false;
        if (view == Read) show(isNight() && idle > 12000 ? Night : Home); // la nuit, sans passer par l'accueil
        else if (view != Classic) build();
    }
    uint32_t n0 = host->now();
    struct tm t0;
    if (view == Ring) { // clignote une fois toutes les deux secondes
        bool on = (ms - ringStart) / 1000 & 1;
        lv_obj_set_style_bg_color(scr, on ? lum() : C(0), 0);
        lv_obj_set_style_text_color(digits, on ? C(0) : lum(), 0);
        lv_obj_set_style_text_color(lDate, C(on ? 0 : TXT), 0);
        lv_obj_set_style_text_color(lv_obj_get_child(scr, 0), C(on ? 0 : TXT), 0);
        lv_obj_t *stop = lv_obj_get_child(scr, -1); // le bouton Arreter reste visible sur le fond allume
        lv_obj_set_style_bg_color(stop, on ? C(0x171412) : lum(), 0);
        lv_obj_set_style_text_color(lv_obj_get_child(stop, 0), on ? lum() : C(0x171412), 0);
    } else if (n0 && loc(n0, &t0)) {
        bool now = snoozeAt && n0 >= snoozeAt;
        if (now) snoozeAt = 0;
        const bool setting = view == Alarm && alTick && ms - alTick < 5000; // l'heure defile pendant le reglage : ne pas sonner au passage
        for (int i = 0; i < 2 && !setting; i++) {
            auto &q = al.a[i];
            if (!q.on || q.hour != t0.tm_hour || q.min != t0.tm_min || alLast == n0 / 60 || (q.days && !(q.days >> t0.tm_wday & 1))) continue;
            now = true;
            rings = 0;
            if (!q.days) { q.on = 0; alDirty = true; alTick = ms; } // une seule fois
        }
        if (now) { alLast = n0 / 60; ring(); return; }
    }
    gpsLoop(ms);
    if (view == Place && cfg.gps) placeTexts();
    bool night = isNight();
    if (view == Home && night && idle > 20000 && !banner) show(Night);
    else if (view == Night && !night && !preview) show(Home);
    else if (view != Home && view != Night && view != Ring && idle > (view == Classic ? host->classicIdle() : 180000u) && !(view == Read && alerting) && !(view == Device && host->keep())) show(Home);
    if (fresh) {
        fresh = false;
        if (view == Radio) radioFresh();
        else if (view == Help) build();
    }
    if (host->wifiState() == 2) {
        bool x = cfg.o[4][1] & 4; // indices et tempetes : toutes les 30 minutes, 2 minutes apres un echec
        if (!lastFetch || ms - lastFetch > (solar.ok && storm.ok ? 1800000u : 120000u)) { lastFetch = ms | 1; host->fetch(true, 0); }
        if (!lastFlare || ms - lastFlare > 300000) { lastFlare = ms | 1; host->fetchFlare(); }
        if (x && (!lastDx || ms - lastDx > 300000)) { lastDx = ms | 1; host->fetch(false, cfg.dxBands); }
        Node *me = find(own); // meteo : toutes les 20 minutes, 2 minutes apres un echec
        if (opt(4, 4, 0) && me && (me->lat || me->lon) && (!lastWx || ms - lastWx > (wx.ok && ms - wxTick < 1300000 ? 1200000u : 120000u))) {
            lastWx = ms | 1;
            host->fetchWeather(cfg.o[1][4], me->lat * 1e-7, me->lon * 1e-7, n0);
        }
    }
    update();
}
