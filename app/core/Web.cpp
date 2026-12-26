// MeshLink V1.00 - (c) 2026 F5PBG - GPL v3
// Memes donnees publiques que l'ecran (firmware/radioface/FaceNet.cpp). Seule la position arrondie a 1 km part vers le serveur meteo.
#include "Web.h"
#include "RadioData.h"
#include "Weather.h"
#include <condition_variable>
#include <mutex>
#include <string.h>
#include <thread>
static Platform *os;
static std::mutex gate;
static std::condition_variable wake;
static int want;
static uint8_t bands;
static int server; static double lat, lon; static uint32_t when;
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
        int w, sv; uint8_t b; double la, lo; uint32_t t;
        {
            std::unique_lock<std::mutex> l(gate);
            wake.wait(l, [] { return want != 0; });
            w = want; want = 0; b = bands; sv = server; la = lat; lo = lon; t = when;
        }
        std::string s;
        char note[160];
        if ((w & 1) && os->get("https://www.hamqsl.com/solarxml.php", s)) {
            RadioFace::Solar o = {tag(s, "solarflux"), tag(s, "sunspots"), tag(s, "aindex"), tag(s, "kindex"), true, {}};
            for (int i = 0; i < 8; i++) o.cond[i / 4][i % 4] = hamCond(s.c_str(), i % 4, i > 3);
            snprintf(note, sizeof(note), "indices : SFI %d, K %d", o.sfi, o.k);
            appLog(note);
            if (o.sfi > 0) post([o](RadioFace *f) { f->solar = o; f->solarTick = lv_tick_get() | 1; f->fresh = true; });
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
            std::string u = "https://www.dxsummit.fi/api/v1/spots?limit=25&include=";
            static const char *B[4] = {"HF", "50MHz", "VHF", "UHF"};
            for (int i = 0, k = 0; i < 4; i++) if (b >> i & 1) { if (k++) u += ","; u += B[i]; }
            if (os->get(u, s)) {
                RadioFace::Dx d[5] = {};
                int n = 0;
                for (size_t p = 0; n < 5 && (p = s.find('{', p)) != std::string::npos;) {
                    const size_t e = s.find('}', p);
                    if (e == std::string::npos) break;
                    const std::string o = s.substr(p, e - p);
                    p = e;
                    const size_t f = o.find("\"frequency\":"), c = o.find("\"dx_call\":");
                    if (f == std::string::npos || c == std::string::npos) continue;
                    const size_t q = o.find('"', c + 10), z = q == std::string::npos ? q : o.find('"', q + 1);
                    if (z == std::string::npos) continue;
                    const float mhz = (float)atof(o.c_str() + o.find_first_not_of(" \"", f + 12)) / 1000;
                    const int bd = hamBand(mhz);
                    if (bd < 0 || !(b >> bd & 1)) continue;
                    snprintf(d[n].freq, sizeof(d[n].freq), "%.3f", mhz);
                    for (char *k = d[n].freq; *k; k++) if (*k == '.') *k = ',';
                    snprintf(d[n].call, sizeof(d[n].call), "%s", o.substr(q + 1, z - q - 1).c_str());
                    n++;
                }
                snprintf(note, sizeof(note), "DX : %d retenus", n);
                appLog(note);
                std::vector<RadioFace::Dx> v(d, d + 5);
                post([=](RadioFace *f) {
                    if (b != f->cfg.dxBands) return; // le choix a change entre-temps
                    memcpy(f->dx, v.data(), sizeof(f->dx));
                    f->dxCount = n; f->dxNone = !n; f->fresh = true;
                });
            }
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
    }
}
static void ask(int w) { std::lock_guard<std::mutex> l(gate); want |= w; wake.notify_one(); }
void webFetch(int w, uint8_t b) { { std::lock_guard<std::mutex> l(gate); if (b) bands = b; } ask(w); }
void webWeather(int s, double la, double lo, uint32_t now) { { std::lock_guard<std::mutex> l(gate); server = s; lat = la; lon = lo; when = now; } ask(4); }
void webPoll(RadioFace *f)
{
    std::vector<std::function<void(RadioFace *)>> l;
    { std::lock_guard<std::mutex> g(gate); l.swap(done); }
    for (auto &x : l) x(f);
}
void webStart(Platform *p) { os = p; std::thread(job).detach(); }
