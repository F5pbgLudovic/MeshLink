// MeshLink - facade "poste radio" pour SenseCAP Indicator (480x480)
// (c) 2026 F5PBG - GPL v3. S'ajoute a l'interface Meshtastic (device-ui) sans la remplacer.
#pragma once
#include "Orbit.h"
#include "RadioData.h"
#include "Tides.h"
#include "Voice.h"
#include "Weather.h"
#include "lvgl.h"
#include <stdint.h>

#define FACE_VERSION "1.08" // interface de l'ecran ; aussi dans le nom des fichiers publies (src/Installer.cs)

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
        virtual int placeFixed(void) { return -1; } // l'appareil doit-il avoir une position fixe ? -1 : ses reglages et ses stations ne sont pas encore lus
        virtual void fetch(bool solar, uint8_t dxBands) = 0; // bandes : 1 HF, 2 50 MHz, 4 144 MHz, 8 UHF ; demande de mise a jour par Internet
        virtual void fetchFlare(void) = 0;
        virtual void fetchWeather(int server, double lat, double lon, uint32_t now) = 0;
        virtual void fetchForecast(int, double, double) {} // serveur, latitude, longitude : quatre jours, heure par heure
        virtual bool fetchIss(void) { return false; } // elements d'orbite de la station spatiale ; faux : la demande precedente est encore en route
        virtual bool fetchTown(const char *) { return false; } // cherche une ville par Internet ; la reponse arrive par towns()
        virtual void voice(int, int) {} // modes (VO_DMR, VO_C4FM) et pays a ecouter ; 0 : arreter. Appele chaque seconde ; les stations arrivent par heard(), l'etat par voiceState()
        virtual bool locate(int) { return false; } // telephone seulement. 0 : sait-il donner sa position ? 1 : la redonner si c'est deja permis ; 2 : la demander. Elle arrive par here()
        virtual bool dictate(bool) { return false; } // telephone seulement : sait-il ecrire ce qu'on lui dit ? vrai : ouvrir sa dictee ; le texte arrive par spoken()
        virtual bool load(const char *name, void *p, size_t n) = 0;
        virtual void save(const char *name, const void *p, size_t n) = 0;
        virtual void beep(uint32_t ms, uint16_t hz, uint8_t duty) = 0; // buzzer, ms = 0 : silence
        virtual void gpsSearch(void) = 0;        // demande au second processeur de chercher un GPS
        virtual uint32_t bluePin(void) { return 0; }  // l'ecran seulement : code Bluetooth
        virtual void setBlue(bool, uint32_t) {}  // idem : enregistre et redemarre
        virtual void askPosition(uint32_t node) = 0; // demande sa position a une station
        virtual int button(void) = 0;            // appuis brefs sur le bouton du dessus depuis le dernier appel
        virtual void note(const char *s) = 0;    // journal de diagnostic
        // Pour l'application Windows ou Android seulement (dossier app) ; l'ecran garde ces valeurs
        struct Option { const char *label; const char *choice[5]; int on; };
        virtual bool app(void) { return false; }
        virtual float scale(void) { return 0; } // points reels pour un point de la facade ; 0 : l'ecran, images en RGB565
        virtual void tell(const char *, const char *) {} // alerte a signaler si la fenetre n'est pas devant : titre, texte
        virtual bool option(int, Option &) { return false; } // ligne i de la page Application, faux apres la derniere
        virtual void setOption(int, int) {}
        virtual void linkState(char *s, size_t n) { if (n) s[0] = 0; }
        // Reglages de Meshtastic dans ces applications (app/core/Params.cpp) ; l'ecran a les siens
        virtual void page(void) {}
        virtual void press(int) {}
        virtual int blue(void) { return -1; } // Bluetooth de l'appareil relie, ou celui de l'ecran : 0 coupe, 1 en marche, -1 pas encore lu
        virtual void write(const char *) {} // clavier du PC
        virtual bool keep(void) { return false; } // reglage en cours : ne pas revenir a l'horloge
        virtual const lv_font_t *icon(const char **s) { *s = ""; return LV_FONT_DEFAULT; } // dessin de la touche Appli
    };
    enum View { Home, Night, Read, Messages, Write, Stations, Radio, Set1, Set2, Set3, Set4, Set5, Weather, Alarm, Ring, Help, Place, App, Device, Timer, Forecasts, World, Guards, Warn, Iss, Contests, IssSet, ContestSet, Tides, Shores, Search, Roll, Omens, Voices, VoiceSet, Blue, Classic };
    enum { SHEETS = 8 }; // pages a glisser, l'horloge comprise
    enum { DEVICE = 3000, BLUETOOTH = 3014 }; // codes d'action de la page Device : 1 revient en arriere, 14 ouvre la rubrique Bluetooth

    static RadioFace *create(Host *h);
    void show(View v);
    View current(void) const { return view; }
    void power(bool on); // bouton du dessus
    void typed(const char *utf8); // clavier du PC : texte, "\b" efface, "\r" envoie
    void back(void);              // touche Echap ou Retour
    void turn(bool next);         // fleches du clavier : page a glisser suivante ou precedente
    enum { ROLLS = 5 };
    static int rollSecs(int i) { static const int S[ROLLS] = {15, 30, 60, 120, 300}; return S[i]; }
    static const char *rollName(int i) { static const char *const N[ROLLS] = {"15 s", "30 s", "1 min", "2 min", "5 min"}; return N[i]; }
    void rollGo(int i);           // les pages defilent toutes seules, jusqu'au prochain appui ; i : rang de la duree
    void rollStop(void);
    int rolling(void) const { return rollOn - 1; } // rang de la duree, -1 : pas de defilement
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
    enum { MAXDX = 24 };
    struct Dx { char freq[12]; char call[14]; int16_t lat, lon; char at[6]; } dx[MAXDX]; // centiemes de degre, est positif, 0 et 0 si inconnus ; at : heure UTC. Du plus recent au plus ancien
    uint8_t dxCount; bool dxNone; // dxNone : reponse recue, mais vide
    struct Wx { int server; float temp; int kind; bool ok; };
    void indices(const Solar &o); // reponse de hamqsl.com
    void weather(const Wx &w);
    void forecast(const Forecast &f);
    void orbit(const Orbit &o);
    void towns(const char *asked, const Town *t, int n); // reponse a fetchTown pour ce nom ; n < 0 : echec
    void sure(void); // « Envoyer ce message ? »
    bool spoken(const char *s); // texte dicte au telephone, ajoute au message ; faux : trop long, la fin n'y est pas
    void here(double la, double lo, const char *why = nullptr); // position du telephone ; why : pourquoi elle manque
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
    // Minuteur : secs, duree choisie ; total, duree du decompte en cours ; left, ms restantes en pause ; end, fin en UTC, pour reprendre apres un redemarrage
    enum { T_OFF, T_RUN, T_PAUSE, T_DONE }; // T_DONE : fini, personne ne l'a encore vu
    struct Countdown { uint32_t magic, secs, total, left, end; uint8_t state, sound; } tim;
    void timerLoad(void);
    uint32_t timerLeft(void) const { return (tmLeft + 999) / 1000; } // secondes affichees
    uint32_t nextRing(void);      // reveil ou fin du minuteur, le premier des deux ; 0 si rien
    bool timerRings(void) const { return ringTm; } // la sonnerie en cours est celle du minuteur
    // Pages a glisser et alerte de vent ou d'orage. pages : bits minuteur, meteo, carte, ISS, concours, marees, puis 64 et 128 : ISS et concours, puis marees, sont connus ; stay : les pages, sauf le minuteur, restent affichees
    // gust : rafales en km/h, 0 = pas d'alerte ; lead : heures avant ; how : comme pour les messages ; night : sonner aussi la nuit ; top, gustEnd, stormEnd : episodes deja signales
    struct Guard { uint32_t magic; uint8_t pages, stay, gust, storm, lead, how, night, top; uint32_t gustEnd, stormEnd; } gd;
    void guardLoad(void);
    // ISS : warn, prevenir (rang dans la liste des minutes) ; high, hauteur minimale (rang) ; eye, seulement si visible a l'oeil nu ; quiet, sans son ; night, la nuit aussi ; told, passage deja annonce
    // Concours : modes, bits CW, SSB, numerique ; bands, bits HF, THF ; weekly, rendez-vous reguliers ; utc, heures UTC
    struct Extra { uint32_t magic; uint8_t warn, high, eye, quiet, night, modes, bands, weekly, utc, spare[3]; uint32_t told; } ex;
    void moreLoad(void);
    // Vent ou orage a la place de l'heure, sans bruit. gust : rafales en km/h, 0 = non ; storm, orage ; secs, duree ; every, minutes entre deux ; lead, heures avant, 0 = seulement sur le moment
    struct Omen { uint32_t magic; uint8_t gust, storm, secs, every, lead; } om;
    void omenLoad(void);
    // Stations entendues en DMR et en C4FM. show : page montree ; land : rang dans LANDS ; modes : VO_DMR, VO_C4FM
    struct VoiceSets { uint32_t magic; uint8_t show, land, modes, spare; } vc;
    void voiceLoad(void);
    void heard(const Heard *h, int n);
    void voiceState(int mode, int state); // 1 connexion, 2 lu, 3 sans reponse

  private:
    friend struct Params;
    int appScroll = 0; // page Application : place dans la liste
    int kept[Classic + 1]; // place dans la liste de chaque page, + 1 ; 0 : page pas encore ouverte, ou quittee pour de bon
    int msgNew, msgOut; View writeFrom; // depuis que la page est dessinee : messages arrives, messages sortis de la memoire ; writeFrom : page a retrouver apres Ecrire
    static bool detour(View v) { return v == Read || v == Write || v == Ring || v == Warn || v == Roll || v == Guards || v == Omens || v == IssSet || v == ContestSet || v == Shores || v == Search || v == VoiceSet; } // pages d'ou l'on revient : la liste d'avant garde sa place
    void keep(lv_obj_t *o); // liste complete : la remettre a sa place, puis suivre le doigt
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
    uint32_t tmLeft, tmTick, tmShown, tmSave; bool tmWait, ringTm; uint8_t tmBuilt, tmBig; View ringFrom; // tmWait : decompte a reprendre des que l'heure est connue
    uint8_t swiping; lv_point_t swipeAt; uint32_t pressAt; // 1 : doigt pose, 2 : glissement ou appui long deja pris en compte
    uint8_t rollOn; bool rollNight, rolled; uint32_t rollAt, tipAt; lv_obj_t *tip; // rollOn : 0 arrete, sinon rang de la duree + 1 ; rollNight : lance pendant la nuit ; rolled : page ouverte par le defilement ; tip : petit message passager
    uint32_t lastSec, lastNeedle, sigTick, lastFetch, lastDx, lastFlare, lastWx, wxTick, lastFc, fcTick; uint8_t fcTries; // fcTries : demandes de previsions restees sans reponse
    Wx wx; bool wxBuilt;
    Forecast fc; uint32_t fcAt, fcSlot; int8_t fcDay; const char *fcWhy; // fcAt : heure de reception ; fcDay : jour agrandi, -1 : les quatre ; fcWhy : ce que la page encore vide attend
    uint8_t warning; bool warnTest, gdDirty; uint32_t warnAt, sirenAt, gdTick; int sirens, calls; FcWatch ahead; View guardFrom, rest; // warning : 1 rafales, 2 orage, pas encore vus ; rest : derniere page a glisser affichee
    char dxPick[14]; uint32_t mapMin; // DX choisi sur la carte ; minute deja dessinee
    bool off, cfgDirty; uint32_t cfgTick, dimEnd, preview, nightAt; // dimEnd : niveau montre quelques secondes ; preview : nuit essayee pendant 2 minutes
    int alTab, rings, note; bool alDirty, trying; uint32_t alTick, alLast, snoozeAt, ringStart, nextNote;
    int32_t lastRssi; float lastSnr; float needle, target;
    uint8_t traffic[60]; int trafficPos;
    lv_obj_t *scr, *digits, *meter, *lSec, *lDate, *lZone, *lHead, *lName, *lGust, *lDawn, *info[8], *lBuf, *banner, *kb, *tab, *beacon[5], *lUtc, *strip, *lTemp, *lHour, *lMin, *lLevel, *shade, *mover, *dxRow[10][2], *lStorm, *wifiIcon, *lPlace[8], *lKp, *lFlare, *lDig[4], *ticks, *lLeft, *lEnd, *lNow, *preset[10], *tmKey[4], *chart, *globe, *lWarn, *lGrey;
    // Derniere position de l'appareil relie, gardee ici : Meshtastic la range avec les stations, et les perd ensemble si le courant manque pendant l'ecriture
    struct Spot { uint32_t magic, num; int32_t lat, lon; } home;
    uint32_t lostAt, placeTold; bool noPlace; lv_obj_t *lNoPlace; // lostAt : absence constatee ; placeTold : position remise a l'instant ; noPlace : a regler par l'operateur
    void placeLoop(uint32_t ms);
    int wifiLevel; char place[7]; // locator en cours de reglage
    Gps gps; uint32_t gpsTick, gpsAsk, gpsNew, gpsSent; char gpsSeen[7]; uint8_t gpsState; // carre releve depuis gpsNew
    Dx shown[5]; uint8_t shownN; // DX affiches
    char clockText[8], bellText[8], timerText[8];

    Node *find(uint32_t n);
    const char *nameOf(uint32_t n, char *out, size_t len);
    const char *chanName(uint8_t c);
    lv_color_t lum(void);
    int unread(void);
    bool opt(int m, int l, int v) const { return cfg.o[m][l] == v; }
    bool isNight(void) { return isNight(host->now()); }
    bool isNight(uint32_t t);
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
    void bStations(void); void bRadio(void); void bHelp(void); void radioFresh(void); void radioTexts(void); void stormText(char *s, uint32_t &col); void bSettings(int m); void tabs(int m); void bWeather(void); void bAlarm(void); void bRing(void); void bPlace(void); void bApp(void); void bTimer(void); void card(lv_obj_t *p, int y, int i); void placeTexts(void); void transmit(double la, double lo); void gpsLoop(uint32_t ms); bool gpsLive(void) { return gpsTick && lv_tick_get() - gpsTick < 10000; }
    lv_color_t tone(const Msg &m);
    Node *gateway(void); int source(double &la, double &lo); // 0 rien, 1 attente, 2 position connue
    bool timerOn(void) const { return tim.state && !tmWait; }
    bool timerRuns(void) const { return !tmWait && (tim.state == T_RUN || tim.state == T_PAUSE); }
    int timerLook(void) const;
    void timerGo(uint32_t secs); void timerState(int s); void timerAdd(int s); bool timerCan(int s) const; void timerTexts(void); void timerSec(uint32_t n); void timerRow(lv_obj_t *p, int x, int y, int w, lv_color_t c); void swipe(void); void dots(lv_obj_t *p, int y);
    // FacePages.cpp : meteo des antennes, alerte, carte du jour et de la nuit
    int tour(View *v) const;
    int dxFive(void) const { return dxCount < 5 ? dxCount : 5; }
    int fcSlotOf(uint32_t t) const { return fc.n && t >= fc.t0 ? (int)((t - fc.t0) / 3600) : -1; }
    uint32_t fcTime(int i) const { return fc.t0 + i * 3600; }
    bool gustNext(int &top) const; bool dawnNext(int &temp) const; void bRoll(void); void rollLoop(uint32_t ms); void say(const char *s);
    static bool sheet(View v) { return v == Home || v == Timer || page(v); } // pages a glisser
    bool typing(void) const { return view == Write || view == Device || view == Search; } // une saisie n'est jamais interrompue
    static bool page(View v) { return v == Forecasts || v == World || v == Iss || v == Contests || v == Tides || v == Voices; }
    bool stays(void) const { return (gd.stay && page(view)) || (rollOn && sheet(view)); }
    View day(void) const { return rest == Timer && tim.state == T_DONE ? Home : rollOn || (gd.stay && page(rest)) ? rest : Home; } // page a retrouver apres la nuit, un message ou une sonnerie
    const char *fcWait(void); void bForecast(void); void bWorld(void); void bGuard(void); void bWarn(void);
    void when(uint32_t t, char *o, bool shortly = false); bool warnLine(char *o, size_t n, bool shortly); uint32_t windTone(int g) const;
    int strong(void) const { return gd.gust ? gd.gust : 80; } // vent fort : le seuil choisi, sinon 80 km/h
    uint32_t due(uint32_t t);
    uint8_t omen, omenDrawn; bool omenTest; int omenSeen; uint32_t omenAt, omenLast; char omenBig[8], omenLine[64]; View omenFrom; lv_obj_t *omenSky; // omen : 0 l'heure, 1 le vent, 2 l'orage ; omenDrawn : ce que la page montre ; omenLast : fin de la derniere alerte
    int omenSlot(int k) const; void omenGo(int k); void omenLoop(uint32_t ms); void omenDraw(void); void omenAct(int c); void omenName(char *o) const; void bOmens(void); static void drawOmen(lv_event_t *e);
    void watch(void); void guardLoop(uint32_t ms); void guardAct(int c); void guardSave(void); void warn(uint8_t what, bool test); void warnText(char *a, char *b, size_t n, bool full = false); void seen(void); void guardName(char *o);
    void worldTexts(void); int dxNow(void); void spot(int la, int lo, int &x, int &y) const; double sunUp(uint32_t t, double la, double lo);
    bool globeReady(uint32_t n); bool mapBase(lv_layer_t *l, const lv_area_t &a, uint32_t n); void mapHome(lv_layer_t *l, const lv_area_t &a); void mapEdge(lv_layer_t *l, const lv_area_t &a);
    void corner(const char *icon, const char *s, bool on, View v); lv_obj_t *panel(int y, int h);
    // FaceMore.cpp : passages de l'ISS et concours
    Orbit orb; PassFinder seek; Pass pass[PassFinder::MAX]; int passes; bool seeking; uint32_t seekAt; double seekLa, seekLo; // seek : recherche en cours ; seekAt : heure ou elle a commence
    Look live; bool liveOk; uint32_t issTick, issPick, issAuto, issMin; uint8_t issTries; bool issUp, issRun, issFill; View issFrom; // live : la station en ce moment ; issPick : lever du passage choisi ; issUp : montrer le ciel, sinon la carte ; issRun : passage en cours ; issFill : premiere recherche, passages montres a mesure ; issAuto : page ouverte par l'alerte, coucher de ce passage ; issFrom : page d'ou on a ouvert les reglages
    struct { uint32_t min; int16_t la, lo; } trail[128]; // trace au sol, minute par minute
    struct { int16_t x, y; bool eye; } arc[17]; uint32_t arcOf; // passage dessine dans le ciel
    enum { MAXCT = 40 }; struct { uint8_t i; uint32_t a, b; } ct[MAXCT]; int cts; uint32_t ctMin; int16_t ctPick; // concours en cours puis a venir
    lv_obj_t *issMap, *issSky, *lIss[20], *lCt[7];
    bool issWanted(void) const { return gd.pages & 8 || ex.warn || view == Iss; }
    bool issHold(void); int passNow(uint32_t n) const; bool passFits(const Pass &p) const; const char *issWait(void);
    void issLoop(void); void issSecond(uint32_t ms, uint32_t n); void issNow(uint32_t n); void issName(char *o); void issTexts(bool all); void issArc(const Pass *p); void bIss(void); void bIssSet(void);
    void ctList(uint32_t n); void ctTexts(bool all); void ctName(char *o); void bContests(void); void bContestSet(void);
    // FaceTide.cpp : marees
    enum { TDAYS = 15, MAXTD = 72 };
    struct Coast { uint32_t magic; uint8_t n, pick; int16_t la, lo, pla, plo; struct { int16_t la, lo; char name[30]; } at[8]; } co; // pick : 0 position de l'appareil, 1 a 8 un lieu garde, 9 position du telephone ; la, lo : derniere position connue de l'appareil, pla, plo : du telephone, en 180es de degre
    TdSet tdSet, tdRef; Tide tide[MAXTD]; uint8_t tideCo[MAXTD]; int tides, tdPort, tdDay, waveOf; float tdAway, tdSmall; uint32_t tdFrom[TDAYS + 1], tdMin; int16_t tdLa, tdLo, wave[145], waveLo, waveHi; // tdSet : ondes du port, tdRef : celles de Brest pour le coefficient ; tdFrom : minuits du port ; wave : hauteurs du jour montre, en mm ; tdSmall : plus grande difference entre deux marees
    Town town[6]; int townN; uint8_t townMode; uint32_t askAt; uint16_t found[10]; int founds; char ask[31], hereWhy[70];
    lv_obj_t *lTd[5];
    void coastLoad(void); void coastSave(void); void coastOwn(void); bool coastAt(int k, int16_t &la, int16_t &lo) const; void coastAdd(const char *name, int16_t la, int16_t lo); static void coastText(int port, float km, char *o, size_t n);
    void tideFind(void); void tideTexts(bool all); void tideAct(int c); void bTides(void); void bShores(void); void bSearch(void);
    void searchKey(const char *s); void searchGo(void); void searchPick(int i); void searchTexts(void);
    static void drawTide(lv_event_t *e);
    // FaceVoice.cpp : stations entendues
    enum { MAXVO = 500 };
    Heard vo[MAXVO]; int voN, voWord; uint8_t voState[2]; uint32_t voSeen, voAt; // voSeen : page vue pour la derniere fois ; voAt : derniere lecture en C4FM, UTC
    lv_obj_t *lVo[3], *voList;
    bool blOn, blSent; char blPin[7]; lv_obj_t *lBlue[3]; // Bluetooth de l'ecran : etat voulu, code tape ; chiffres, explication, touche Enregistrer
    void blueStart(void); int blueCheck(void) const; void blueTexts(void); void blueAct(int c); void bBlue(void);
    void voiceLoop(uint32_t ms); void voiceTexts(int above = 0); void voiceAct(int c); void bVoices(void); void bVoiceSet(void);
    static void drawVoice(lv_event_t *e);
    void moreAct(int c); void moreSave(void); void chips(int y, const char *label, const char *const *t, int code, uint32_t on);
    static void drawIssMap(lv_event_t *e); static void drawIssSky(lv_event_t *e);
    static void drawChart(lv_event_t *e); static void drawGlobe(lv_event_t *e); static void onGlobe(lv_event_t *e); static void drawWarn(lv_event_t *e);
    void ring(bool timer); void ringEnd(bool again, uint32_t more = 0); void ringLoop(uint32_t ms); void bell(char *out);
    lv_obj_t *box(lv_obj_t *p, int x, int y, int w, int h, uint32_t col, int r);
    lv_obj_t *text(lv_obj_t *p, int x, int y, int w, const lv_font_t *f, lv_color_t c, const char *s, lv_text_align_t a = LV_TEXT_ALIGN_LEFT);
    lv_obj_t *key(lv_obj_t *p, int x, int y, int w, int h, const char *s, int code, const lv_font_t *f, bool on = false);
    lv_obj_t *title(const char *t, int back = Home); // back : page, ou code d'action
    void lit(lv_obj_t *k, bool on);
    static void onClick(lv_event_t *e);
    static void onHold(lv_event_t *e);
    static void onStep(lv_event_t *e);
    static void onLevel(lv_event_t *e);
    static void onPlace(lv_event_t *e);
    static void onTimer(lv_event_t *e);
    static void drawTicks(lv_event_t *e);
    static void drawWifi(lv_event_t *e);
    static void onKey(lv_event_t *e);
    // FaceWrite.cpp : page Ecrire. sug : mots proposes ; sugAt : debut du mot tape ; sugGap : une espace vient d'etre ajoutee apres un mot propose ; altText : lettre et ses accents
    lv_obj_t *lSug[4], *lPhrases, *lMic, *altBox, *sureBox; char sug[4][40]; int sugN; size_t sugAt; bool sugGap; const char *altText;
    void erase(void); void put(const char *s); void written(void); void suggest(void); void useWord(int i); void accents(const char *s, int i); void writeAct(int c); static void kbDraw(lv_event_t *e);
    static void drawDigits(lv_event_t *e);
    static void drawMeter(lv_event_t *e);
    static void drawWeather(lv_event_t *e);
};
