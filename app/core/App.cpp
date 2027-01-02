// MeshLink - (c) 2026 F5PBG - GPL v3
#include "App.h"
#include "Draw.h"
#include "Params.h"
#include "Web.h"
#include <atomic>
#include <chrono>
#include <math.h>
#include <mutex>
#include <string.h>
#include <time.h>
#ifdef _WIN32
#include <windows.h>
static FILE *file(const std::string &p, const wchar_t *m) { wchar_t w[600]; MultiByteToWideChar(CP_UTF8, 0, p.c_str(), -1, w, 600); return _wfopen(w, m); }
#define OPEN(p, m) file(p, L##m)
#else
#define OPEN(p, m) fopen((p).c_str(), m)
#endif
LV_FONT_DECLARE(ml_icons_28)
Pointer pointer;
Mesh mesh;
RadioFace *face;
float dim = 1;
static Platform *os;
static bool demo;
static uint8_t web = 1; // acces a Internet permis
static std::vector<Mesh::Text> past;
static bool pastDirty, arrived;
static uint32_t pastTick;

static uint32_t ticks(void) { static const auto t0 = std::chrono::steady_clock::now(); return (uint32_t)std::chrono::duration_cast<std::chrono::milliseconds>(std::chrono::steady_clock::now() - t0).count() + 1; }
void appLog(const char *s)
{
    static std::mutex m;
    std::lock_guard<std::mutex> l(m);
    static long size = -1;
    const std::string p = os->dir + "journal.txt";
    FILE *f = OPEN(p, "ab");
    if (!f) return;
    fseek(f, 0, SEEK_END);
    size = ftell(f);
    if (size > 500000) { fclose(f); f = OPEN(p, "wb"); if (!f) return; }
    const time_t t = time(nullptr);
    char d[32];
    strftime(d, sizeof(d), "%Y-%m-%d %H:%M:%S", localtime(&t));
    fprintf(f, "%s  %s\r\n", d, s);
    fclose(f);
}
bool appLoad(const char *n, std::string &s)
{
    FILE *f = OPEN(os->dir + n, "rb");
    if (!f) return false;
    char b[4096];
    s.clear();
    for (size_t k; (k = fread(b, 1, sizeof(b), f)) > 0;) s.append(b, k);
    fclose(f);
    return true;
}
void appSave(const char *n, const std::string &s) // a cote puis renomme : une coupure ne laisse jamais un fichier a moitie ecrit
{
    if (demo) return;
    const std::string p = os->dir + n, q = p + ".nouveau";
    FILE *f = OPEN(q, "wb");
    if (!f) return;
    const bool ok = fwrite(s.data(), 1, s.size(), f) == s.size();
    if (fclose(f) || !ok) return;
#ifdef _WIN32
    wchar_t a[600], b[600];
    MultiByteToWideChar(CP_UTF8, 0, q.c_str(), -1, a, 600);
    MultiByteToWideChar(CP_UTF8, 0, p.c_str(), -1, b, 600);
    MoveFileExW(a, b, MOVEFILE_REPLACE_EXISTING);
#else
    rename(q.c_str(), p.c_str());
#endif
}

// ---------------------------------------------------------------- sons : une note a la fois, fondue pour ne pas claquer
static std::atomic<uint32_t> toneHz{0}, toneLeft{0};
static std::atomic<float> toneAmp{0};
static uint32_t toneEnd;
static bool soundOn;
void toneFill(int16_t *o, int n)
{
    static float phase = 0, level = 0, hz = 880;
    for (int i = 0; i < n; i++) {
        const uint32_t left = toneLeft;
        if (left) { toneLeft = left - 1; hz = (float)toneHz; }
        const float want = left ? (float)toneAmp : 0;
        level += (want - level) * .006f;
        phase += hz * 6.2831853f / 44100;
        if (phase > 6.2831853f) phase -= 6.2831853f;
        o[i] = (int16_t)(level * 32000 * (sinf(phase) + .18f * sinf(2 * phase)));
    }
}

