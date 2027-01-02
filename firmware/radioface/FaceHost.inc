// MeshLink - (c) 2026 F5PBG - GPL v3
// Raccorde la facade a l'interface Meshtastic. Inclus a la fin de TFTView_320x240.cpp.
#include "FaceNet.h"
#include <Preferences.h>
#include <driver/uart.h>
#include <esp_timer.h>
#include <map>
#include <string>
#include "NetClock.h"
int getRTCQuality(void); // firmware Meshtastic, gps/RTC.cpp

static NetClock mlClock;
static volatile uint32_t mlClicks = 0;
static uint32_t upSeconds(void) { return (uint32_t)(esp_timer_get_time() / 1000000); }
// Bouton du dessus, lu toutes les 10 ms : un appui bref n'est jamais manque, meme pendant un dessin
static void mlButton(void *)
{
    static uint8_t same = 0;
    static bool level = false, down = false;
    static uint32_t held = 0;
    bool b = !digitalRead(INPUTDRIVER_BUTTON_TYPE);
    same = b == level ? (same < 200 ? same + 1 : same) : 0;
    level = b;
    if (down) held++;
    if (same < 3 || b == down) return;
    down = b;
    if (b) held = 0;
    else if (held < 100) mlClicks = mlClicks + 1; // plus d'une seconde : appui long, laisse a Meshtastic
}

