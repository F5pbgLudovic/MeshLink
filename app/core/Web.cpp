// MeshLink - (c) 2026 F5PBG - GPL v3
// Memes donnees publiques que l'ecran (firmware/radioface/FaceNet.cpp). Seuls partent la position arrondie a 1 km, vers le serveur meteo, et le nom de ville tape dans la page Autre lieu.
#include "Web.h"
#include "Spots.h"
#include <chrono>
#include <condition_variable>
#include <mutex>
#include <string.h>
#include <thread>
#include <time.h>
static Platform *os;
static std::mutex gate;
static std::condition_variable wake;
static int want, run; // run : demandes en route
static uint8_t bands;
static int server; static double lat, lon; static uint32_t when;
static std::string town;
static std::vector<std::function<void(RadioFace *)>> done;

static int tag(const std::string &s, const char *t)
{
    const size_t i = s.find(std::string("<") + t + ">");
    return i == std::string::npos ? -1 : atoi(s.c_str() + i + strlen(t) + 2);
}
static void post(std::function<void(RadioFace *)> f) { std::lock_guard<std::mutex> l(gate); done.push_back(std::move(f)); }
static void job(void)
{
    for (;;) {
        int w, sv; uint8_t b; double la, lo; uint32_t t; std::string q;
        {
            std::unique_lock<std::mutex> l(gate);
            run = 0;
            wake.wait(l, [] { return want != 0; });
            w = run = want; want = 0; b = bands; sv = server; la = lat; lo = lon; t = when; q = town;
        }
        std::string s;
        char note[160];
        if (w & 64) { // quelqu'un attend la reponse : d'abord
            char u[200];
            tdTownUrl(q.c_str(), u, sizeof(u));
            std::vector<Town> v(6);
            const int n = os->get(u, s) ? tdTowns(s.c_str(), v.data(), 6) : -1;
            snprintf(note, sizeof(note), n < 0 ? "ville : pas de reponse" : "ville : %d reponses", n);
            appLog(note);
            post([q, v, n](RadioFace *f) { f->towns(q.c_str(), v.data(), n); });
        }
        if ((w & 1) && os->get("https://www.hamqsl.com/solarxml.php", s)) {
            RadioFace::Solar o = {tag(s, "solarflux"), tag(s, "sunspots"), tag(s, "aindex"), tag(s, "kindex"), true, {}};
            for (int i = 0; i < 8; i++) o.cond[i / 4][i % 4] = hamCond(s.c_str(), i % 4, i > 3);
            snprintf(note, sizeof(note), "indices : SFI %d, K %d", o.sfi, o.k);
            appLog(note);
            post([o](RadioFace *f) { f->indices(o); });
        } else if (w & 1) appLog("indices : pas de reponse");
        if ((w & 1) && os->get("https://services.swpc.noaa.gov/products/noaa-scales.json", s)) {
            const int g = noaaScale(s.c_str(), 'G'), r = noaaScale(s.c_str(), 'R'), x = noaaScale(s.c_str(), 'S');
            if (g >= 0 && r >= 0 && x >= 0) post([=](RadioFace *f) { f->storm = {g, x, r, true}; f->fresh = true; });
        }
        if ((w & 8) && os->get("https://services.swpc.noaa.gov/json/goes/primary/xray-flares-latest.json", s)) {
            RadioFace::Flare o = {};
            o.rank = flareClass(s.c_str(), o.cls);
            snprintf(note, sizeof(note), "eruption : %s", o.rank >= 0 ? o.cls : "illisible");
            appLog(note);
            if (o.rank >= 0) post([o](RadioFace *f) { f->flare = o; f->flareTick = lv_tick_get() | 1; });
        }
        if (w & 2) {
            char u[200];
            dxUrl(b, u, sizeof(u));
            if (os->get(u, s)) {
                std::vector<RadioFace::Dx> v(RadioFace::MAXDX);
                const int n = dxParse(s.c_str(), b, v.data());
                snprintf(note, sizeof(note), "DX : %d retenus", n);
                appLog(note);
                post([=](RadioFace *f) {
                    if (b != f->cfg.dxBands) return; // le choix a change entre-temps
                    memcpy(f->dx, v.data(), sizeof(f->dx));
                    f->dxCount = n; f->dxNone = !n; f->fresh = true;
                });
            } else appLog("DX : pas de reponse");
        }
        if (w & 4) {
            char u[200];
            wxUrl(sv, la, lo, u, sizeof(u));
            RadioFace::Wx x = {sv, 0, 0, false};
            x.ok = os->get(u, s) && wxParse(sv, s.c_str(), la, lo, t, x.temp, x.kind);
            snprintf(note, sizeof(note), "meteo : serveur %d, %s", sv, x.ok ? "ok" : "echec");
            appLog(note);
            if (x.ok) post([x](RadioFace *f) { f->weather(x); });
        }
        if (w & 16) {
            char u[340];
            fcUrl(sv, la, lo, u, sizeof(u));
            Forecast x;
            const bool ok = os->get(u, s) && fcParse(s.c_str(), sv, x);
            const bool empty = s.empty();
            if (ok) { fcGustUrl(la, lo, u, sizeof(u)); if (os->get(u, s)) fcGusts(s.c_str(), x); }
            snprintf(note, sizeof(note), "previsions : serveur %d, %s", sv, ok ? x.mix ? "ok, rafales de quatre modeles" : "ok, rafales de ce modele seul" : empty ? "echec, pas de reponse" : "echec, reponse illisible");
            appLog(note);
            if (ok) post([x](RadioFace *f) { f->forecast(x); });
        }
        for (int i = 0; i < 2 && w & 32; i++) { // orbite de l'ISS : CelesTrak, sinon l'AMSAT
            Orbit x;
            const bool ok = os->get(i ? "https://www.amsat.org/tle/current/nasabare.txt" : "https://celestrak.org/NORAD/elements/gp.php?CATNR=25544&FORMAT=TLE", s) && orbitRead(s.c_str(), 25544, 0, x);
            snprintf(note, sizeof(note), "orbite de l'ISS, %s : %s", i ? "amsat.org" : "celestrak.org", ok ? "ok" : s.empty() ? "echec, pas de reponse" : "echec, reponse illisible");
            appLog(note);
            if (ok) { post([x](RadioFace *f) { f->orbit(x); }); break; }
        }
    }
}
static void ask(int w) { std::lock_guard<std::mutex> l(gate); want |= w; wake.notify_one(); }
void webFetch(int w, uint8_t b) { { std::lock_guard<std::mutex> l(gate); if (b) bands = b; } ask(w); }
void webWeather(int s, double la, double lo, uint32_t now) { { std::lock_guard<std::mutex> l(gate); server = s; lat = la; lon = lo; when = now; } ask(4); }
void webForecast(int s, double la, double lo) { { std::lock_guard<std::mutex> l(gate); server = s; lat = la; lon = lo; } ask(16); }
void webTown(const char *s) { { std::lock_guard<std::mutex> l(gate); town = s; } ask(64); }
bool webIss(void) // jamais deux fois : CelesTrak demande de telecharger le moins possible
{
    { std::lock_guard<std::mutex> l(gate); if ((run | want) & 32) return false; }
    ask(32);
    return true;
}
void webPoll(RadioFace *f)
{
    std::vector<std::function<void(RadioFace *)>> l;
    { std::lock_guard<std::mutex> g(gate); l.swap(done); }
    for (auto &x : l) x(f);
}
// ---- stations entendues (Voice.h), tant que la page est affichee
static std::condition_variable voWake;
static int voModes, voLand;
static bool voAsk(const char *url, const char *body, char **out)
{
    static std::string r; // une seule tache s'en sert
    const bool ok = body ? os->post(url, body, r) : os->get(url, r);
    *out = &r[0];
    return ok;
}
static void voJob(void)
{
    static Heard h[VO_BATCH];
    VoRun go;
    go.start();
    time_t told = 0;
    int reads = 0, seen = 0;
    for (bool on = false;;) {
        int modes, land;
        {
            std::unique_lock<std::mutex> l(gate);
            if (!voModes && on) { l.unlock(); go.link.close(voAsk); told = 0; on = false; l.lock(); }
            voWake.wait(l, [] { return voModes != 0; });
            modes = voModes; land = voLand;
        }
        if (!on) { on = true; go.start(); told = time(nullptr); reads = seen = 0; }
        reads++;
        const uint32_t wait = go.step(modes, land, (uint32_t)std::chrono::duration_cast<std::chrono::milliseconds>(std::chrono::steady_clock::now().time_since_epoch()).count(), (uint32_t)time(nullptr), voAsk, h,
            [&](int n) { seen += n; std::vector<Heard> v(h, h + n); post([v, land](RadioFace *f) { if (f->vc.land == land) f->heard(v.data(), (int)v.size()); }); }, // sinon le choix a change entre-temps
            [&](int mode, int state) { static int old[2]; if (state != old[mode == VO_C4FM]) { char s[60]; snprintf(s, sizeof(s), "stations entendues : %s, etat %d", mode == VO_C4FM ? "C4FM" : "DMR", state); appLog(s); old[mode == VO_C4FM] = state; } post([=](RadioFace *f) { f->voiceState(mode, state); }); });
        if (time(nullptr) - told >= 60) { char s[80]; snprintf(s, sizeof(s), "stations entendues : en une minute, %d lectures, %d stations", reads, seen); appLog(s); told = time(nullptr); reads = seen = 0; }
        std::unique_lock<std::mutex> l(gate);
        voWake.wait_for(l, std::chrono::milliseconds(wait), [] { return !voModes; });
    }
}
void webVoice(int m, int land)
{
    std::lock_guard<std::mutex> l(gate);
    if (m == voModes && land == voLand) return;
    voModes = m; voLand = land;
    voWake.notify_one();
}
void webStart(Platform *p) { os = p; std::thread(job).detach(); std::thread(voJob).detach(); }
