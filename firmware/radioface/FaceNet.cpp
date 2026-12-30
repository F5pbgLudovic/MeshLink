// MeshLink - (c) 2026 F5PBG - GPL v3
// Donnees publiques : hamqsl.com (N0NBH), swpc.noaa.gov (tempetes), dxsummit.fi, orbite de l'ISS (celestrak.org, sinon amsat.org), villes (open-meteo.com) et serveurs meteo (Weather.h).
// Seuls partent la position arrondie a 1 km environ, vers le serveur meteo choisi, et le nom de ville tape dans la page Autre lieu.
#if defined(ARDUINO_ARCH_ESP32)
#include "FaceNet.h"
#include "Spots.h"
#include "util/ILog.h"
#include <HTTPClient.h>
#include <WiFi.h>
#include <WiFiClientSecure.h>
#include <esp_heap_caps.h>
#include <mbedtls/platform.h>

int faceNetWifi(void)
{
    if (WiFi.status() != WL_CONNECTED) return 0;
    int r = WiFi.RSSI();
    return r >= -60 ? 4 : r >= -67 ? 3 : r >= -75 ? 2 : 1;
}
static RadioFace::Solar sSolar;
static RadioFace::Storm sStorm;
static RadioFace::Dx sDx[RadioFace::MAXDX];
static Forecast sFc;
static Orbit sOrb;
static volatile uint8_t sCount, sWant, sRun, sBands, sGotBands; // sRun : demandes en route
static volatile bool sBusy, sGotSolar, sGotDx, sGotWx, sGotStorm, sGotFlare, sGotFc, sGotOrb;
static RadioFace::Flare sFlare;
static RadioFace::Wx sWx;
static volatile int sServer;
static double sLat, sLon;
static uint32_t sNow;
static char sAsk[31], sTold[31]; // ville demandee, ville de la reponse
static Town sTown[6];
static volatile int sTowns;
static volatile bool sGotTown;

