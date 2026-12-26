// MeshLink V1.00 - (c) 2026 F5PBG - GPL v3
// Donnees publiques : hamqsl.com (N0NBH), swpc.noaa.gov (tempetes), dxsummit.fi et serveurs meteo (Weather.h).
// Seule la position arrondie a 1 km environ part vers le serveur meteo choisi.
#if defined(ARDUINO_ARCH_ESP32)
#include "FaceNet.h"
#include "RadioData.h"
#include "Weather.h"
#include "util/ILog.h"
#include <HTTPClient.h>
#include <WiFi.h>
#include <WiFiClientSecure.h>

int faceNetWifi(void)
{
    if (WiFi.status() != WL_CONNECTED) return 0;
    int r = WiFi.RSSI();
    return r >= -60 ? 4 : r >= -67 ? 3 : r >= -75 ? 2 : 1;
}
static RadioFace::Solar sSolar;
static RadioFace::Storm sStorm;
static RadioFace::Dx sDx[5];
static volatile uint8_t sCount, sWant, sBands, sGotBands;
static volatile bool sBusy, sGotSolar, sGotDx, sGotWx, sGotStorm, sGotFlare;
static RadioFace::Flare sFlare;
static RadioFace::Wx sWx;
static volatile int sServer;
static double sLat, sLon;
static uint32_t sNow;

// head > 0 : ne lire que le debut de la reponse
static bool get(const char *url, String &out, size_t head = 0)
{
    WiFiClientSecure c;
    c.setInsecure(); // donnees publiques, sans secret
    c.setTimeout(10);
    HTTPClient h;
    h.setUserAgent("MeshLink/1.00");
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
    while (sWant) {
        uint8_t w = sWant;
        sWant = 0;
        String s;
        if ((w & 1) && !sGotSolar && get("https://www.hamqsl.com/solarxml.php", s)) {
            sSolar = {tag(s, "solarflux"), tag(s, "sunspots"), tag(s, "aindex"), tag(s, "kindex"), true};
            for (int i = 0; i < 8; i++) sSolar.cond[i / 4][i % 4] = hamCond(s.c_str(), i % 4, i > 3);
            sGotSolar = sSolar.sfi > 0;
        }
        s = "";
        if ((w & 1) && !sGotStorm && get("https://services.swpc.noaa.gov/products/noaa-scales.json", s)) {
            int g = noaaScale(s.c_str(), 'G'), r = noaaScale(s.c_str(), 'R'), x = noaaScale(s.c_str(), 'S');
            if (g >= 0 && r >= 0 && x >= 0) { sStorm = {g, x, r, true}; sGotStorm = true; }
        }
        if (w & 1) ILOG_INFO("MeshLink: indices %d, SFI %d K %d ; tempetes %d, G%d S%d R%d", (int)sGotSolar, sSolar.sfi, sSolar.k, (int)sGotStorm, sStorm.g, sStorm.s, sStorm.r);
        s = "";
        if ((w & 8) && !sGotFlare && get("https://services.swpc.noaa.gov/json/goes/primary/xray-flares-latest.json", s)) {
            sFlare.rank = flareClass(s.c_str(), sFlare.cls);
            sGotFlare = sFlare.rank >= 0;
            ILOG_INFO("MeshLink: eruption %s, rang %d", sGotFlare ? sFlare.cls : "illisible", sFlare.rank);
        }
        s = "";
        uint8_t want = sBands;
        String u = "https://www.dxsummit.fi/api/v1/spots?limit=25&include=";
        static const char *B[4] = {"HF", "50MHz", "VHF", "UHF"};
        for (int i = 0, k = 0; i < 4; i++)
            if (want >> i & 1) { if (k++) u += ","; u += B[i]; }
        if ((w & 2) && !sGotDx && get(u.c_str(), s)) {
            int n = 0, p = 0;
            while (n < 5 && (p = s.indexOf('{', p)) >= 0) {
                int e = s.indexOf('}', p);
                if (e < 0) break;
                String o = s.substring(p, e);
                p = e;
                int f = o.indexOf("\"frequency\":"), c = o.indexOf("\"dx_call\":");
                if (f < 0 || c < 0) continue;
                int q = o.indexOf('"', c + 10);
                int z = o.indexOf('"', q + 1);
                if (q < 0 || z < 0) continue;
                String v = o.substring(f + 12);
                v.replace("\"", "");
                v.trim();
                float mhz = v.toFloat() / 1000;
                int bd = hamBand(mhz);
                if (bd < 0 || !(want >> bd & 1)) continue;
                snprintf(sDx[n].freq, sizeof(sDx[n].freq), "%.3f", mhz);
                for (char *k = sDx[n].freq; *k; k++)
                    if (*k == '.') *k = ',';
                strlcpy(sDx[n].call, o.substring(q + 1, z).c_str(), sizeof(sDx[n].call));
                n++;
            }
            sCount = n;
            sGotBands = want;
            sGotDx = true;
            ILOG_INFO("MeshLink: DX bandes %d : %d octets, %d retenus, premier %s", want, (int)s.length(), n, n ? sDx[0].freq : "-");
        }
        s = "";
        if ((w & 4) && !sGotWx) {
            char u[200];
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
    }
    sBusy = false;
    vTaskDelete(nullptr);
}
static void start(uint8_t w)
{
    sWant = sWant | w;
    if (sBusy || WiFi.status() != WL_CONNECTED) return;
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
void faceNetPoll(RadioFace *f)
{
    if (sGotWx) {
        f->weather(sWx);
        sGotWx = false;
    }
    if (sGotSolar) {
        f->solar = sSolar;
        f->solarTick = lv_tick_get() | 1;
        f->fresh = true;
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
