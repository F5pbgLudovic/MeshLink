// MeshLink - (c) 2026 F5PBG - GPL v3
// Dernieres stations entendues en DMR (flux public de BrandMeister) et en C4FM (page du reflecteur YSF-France).
#pragma once
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

enum { VO_DMR = 1, VO_C4FM = 2, VO_BATCH = 48 };
struct Heard { char call[10], name[20]; uint32_t t, tg; uint8_t mode; bool live; }; // t : debut du passage, UTC ; tg : groupe DMR ou DG-ID ; live : emet en ce moment

// Pays : debut de l'identifiant DMR, et prefixes des indicatifs. Le premier de la liste est le choix de depart
struct Land { const char *name; uint16_t id[7]; const char *call; };
static const Land LANDS[] = {
    {"France", {208, 340, 546, 547, 647, 742}, "F TM TK TO TX TH HW HX HY"},
    {"Belgique", {206}, "ON OO OP OQ OR OS OT"},
    {"Suisse", {228}, "HB HE"},
    {"Luxembourg", {270}, "LX"},
    {"Canada", {302}, "VE VA VO VY"},
    {"Allemagne", {262, 263, 264}, "DA DB DC DD DF DG DH DJ DK DL DM DN DO DP DQ DR"},
    {"Autriche", {232}, "OE"},
    {"Espagne", {214}, "EA EB EC ED EE EF EG EH AM AN AO"},
    {"Italie", {222}, "I"},
    {"Pays-Bas", {204}, "PA PB PC PD PE PF PG PH PI"},
    {"Portugal", {268}, "CT CR CS CU CQ"},
    {"Royaume-Uni", {234, 235}, "G M 2"},
    {"États-Unis", {310, 311, 312, 313, 314, 315, 316}, "K W N AA AB AC AD AE AF AG AH AI AJ AK AL"},
    {"Tous", {0}, ""}};
enum { LANDS_N = sizeof(LANDS) / sizeof(LANDS[0]) };

static inline bool voFrom(int land, uint32_t id) // identifiant DMR
{
    while (id > 999) id /= 10;
    const Land &l = LANDS[land];
    if (!l.id[0]) return true;
    for (int i = 0; i < 7 && l.id[i]; i++) if (l.id[i] == id) return true;
    return false;
}
static inline bool voFrom(int land, const char *call) // indicatif
{
    const char *p = LANDS[land].call;
    if (!*p) return true;
    while (*p) {
        const size_t n = strcspn(p, " ");
        if (!strncmp(call, p, n)) return true;
        p += n + (p[n] == ' ');
    }
    return false;
}
static inline bool voCall(const char *s, size_t n, char *o) // indicatif nettoye ; faux si cela n'en est pas un
{
    int k = 0, d = 0, l = 0;
    for (size_t i = 0; i < n && k < 8; i++) {
        char c = s[i];
        if (c >= 'a' && c <= 'z') c -= 32;
        if (c >= 'A' && c <= 'Z') l++;
        else if (c >= '0' && c <= '9') d++;
        else break;
        o[k++] = c;
    }
    o[k] = 0;
    return d && l > 1 && k > 2;
}
static inline void voName(const char *s, size_t n, char *o, size_t size) // sans les signes que la police n'a pas
{
    size_t k = 0;
    for (size_t i = 0; i < n;) {
        const uint8_t c = s[i];
        const size_t w = c < 0x80 ? 1 : c < 0xE0 ? 2 : c < 0xF0 ? 3 : 4;
        if (i + w > n || k + w >= size) break;
        if (c == '\\') { i += 2; continue; }
        if ((c >= 32 && c < 0x80 && !(c == ' ' && !k)) || c == 0xC3) { memcpy(o + k, s + i, w); k += w; }
        i += w;
    }
    while (k && o[k - 1] == ' ') k--;
    o[k] = 0;
}

// ---------------------------------------------------------------- DMR : flux de BrandMeister (Socket.IO, par lectures HTTPS successives)
// ask : lit url, ou y envoie body ; out : la reponse, modifiable, valable jusqu'a l'appel suivant
typedef bool (*VoAsk)(const char *url, const char *body, char **out);
#define VO_LINK "https://api.brandmeister.network/lh/socket.io/?EIO=4&transport=polling"

