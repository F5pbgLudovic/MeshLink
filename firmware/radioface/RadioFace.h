// MeshLink - facade "poste radio" pour SenseCAP Indicator (480x480)
// (c) 2026 F5PBG - GPL v3. S'ajoute a l'interface Meshtastic (device-ui) sans la remplacer.
#pragma once
#include "RadioData.h"
#include "lvgl.h"
#include <stdint.h>

class RadioFace
{
  public:
    // Ce que la facade demande a l'appareil (ou au simulateur sur PC)
    struct Host {
        virtual ~Host() {}
        virtual uint32_t now(void) = 0; // heure UTC en secondes, 0 si inconnue
        virtual bool send(bool direct, uint32_t node, uint8_t ch, char *text) = 0;
        virtual void brightness(uint8_t v) = 0;
        virtual uint8_t dayBrightness(void) = 0;
        virtual void classic(bool wifiDialog) = 0; // ouvre l'interface Meshtastic d'origine
        virtual uint32_t classicIdle(void) = 0;    // ms avant retour a l'horloge
        virtual int wifiState(void) = 0;           // 0 coupe, 1 active, 2 connecte
        virtual void wifiToggle(void) = 0;
        virtual int wifi(char *name, size_t n) = 0; // nom du reseau choisi ; niveau de 1 a 4, 0 si non connecte
        virtual void setPlace(int32_t lat, int32_t lon) = 0; // position fixe de l'ecran, transmise aux autres
        virtual void fetch(bool solar, uint8_t dxBands) = 0; // bandes : 1 HF, 2 50 MHz, 4 144 MHz, 8 UHF ; demande de mise a jour par Internet
        virtual void fetchFlare(void) = 0;
        virtual void fetchWeather(int server, double lat, double lon, uint32_t now) = 0;
        virtual bool load(const char *name, void *p, size_t n) = 0;
        virtual void save(const char *name, const void *p, size_t n) = 0;
        virtual void beep(uint32_t ms, uint16_t hz, uint8_t duty) = 0; // buzzer, ms = 0 : silence
        virtual void gpsSearch(void) = 0;        // demande au second processeur de chercher un GPS
        virtual void askPosition(uint32_t node) = 0; // demande sa position a une station
        virtual int button(void) = 0;            // appuis brefs sur le bouton du dessus depuis le dernier appel
        virtual void note(const char *s) = 0;    // journal de diagnostic
        // Pour l'application Windows ou Android seulement (dossier app) ; l'ecran garde ces valeurs
        struct Option { const char *label; const char *choice[5]; int on; };
        virtual bool app(void) { return false; }
        virtual bool option(int, Option &) { return false; } // ligne i de la page Application, faux apres la derniere
        virtual void setOption(int, int) {}
        virtual void linkState(char *s, size_t n) { if (n) s[0] = 0; }
        // Reglages de Meshtastic dans ces applications (app/core/Params.cpp) ; l'ecran a les siens
        virtual void page(void) {}
        virtual void press(int) {}
        virtual void write(const char *) {} // clavier du PC
        virtual bool keep(void) { return false; } // reglage en cours : ne pas revenir a l'horloge
        virtual const lv_font_t *icon(const char **s) { *s = ""; return LV_FONT_DEFAULT; } // dessin de la touche Appli
    };
    enum View { Home, Night, Read, Messages, Write, Stations, Radio, Set1, Set2, Set3, Set4, Set5, Weather, Alarm, Ring, Help, Place, App, Device, Classic };
    enum { DEVICE = 3000 }; // codes d'action de la page Device : 1 revient en arriere

    static RadioFace *create(Host *h);
    void show(View v);
    View current(void) const { return view; }
    void power(bool on); // bouton du dessus
    void typed(const char *utf8); // clavier du PC : texte, "\b" efface, "\r" envoie
    void back(void);              // touche Echap ou Retour
    bool alerted(void) const { return alerting; }
    void who(uint32_t n, char *out, size_t len) { nameOf(n, out, len); }
    void loop(void); // a appeler souvent, depuis la tache graphique