// Les gros tampons du chiffrement vont dans la grande memoire : l'interne, comptee, sert a tout l'appareil. Les petits, tres sollicites par les calculs, y restent
static void *roomy(size_t n, size_t size)
{
    void *p = n * size >= 1024 ? heap_caps_calloc(n, size, MALLOC_CAP_SPIRAM | MALLOC_CAP_8BIT) : nullptr;
    return p ? p : heap_caps_calloc(n, size, MALLOC_CAP_INTERNAL | MALLOC_CAP_8BIT);
}
// head > 0 : ne lire que le debut de la reponse
static bool get(const char *url, String &out, size_t head = 0)
{
    for (int i = 0; ESP.getFreeHeap() < 60000; i++) { // une demande en prend une bonne partie, pendant une seconde
        if (i == 40) { ILOG_WARN("MeshLink: memoire interne trop basse pour Internet : %u", (unsigned)ESP.getFreeHeap()); return false; }
        vTaskDelay(250);
    }
    WiFiClientSecure c;
    c.setInsecure(); // donnees publiques, sans secret
    c.setTimeout(10);
    HTTPClient h;
    h.setUserAgent("MeshLink/" FACE_VERSION);
    h.setTimeout(10000);
    if (!h.begin(c, url)) return false;
    if (head) h.useHTTP10(true); // reponse d'un seul tenant
    int r = h.GET();
    if (r == 200 && head) {
        out.reserve(head + 1);
        uint32_t t = millis();
        char b[257];
        while (out.length() < head && millis() - t < 10000) {
            int n = c.available();
            if (n > 0) {
                n = c.read((uint8_t *)b, n > 256 ? 256 : n);
                if (n <= 0) break;
                b[n] = 0;
                out += b;
            } else if (!c.connected()) break;
            else vTaskDelay(10);
        }
    } else if (r == 200 && h.getSize() < 20000) out = h.getString();
    h.end();
    return r == 200 && out.length() > 0;
}
static int tag(const String &s, const char *t)
{
    int i = s.indexOf(String("<") + t + ">");
    return i < 0 ? -1 : s.substring(i + strlen(t) + 2).toInt();
}
static void job(void *)
{
    mbedtls_platform_set_calloc_free(roomy, heap_caps_free);
    while (sWant) {
        sRun = sWant; // avant de vider sWant : faceNetIss regarde les deux
        const uint8_t w = sRun = __atomic_exchange_n(&sWant, (uint8_t)0, __ATOMIC_SEQ_CST); // d'un seul geste : une demande faite a cet instant n'est pas perdue
        String s;
        char u[340];
        if (w & 64) { // quelqu'un attend la reponse : d'abord
            while (sGotTown) vTaskDelay(50); // la precedente n'est pas encore lue
            memcpy(sTold, sAsk, sizeof(sTold));
            tdTownUrl(sTold, u, sizeof(u));
            sTowns = get(u, s) ? tdTowns(s.c_str(), sTown, 6) : -1;
            sGotTown = true;
            ILOG_INFO("MeshLink: ville : %d octets, %d reponses", (int)s.length(), sTowns);
        }
        s = "";
        if ((w & 1) && !sGotSolar && get("https://www.hamqsl.com/solarxml.php", s)) {
            sSolar = {tag(s, "solarflux"), tag(s, "sunspots"), tag(s, "aindex"), tag(s, "kindex"), true};
            for (int i = 0; i < 8; i++) sSolar.cond[i / 4][i % 4] = hamCond(s.c_str(), i % 4, i > 3);
            ILOG_INFO("MeshLink: indices %s, SFI %d K %d", sSolar.k < 0 ? "illisibles" : sSolar.sfi > 0 ? "lus" : "lus sauf le SFI", sSolar.sfi, sSolar.k);
            sGotSolar = sSolar.k >= 0;
        }
        s = "";
        if ((w & 1) && !sGotStorm && get("https://services.swpc.noaa.gov/products/noaa-scales.json", s)) {
            int g = noaaScale(s.c_str(), 'G'), r = noaaScale(s.c_str(), 'R'), x = noaaScale(s.c_str(), 'S');
            if (g >= 0 && r >= 0 && x >= 0) { sStorm = {g, x, r, true}; sGotStorm = true; }
            ILOG_INFO("MeshLink: tempetes G%d S%d R%d", g, x, r);
        }
        s = "";
        if ((w & 8) && !sGotFlare && get("https://services.swpc.noaa.gov/json/goes/primary/xray-flares-latest.json", s)) {
            sFlare.rank = flareClass(s.c_str(), sFlare.cls);
            sGotFlare = sFlare.rank >= 0;
            ILOG_INFO("MeshLink: eruption %s, rang %d", sGotFlare ? sFlare.cls : "illisible", sFlare.rank);
        }
        s = "";
        uint8_t want = sBands;
        dxUrl(want, u, sizeof(u));
        if ((w & 2) && !sGotDx && get(u, s)) {
            const int n = dxParse(s.c_str(), want, sDx);
            sCount = n;
            sGotBands = want;
            sGotDx = true;
            ILOG_INFO("MeshLink: DX bandes %d : %d octets, %d retenus, premier %s", want, (int)s.length(), n, n ? sDx[0].freq : "-");
        }
        s = "";
        if ((w & 4) && !sGotWx) {
            int v = sServer;
            wxUrl(v, sLat, sLon, u, sizeof(u));
            RadioFace::Wx x = {v, 0, 0, false};
            bool g = get(u, s, v == WX_METAR ? 14000 : v == WX_METNO ? 5000 : 1500);
            x.ok = g && wxParse(v, s.c_str(), sLat, sLon, sNow, x.temp, x.kind);
            ILOG_INFO("MeshLink: weather server %d, %d bytes, %s", v, (int)s.length(), x.ok ? "ok" : "failed");
            if (x.ok) {
                sWx = x;
                sGotWx = true;
            }
        }
        s = "";
        if ((w & 16) && !sGotFc) {
            const int v = sServer;
            fcUrl(v, sLat, sLon, u, sizeof(u));
            sGotFc = get(u, s) && fcParse(s.c_str(), v, sFc);
            ILOG_INFO("MeshLink: previsions %d : %d octets, %s", v, (int)s.length(), sGotFc ? "lues" : "echec");
        }
        for (int i = 0; i < 2 && (w & 32) && !sGotOrb; i++) { // CelesTrak, sinon l'AMSAT
            s = "";
            const bool ok = get(i ? "https://www.amsat.org/tle/current/nasabare.txt" : "https://celestrak.org/NORAD/elements/gp.php?CATNR=25544&FORMAT=TLE", s) && orbitRead(s.c_str(), 25544, 0, sOrb);
            ILOG_INFO("MeshLink: orbite de l'ISS, %s : %d octets, %s", i ? "amsat.org" : "celestrak.org", (int)s.length(), ok ? "lue" : "echec");
            if (ok) sGotOrb = true;
        }
    }
    sRun = 0;
    sBusy = false;
    vTaskDelete(nullptr);
}
static volatile bool sReady;
static void start(uint8_t w)
{
    __atomic_fetch_or(&sWant, w, __ATOMIC_SEQ_CST);
    if (sBusy || !sWant || !sReady || WiFi.status() != WL_CONNECTED) return; // demande gardee : faceNetPoll la reprend. Au demarrage, le chargement des stations prend lui aussi de la memoire interne
    sBusy = true;
    if (xTaskCreate(job, "meshlink", 12288, nullptr, 1, nullptr) != pdPASS) sBusy = false;
}
void faceNetFetch(bool solar, uint8_t dxBands)
{
    if (dxBands) sBands = dxBands;
    start((solar ? 1 : 0) | (dxBands ? 2 : 0));
}
void faceNetFlare(void) { start(8); }
void faceNetWeather(int server, double lat, double lon, uint32_t now)
{
    sServer = server;
    sLat = lat;
    sLon = lon;
    sNow = now;
    start(4);
}
void faceNetForecast(int server, double lat, double lon)
{
    sServer = server;
    sLat = lat;
    sLon = lon;
    start(16);
}
void faceNetTown(const char *name)
{
    snprintf(sAsk, sizeof(sAsk), "%s", name);
    start(64);
}
bool faceNetIss(void) // jamais deux fois : CelesTrak demande de telecharger le moins possible
{
    if ((sRun | sWant) & 32) return false;
    start(32);
    return true;
}
void faceNetPoll(RadioFace *f, bool ready)
{
    sReady = ready;
    if (sWant && !sBusy) start(0);
    if (sGotTown) {
        f->towns(sTold, sTown, sTowns);
        sGotTown = false;
    }
    if (sGotFc) {
        f->forecast(sFc);
        sGotFc = false;
    }
    if (sGotOrb) {
        f->orbit(sOrb);
        sGotOrb = false;
    }
    if (sGotWx) {
        f->weather(sWx);
        sGotWx = false;
    }
    if (sGotSolar) {
        f->indices(sSolar);
        sGotSolar = false;
    }
    if (sGotFlare) {
        f->flare = sFlare;
        f->flareTick = lv_tick_get() | 1;
        sGotFlare = false;
    }
    if (sGotStorm) {
        f->storm = sStorm;
        f->fresh = true;
        sGotStorm = false;
    }
    if (sGotDx) {
        if (sGotBands == f->cfg.dxBands) { // sinon le choix a change entre-temps
            memcpy(f->dx, sDx, sizeof(sDx));
            f->dxCount = sCount;
            f->dxNone = !sCount;
            f->fresh = true;
        }
        sGotDx = false;
    }
}
#endif