static inline const char *voField(const char *p, const char *key, size_t *n) // valeur dans le texte JSON contenu dans le JSON ; n : longueur
{
    char k[32];
    const int l = snprintf(k, sizeof(k), "\\\"%s\\\":", key);
    p = strstr(p, k);
    if (!p) return nullptr;
    p += l;
    const char *q;
    if (p[0] == '\\' && p[1] == '"') { p += 2; q = strstr(p, "\\\""); }
    else q = strpbrk(p, ",}");
    if (!q) return nullptr;
    *n = q - p;
    return p;
}
static inline int voDmr(char *s, int land, Heard *o, int max, bool *ping) // une reponse : des paquets separes par le signe 30
{
    int n = 0;
    *ping = false;
    while (*s) {
        char *e = strchr(s, 30);
        if (e) *e++ = 0;
        else e = s + strlen(s);
        if (!strcmp(s, "2")) *ping = true;
        else if (!strncmp(s, "42[\"mqtt\"", 9) && n < max) {
            size_t a, b, c, d, g, h;
            const char *id = voField(s, "SourceID", &a), *call = nullptr, *ev, *t, *tg, *who;
            Heard &x = o[n];
            if (id && voFrom(land, (uint32_t)strtoul(id, nullptr, 10)) && strstr(s, "\\\"Group\\\"") && (call = voField(s, "SourceCall", &b)) && (ev = voField(s, "Event", &c)) && (t = voField(s, "Start", &d)) && (tg = voField(s, "DestinationID", &g)) && voCall(call, b, x.call)) {
                who = voField(s, "SourceName", &h);
                x.name[0] = 0;
                if (who) voName(who, h, x.name, sizeof(x.name));
                x.t = strtoul(t, nullptr, 10);
                x.tg = strtoul(tg, nullptr, 10);
                x.mode = VO_DMR;
                x.live = strncmp(ev, "Session-Stop", 12) != 0;
                if (x.t > 1700000000) n++;
            }
        }
        s = e;
    }
    return n;
}
struct VoLink {
    char url[170];
    bool on;
    bool open(VoAsk ask)
    {
        char *r;
        on = false;
        if (!ask(VO_LINK, nullptr, &r)) return false;
        const char *p = strstr(r, "\"sid\":\""), *q = p ? strchr(p + 7, '"') : nullptr;
        if (!q || q - p > 60) return false;
        snprintf(url, sizeof(url), VO_LINK "&sid=%.*s", (int)(q - p - 7), p + 7);
        for (char *c = strstr(url, "&sid=") + 5; *c; c++) if (!strchr("ABCDEFGHIJKLMNOPQRSTUVWXYZabcdefghijklmnopqrstuvwxyz0123456789-_", *c)) return false;
        if (!ask(url, "40", &r) || !ask(url, nullptr, &r) || strncmp(r, "40", 2)) return false;
        return on = ask(url, "42[\"join\",\"everything\"]", &r);
    }
    int read(VoAsk ask, int land, Heard *o, int max) // -1 : liaison perdue
    {
        char *r;
        bool ping;
        if (!on || !ask(url, nullptr, &r)) { on = false; return -1; }
        const int n = voDmr(r, land, o, max, &ping);
        if (ping && !ask(url, "3", &r)) on = false;
        return n;
    }
    void close(VoAsk ask) { char *r; if (on) ask(url, "1", &r); on = false; }
};