    // Donnees venant du reseau
    void setOwn(uint32_t node) { own = node; }
    void setNode(uint32_t node, const char *shortName, const char *longName, uint32_t heard, uint8_t via = 0);
    void setPosition(uint32_t node, int32_t lat, int32_t lon);
    void removeNode(uint32_t node);
    void setChannel(uint8_t i, const char *name, bool active);
    void packet(uint32_t from, int32_t rssi, float snr, bool mqtt);
    void message(uint32_t from, uint32_t to, uint8_t ch, uint32_t time, const char *text, bool restore);
    void sentStatus(bool ok);
    // Donnees venant d'Internet
    struct Solar { int sfi, spots, a, k; bool ok; uint8_t cond[2][4]; } solar; // cond : jour et nuit, 80-40, 30-20, 17-15, 12-10 m
    struct Storm { int g, s, r; bool ok; } storm; // echelles NOAA, 0 a 5
    struct Flare { char cls[6]; int rank; } flare; // eruption solaire en cours
    uint32_t solarTick, flareTick;                 // arrivee des donnees, 0 = jamais
    struct Dx { char freq[12]; char call[14]; } dx[5];
    uint8_t dxCount; bool dxNone; // dxNone : reponse recue, mais vide
    struct Wx { int server; float temp; int kind; bool ok; };
    void weather(const Wx &w);
    void gpsData(const Gps &g) { gps = g; gpsTick = lv_tick_get() | 1; }
    volatile bool fresh; // vrai quand solar ou dx vient de changer

    // Reglages : un octet par ligne de menu ; menus 5.1 et 5.2 = cases a cocher
    // o[1][4] = serveur meteo (choisi dans sa propre liste)
    // ver, dxBands et gps occupent des octets restes a zero dans la premiere version : la taille n'a pas change
    struct Settings { uint32_t magic; uint8_t o[5][5]; char phrase[4][40]; uint8_t ver, dxBands, gps; } cfg; // gps, source du locator : 0 fixe, 1 recepteur GPS, 2 passerelle (position recue par Ethernet)
    static void upgrade(Settings &c);
    void apply(void);
    bool isOff(void) const { return off; } // eteint par le bouton du dessus
    // Reveils : jours = bits 0 (dimanche) a 6, aucun = une seule fois
    struct Alarms { uint32_t magic; struct { uint8_t on, hour, min, days; } a[2]; uint8_t snooze, sound; } al;
    bool snoozed(void) const { return snoozeAt != 0; } // sonnerie repoussee de quelques minutes
    uint32_t nextAlarm(int *which = nullptr); // heure UTC de la prochaine sonnerie, 0 si aucune

  private:
    friend struct Params;
    int appScroll = 0; // page Application : place dans la liste
    struct Node { uint32_t num, heard; int32_t lat, lon; char sn[6]; char ln[40]; uint8_t via; }; // via : 0 inconnu, 1 radio, 2 Internet
    struct Msg { uint32_t from, time; uint8_t ch, st; bool direct, mine, unread; char text[238]; };
    enum { MAXN = 120, MAXM = 30 };
    Host *host;
    View view, before;
    uint32_t own;
    Node node[MAXN]; int nodes;
    Msg msg[MAXM]; int msgs;
    char chan[8][13]; bool chanOn[8];
    int reading; bool alerting; uint32_t alertEnd; int flashes, chirps; uint32_t chirpAt;
    char buf[204]; bool toDirect; uint32_t toNode; uint8_t toCh; uint8_t kbPage;
    volatile int pending;
    uint32_t lastSec, lastNeedle, sigTick, lastFetch, lastDx, lastFlare, lastWx, wxTick;
    Wx wx; bool wxBuilt;
    bool off, cfgDirty; uint32_t cfgTick, dimEnd, preview, nightAt; // dimEnd : niveau montre quelques secondes ; preview : nuit essayee pendant 2 minutes
    int alTab, rings, note; bool alDirty, trying; uint32_t alTick, alLast, snoozeAt, ringStart, nextNote;
    int32_t lastRssi; float lastSnr; float needle, target;
    uint8_t traffic[60]; int trafficPos;
    lv_obj_t *scr, *digits, *meter, *lSec, *lDate, *lZone, *lHead, *lName, *info[8], *lBuf, *banner, *kb, *tab, *beacon[5], *lUtc, *strip, *lTemp, *lHour, *lMin, *lLevel, *shade, *mover, *dxRow[10][2], *lStorm, *wifiIcon, *lPlace[8], *lKp, *lFlare;
    int wifiLevel; char place[7]; // locator en cours de reglage
    Gps gps; uint32_t gpsTick, gpsAsk, gpsNew, gpsSent; char gpsSeen[7]; uint8_t gpsState; // carre releve depuis gpsNew
    Dx shown[5]; uint8_t shownN; // DX affiches
    char clockText[8], bellText[8];