struct FaceHost : RadioFace::Host {
    TFTView_320x240 *v;
    bool sending = false;
    uint32_t now(void) override
    {
        time_t t = time(nullptr);
        return mlClock.now(upSeconds(), t > 0 ? (uint32_t)t : 0, getRTCQuality());
    }
    int button(void) override
    {
        static uint32_t seen = 0;
        uint32_t c = mlClicks, d = c - seen;
        seen = c;
        return (int)d;
    }
    void note(const char *s) override { ILOG_INFO("MeshLink: %s", s); }
    bool send(bool direct, uint32_t node, uint8_t ch, char *text) override
    {
        if (direct && v->nodes.find(node) == v->nodes.end()) return false;
        lv_obj_t *c = direct ? v->newMessageContainer(node, v->ownNode, (uint8_t)(unsigned long)v->nodes[node]->user_data)
                             : v->newMessageContainer(v->ownNode, UINT32_MAX, ch);
        if (!c) return false;
        lv_obj_t *old = v->activeMsgContainer;
        v->activeMsgContainer = c;
        sending = true;
        v->handleAddMessage(text);
        sending = false;
        v->activeMsgContainer = old;
        if (c != old) lv_obj_add_flag(c, LV_OBJ_FLAG_HIDDEN);
        return true;
    }
    void brightness(uint8_t b) override { v->displaydriver->setBrightness(b); }
    uint8_t dayBrightness(void) override { return v->db.uiConfig.screen_brightness < 10 ? 153 : v->db.uiConfig.screen_brightness; }
    void classic(bool) override
    {
        v->hideMessagePopup();
        lv_screen_load(v->db.uiConfig.screen_lock ? objects.lock_screen : objects.main_screen);
    }
    uint32_t classicIdle(void) override { return v->db.uiConfig.screen_timeout ? v->db.uiConfig.screen_timeout * 1000 : 0xFFFFFFFF; }
    int wifiState(void) override
    {
        return !v->db.config.network.wifi_enabled ? 0 : faceNetWifi() ? 2 : 1;
    }
    int wifi(char *name, size_t n) override
    {
        snprintf(name, n, "%s", v->db.config.network.wifi_ssid);
        return faceNetWifi();
    }
    void setPlace(int32_t lat, int32_t lon) override // enregistre et envoye par Meshtastic, sans redemarrer
    {
        meshtastic_Position p = meshtastic_Position_init_default;
        p.has_latitude_i = p.has_longitude_i = true;
        p.latitude_i = lat;
        p.longitude_i = lon;
        p.time = now();
        p.location_source = meshtastic_Position_LocSource_LOC_MANUAL;
        v->db.config.position.fixed_position = true;
        note(v->controller->sendConfig(std::move(p), v->ownNode) ? "position fixe envoyee a Meshtastic" : "position fixe : echec de l'envoi");
        v->updatePosition(v->ownNode, lat, lon, 0, 0, 0);
    }
    bool loaded = false; // reglages et stations recus de Meshtastic
    int placeFixed(void) override { return loaded ? v->db.config.position.fixed_position : -1; }
    void wifiToggle(void) override
    {
        lv_screen_load(objects.main_screen);
        if (!v->db.config.network.wifi_enabled && !v->db.config.network.wifi_ssid[0]) { // reseau a saisir
            v->ui_set_active(objects.settings_button, objects.controller_panel, objects.top_settings_panel);
            lv_obj_send_event(objects.basic_settings_wifi_button, LV_EVENT_CLICKED, NULL);
            return;
        }
        meshtastic_Config_NetworkConfig &n = v->db.config.network;
        n.wifi_enabled = !n.wifi_enabled;
        v->controller->sendConfig(meshtastic_Config_NetworkConfig{n});
        v->notifyReboot(true);
    }
    // Bluetooth : meme ordre que le « mode programmation » de Meshtastic, avec le code choisi ici. Le Wi-Fi coupe pour lui est remis au retour
    int blue(void) override { return v->db.config.bluetooth.enabled ? 1 : 0; }
    uint32_t bluePin(void) override { return v->db.config.bluetooth.fixed_pin; }
    void setBlue(bool on, uint32_t pin) override
    {
        meshtastic_Config_NetworkConfig &n = v->db.config.network;
        if (on && n.wifi_enabled) {
            const uint8_t back = 1;
            save("bluewifi", &back, 1);
            n.wifi_enabled = false;
            v->controller->sendConfig(meshtastic_Config_NetworkConfig{n});
        }
        meshtastic_Config_BluetoothConfig &b = v->db.config.bluetooth;
        b.mode = meshtastic_Config_BluetoothConfig_PairingMode_FIXED_PIN;
        b.fixed_pin = pin;
        b.enabled = on;
        note(v->controller->sendConfig(meshtastic_Config_BluetoothConfig{b}, v->ownNode) ? on ? "Bluetooth : mise en marche" : "Bluetooth : coupe" : "Bluetooth : echec de l'envoi");
    }
    void wifiBack(void) // une fois, quand les reglages sont lus
    {
        static bool done = false;
        uint8_t back = 0;
        if (done || !v->configComplete) return;
        done = true;
        if (!load("bluewifi", &back, 1) || !back || v->db.config.bluetooth.enabled) return;
        back = 0;
        save("bluewifi", &back, 1);
        meshtastic_Config_NetworkConfig &n = v->db.config.network;
        if (n.wifi_enabled || !n.wifi_ssid[0]) return;
        n.wifi_enabled = true;
        v->controller->sendConfig(meshtastic_Config_NetworkConfig{n});
        note("Bluetooth fini : le Wi-Fi revient");
    }
    void fetch(bool s, uint8_t d) override { faceNetFetch(s, d); }
    void fetchFlare(void) override { faceNetFlare(); }
    void fetchWeather(int s, double la, double lo, uint32_t t) override { faceNetWeather(s, la, lo, t); }
    void fetchForecast(int s, double la, double lo) override { faceNetForecast(s, la, lo); }
    bool fetchIss(void) override { return faceNetIss(); }
    bool fetchTown(const char *s) override { faceNetTown(s); return true; }
    void voice(int modes, int land) override { faceNetVoice(modes, land, now()); }
    // Le buzzer est commande par le second processeur (firmware/buzzer), par trames COBS sur le port serie 2
    void beep(uint32_t ms, uint16_t hz, uint8_t duty) override
    {
        uint8_t d[8] = {ms ? (uint8_t)0xA1 : (uint8_t)0xA2, (uint8_t)ms, (uint8_t)(ms >> 8), (uint8_t)(ms >> 16), (uint8_t)(ms >> 24), (uint8_t)hz, (uint8_t)(hz >> 8), duty};
        frame(d, ms ? 8 : 1);
    }
    void gpsSearch(void) override
    {
        const uint8_t d = 0xA4;
        frame(&d, 1);
        note("GPS : recherche demandee");
    }
    void askPosition(uint32_t node) override
    {
        auto it = v->nodes.find(node);
        if (it == v->nodes.end()) return;
        note(v->controller->requestPosition(node, (uint8_t)(unsigned long)it->second->user_data, esp_random()) ? "position demandee a la passerelle" : "position de la passerelle : echec de la demande");
    }
    void frame(const uint8_t *d, int n)
    {
        const uart_port_t U = UART_NUM_2;
        if (!uart_is_driver_installed(U)) {
            uart_config_t c = {};
            c.baud_rate = 115200;
            c.data_bits = UART_DATA_8_BITS;
            c.stop_bits = UART_STOP_BITS_1;
            c.source_clk = UART_SCLK_APB;
            uart_driver_install(U, 1024, 0, 0, NULL, 0);
            uart_param_config(U, &c);
        }
        uart_set_pin(U, 19, 20, UART_PIN_NO_CHANGE, UART_PIN_NO_CHANGE); // Meshtastic peut avoir pris ces broches pour un GPS
        uint8_t o[11] = {0}, at = 1, w = 2; // o[0] = 0 : ecarte les parasites deja recus
        for (int i = 0; i < n; i++)
            if (d[i]) o[w++] = d[i];
            else { o[at] = w - at; at = w++; }
        o[at] = w - at;
        o[w++] = 0;
        uart_write_bytes(U, o, w);
    }
    // Phrases du GPS, transmises par le second processeur dans des trames de type 0xB6
    void gpsPoll(RadioFace *f)
    {
        static uint8_t in[128], out[128];
        static size_t n = 0;
        uint8_t b[64];
        size_t left = 0;
        if (!uart_is_driver_installed(UART_NUM_2)) return;
        uart_get_buffered_data_len(UART_NUM_2, &left);
        while (left) {
            int k = uart_read_bytes(UART_NUM_2, b, left < sizeof(b) ? left : sizeof(b), 0);
            if (k <= 0) return;
            left -= k;
            for (int i = 0; i < k; i++) {
                if (b[i]) { if (n < sizeof(in)) in[n++] = b[i]; continue; }
                size_t z = n < sizeof(in) ? cobsDecode(in, n, out) : 0;
                n = 0;
                Gps g;
                if (z < 2 || z >= sizeof(out) || out[0] != 0xB6) continue;
                out[z] = 0;
                if (gpsGga((const char *)out + 1, g)) f->gpsData(g);
            }
        }
    }
    bool load(const char *name, void *p, size_t n) override
    {
        Preferences k;
        if (!k.begin("meshlink", true)) return false;
        bool ok = k.getBytesLength(name) == n && k.getBytes(name, p, n) == n;
        k.end();
        return ok;
    }
    // Ecrire pendant une demande Internet abimerait la donnee (FaceNet.cpp) : elle attend ici la fin de la demande en route, sans arreter l'interface
    std::map<std::string, std::string> waiting;
    void save(const char *name, const void *p, size_t n) override
    {
        if (waiting.empty()) faceNetStill(1);
        waiting[name].assign((const char *)p, n);
        flush();
    }
    void flush(void)
    {
        if (waiting.empty() || !faceNetCalm()) return;
        Preferences k;
        if (k.begin("meshlink", false)) {
            for (auto &w : waiting) k.putBytes(w.first.c_str(), w.second.data(), w.second.size());
            k.end();
        }
        waiting.clear();
        faceNetStill(-1);
    }
};
static FaceHost mlHost;