// ---------------------------------------------------------------- C4FM : tableau de la page, heures de Paris sans la date
#define VO_YSF "https://ysf-france.fr/main.php"
static inline int voParis(uint32_t t) // decalage avec l'heure UTC, en secondes : ete du dernier dimanche de mars a celui d'octobre, 1 h UTC
{
    const uint32_t days = t / 86400;
    uint32_t z = days + 719468, era = z / 146097, doe = z - era * 146097, yoe = (doe - doe / 1460 + doe / 36524 - doe / 146096) / 365, doy = doe - (365 * yoe + yoe / 4 - yoe / 100), mp = (5 * doy + 2) / 153;
    const int d = doy - (153 * mp + 2) / 5 + 1, m = mp < 10 ? mp + 3 : mp - 9, w = (days + 4) % 7; // w : 0, dimanche
    if (m < 3 || m > 10) return 3600;
    if (m > 3 && m < 10) return 7200;
    const int last = d + (31 - d) - ((w + 31 - d) % 7); // date du dernier dimanche du mois, qui a 31 jours
    const bool after = d > last || (d == last && t % 86400 >= 3600);
    return (m == 3) == after ? 7200 : 3600;
}
static inline int voC4fm(const char *s, int land, uint32_t now, Heard *o, int max)
{
    int n = 0;
    if (!now) return 0;
    while (n < max && (s = strstr(s, "scope='row'>"))) {
        s += 12;
        const char *end = strstr(s, "</tr>"), *c[9], *p = s;
        size_t l[9];
        if (!end) end = s + strlen(s);
        int k = 0;
        for (; k < 9; k++) { // statut, indicatif, passerelle, description, poste, DG-ID, entree, deviation, heure
            const char *a = strstr(p, "<td>"), *b = a ? strstr(a, "</td>") : nullptr;
            if (!b || b > end) break;
            c[k] = a + 4;
            l[k] = b - a - 4;
            p = b;
        }
        s = end;
        Heard &x = o[n];
        int h, m, q;
        if (k < 9 || !voCall(c[1], l[1], x.call) || !voFrom(land, x.call) || sscanf(c[8], "%2d:%2d:%2d", &h, &m, &q) != 3 || h > 23 || m > 59 || q > 59 || h < 0 || m < 0 || q < 0) continue;
        voName(c[4], l[4], x.name, sizeof(x.name)); // le poste utilise
        const char *g = (const char *)memchr(c[0], '/', l[0]);
        x.tg = g ? strtoul(g + 1, nullptr, 10) : 0;
        const uint32_t local = now + voParis(now);
        uint32_t t = local - local % 86400 + h * 3600 + m * 60 + q;
        if (t > local + 300) t -= 86400; // hier
        x.t = t - voParis(now);
        x.mode = VO_C4FM;
        x.live = false;
        n++;
    }
    return n;
}

// ---------------------------------------------------------------- une etape de la lecture, commune a l'ecran, au telephone et au PC
struct VoRun {
    VoLink link;
    uint32_t dmrAt, ysfAt; // prochaine connexion, prochaine lecture
    uint8_t fails;
    int was;               // pays de la derniere etape
    void start(void) { link.on = false; dmrAt = ysfAt = 0; fails = 0; was = -1; }
    // o : VO_BATCH places ; give(n) : n stations dans o ; tell(mode, etat) : 1 connexion, 2 lu, 3 sans reponse. Rend l'attente avant l'etape suivante, en ms
    template <class Give, class Tell> uint32_t step(int modes, int land, uint32_t ms, uint32_t now, VoAsk ask, Heard *o, Give give, Tell tell)
    {
        char *r;
        if (land != was) { was = land; ysfAt = 0; }
        if (modes & VO_C4FM && (!ysfAt || (int32_t)(ms - ysfAt) >= 0)) { // les stations deja entendues arrivent d'un coup : d'abord
            const bool ok = ask(VO_YSF, nullptr, &r) && strstr(r, "scope='row'>");
            const int n = ok ? voC4fm(r, land, now, o, VO_BATCH) : 0;
            if (n) give(n);
            tell(VO_C4FM, ok ? 2 : 3);
            ysfAt = (ms + (ok ? 30000 : 60000)) | 1;
        }
        if (!(modes & VO_DMR)) { link.close(ask); return 1000; }
        if (link.on) {
            const int n = link.read(ask, land, o, VO_BATCH);
            if (n > 0) give(n);
            if (n >= 0) { fails = 0; return 800; } // chaque lecture attend elle-meme qu'il y ait du nouveau
        }
        if (dmrAt && (int32_t)(ms - dmrAt) < 0) return 1000;
        if (!fails) tell(VO_DMR, 1);
        const bool ok = link.open(ask);
        if (ok) { tell(VO_DMR, 2); dmrAt = (ms + 5000) | 1; return 100; } // perdue aussitot : pas de reconnexions en rafale
        if (fails < 5) fails++;
        tell(VO_DMR, 3);
        dmrAt = (ms + fails * 15000) | 1;
        return 1000;
    }
};