    Node *find(uint32_t n);
    const char *nameOf(uint32_t n, char *out, size_t len);
    const char *chanName(uint8_t c);
    lv_color_t lum(void);
    int unread(void);
    bool opt(int m, int l, int v) const { return cfg.o[m][l] == v; }
    bool isNight(void);
    bool isDaylight(void);
    bool weatherOn(void);
    bool isRobot(const Msg &m);
    void act(int code);
    void light(uint8_t v) { host->brightness(off ? 0 : v); }
    void veil(void);
    int nightLevel(void) const { return cfg.o[3][3] < 1 ? 1 : cfg.o[3][3] > 20 ? 20 : cfg.o[3][3]; } // 1 a 20
    lv_color_t faint(lv_color_t c);
    void build(void);
    void update(void);
    void clockTexts(void);
    void distance(int32_t lat, int32_t lon, char *d, char *c);
    void sun(char *rise, char *set);
    void locator(char *out);
    void infoText(int k, char *name, char *val);
    float meterPos(void);
    void bHome(void); void bNight(void); void bRead(void); void bMessages(void); void bWrite(void);
    void bStations(void); void bRadio(void); void bHelp(void); void radioFresh(void); void radioTexts(void); void stormText(char *s, uint32_t &col); void bSettings(int m); void tabs(int m); void bWeather(void); void bAlarm(void); void bRing(void); void bPlace(void); void bApp(void); void card(lv_obj_t *p, int y, int i); void placeTexts(void); void transmit(double la, double lo); void gpsLoop(uint32_t ms); bool gpsLive(void) { return gpsTick && lv_tick_get() - gpsTick < 10000; }
    lv_color_t tone(const Msg &m);
    Node *gateway(void); int source(double &la, double &lo); // 0 rien, 1 attente, 2 position connue
    void ring(void); void ringEnd(bool again); void ringLoop(uint32_t ms); void bell(char *out);
    lv_obj_t *box(lv_obj_t *p, int x, int y, int w, int h, uint32_t col, int r);
    lv_obj_t *text(lv_obj_t *p, int x, int y, int w, const lv_font_t *f, lv_color_t c, const char *s, lv_text_align_t a = LV_TEXT_ALIGN_LEFT);
    lv_obj_t *key(lv_obj_t *p, int x, int y, int w, int h, const char *s, int code, const lv_font_t *f, bool on = false);
    lv_obj_t *title(const char *t, View back = Home);
    static void onClick(lv_event_t *e);
    static void onHold(lv_event_t *e);
    static void onStep(lv_event_t *e);
    static void onLevel(lv_event_t *e);
    static void onPlace(lv_event_t *e);
    static void drawWifi(lv_event_t *e);
    static void onKey(lv_event_t *e);
    static void drawDigits(lv_event_t *e);
    static void drawMeter(lv_event_t *e);
    static void drawWeather(lv_event_t *e);
};