struct AppHost : RadioFace::Host {
    uint32_t now(void) override { return demo ? 1798194120 + ticks() / 1000 : (uint32_t)time(nullptr); }
    bool send(bool d, uint32_t n, uint8_t c, char *s) override
    {
        if (demo) return true;
        const bool ok = mesh.sendText(d, n, c, s);
        if (!ok) appLog("envoi impossible : appareil non relie");
        return ok;
    }
    void brightness(uint8_t v) override
    {
        const float x = v >= 153 ? 1 : v ? .2f + .8f * sqrtf(v / 153.f) : 0;
        if (x != dim) { dim = x; canvas.dirty = true; }
    }
    uint8_t dayBrightness(void) override { return 153; }
    void classic(bool) override {}
    uint32_t classicIdle(void) override { return 0xFFFFFFFF; }
    int wifiState(void) override { return web ? 2 : 0; }
    void wifiToggle(void) override { web = !web; appSave("internet", std::string(1, (char)web)); }
    int wifi(char *s, size_t n) override
    {
        const bool ok = demo || mesh.state == Mesh::Connected;
        snprintf(s, n, "%s", mesh.state == Mesh::Paused ? "Pause" : mesh.state == Mesh::Away ? "Wi-Fi" : mesh.queued ? "Att." : mesh.relayed ? "Tél." : mesh.serial ? "USB" : "LAN");
        return ok ? 4 : 0;
    }
    void setPlace(int32_t la, int32_t lo) override
    {
        if (mesh.state != Mesh::Connected) return;
        mesh.setPlace(la, lo, now());
        face->setPosition(mesh.me, la, lo);
        appLog("position fixe envoyee a l'appareil");
    }
    int placeFixed(void) override { return demo || mesh.state != Mesh::Connected ? -1 : mesh.fixed; }
    void fetch(bool s, uint8_t d) override { if (!demo) webFetch((s ? 1 : 0) | (d ? 2 : 0), d); }
    void fetchFlare(void) override { if (!demo) webFetch(8, 0); }
    void fetchWeather(int s, double la, double lo, uint32_t t) override { if (!demo) webWeather(s, la, lo, t); }
    void fetchForecast(int s, double la, double lo) override { if (!demo) webForecast(s, la, lo); }
    bool fetchIss(void) override { return demo || webIss(); }
    bool fetchTown(const char *s) override { if (!demo) webTown(s); return !demo; }
    void voice(int m, int land) override
    {
        if (!demo) { webVoice(m, land); return; }
        static int was;
        if (!m || was == m * 100 + land + 1) return;
        was = m * 100 + land + 1;
        if (land) return;
        static const Heard H[] = {{"F0ABC", "Camille", 6, 208, VO_DMR, true}, {"F0DEF", "FT5D", 74, 71, VO_C4FM, false}, {"F0GHI", "Dominique", 190, 2080, VO_DMR, false}, {"TK0ABC", "Ange", 405, 208, VO_DMR, false}, {"F0JKL", "FTM-300D", 902, 99, VO_C4FM, false},
            {"F0MNO", "Claude", 1310, 20844, VO_DMR, false}, {"F0PQR", "FTM-200D", 1985, 71, VO_C4FM, false}, {"FM0ABC", "Maxence", 2640, 340, VO_DMR, false}, {"F0VWX", "Alix", 3302, 933, VO_DMR, false}, {"F0STU", "DroidStar", 4100, 71, VO_C4FM, false}};
        for (Heard h : H) { h.t = now() - h.t; face->heard(&h, 1); }
        face->voiceState(VO_DMR, 2);
        face->voiceState(VO_C4FM, 2);
    }
    bool dictate(bool go) override { return os->dictate(go); }
    bool locate(int k) override { return os->locate(demo ? 0 : k); }
    float scale(void) override { return canvas.step / 8.f; }
    void tell(const char *a, const char *b) override { if (!os->foreground()) os->notify(a, b); }
    bool load(const char *n, void *p, size_t k) override
    {
        std::string s;
        if (demo || !strcmp(n, "off") || !appLoad(n, s) || s.size() != k) return false;
        memcpy(p, s.data(), k);
        return true;
    }
    void save(const char *n, const void *p, size_t k) override { appSave(n, std::string((const char *)p, k)); }
    void beep(uint32_t ms, uint16_t hz, uint8_t duty) override
    {
        if (!ms) { toneLeft = 0; return; }
        toneHz = hz * 2 / 5; // le buzzer de l'ecran est aigu ; un haut-parleur rend mieux une note plus grave
        toneAmp = .05f + .3f * duty / 127;
        toneLeft = ms * 441 / 10;
        toneEnd = ticks() + ms + 2500;
        if (!soundOn) { soundOn = true; os->sound(true); }
    }
    void gpsSearch(void) override {}
    void askPosition(uint32_t) override {}
    int button(void) override { return 0; }
    void note(const char *s) override { if (mesh.here || mesh.address == "10.0.2.2" || strncmp(s, "vue ", 4)) appLog(s); } // les changements de page, pendant les essais seulement (/local, ou telephone virtuel)
    bool app(void) override { return true; }
    bool option(int i, Option &o) override { return os->option(i, o); }
    void setOption(int i, int v) override { os->setOption(i, v); }
    void page(void) override { paramsPage(); }
    void press(int c) override { paramsPress(c); }
    void write(const char *s) override { paramsTyped(s); }
    int blue(void) override { return demo ? 0 : mesh.blue; }
    bool keep(void) override { return paramsState() != 0; }
    const lv_font_t *icon(const char **s) override { *s = os->icon(); return &ml_icons_28; }
    void linkState(char *s, size_t n) override
    {
        static const char *T[7] = {"Recherche de l'appareil…", "Lecture de l'appareil…", "", "Appareil laissé au réglage en cours", "Appareil introuvable, nouvel essai automatique", "Pris par un autre programme, un appui le reprend", "Pas de Wi-Fi : appareil hors de portée"};
        if (mesh.state == Mesh::Taken && mesh.queued) snprintf(s, n, "Le téléphone se sert de l'appareil, attente");
        else if (mesh.state == Mesh::Connected && !demo) { // la version s'efface quand la ligne serait trop longue
            std::string v = mesh.relayed || mesh.radio > 999 || mesh.internet > 9999 ? "" : ", Meshtastic " + mesh.version.substr(0, mesh.version.rfind('.'));
            snprintf(s, n, "%s%s ; reçus : %d radio, %d Internet", mesh.relayed ? "Par le téléphone" : "Relié", v.c_str(), mesh.radio, mesh.internet);
        }
        else snprintf(s, n, "%s", demo ? "Démonstration" : T[mesh.state % 7]);
    }
};
static AppHost host;