void TFTView_320x240::faceInit(void)
{
    mlHost.v = this;
    mlFace = RadioFace::create(&mlHost);
    mlFace->setOwn(ownNode);
    mlFace->show(RadioFace::Home);
    mlHost.beep(1, 2700, 0); // muet : le second processeur le note dans son journal, pour verifier la liaison
    if (mlFace->isOff()) mlFace->power(false);
    static esp_timer_handle_t tick;
    esp_timer_create_args_t a = {};
    a.callback = mlButton;
    a.name = "mlbutton";
    if (esp_timer_create(&a, &tick) == ESP_OK) esp_timer_start_periodic(tick, 10000);
    ILOG_INFO("MeshLink " FACE_VERSION ": face ready");
}
void TFTView_320x240::faceLoop(void)
{
    static uint32_t last = 0;
    mlFace->loop();
    mlHost.flush();
    if (lv_tick_get() - last < 1000) return;
    last = lv_tick_get();
    static uint32_t count = 0;
    if (count++ % 600 == 30) { // diagnostic, toutes les 10 minutes
        char s[160];
        snprintf(s, sizeof(s), "memoire libre : interne %u sur %u (mini %u), PSRAM %u sur %u ; heure %u, qualite %d, %d stations", (unsigned)ESP.getFreeHeap(), (unsigned)ESP.getHeapSize(),
                 (unsigned)ESP.getMinFreeHeap(), (unsigned)ESP.getFreePsram(), (unsigned)ESP.getPsramSize(), (unsigned)mlHost.now(), getRTCQuality(), mlClock.n);
        mlHost.note(s);
    }
    mlHost.loaded = configComplete;
    mlHost.wifiBack();
    faceNetPoll(mlFace, configComplete);
    mlHost.gpsPoll(mlFace);
    displaydriver->setScreenTimeout(0); // la facade gere la veille, la duree choisie sert au retour a l'horloge
    if (mlFace->current() != RadioFace::Classic && lv_screen_active() == objects.main_screen) mlFace->show(RadioFace::Home);
}
void TFTView_320x240::faceSent(uint32_t to, uint8_t ch, const char *msg)
{
    if (mlFace && !mlHost.sending) mlFace->message(ownNode, to, ch, mlHost.now(), msg, false);
}
// Heure annoncee par une station avec sa position
void TFTView_320x240::faceTime(uint32_t t)
{
    if (!mlFace || !t || !mlFrom || mlFrom == ownNode) return;
    uint32_t n = mlHost.now();
    mlClock.add(mlFrom, t, upSeconds());
    char s[90];
    snprintf(s, sizeof(s), "heure annoncee par %08x : %u, ecart %d s", (unsigned)mlFrom, (unsigned)t, n ? (int)(t - n) : 0);
    mlHost.note(s);
    mlFrom = 0;
}