// ---------------------------------------------------------------- messages gardes entre deux ouvertures
static void put32(std::string &s, uint32_t v) { s.append((const char *)&v, 4); }
static void savePast(void)
{
    std::string s = "MLP1";
    for (auto &t : past) { put32(s, t.from); put32(s, t.to); put32(s, t.time); s += (char)t.ch; s += (char)t.mine; put32(s, (uint32_t)t.text.size()); s += t.text; }
    appSave("messages", s);
}
static void loadPast(void)
{
    std::string s;
    if (!appLoad("messages", s) || s.compare(0, 4, "MLP1")) return;
    size_t p = 4;
    auto g = [&]() { uint32_t v = 0; if (s.size() - p >= 4) memcpy(&v, &s[p], 4); p += 4; return v; };
    while (p + 18 <= s.size()) {
        Mesh::Text t;
        t.from = g(); t.to = g(); t.time = g(); t.ch = s[p++]; t.mine = s[p++];
        const uint32_t n = g();
        if (n > 500 || n > s.size() - p) break;
        t.text = s.substr(p, n);
        p += n;
        past.push_back(t);
    }
}
static void showDemo(RadioFace *f)
{
    const uint32_t t = host.now();
    f->setOwn(1);
    f->setNode(1, "ABCG", "F0ABC", t); f->setPosition(1, 488566000, 23522000);
    f->setChannel(0, "Fr_Balise", true); f->setChannel(1, "Fr_EMCOM", true); f->setChannel(2, "Fr_BlaBla", true);
    f->setNode(2, "RNS1", "Relais Rennes", t - 300, 1); f->setPosition(2, 481173000, -16778000);
    f->setNode(3, "BOT", "Robot Gaulix", t - 60, 2); f->setPosition(3, 457640000, 48357000);
    f->setNode(4, "NTS4", "Station Nantes Loire 44", t - 9000, 2); f->setPosition(4, 472184000, -15536000);
    f->message(2, 0xFFFFFFFF, 2, t - 7200, "Bonjour à tous depuis Rennes, joyeux Noël !", true);
    f->message(1, 0xFFFFFFFF, 2, t - 3600, "Bonjour, essai depuis Paris", true); f->sentStatus(true);
    f->message(4, 1, 0, t - 1800, "Bien reçu par Internet, QSL ?", true);
    f->solar = {148, 96, 8, 2, true, {{2, 3, 2, 1}, {3, 3, 2, 1}}}; f->storm = {0, 0, 0, true}; f->flare = {"B6,2", 0}; f->solarTick = f->flareTick = lv_tick_get() | 1;
    f->packet(2, -101, 6.5f, false);
    f->weather({0, 12, 1, true});
    static const struct { const char *f, *c; int16_t la, lo; const char *at; } X[12] = {{"14,195", "VK9XX", -1050, 10560, "10:20"}, {"21,260", "ZD7BG", -1590, -570, "10:19"}, {"28,495", "PY2ABC", -2350, -4660, "10:17"}, {"7,130", "JA1XYZ", 3570, 13970, "10:16"}, {"50,110", "CT3AA", 3270, -1700, "10:14"}, {"14,022", "ZL2ABC", -4130, 17480, "10:13"},
        {"18,075", "K1ABC", 4240, -7110, "10:11"}, {"21,020", "KH6XX", 2130, -15780, "10:09"}, {"24,895", "ZS1ABC", -3390, 1840, "10:08"}, {"10,112", "UA0ABC", 5600, 9280, "10:06"}, {"14,240", "TF3XX", 6410, -2190, "10:05"}, {"3,790", "9K2XX", 2930, 4800, "10:02"}};
    for (auto &x : X) { auto &d = f->dx[f->dxCount++]; strcpy(d.freq, x.f); strcpy(d.call, x.c); strcpy(d.at, x.at); d.lat = x.la; d.lon = x.lo; }
    Forecast w = {t / 3600 * 3600 - 86400, FC_MAX, 0, {}}; // une tempete demain soir, suivie d'averses
    for (int i = 0; i < FC_MAX; i++) {
        const float x = (i - 58) / 5.f, front = expf(-x * x / 2), day = sinf((i - 23) * .2618f), rain = front > .35f ? front * 34 * (1 + .6f * sinf(i * 1.9f)) : i % 31 > 26 ? 4 : 0;
        w.h[i] = {(int8_t)lroundf(9 + 3.5f * day - x * .4f * front), (uint8_t)fmaxf(26 + 9 * sinf(i * .23f) + 6 * day, front * 97), (uint8_t)rain, (uint8_t)(i > 54 && i < 59 ? WX_STORM : rain > 0 ? WX_RAIN : i % 17 < 6 ? WX_CLOUD : i % 17 < 11 ? WX_PARTLY : WX_CLEAR), (uint8_t)((int)(8.5f + i * .06f) & 15)};
    }
    f->forecast(w);
    Orbit o;
    if (orbitRead("1 25544U 98067A   26360.66968306  .00005637  00000+0  10664-3 0  9991\n2 25544  51.6322  67.3895 0006566 170.3643 189.7473 15.50007816601599\n", 25544, t, o)) f->orbit(o);
}
void appFiles(Platform *p, bool d)
{
    os = p;
    demo = d;
}
void appInit(void)
{
    lv_init();
    lv_tick_set_cb(ticks);
    drawInit();
    lv_indev_t *in = lv_indev_create();
    lv_indev_set_type(in, LV_INDEV_TYPE_POINTER);
    lv_indev_set_read_cb(in, [](lv_indev_t *, lv_indev_data_t *q) { if (pointer.down && pointer.seen && pointer.late) pointer.down = false; pointer.seen = pointer.down; q->point.x = pointer.x; q->point.y = pointer.y; q->state = pointer.down ? LV_INDEV_STATE_PRESSED : LV_INDEV_STATE_RELEASED; });
    std::string s;
    if (!demo && appLoad("internet", s) && s.size() == 1) web = s[0] != 0;
    face = RadioFace::create(&host);
    if (demo) { showDemo(face); paramsDemo(false); }
    else {
        if (appLoad("moi", s) && s.size() == 4) { uint32_t v; memcpy(&v, s.data(), 4); mesh.me = v; face->setOwn(v); }
        loadPast();
        for (auto &t : past) face->message(t.mine ? mesh.me : t.from, t.to, t.ch, t.time, t.text.c_str(), true);
        for (size_t i = 0; i < past.size(); i++) face->sentStatus(true); // sans effet au-dela des messages envoyes
        mesh.log = appLog;
        mesh.found = [](const std::string &a) { appSave("adresse", a); };
        mesh.met = [](const std::string &a) { appSave("voisin", a); };
        mesh.onText = [](const Mesh::Text &t, bool old) { // old : redit par le telephone ; seulement ce que ce programme a manque depuis son dernier message
            if (old) for (auto &p : past) if (p.time > t.time + 2 || ((int32_t)(t.time - p.time) < 120 && p.mine == t.mine && p.to == t.to && p.text == t.text && (t.mine || p.from == t.from))) return false;
            past.push_back(t);
            if (past.size() > 30) past.erase(past.begin());
            pastDirty = true;
            pastTick = ticks();
            arrived |= !t.mine;
            return true;
        };
        if (appLoad("adresse", s) && s.size() < 20) mesh.address = s;
        if (appLoad("voisin", s) && s.size() < 20) mesh.lender = s;
        webStart(os);
        mesh.start();
    }
    face->show(RadioFace::Home);
}
void appLoop(void)
{
    static uint32_t own = 0;
    if (!demo) {
        mesh.poll(face);
        webPoll(face);
        if (mesh.me && mesh.me != own) { own = mesh.me; appSave("moi", std::string((const char *)&own, 4)); }
        if (pastDirty && ticks() - pastTick > 1000) { pastDirty = false; savePast(); }
    }
    face->loop();
    paramsLoop();
    if (arrived) { // la facade l'affiche ou le signale, mais la fenetre n'est pas devant
        arrived = false;
        if (face->alerted() && !os->foreground()) {
            char n[64];
            face->who(past.back().from, n, sizeof(n));
            os->notify(n, past.back().text);
        }
    }
    lv_timer_handler();
    if (soundOn && (int32_t)(ticks() - toneEnd) > 0) { soundOn = false; os->sound(false); }
}
void appPress(bool down)
{
    if (down && mesh.state == Mesh::Taken) mesh.restart(); // l'utilisateur est la : reprendre l'appareil laisse a un autre
    if (down) { if (!pointer.down) pointer.seen = false; pointer.down = true; pointer.late = false; }
    else if (pointer.down && !pointer.seen) pointer.late = true; // relache avant d'avoir ete lu : le sera juste apres
    else pointer.down = false;
}
static bool roll(lv_obj_t *o, int d) // vrai : il defile
{
    if (!lv_obj_has_flag(o, LV_OBJ_FLAG_SCROLLABLE)) return false;
    lv_point_t e;
    lv_obj_get_scroll_end(o, &e); // partir de l'arrivee du mouvement en cours : les crans rapides s'ajoutent
    const bool wide = lv_obj_get_scroll_dir(o) == LV_DIR_HOR;
    if (wide) lv_obj_scroll_to_x(o, e.x - d, LV_ANIM_ON);
    else if (lv_obj_get_scroll_top(o) > 0 || lv_obj_get_scroll_bottom(o) > 0) lv_obj_scroll_to_y(o, e.y - d, LV_ANIM_ON);
    else return false;
    return true;
}
void appWheel(int d)
{
    lv_point_t p = {pointer.x, pointer.y};
    lv_obj_t *o = lv_indev_search_obj(lv_screen_active(), &p);
    while (o && !roll(o, d)) o = lv_obj_get_parent(o);
    for (uint32_t i = 0; !o && i < lv_obj_get_child_count(lv_screen_active()); i++) { // a cote de la liste : elle defile quand meme
        lv_obj_t *q = lv_obj_get_child(lv_screen_active(), i);
        if (!lv_obj_has_flag(q, LV_OBJ_FLAG_HIDDEN) && lv_obj_get_scroll_dir(q) != LV_DIR_HOR && roll(q, d)) o = q;
    }
    lv_display_trigger_activity(nullptr);
}
void appClose(void)
{
    if (demo) return;
    if (pastDirty) savePast();
    paramsClose();
    mesh.stop();
}
void appCopy(const std::string &s, bool secret) { os->copy(s, secret); }
void appPaste(void) { os->paste(); }
std::string appReport(void)
{
    static const char *T[7] = {"recherche", "lecture", "relie", "en pause", "introuvable", "pris", "sans Wi-Fi"};
    char s[300];
    snprintf(s, sizeof(s), "liaison : %s (%s)\nversion : %s\npaquets recus : %d par radio, %d par Internet\nmessages gardes : %d\nindices %d, tempetes %d, eruption %d, DX %d\n", T[mesh.state % 7], mesh.serial ? "USB" : mesh.relayed ? "par le telephone" : "Ethernet", mesh.version.c_str(), mesh.radio,
             mesh.internet, (int)past.size(), (int)face->solar.ok, (int)face->storm.ok, face->flareTick ? 1 : 0, face->dxCount);
    return s;
}
