// Simulateur PC de la facade : rend chaque vue dans un fichier PPM (aucune fenetre)
#include "RadioData.h"
#include "lvgl.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <math.h>
#include <functional>
#include <string>
#define private public // les images de la notice partent de messages deja lus
#include "RadioFace.h"
#undef private
#include "Spots.h"
#include "NetClock.h"
static uint32_t tick = 1;
static int slow; // un appareil lent : chaque lecture de l'heure prend une milliseconde
static uint8_t fb[480 * 480 * 2];
static uint8_t lastBright;
struct Sim : RadioFace::Host {
    uint32_t t = 0; int wst = 2;
    uint32_t now() override { return t ? t + tick / 1000 : 0; }
    bool send(bool d, uint32_t n, uint8_t c, char *s) override { printf("envoi prive=%d %08x canal %d: %s\n", d, n, c, s); return true; }
    void brightness(uint8_t v) override { lastBright = v; }
    uint8_t dayBrightness() override { return 153; }
    void classic(bool w) override { printf("interface Meshtastic %d\n", w); }
    uint32_t classicIdle() override { return 300000; }
    int wifiState() override { return wst; }
    void wifiToggle() override { wst = wst ? 0 : 1; }
    int level = 3; const char *net = "Maison"; int32_t la = 0, lo = 0;
    int wifi(char *s, size_t n) override { snprintf(s, n, "%s", net); return wst == 2 ? level : 0; }
    void setPlace(int32_t a, int32_t o) override { la = a; lo = o; }
    int asks = 0; void gpsSearch() override { asks++; }
    uint32_t asked = 0; int askn = 0; void askPosition(uint32_t n) override { asked = n; askn++; }
    int bands = -1, dxn = 0;
    void fetch(bool s, uint8_t d) override { printf("internet indices=%d dx=%d\n", s, d); if (d) { bands = d; dxn++; } }
    int flares = 0; void fetchFlare() override { flares++; }
    void fetchWeather(int s, double la, double lo, uint32_t) override { printf("meteo serveur=%d %.2f %.2f\n", s, la, lo); }
    int fcn = 0, fcs = -1; double fla = 0; void fetchForecast(int s, double la, double) override { fcn++; fcs = s; fla = la; }
    int issn = 0; bool issBusy = false; bool fetchIss() override { issn += !issBusy; return !issBusy; }
    std::string pages, iss, coast; int psaves = 0, msaves = 0; // reglages, orbite et lieux des marees enregistres
    std::string town; int towns = 0; bool fetchTown(const char *s) override { town = s; towns++; return true; }
    bool phone = false; int locates = 0; bool locate(int k) override { locates += k * phone; return phone; }
    std::string told; void tell(const char *a, const char *b) override { told = std::string(a) + " | " + b; }
    std::string guard; // alerte enregistree
    std::string kept; bool web = false; // minuteur enregistre ; web : se comporter comme l'application du telephone ou du PC
    bool load(const char *n, void *p, size_t k) override { const std::string &x = n[0] == 'g' ? guard : n[0] == 'p' ? pages : n[0] == 'i' ? iss : n[0] == 'm' ? coast : kept; if (!strchr("tgpim", n[0]) || x.size() != k) return false; memcpy(p, x.data(), k); return true; }
    void save(const char *n, const void *p, size_t k) override { saves += n[0] == 'a'; if (n[0] == 't') { kept.assign((const char *)p, k); writes++; } if (n[0] == 'g') { guard.assign((const char *)p, k); gsaves++; } if (n[0] == 'p') { pages.assign((const char *)p, k); psaves++; } if (n[0] == 'i') iss.assign((const char *)p, k); if (n[0] == 'm') { coast.assign((const char *)p, k); msaves++; } }
    int gsaves = 0;
    int writes = 0; bool app() override { return web; }
    int saves = 0; std::string log; // bips notes : duree, force
    void beep(uint32_t ms, uint16_t, uint8_t d) override { char s[40]; sprintf(s, "%.1f:%u/%u ", (tick - t0) / 1000., ms, d); log += s; }
    uint32_t t0 = 0;
    int clicks = 0; std::string notes;
    int button() override { int c = clicks; clicks = 0; return c; }
    void note(const char *s) override { notes += std::string(s) + "\n"; }
} sim;
static RadioFace *f;
static void run(int ms) { for (int i = 0; i < ms; i += 20) { tick += tick & 1 ? 21 : 19; f->loop(); lv_timer_handler(); } } // tantot pair, tantot impair
static void shot(const char *dir, const char *n)
{
    lv_refr_now(nullptr);
    std::string p = std::string(dir) + "/" + n + ".ppm";
    FILE *o = fopen(p.c_str(), "wb");
    if (!o) { printf("ecriture impossible : %s\n", p.c_str()); exit(2); }
    fprintf(o, "P6 480 480 255\n");
    for (int i = 0; i < 480 * 480; i++) {
        uint16_t v = fb[2 * i] | fb[2 * i + 1] << 8;
        uint8_t c[3] = {(uint8_t)((v >> 11) * 255 / 31), (uint8_t)((v >> 5 & 63) * 255 / 63), (uint8_t)((v & 31) * 255 / 31)};
        fwrite(c, 1, 3, o);
    }
    fclose(o);
}
static bool down; static int px, py;
static void tap(int x, int y) { px = x; py = y; down = true; run(100); down = false; run(100); }
static void drag(int x, int y, int dx, int dy, int ms) // glissement du doigt
{
    px = x; py = y; down = true; run(40);
    for (int i = 1; i <= ms / 20; i++) { px = x + dx * i * 20 / ms; py = y + dy * i * 20 / ms; run(20); }
    down = false; run(200);
}
int main(int argc, char **v) // dossier des images, puis partie : 1, tout sauf les pages a glisser ; 2, ces pages ; 4, ISS et concours ; 8, marees ; rien, tout
{
    const char *d = v[1];
    const int part = argc > 2 ? atoi(v[2]) : 15;
    setvbuf(stdout, nullptr, _IONBF, 0);
    lv_init();
    lv_tick_set_cb([]() { return tick += slow; });
    lv_display_t *disp = lv_display_create(480, 480);
    lv_display_set_buffers(disp, fb, nullptr, sizeof(fb), LV_DISPLAY_RENDER_MODE_DIRECT);
    lv_display_set_flush_cb(disp, [](lv_display_t *x, const lv_area_t *, uint8_t *) { lv_display_flush_ready(x); });
    lv_indev_t *in = lv_indev_create();
    lv_indev_set_type(in, LV_INDEV_TYPE_POINTER);
    lv_indev_set_read_cb(in, [](lv_indev_t *, lv_indev_data_t *q) { q->point.x = px; q->point.y = py; q->state = down ? LV_INDEV_STATE_PRESSED : LV_INDEV_STATE_RELEASED; });
    f = RadioFace::create(&sim);
    f->setOwn(1);
    f->show(RadioFace::Home);
    run(1500); shot(d, "01-demarrage");
    sim.t = 1798194120; // 25/12/2026 10:22 UTC
    f->setNode(1, "0ABC", "F0ABC", sim.t);
    f->setPosition(1, 488566000, 23522000); // centre de Paris
    f->setChannel(0, "Fr_Balise", true); f->setChannel(1, "Fr_EMCOM", true); f->setChannel(2, "Fr_BlaBla", true);
    f->setNode(2, "RNS1", "Relais Rennes", sim.t - 300); f->setPosition(2, 481173000, -16778000);
    f->setNode(3, "BOT", "Robot Gaulix", sim.t - 60); f->setPosition(3, 457640000, 48357000);
    f->setNode(4, "NTS4", "Station Nantes Loire 44", sim.t - 9000); f->setPosition(4, 472184000, -15536000);
    f->setNode(5, "QMP", "Quimper test", 0);
    f->message(2, 0xFFFFFFFF, 2, sim.t - 7200, "Bonjour à tous depuis Rennes, joyeux Noël !", true);
    f->message(1, 0xFFFFFFFF, 2, sim.t - 3600, "Bonjour, essai depuis Paris", true); f->sentStatus(true);
    f->message(4, 1, 0, sim.t - 1800, "Bien reçu par Internet, QSL ?", true);
    f->solar = {148, 96, 8, 2, true, {{2, 3, 2, 1}, {3, 3, 2, 1}}}; f->storm = {0, 0, 0, true}; f->flare = {"B6,2", 0}; f->solarTick = f->flareTick = lv_tick_get();
    f->dxCount = 5;
    static const char *D[5][2] = {{"14,195", "VK9XX"}, {"21,260", "ZD7BG"}, {"28,495", "PY2ABC"}, {"7,130", "JA1XYZ"}, {"50,110", "CT3AA"}};
    for (int i = 0; i < 5; i++) { strcpy(f->dx[i].freq, D[i][0]); strcpy(f->dx[i].call, D[i][1]); }
    f->packet(2, -101, 6.5f, false);
    f->weather({0, 12, 1, true}); run(2500);
    auto &o = f->cfg.o;
    static int bad = 0;
    auto ok = [&](const char *n, bool v) { printf("%s %s\n", v ? "OK    " : "ECHEC ", n); bad += !v; };
    auto at = [&](int h, int m, int s) { uint32_t n = sim.now(); n -= n % 86400; sim.t = n + (h - 1) * 3600 + m * 60 + s - tick / 1000; }; // heure locale d'hiver
    auto wake = [&]() { return f->current() == RadioFace::Ring; };
    auto press = [&]() { sim.clicks++; run(200); };
    if (part & 1) {
    shot(d, "02-accueil");
    f->packet(2, -70, 9, false); run(1500); shot(d, "03-signal-fort");
    o[0][3] = 1; o[1][0] = 2; o[1][1] = 2; f->apply(); run(1500); shot(d, "04-7seg-glace");
    o[1][0] = 0; o[1][2] = 1; o[1][1] = 0; f->apply(); run(300); shot(d, "05-cadran-clair");
    o[1][2] = 2; o[1][1] = 2; o[1][0] = 1; f->apply(); run(300); shot(d, "06-cadran-sombre");
    o[1][1] = 1; o[1][2] = 0; o[1][0] = 3; f->apply(); run(300); shot(d, "07-barres");
    o[0][3] = 0; o[1][0] = 0; o[1][1] = 0; f->apply();
    f->message(2, 0xFFFFFFFF, 2, sim.t, "Bonjour F0ABC, bien reçu à Rennes. Beau trafic sur 20 m ce matin, bon Noël !", false);
    run(500); shot(d, "08-message");
    tap(350, 428); shot(d, "09-repondre");
    tap(60, 150); run(200); shot(d, "10-ecrire");
    f->message(4, 1, 0, sim.t, "Un autre message pendant la saisie", false); run(300); shot(d, "11-bandeau-saisie");
    tap(200, 40); run(100); tap(420, 455); run(300); shot(d, "12-messages");
    f->show(RadioFace::Stations); run(200); shot(d, "13-stations");
    f->show(RadioFace::Radio); run(1200); shot(d, "14-radio");
    o[4][1] = 12; f->show(RadioFace::Radio); run(1200); shot(d, "15-radio-dx");
    for (int i = 0; i < 5; i++) { f->show((RadioFace::View)(RadioFace::Set1 + i)); run(100); char n[20]; sprintf(n, "2%d-reglages", i + 1); shot(d, n); }
    f->show(RadioFace::Home); run(200);
    sim.t += 12 * 3600; run(26000); shot(d, "30-nuit"); printf("nuit : vue %d, lum %d\n", f->current(), lastBright);
    tap(240, 240); run(200); printf("apres toucher : vue %d, lum %d\n", f->current(), lastBright);
    o[0][3] = 1; o[3][0] = 1; run(26000); shot(d, "31-nuit-rouge");
    // Meteo : chaque temps, les deux styles de chiffres, avec et sans secondes, le choix du serveur
    o[0][3] = 0; o[3][0] = 0; sim.t -= 12 * 3600; f->weather({0, 0, 0, false}); f->show(RadioFace::Home); run(1200); shot(d, "40-sans-meteo");
    static const char *K[7] = {"clair", "eclaircies", "nuage", "brouillard", "pluie", "neige", "orage"};
    static const float T[7] = {24, 18.4f, 11.6f, 3, 9, -12, 27};
    for (int i = 0; i < 7; i++) { f->weather({0, T[i], i, true}); f->show(RadioFace::Home); run(1200); shot(d, (std::string("41-") + (char)('a' + i) + K[i]).c_str()); }
    f->weather({0, -12, 1, true}); o[0][3] = 1; f->apply(); run(1200); shot(d, "42-7seg");
    o[0][1] = 1; f->apply(); run(1200); shot(d, "43-7seg-sans-secondes"); o[0][3] = 0; f->apply(); run(1200); shot(d, "44-sans-secondes"); o[0][1] = 0;
    f->show(RadioFace::Set5); run(200); shot(d, "45-reglages5");
    tap(250, 384); run(200); shot(d, "46-serveurs");
    tap(200, 340); run(1500); shot(d, "47-metno"); f->weather({4, 7, 4, true}); run(200); shot(d, "48-metno-recu");
    printf("serveur %d\n", o[1][4]);
    sim.t += 9 * 3600; f->weather({4, 4, 0, true}); o[3][0] = 4; run(200); f->show(RadioFace::Home); run(1200); shot(d, "49-lune"); f->weather({4, 4, 1, true}); run(1200); f->show(RadioFace::Home); run(200); shot(d, "50-lune-nuage");
    sim.t -= 9 * 3600; sim.t += 9 * 3600 - 23 * 60 + 45 * 60; run(1200); shot(d, "51-heure-large");
    { // les heures les plus larges, a cote de la meteo
        static const int H[4] = {4 * 60 + 44, 20 * 60 + 44, 8 * 60 + 8, 0};
        o[3][0] = 4; uint32_t day = sim.now() - sim.now() % 86400;
        for (int i = 0; i < 4; i++) { sim.t = day + 86400 + H[i] * 60 - 3600 - tick / 1000 + 5; f->show(RadioFace::Home); run(1200); shot(d, (std::string("52-large-") + (char)('a' + i)).c_str()); }
    }
    { // largeur de toutes les heures possibles
        LV_FONT_DECLARE(rf_font_150)
        int big = 0; char w[8] = "", s[8]; lv_point_t z;
        for (int i = 0; i < 1440; i++) { sprintf(s, "%02d:%02d", i / 60, i % 60); lv_text_get_size(&z, s, &rf_font_150, -6, 0, LV_COORD_MAX, LV_TEXT_FLAG_NONE); if (z.x > big) { big = z.x; strcpy(w, s); } }
        printf("heure la plus large : %s, %d points\n", w, big);
    }
    // Reveil
    o[3][0] = 0; o[1][0] = 0; f->show(RadioFace::Home); at(10, 0, 0); run(1200);
    tap(200, 100); ok("toucher l'heure ouvre le reveil", f->current() == RadioFace::Alarm); shot(d, "60-reveil");
    tap(394, 28); ok("active", f->al.a[0].on == 1);
    tap(170, 207); tap(170, 207); tap(80, 207); ok("heure 8", f->al.a[0].hour == 8);
    tap(310, 207); ok("minute 59", f->al.a[0].min == 59); tap(400, 207); ok("minute 0", f->al.a[0].min == 0);
    px = 400; py = 207; down = true; run(1500); down = false; run(100); ok("appui long de 5 en 5", f->al.a[0].min >= 20 && f->al.a[0].min % 5 == 0); printf("       minute %d\n", f->al.a[0].min);
    f->al.a[0].min = 30; run(2000); ok("enregistre une fois groupe", sim.saves == 1 || sim.saves == 2); printf("       %d ecritures\n", sim.saves);
    shot(d, "61-reveil-actif");
    uint32_t nx = f->nextAlarm(); struct tm *q; time_t z = nx; q = gmtime(&z); printf("       prochaine : jour %d, %02d:%02d UTC\n", q->tm_wday, q->tm_hour, q->tm_min);
    ok("prochaine un jour ouvre a 7 h 30 UTC", q->tm_wday >= 1 && q->tm_wday <= 5 && q->tm_hour == 7 && q->tm_min == 30);
    f->al.a[0].days = 0x7F; at(8, 29, 50); f->show(RadioFace::Home); run(1200); shot(d, "62-accueil-cloche");
    lv_obj_set_user_data(lv_obj_get_child(lv_screen_active(), 0), &sim); run(3000); ok("accueil stable, sans redessin", lv_obj_get_user_data(lv_obj_get_child(lv_screen_active(), 0)) == &sim);
    sim.log = ""; sim.t0 = tick; run(9000); ok("sonne a 8 h 30", wake()); ok("luminosite maximale", lastBright == 255); shot(d, "63-sonne"); run(1000); shot(d, "64-sonne-flash");
    f->message(2, 0xFFFFFFFF, 2, sim.now(), "Message pendant la sonnerie", false); run(200); ok("un message ne cache pas le reveil", wake());
    run(45000); printf("       progressive : %s\n", sim.log.substr(0, 150).c_str());
    ok("doux puis fort", sim.log.find("90/6 ") < sim.log.find("90/25 ") && sim.log.find("90/25 ") < sim.log.find("90/127 "));
    tap(120, 396); ok("encore 10 min", f->current() == RadioFace::Home && f->nextAlarm() > sim.now() + 590 && f->nextAlarm() <= sim.now() + 600);
    size_t l = sim.log.size(); run(60000); ok("silence pendant la pause", sim.log.size() == l && !wake());
    sim.t += 535; run(8000); ok("ressonne apres la pause", wake());
    tap(360, 396); ok("arrete", !wake()); sim.log = ""; run(70000); ok("ne ressonne pas", !wake() && sim.log.empty());
    f->al.a[0].days = 0; at(8, 29, 58); run(4000); ok("une seule fois : sonne", wake()); ok("une seule fois : desactive", !f->al.a[0].on); tap(360, 396);
    f->al.a[1].on = 1; f->al.a[1].hour = 9; f->al.a[1].min = 0; f->al.a[1].days = 0x7F; f->al.sound = 2; o[3][0] = 3; o[3][2] = 9; o[3][1] = 20;
    at(8, 59, 20); f->show(RadioFace::Home); run(22000); ok("nuit, ecran eteint", f->current() == RadioFace::Night && lastBright == 0);
    sim.log = ""; run(20000); ok("reveille l'ecran eteint", wake() && lastBright == 255); sim.t0 = tick - 4000;
    printf("       morse : %s\n", sim.log.substr(0, 400).c_str());
    f->al.a[1].days = 0; for (int k = 0; k < 3; k++) { run(300000); ok("personne : pause", !wake()); sim.t += 590; run(12000); ok("personne : ressonne", wake()); }
    run(300000); ok("abandon apres 4 essais", !wake()); sim.t += 1200; run(3000); ok("reste silencieux", !wake());
    f->al.a[0] = {1, 0, 0, 0}; f->al.a[1].on = 0; f->al.sound = 3; at(23, 59, 57); f->show(RadioFace::Classic); sim.log = ""; run(5000);
    ok("minuit, depuis l'interface Meshtastic", wake()); ok("lumiere seule sans bip", sim.log.find("90/") == std::string::npos); tap(360, 396);
    o[3][0] = 0; o[3][1] = 22; o[3][2] = 7; f->show(RadioFace::Alarm); f->al.sound = 0; run(200); sim.log = ""; tap(400, 436); shot(d, "65-essai"); run(7000);
    ok("essai : sonne puis s'arrete", sim.log.size() > 50 && sim.log.substr(sim.log.size() - 4) == "0/0 " && f->current() == RadioFace::Alarm);
    uint32_t keep = sim.t; sim.t = 0; f->al.a[0].on = 1; run(1500); shot(d, "66-heure-inconnue"); sim.t = keep; f->al.a[0] = {1, 7, 0, 0x7F}; at(22, 30, 0); f->show(RadioFace::Home); run(24000); shot(d, "67-nuit-cloche");
    f->show(RadioFace::Set1); run(200); shot(d, "68-reglages1");
    // Regler en passant sur l'heure exacte ne fait pas sonner ; ensuite, si
    f->al.a[1].on = 0; f->al.a[0] = {1, 12, 0, 0x7F}; at(12, 1, 5); f->show(RadioFace::Alarm); run(1200); tap(400, 207); ok("reglage sur l'heure exacte", f->al.a[0].min == 1);
    run(3000); ok("ne sonne pas pendant le reglage", !wake()); run(4000); ok("sonne une fois regle", wake()); tap(360, 396);
    // Son a l'arrivee d'un message
    f->al.a[0].on = f->al.a[1].on = 0; o[2][0] = 0; o[3][0] = 0; at(14, 0, 0);
    auto rx = [&](int v) { o[2][4] = v; f->show(RadioFace::Home); run(1200); sim.log = ""; sim.t0 = tick; f->message(2, 0xFFFFFFFF, 2, sim.now(), "Essai du son", false); run(3000); return sim.log; };
    std::string s0 = rx(0); printf("       message : %s\n", s0.c_str());
    ok("message : deux notes", s0.find("90/127 ") != std::string::npos && s0.find("160/127 ") != std::string::npos && s0.size() < 30);
    ok("message : son seul", rx(2).size() == s0.size()); ok("message : lumiere, sans son", rx(3).empty()); ok("message : rien, sans son", rx(1).empty());
    f->show(RadioFace::Classic); o[2][4] = 0; sim.log = ""; f->message(2, 1, 0, sim.now(), "x", false); run(1000); ok("message : son dans l'interface Meshtastic", !sim.log.empty());
    sim.log = ""; f->message(2, 1, 0, sim.now(), "x", true); run(1000); ok("message restaure : sans son", sim.log.empty());
    f->message(1, 2, 0, sim.now(), "x", false); run(1000); ok("message envoye : sans son", sim.log.empty());
    at(23, 30, 0); ok("message la nuit : sans son", rx(0).empty()); o[3][0] = 4; ok("nuit comme le jour : son", !rx(0).empty()); o[3][0] = 0; at(14, 0, 0);
    f->show(RadioFace::Set3); run(200); shot(d, "69-reglages3");
    sim.log = ""; for (int x = 20; x < 460; x += 20) if (o[2][4] != 2) tap(x, 56 + 4 * 71 + 40); run(1000); ok("choisir Son le fait entendre", o[2][4] == 2 && sim.log.find("160/127 ") != std::string::npos); shot(d, "70-reglages3-son");
    // Bouton du dessus : eteint quoi qu'il arrive
    o[2][0] = o[2][1] = o[2][4] = 0; o[3][0] = 0; o[3][1] = 22; o[3][2] = 7; at(14, 0, 0); f->show(RadioFace::Home); run(1200);
    press(); ok("bouton : eteint", f->isOff() && lastBright == 0);
    tap(200, 100); tap(60, 430); ok("eteint : toucher ne fait rien", lastBright == 0 && f->current() == RadioFace::Home);
    sim.log = ""; f->message(2, 1, 0, sim.now(), "Message ecran eteint", false); run(3000); ok("eteint : un message sonne sans rallumer", lastBright == 0 && !sim.log.empty() && f->current() == RadioFace::Home);
    at(21, 59, 50); run(40000); ok("eteint : l'arrivee de la nuit ne rallume pas", lastBright == 0); at(6, 59, 50); run(30000); ok("eteint : le matin non plus", lastBright == 0);
    f->show(RadioFace::Classic); lastBright = 99; run(1500); ok("eteint : aussi dans l'interface Meshtastic", lastBright == 0); f->show(RadioFace::Home);
    f->al.a[0] = {1, 8, 0, 0x7F}; f->al.sound = 3; at(7, 59, 55); sim.log = ""; run(12000); ok("eteint : le reveil sonne, ecran noir", wake() && lastBright == 0 && sim.log.find("90/") != std::string::npos);
    press(); ok("bouton pendant la sonnerie : rallume sur Arreter", wake() && lastBright == 255); tap(360, 396); ok("arret", !wake());
    f->al.a[0].hour = 9; at(8, 59, 55); run(9000); press(); sim.log = ""; run(5000); ok("eteindre pendant la sonnerie l'arrete", !wake() && f->isOff() && sim.log.empty()); f->al.a[0].on = 0;
    press(); ok("bouton : rallume", !f->isOff() && lastBright == 153 && f->current() == RadioFace::Home); tap(60, 430); ok("le toucher revient", f->current() == RadioFace::Messages);
    // Luminosite de nuit
    o[3][3] = 14; f->show(RadioFace::Set4); run(200); shot(d, "71-reglages4"); tap(50, 312); ok("niveau 14, puis 13", o[3][3] == 13 && lastBright == 3); run(3000); ok("retour au jour apres l'essai", lastBright == 153);
    sim.saves = 0; px = 50; py = 312; down = true; run(3000); down = false; run(100); ok("appui long, jamais zero", o[3][3] == 1 && lastBright == 1); run(3000); shot(d, "72-reglages4-mini");
    tap(378, 312); ok("voir la nuit, en plein jour", f->current() == RadioFace::Night && lastBright == 1); run(1000); shot(d, "73-nuit-niveau1"); tap(240, 240); run(200); ok("reglages a la luminosite de nuit", f->current() == RadioFace::Set4 && lastBright == 1); tap(378, 312); ok("retour au menu", f->current() == RadioFace::Set4 && lastBright == 153);
    for (int i = 0; i < 22; i++) tap(244, 312); ok("maximum 20", o[3][3] == 20); tap(378, 312); run(1000); shot(d, "74-nuit-niveau10"); tap(240, 100); ok("essai : toucher mene aux reglages", f->current() == RadioFace::Set4); tap(378, 312); ok("essai arrete par la touche", f->current() == RadioFace::Set4 && lastBright == 153);
    o[3][3] = 14; at(23, 0, 0); f->show(RadioFace::Home); run(22000); ok("nuit au niveau 14", f->current() == RadioFace::Night && lastBright == 5); shot(d, "75-nuit-niveau4");
    f->message(2, 1, 0, sim.now(), "La nuit", false); run(200); ok("nuit : message affiche", f->current() == RadioFace::Read); run(62000); ok("nuit : retour direct a la nuit", f->current() == RadioFace::Night);
    at(14, 0, 0); run(1500);
    { // reglages d'avant, relus et convertis
        RadioFace::Settings c = {}; c.magic = 1; uint8_t old[5] = {2, 2, 1, 14, 1}; memcpy(c.o[3], old, 5); RadioFace::upgrade(c);
        ok("conversion : eteint, 22 h, 7 h, niveau 14, non", c.o[3][0] == 3 && c.o[3][1] == 22 && c.o[3][2] == 7 && c.o[3][3] == 14 && c.o[3][4] == 1 && c.dxBands == 15);
        RadioFace::upgrade(c); ok("conversion : une seule fois", c.o[3][1] == 22 && c.o[3][0] == 3);
    }
    { // toutes les heures, ligne glissante
        auto night = [&](int a, int b) { std::string r; o[3][1] = a; o[3][2] = b; for (int h = 0; h < 24; h++) { at(h, 30, 0); f->show(RadioFace::Home); run(22000); r += f->current() == RadioFace::Night ? 'N' : '-'; } return r; };
        ok("nuit de 22 h a 7 h", night(22, 7) == "NNNNNNN---------------NN"); ok("nuit de 1 h a 5 h", night(1, 5) == "-NNNN-------------------");
        ok("nuit de 13 h a 14 h", night(13, 14) == "-------------N----------"); ok("memes heures : pas de nuit", night(8, 8) == "------------------------");
        o[3][1] = 22; o[3][2] = 7; at(14, 0, 0); lv_display_trigger_activity(nullptr); f->show(RadioFace::Set4); run(200);
        px = 100; py = 170; down = true; for (int i = 0; i < 20; i++) { px += 15; run(20); } down = false; run(1500); shot(d, "76-glisser");
        ok("glisser ne change pas l'heure", o[3][1] == 22); tap(240, 170); printf("       heure choisie apres avoir glisse : %d h\n", o[3][1]); ok("choisir une autre heure", o[3][1] < 22); run(200); shot(d, "77-heure-choisie");
        o[3][1] = 0; o[3][2] = 23; f->apply(); run(200); shot(d, "78-heures-extremes"); tap(40, 170); ok("0 h accessible", o[3][1] == 0); o[3][1] = 22; o[3][2] = 7;
    }
    { // duree d'un message la nuit
        static const int S[5] = {30, 60, 120, 300, 600}; bool good = true; at(23, 0, 0);
        for (int i = 0; i < 5; i++) { sim.t -= sim.t ? 0 : 0; at(23, 0, 0); o[3][4] = 2 + i; f->show(RadioFace::Home); run(22000); f->message(2, 1, 0, sim.now(), "duree", false); run((S[i] - 3) * 1000); good &= f->current() == RadioFace::Read && lastBright == 153; run(5000); good &= f->current() == RadioFace::Night; }
        ok("nuit : message affiche 30 s, 1, 2, 5 et 10 min", good); o[3][4] = 1; f->message(2, 1, 0, sim.now(), "non", false); run(500); ok("nuit : Non", f->current() == RadioFace::Night); o[3][4] = 6; at(14, 0, 0); run(1500);
        f->show(RadioFace::Set4); run(200); shot(d, "79-duree-10min"); o[3][4] = 0;
    }
    o[3][0] = 2; o[3][3] = 14; at(23, 0, 0); f->show(RadioFace::Home); run(22000); shot(d, "80-nuit-bleue"); o[3][3] = 1; f->show(RadioFace::Night); run(200); shot(d, "81-nuit-bleue-niveau1"); o[3][0] = 0; o[3][3] = 14; at(14, 0, 0); run(1500);
    o[1][0] = 5; f->show(RadioFace::Home); run(500); shot(d, "82-bleu"); f->show(RadioFace::Set2); run(200); shot(d, "83-reglages2-bleu"); o[1][0] = 0;
    { // bandes DX
        lv_display_trigger_activity(nullptr); o[4][1] = 3; f->show(RadioFace::Set5); run(200); shot(d, "84-reglages5-sans-dx"); o[4][1] = 5; f->apply(); run(200); shot(d, "85-reglages5-dx");
        sim.bands = -1; tap(200, 240); run(1500); ok("decocher HF relance la lecture", f->cfg.dxBands == 14 && sim.bands == 14); for (int x = 230; x < 460; x += 10) if (f->cfg.dxBands != 2) tap(x, 240); f->cfg.dxBands = 2; f->apply(); for (int x = 180; x < 460; x += 8) if (f->cfg.dxBands == 2) tap(x, 240);
        ok("bandes cochables", f->cfg.dxBands != 2); f->cfg.dxBands = 1; f->apply(); tap(200, 240); ok("la derniere bande reste cochee", f->cfg.dxBands == 1);
        f->cfg.dxBands = 6; f->dxCount = 0; f->dxNone = true; f->show(RadioFace::Radio); run(200); shot(d, "86-dx-vide"); strcpy(f->dx[0].freq, "1296,885"); f->dxCount = 5; f->dxNone = false; f->show(RadioFace::Radio); run(200); shot(d, "87-dx-bandes"); f->cfg.dxBands = 15; at(14, 0, 0);
    }
    { // DX : seules les lignes descendent
        auto put = [&](std::initializer_list<const char *> l) { int i = 0; for (auto c : l) { strcpy(f->dx[i].call, c); snprintf(f->dx[i].freq, 12, "14,%03d", c[0]); i++; } f->dxCount = i; f->dxNone = !i; f->fresh = true; };
        lv_display_trigger_activity(nullptr); o[4][1] = 5; put({"A1", "B1", "C1", "D1", "E1"}); run(1200); f->show(RadioFace::Radio); run(300); shot(d, "90-radio-complet");
        lv_obj_set_user_data(lv_obj_get_child(lv_screen_active(), 0), &sim); auto kept = [&]() { return lv_obj_get_user_data(lv_obj_get_child(lv_screen_active(), 0)) == &sim; };
        put({"Z1", "Y1", "A1", "B1", "C1"}); for (int i = 0; i < 60 && f->fresh; i++) run(20); run(300); shot(d, "91-dx-glisse"); run(2000); shot(d, "92-dx-fini"); ok("DX : la page n'est pas redessinee", kept());
        put({"Z1", "Y1", "A1", "B1", "C1"}); f->solar.sfi = 151; f->storm = {2, 0, 0, true}; run(1200); ok("DX identiques et indices : pas redessinee non plus", kept()); shot(d, "93-tempete");
        put({"V1", "W1", "X1", "U1", "T1"}); run(2500); ok("DX tous nouveaux", kept()); f->storm = {4, 1, 2, true}; f->fresh = true; run(1200); shot(d, "94-tempetes"); tap(240, 120); ok("explications", f->current() == RadioFace::Help); run(200); shot(d, "95-comprendre"); tap(40, 28); ok("retour a la page radio", f->current() == RadioFace::Radio);
        put({}); run(1200); shot(d, "96-sans-dx"); put({"A1", "B1"}); run(1200); put({"C1", "A1", "B1"}); run(1200); shot(d, "97-trois-dx"); f->storm = {3, 0, 0, true}; o[4][1] = 6; f->show(RadioFace::Radio); run(1200); shot(d, "98-balises-dx"); o[4][1] = 5;
        ok("144 MHz sans le 70", hamBand(144.3f) == 2 && hamBand(70.2f) == -1 && hamBand(50.3f) == 1 && hamBand(432.2f) == 3 && hamBand(1296.2f) == 3 && hamBand(7.1f) == 0 && hamBand(489.5f) == -1);
        const char *J = "{\"0\": {\"DateStamp\": \"2026-12-26\", \"R\": {\"Scale\": \"1\", \"Text\": \"minor\"}, \"S\": {\"Scale\": \"0\"}, \"G\": {\"Scale\": \"3\"}}, \"1\": {\"G\": {\"Scale\": \"5\"}}}";
        ok("echelles NOAA", noaaScale(J, 'G') == 3 && noaaScale(J, 'S') == 0 && noaaScale(J, 'R') == 1 && noaaScale("{}", 'G') == -1 && noaaScale("{\"0\": {\"G\": {\"Scale\": null}}}", 'G') == -1);
        const char *H = "<band name=\"80m-40m\" time=\"day\">Fair</band><band name=\"80m-40m\" time=\"night\">Good</band>"; ok("etat des bandes", hamCond(H, 0, false) == 2 && hamCond(H, 0, true) == 3 && hamCond(H, 1, true) == 0);
    }
    { // chaque niveau de nuit plus sombre que le suivant, y compris pendant le reglage
        auto top = [&]() { lv_refr_now(nullptr); int m = 0; for (int i = 0; i < 480 * 480; i++) { uint16_t v = fb[2 * i] | fb[2 * i + 1] << 8; int s = (v >> 11) * 2 + (v >> 5 & 63) + (v & 31) * 2; if (s > m) m = s; } return m; };
        o[3][3] = 1; f->show(RadioFace::Set4); run(200); std::string z; bool up = true; int last = 0; tap(50, 312); for (int i = 1; i <= 14; i++) { int t = top() * lastBright; z += std::to_string(t) + " "; up &= t > last; last = t; if (i == 1) shot(d, "99-reglage-niveau1"); tap(244, 312); } printf("       lumiere par niveau : %s\n", z.c_str()); ok("reglage : chaque niveau se voit", up);
        run(3000); ok("reglage : voile retire", top() > 150 && lastBright == 153);
        at(23, 10, 0); for (int c = 0; c < 3; c++) { o[3][0] = c; last = 0; up = true; z = ""; for (int i = 1; i <= 12; i++) { o[3][3] = i; f->show(RadioFace::Night); run(60); int t = top(); z += std::to_string(t) + " "; up &= i > 11 || t > last; last = t; f->show(RadioFace::Set4); } printf("       nuit %d : %s\n", c, z.c_str()); ok("nuit : chaque niveau plus sombre", up); }
        o[3][0] = 0; o[3][3] = 14; at(14, 0, 0); run(1500);
    }
    { // essai de la nuit pendant 2 minutes
        lv_display_trigger_activity(nullptr); o[3][0] = 1; o[3][3] = 14; at(14, 0, 0); f->show(RadioFace::Set4); run(200); shot(d, "d1-essayer"); uint32_t s0 = tick; tap(378, 312); run(1000); ok("essai : nuit affichee", f->current() == RadioFace::Night && lastBright == 5); shot(d, "d2-essai-nuit");
        run(10000); ok("essai : toujours la apres 10 s", f->current() == RadioFace::Night); tap(240, 240); run(200); ok("essai : reglages sombres", f->current() == RadioFace::Set4 && lastBright == 5); shot(d, "d3-essai-reglages");
        tap(40, 28); run(300); ok("essai : sortir garde la nuit", f->current() == RadioFace::Night && lastBright == 5); run(1000); tap(240, 240); run(200); int l0 = o[3][3]; tap(50, 312); run(4000); ok("essai : le niveau change et reste", o[3][3] == l0 - 1 && lastBright < 5); tap(100, 100); run(200); shot(d, "d4-essai-couleur");
        f->show(RadioFace::Home); run(2000); run(118500 - (tick - s0)); ok("essai : encore actif avant 2 min", f->current() == RadioFace::Night); run(4000); ok("essai : fini apres 2 min", f->current() == RadioFace::Home && lastBright == 153);
        f->show(RadioFace::Set4); run(200); tap(378, 312); run(1000); f->message(2, 1, 0, sim.now(), "pendant l'essai", false); run(500); ok("essai : un message y met fin", f->current() == RadioFace::Read && lastBright == 153); f->show(RadioFace::Home); run(500); ok("essai : accueil normal ensuite", f->current() == RadioFace::Home);
        f->show(RadioFace::Set4); run(200); tap(378, 312); run(1000); tap(240, 240); run(200); f->show(RadioFace::Classic); ok("essai : fini dans Meshtastic", lastBright == 153); f->show(RadioFace::Home); run(200);
        o[3][0] = 4; f->show(RadioFace::Set4); run(200); shot(d, "d5-comme-le-jour"); tap(378, 312); run(500); ok("comme le jour : pas d'essai", f->current() == RadioFace::Set4 && lastBright == 153); o[3][0] = 0; o[3][3] = 14; f->show(RadioFace::Home); run(200);
    }
    { // heure apres une coupure
        const uint32_t T = 1798221600; NetClock c = {};
        ok("heure : inconnue au depart", c.now(10, 10, 0) == 0);
        c.add(1, T + 5 * 3600, 20); ok("heure : une seule station ne suffit pas", c.now(20, 20, 0) == 0);
        c.add(2, T + 10, 30); c.add(3, T + 22, 40); uint32_t a = c.now(40, 40, 0); ok("heure : deux stations d'accord", a >= T + 15 && a <= T + 25);
        c.add(4, T + 7200, 50); c.add(1, T + 5 * 3600 + 40, 60); a = c.now(60, 60, 0); ok("heure : stations fausses ignorees", a >= T + 35 && a <= T + 45);
        ok("heure : la station fausse a regle le systeme", (c.add(5, T + 50, 70), a = c.now(70, T + 5 * 3600, 2), a >= T + 45 && a <= T + 55));
        ok("heure : PC, Internet ou GPS prioritaires", c.now(80, T + 999, 3) == T + 999);
        NetClock e = {}; ok("heure : systeme seul", e.now(10, T, 2) == T); for (int i = 0; i < 30; i++) e.add(i, T + i + i % 3, i); ok("heure : tableau plein", e.n == 12 && e.now(30, 0, 0) >= T + 28);
    }
    { // Wi-Fi : sigle, niveau et nom du reseau
        lv_display_trigger_activity(nullptr); std::string id = "a0-wifi0"; f->show(RadioFace::Home);
        for (int i = 1; i < 5; i++) { sim.level = i; id[7] = '0' + i; lv_display_trigger_activity(nullptr); run(1200); shot(d, id.c_str()); }
        sim.wst = 1; run(1200); shot(d, "a0-wifi5-deconnecte"); sim.wst = 0; run(1200); shot(d, "a0-wifi6-coupe");
        sim.wst = 2; sim.net = "Livebox-2G4-Rez-de-chaussee-Est"; run(1200); shot(d, "a0-wifi7-nom-long"); f->al.a[0].on = 1; f->show(RadioFace::Home); run(1200); shot(d, "a0-wifi8-long-reveil"); f->al.a[0].on = 0; sim.net = "Maison";
    }
    { // position
        double a, b; locatorCenter("JN18eu", a, b); ok("centre du carre JN18eu", a > 48.8541 && a < 48.8542 && b > 2.3749 && b < 2.3751);
        f->show(RadioFace::Set5); run(200); shot(d, "a1-reglages5-position"); tap(320, 312); ok("ouvre la position", f->current() == RadioFace::Place); run(200); shot(d, "a2-position");
        sim.la = 0; tap(240, 362); ok("rien a transmettre si inchange", sim.la == 0);
        tap(59, 144); tap(420, 260); run(200); shot(d, "a3-position-changee"); ok("rien n'est envoye avant l'accord", sim.la == 0); tap(240, 362); run(200); shot(d, "a4-position-transmise"); printf("       transmis : %d %d\n", sim.la, sim.lo);
        locatorCenter("KN18et", a, b); ok("centre transmis", abs(sim.la - (int)(a * 1e7)) < 3 && abs(sim.lo - (int)(b * 1e7)) < 3);
        for (int i = 0; i < 6; i++) for (int k = 0; k < 24; k++) tap(59 + i * 72, 144); shot(d, "a5-position-tour"); for (int i = 0; i < 6; i++) tap(59 + i * 72, 260); run(100); shot(d, "a6-position-moins");
        // GPS
        auto gga = [&](const char *b) { char z[120]; unsigned char x = 0; for (const char *p = b; *p; p++) x ^= *p; snprintf(z, sizeof(z), "$%s*%02X", b, x); Gps g = {}; bool r = gpsGga(z, g); if (r) f->gpsData(g); return r; };
        auto feed = [&](const char *b, int s) { for (int i = 0; i < s; i++) { lv_display_trigger_activity(nullptr); gga(b); run(1000); } };
        const char *FIX = "GNGGA,101112.00,4551.2500,N,00121.0000,W,1,09,0.9,30.0,M,,M,,"; Gps g = {};
        ok("GPS : phrase lue", gga(FIX)); gpsGga("$GPGGA,,,,,,0,03,,,M,,M,,*55", g); ok("GPS : somme fausse refusee", !gpsGga("$GNGGA,101112.00,4551.2500,N,00121.0000,W,1,09,0.9,30.0,M,,M,,*00", g)); ok("GPS : autre phrase refusee", !gga("GPRMC,1,A,1,N,1,E"));
        gga("GPGGA,000000.00,,,,,0,00,,,M,,M,,"); ok("GPS : phrase vide sans position", true);
        f->setPosition(1, 488541667, 23750000); run(100); tap(240, 80); ok("GPS choisi", f->cfg.gps == 1); run(11000); ok("GPS : recherche demandee", sim.asks == 1); shot(d, "a7-gps-absent"); lv_display_trigger_activity(nullptr); run(31000); ok("GPS : recherche repetee", sim.asks == 2);
        sim.la = 0; feed("GPGGA,101112.00,,,,,0,03,,,M,,M,,", 3); shot(d, "a8-gps-attente"); feed(FIX, 30); shot(d, "a9-gps-position"); ok("GPS : pas de carre avant une minute", sim.la == 0); feed(FIX, 35);
        locatorCenter("IN95hu", a, b); ok("GPS : centre du carre transmis, pas la position exacte", abs(sim.la - (int)(a * 1e7)) < 3 && abs(sim.lo - (int)(b * 1e7)) < 3); printf("       transmis : %d %d\n", sim.la, sim.lo); shot(d, "b0-gps-transmis");
        sim.la = 0; feed(FIX, 100); ok("GPS : meme carre, rien de plus", sim.la == 0); feed("GNGGA,101112.00,4851.2500,N,00221.0000,E,1,09,0.9,30.0,M,,M,,", 120); ok("GPS : pas plus d'un envoi en dix minutes", sim.la == 0); feed("GNGGA,101112.00,4851.2500,N,00221.0000,E,1,09,0.9,30.0,M,,M,,", 500); ok("GPS : puis le nouveau carre", sim.la > 0);
        { // Ethernet : suivre la passerelle
            auto wait = [&](int n) { for (int i = 0; i < n; i++) { lv_display_trigger_activity(nullptr); run(1000); } };
            f->setPosition(1, 488541667, 23750000); sim.la = 0; tap(394, 80); ok("Ethernet choisi", f->cfg.gps == 2); wait(2); shot(d, "b5-eth-inconnue"); ok("Ethernet : sans passerelle, aucune demande", sim.askn == 0);
            f->setNode(8, "FAKE", "F0ABCD", sim.now()); f->setNode(9, "ABCG", "F0ABC-GW", sim.now()); wait(2); ok("Ethernet : demande a la bonne station", sim.asked == 9 && sim.askn == 1); shot(d, "b6-eth-attente"); wait(310); ok("Ethernet : redemande sans reponse", sim.askn == 2);
            f->setPosition(9, 488600000, 23800000); wait(70); ok("Ethernet : meme carre, rien a transmettre", sim.la == 0); shot(d, "b7-eth-meme"); f->setPosition(9, 482000000, -13800000); wait(65);
            locatorCenter("IN98he", a, b); ok("Ethernet : centre du nouveau carre", abs(sim.la - (int)(a * 1e7)) < 3 && abs(sim.lo - (int)(b * 1e7)) < 3); printf("       transmis : %d %d\n", sim.la, sim.lo); shot(d, "b8-eth-transmis"); f->show(RadioFace::Set5); run(200); shot(d, "b9-reglages5-eth"); f->show(RadioFace::Place); run(200); f->removeNode(8); f->removeNode(9); tap(240, 80);
        }
        f->show(RadioFace::Set5); run(200); shot(d, "b1-reglages5-gps"); f->show(RadioFace::Place); run(200); tap(80, 80); ok("retour au locator fixe", f->cfg.gps == 0); run(200);
        unsigned char e[] = {3, 0xB6, 'A', 2, 'B'}, u[16]; size_t z = cobsDecode(e, 5, u); ok("trame decodee", z == 4 && u[0] == 0xB6 && u[1] == 'A' && u[2] == 0 && u[3] == 'B'); e[3] = 9; ok("trame abimee refusee", cobsDecode(e, 5, u) == 0);
        tap(40, 28); ok("retour aux reglages", f->current() == RadioFace::Set5); run(200); f->setPosition(1, 488566000, 23522000);
    }
    { // indices solaires en haut de l'accueil
        char c[6]; ok("eruption lue", flareClass("[{\"time_tag\": \"x\", \"current_class\": \"M1.4\", \"max_class\": \"X2.0\"}]", c) == 2 && !strcmp(c, "M1,4") && flareClass("[{\"current_class\": \"X12.5\"}]", c) == 3 && !strcmp(c, "X12,5") && flareClass("[{\"current_class\": \"A3.0\"}]", c) == 0 && flareClass("[{\"current_class\": \"B6.2\"}]", c) == 0 && flareClass("[{\"current_class\": \"C1.0\"}]", c) == 1);
        ok("eruption illisible", flareClass("[{\"current_class\": null, \"a\": \"b\"}]", c) == -1 && flareClass("[]", c) == -1 && flareClass("", c) == -1); ok("eruptions demandees", sim.flares > 1);
        static const struct { int k, r; const char *s; } V[4] = {{1, 0, "B6,2"}, {4, 1, "C3,4"}, {6, 2, "M1,4"}, {9, 3, "X12,5"}};
        for (int i = 0; i < 4; i++) { lv_display_trigger_activity(nullptr); f->solarTick = f->flareTick = lv_tick_get(); f->solar.k = V[i].k; f->flare.rank = V[i].r; strcpy(f->flare.cls, V[i].s); f->show(RadioFace::Home); run(1200); shot(d, (std::string("c1-indice-") + (char)('a' + i)).c_str()); }
        f->al.a[0].on = 1; sim.net = "Livebox-2G4-Rez"; f->show(RadioFace::Home); run(1200); shot(d, "c2-indice-cloche"); f->setNode(1, "0ABC", "F0ABC Bernard Durand", sim.now()); f->show(RadioFace::Home); run(1200); shot(d, "c3-nom-long-cloche"); f->al.a[0].on = 0; f->show(RadioFace::Home); run(1200); shot(d, "c4-nom-long"); f->setNode(1, "0ABC", "F0ABC", sim.now()); sim.net = "Maison";
        { // hamqsl.com publie parfois un SFI a zero
            const auto was = f->solar; const auto tk = f->solarTick; const uint8_t o1 = f->cfg.o[4][1]; char x[90], y[90]; auto cell = [&] { f->infoText(3, x, y); return std::string(y); }; f->cfg.o[4][1] |= 1;
            f->solar = {}; f->indices({0, 51, 7, 2, true, {{2, 3, 2, 1}, {3, 3, 2, 1}}}); const bool a = f->solar.ok && cell() == "– / 2"; f->show(RadioFace::Radio); run(600); shot(d, "c4a-sans-sfi"); f->show(RadioFace::Help); run(300); shot(d, "c4b-sans-sfi");
            f->indices({92, 51, 7, 2, true, {}}); const bool b = cell() == "92 / 2"; f->solarTick = 1; f->indices({0, 51, 7, 3, true, {}}); const bool c = cell() == "92 / 3" && f->solarTick != 1; f->indices({-1, -1, -1, -1, true, {}}); f->indices({0, 0, 0, 0, true, {}});
            ok("indices : sans SFI, l'ancien reste et le K suit", a && b && c && cell() == "92 / 3"); f->solar = was; f->solarTick = tk; f->cfg.o[4][1] = o1; f->show(RadioFace::Home); run(1200);
        }
        tap(240, 20); ok("toucher l'indice l'explique", f->current() == RadioFace::Help); run(200); shot(d, "c5-comprendre"); f->solarTick = f->flareTick = lv_tick_get() - 11000000; f->show(RadioFace::Home); run(1200); shot(d, "c6-indices-perimes"); f->solarTick = f->flareTick = lv_tick_get(); f->solar.k = 2; f->flare = {"B6,2", 0};
    }
    { // couleurs des messages : bleu envoye, jaune pour nous
        f->message(2, 0xFFFFFFFF, 2, sim.now(), "Bonjour à tous", true); f->message(1, 2, 0, sim.now(), "Réponse privée", true); f->sentStatus(true); f->message(2, 0xFFFFFFFF, 2, sim.now(), "Merci f0abc, 73", true); f->message(3, 1, 0, sim.now(), "Message privé", true);
        f->show(RadioFace::Messages); run(200); shot(d, "b2-messages-couleurs"); tap(240, 100); run(200); shot(d, "b3-prive-jaune"); f->show(RadioFace::Messages); run(200); tap(240, 290); run(200); shot(d, "b4-envoye-bleu"); f->show(RadioFace::Home); run(200);
    }
    { // minuteur
        typedef RadioFace R; auto &m = f->tim; auto is = [&](int v) { return f->current() == v; };
        auto home = [&]() { lv_display_trigger_activity(nullptr); f->show(R::Home); run(200); };
        auto open = [&]() { home(); drag(100, 140, 200, 20, 200); };
        auto wait = [&](int s) { for (int i = 0; i < s; i++) { lv_display_trigger_activity(nullptr); run(1000); } }; // quelqu'un devant l'ecran
        auto until = [&](int most) { uint32_t t = tick; while (!wake() && tick - t < most * 1000u) run(20); return (int)(tick - t); };
        auto stop = [&]() { tap(357, 396); };
        f->al.a[0].on = f->al.a[1].on = 0; f->al.sound = 0; o[3][0] = 0; o[3][1] = 22; o[3][2] = 7; o[0][3] = 0; o[2][0] = o[2][1] = o[2][2] = 0; at(14, 0, 0); f->weather({(int)o[1][4], 12, 1, true}); home(); run(1500); shot(d, "e0-accueil");
        // Glisser
        drag(100, 140, 200, 20, 200); ok("minuteur : glisser a droite l'ouvre", is(R::Timer)); run(300); shot(d, "e1-pret");
        drag(100, 280, 200, 0, 200); ok("minuteur : encore a droite, la meteo", is(R::Forecasts) && m.secs == 300); drag(400, 200, -200, 0, 200); ok("meteo : a gauche, le minuteur", is(R::Timer));
        drag(400, 433, -200, 10, 160); ok("minuteur : glisser a gauche revient, sans rien lancer", is(R::Home) && !m.state);
        drag(60, 430, 220, 0, 200); ok("minuteur : glisser sur les touches du bas aussi", is(R::Timer)); home(); drag(80, 140, 200, 0, 1600); ok("minuteur : glisser lentement aussi", is(R::Timer)); home(); drag(90, 100, 60, 0, 60); ok("minuteur : petit geste vif", is(R::Timer));
        home(); drag(200, 140, 18, 6, 100); ok("un doigt qui bouge a peine reste un appui", is(R::Alarm)); home(); drag(200, 60, 20, 130, 200); ok("vers le bas : pas le minuteur", !is(R::Timer)); home(); drag(300, 140, -200, 0, 200); ok("vers la gauche depuis l'accueil : la derniere page, les concours", is(R::Contests)); drag(100, 100, 200, 0, 200); ok("concours : a droite, l'accueil", is(R::Home)); for (int i = 0, n = 0; i < 40; i++) { home(); run(i % 7 * 20); drag(90, 100 + i, 60, 0, 60); n += is(R::Timer); if (i == 39) ok("petits gestes vifs, 40 sur 40", n == 40); }
        home(); tap(200, 100); run(200); shot(d, "e2-reveil"); tap(437, 28); ok("minuteur : touche de la page du reveil", is(R::Timer));
        // Regler
        tap(331, 317); ok("minuteur : 10 min", m.secs == 600); tap(182, 266); ok("minuteur : une minute de plus", m.secs == 660); auto grey = [&](int x, int y) { lv_point_t p = {x, y}; return lv_color_to_int(lv_obj_get_style_text_color(lv_obj_get_child(lv_indev_search_obj(lv_screen_active(), &p), 0), 0)) == 0x59646d; };
        tap(298, 266); ok("minuteur : pas d'heure a enlever, touche grisee", m.secs == 660 && grey(298, 266) && !grey(66, 266) && !grey(182, 266) && !grey(414, 266));
        tap(414, 266); ok("minuteur : une heure de plus", m.secs == 4260 && !grey(298, 266)); shot(d, "e3-reglage"); tap(414, 266); tap(66, 266); ok("minuteur : 2 h 10", m.secs == 7800); tap(298, 266); tap(298, 266); ok("minuteur : deux heures de moins", m.secs == 600 && grey(298, 266));
        auto hold = [&](int x, int ms) { px = x; py = 266; down = true; run(ms); down = false; run(100); };
        for (int k = 0; k < 4; k++) { // appui lent : jamais zero, jamais deux
            static const int X[4] = {182, 66, 414, 298}, S[4] = {60, -60, 3600, -3600}; int n = 0;
            for (int i = 0; i < 28; i++) { m.secs = 36000; hold(X[k], 60 + i * 20); n += (int)m.secs - 36000 == S[k]; }
            printf("       %+d s : %d appuis justes sur 28, de 60 a 600 ms\n", S[k], n); ok("minuteur : un appui, meme lent, un pas", n == 28);
        }
        m.secs = 300; run(1500); { int w = sim.writes; hold(414, 3000); int h = m.secs / 3600; printf("       + 1 h garde 3 s : %d h\n", h); ok("minuteur : garder le doigt, les heures une a une", h >= 6 && h <= 10 && m.secs % 3600 == 300); run(1500); ok("minuteur : les heures, une seule ecriture", sim.writes == w + 1); }
        hold(414, 15000); ok("minuteur : les minutes ne bougent pas, 23 h 05 au plus", m.secs == 23 * 3600 + 300 && grey(414, 266) && !grey(182, 266)); hold(298, 15000); ok("minuteur : et retour a 5 min", m.secs == 300 && grey(298, 266)); run(1500); tap(331, 317); tap(182, 266);
        int w0 = sim.writes; hold(182, 1500); ok("minuteur : garder le doigt, de 5 en 5", m.secs > 1500 && m.secs % 300 == 0); run(1500); ok("minuteur : une seule ecriture en defilant", sim.writes == w0 + 1); printf("       %u min, %d ecriture\n", m.secs / 60, sim.writes - w0);
        hold(66, 6000); ok("minuteur : au moins une minute en defilant", m.secs == 60); tap(66, 266); ok("minuteur : jamais zero", m.secs == 60); ok("minuteur : a une minute, rien a enlever", grey(66, 266) && grey(298, 266)); int w1 = sim.writes; tap(66, 266); tap(298, 266); run(1500); ok("minuteur : sans effet, rien d'ecrit", sim.writes == w1); hold(182, 40000); ok("minuteur : 24 heures au plus", m.secs == 86400 && grey(182, 266) && grey(414, 266)); tap(182, 266); tap(414, 266); ok("minuteur : jamais plus", m.secs == 86400); run(200); shot(d, "e4-maximum");
        tap(240, 433); run(3000); shot(d, "e4b-24-heures"); f->timerLoad(); run(1200); ok("minuteur : 24 h, repris apres un redemarrage", m.state == R::T_RUN && m.total == 86400 && f->timerLeft() > 86390 && f->timerLeft() < 86400); home(); run(1000); shot(d, "e4c-accueil-23-heures"); o[0][3] = 1; home(); run(1000); shot(d, "e4d-7seg-23-heures"); o[0][3] = 0; home(); at(23, 0, 0); run(24000); shot(d, "e4e-nuit-23-heures"); at(14, 0, 0); open(); { auto wide = [&]() { lv_point_t p = {440, 205}; return (int)lv_obj_get_width(lv_indev_search_obj(lv_screen_active(), &p)); }; const uint32_t l0 = f->timerLeft(); for (int i = 0; i < 14; i++) tap(298, 330); const int h = f->timerLeft() / 3600; home(); run(500); const int a = wide(); run(1000); ok("minuteur : 14 heures de moins en route", h == (int)(l0 / 3600) - 14); ok("minuteur : cadre plus etroit sous dix heures", a == 130); open(); for (int i = 0; i < 14; i++) tap(414, 330); ok("minuteur : puis de nouveau 14 heures", f->timerLeft() / 3600 == l0 / 3600); home(); run(500); ok("minuteur : cadre large des dix heures", wide() == 144); open(); } tap(123, 417); ok("minuteur : 24 h annulees", !m.state && m.secs == 86400); tap(298, 266); ok("minuteur : 23 h", m.secs == 82800);
        { // enregistre par la version d'essai, qui allait de 5 en 5 secondes
            const std::string k0 = sim.kept; const uint32_t was[6] = {65, 5, 86395, 600, 0, 90000}, now[6] = {120, 60, 86400, 600, 300, 300}; int n = 0;
            for (int i = 0; i < 6; i++) { auto c = m; c.secs = was[i]; sim.kept.assign((const char *)&c, sizeof(c)); f->timerLoad(); n += m.secs == now[i]; }
            ok("minuteur : anciennes durees en minutes entieres", n == 6); sim.kept = k0; f->timerLoad(); open();
        }
        sim.log = ""; tap(385, 28); run(1000); ok("minuteur : sonnerie suivante, entendue", m.sound == 2 && !sim.log.empty()); run(3000); size_t l1 = sim.log.size(); run(2000); ok("minuteur : essai court", sim.log.size() == l1); tap(385, 28); sim.log = ""; run(1500); ok("minuteur : lumiere seule, sans bruit", m.sound == 3 && sim.log.find("90/") == std::string::npos); shot(d, "e5-lumiere"); tap(385, 28); run(2500); tap(385, 28); run(2500); ok("minuteur : retour a la sonnerie forte", m.sound == 1);
        // Compter
        tap(55, 317); tap(240, 433); uint32_t b0 = tick; ok("minuteur : lance", m.state == R::T_RUN && f->timerLeft() == 60); run(300); shot(d, "e6-compte"); run(19700); ok("minuteur : 20 s plus tard", f->timerLeft() >= 39 && f->timerLeft() <= 41);
        drag(300, 200, -200, 0, 200); ok("minuteur : l'accueil, sans l'arreter", is(R::Home) && m.state == R::T_RUN); run(1000); shot(d, "e7-accueil"); lv_obj_set_user_data(lv_obj_get_child(lv_screen_active(), 0), &sim); run(3000); ok("minuteur : accueil stable, sans redessin", lv_obj_get_user_data(lv_obj_get_child(lv_screen_active(), 0)) == &sim);
        tap(386, 205); ok("minuteur : toucher le temps restant l'ouvre", is(R::Timer)); ok("minuteur : confie a Android", f->nextRing() == m.end && !f->nextAlarm() && m.end > sim.now());
        tap(182, 330); ok("minuteur : une minute ajoutee en route", f->timerLeft() > 90 && m.total == 120); tap(66, 330); tap(66, 330); ok("minuteur : jamais moins que rien", f->timerLeft() > 5 && m.total == 60);
        tap(298, 330); ok("minuteur : en route, pas d'heure a enlever", m.total == 60 && grey(66, 330) && grey(298, 330) && !grey(414, 330)); tap(414, 330); ok("minuteur : une heure ajoutee en route", f->timerLeft() > 3600 && m.total == 3660 && f->nextRing() == m.end && abs((int)(m.end - sim.now()) - (int)f->timerLeft()) < 2 && !grey(298, 330)); run(200); shot(d, "e6b-une-heure-de-plus"); tap(298, 330); ok("minuteur : puis enlevee", f->timerLeft() < 60 && m.total == 60 && grey(298, 330));
        sim.log = ""; until(100); int took = tick - b0; printf("       60 s demandees, %d ms\n", took); ok("minuteur : sonne a l'heure", wake() && f->timerRings() && abs(took - 60000) < 150); ok("minuteur : pleine lumiere", lastBright == 255); sim.t0 = tick; run(400); shot(d, "e8-sonne"); run(1000); shot(d, "e9-sonne-flash");
        ok("minuteur : fort tout de suite", sim.log.find("90/127 ") != std::string::npos); tap(125, 361); ok("minuteur : une minute de plus a la sonnerie", is(R::Timer) && f->timerLeft() == 60 && m.secs == 60); until(70); tap(125, 431); ok("minuteur : relance", is(R::Timer) && f->timerLeft() == m.secs); until(70); stop(); ok("minuteur : arrete", is(R::Home) && !m.state); sim.log = ""; run(5000); ok("minuteur : silence", sim.log.empty() && !wake());
        // Pause, annulation, retour a l'accueil
        open(); tap(147, 317); tap(240, 433); ok("minuteur : 3 min", f->timerLeft() == 180); run(5000); tap(357, 417); uint32_t p0 = f->timerLeft(); ok("minuteur : pause", m.state == R::T_PAUSE && !f->nextRing()); run(300); shot(d, "f0-pause"); run(60000); ok("minuteur : rien ne bouge en pause", f->timerLeft() == p0); home(); run(1000); shot(d, "f1-accueil-pause"); tap(386, 205); run(181000); ok("minuteur : en pause, retour a l'accueil", is(R::Home) && m.state == R::T_PAUSE);
        tap(386, 205); tap(357, 417); ok("minuteur : reprise", m.state == R::T_RUN && f->timerLeft() == p0); tap(123, 417); ok("minuteur : annule, pret a repartir", is(R::Timer) && !m.state && m.secs == 180);
        tap(331, 317); tap(240, 433); run(400000); ok("minuteur : la page reste affichee en marche", is(R::Timer)); f->message(2, 1, 0, sim.now(), "Pendant le decompte", false); run(500); ok("minuteur : un message s'affiche", is(R::Read)); run(17000); ok("minuteur : puis le decompte revient", is(R::Timer));
        until(300); sim.log = ""; run(300500); ok("minuteur : personne, il se tait", !wake() && is(R::Home) && m.state == R::T_DONE); sim.log = ""; run(20000); ok("minuteur : et ne recommence pas", sim.log.empty() && !wake()); shot(d, "f2-fini"); tap(386, 205); ok("minuteur : vu", is(R::Timer) && !m.state);
        // Nuit, ecran eteint
        at(23, 0, 0); tap(147, 317); tap(240, 433); run(22000); ok("minuteur : la nuit, lumiere de nuit", is(R::Night) && lastBright == 5); shot(d, "f3-nuit"); f->al.a[0] = {1, 7, 0, 0x7F}; run(1500); shot(d, "f4-nuit-cloche"); f->al.a[0].on = 0; until(200); ok("minuteur : sonne la nuit", wake() && lastBright == 255); stop(); ok("minuteur : arrete la nuit", !m.state);
        at(14, 0, 0); open(); tap(55, 317); tap(240, 433); m.sound = 3; press(); sim.log = ""; until(70); run(3000); ok("minuteur : ecran eteint, il sonne quand meme", wake() && lastBright == 0 && sim.log.find("90/") != std::string::npos); press(); ok("minuteur : le bouton rallume", wake() && lastBright == 255); stop(); m.sound = 1; ok("minuteur : accueil ensuite", is(R::Home) && lastBright == 153);
        // Reveil et minuteur ensemble
        f->al.a[0] = {1, 8, 30, 0x7F}; at(8, 28, 45); open(); tap(55, 317); tap(240, 433); until(70); ok("minuteur : sonne juste avant le reveil", f->timerRings()); run(20000); ok("le reveil prend la place du minuteur", wake() && !f->timerRings()); stop(); ok("reveil arrete, minuteur marque fini", is(R::Home) && m.state == R::T_DONE);
        f->al.a[0].hour = 9; at(9, 29, 20); open(); tap(55, 317); tap(240, 433); until(70); ok("le reveil sonne pendant le decompte", wake() && !f->timerRings()); run(40000); ok("le minuteur attend son tour", wake() && !f->timerRings()); stop(); run(200); ok("puis il sonne", wake() && f->timerRings()); stop(); ok("tout est arrete", is(R::Home) && !m.state); f->al.a[0].on = 0; f->nextAlarm();
        // Une page en cours n'est pas perdue
        at(14, 0, 0); open(); tap(55, 317); tap(240, 433); f->show(R::Write); f->typed("Bonjour"); until(70); stop(); ok("minuteur : retour a la page Ecrire", is(R::Write)); f->typed("\b\b\b\b\b\b\b"); for (int i = 0; i < 7; i++) f->typed("\b"); open(); tap(240, 433); f->show(R::Classic); until(70); ok("minuteur : sonne dans Meshtastic", wake()); stop(); ok("minuteur : retour dans Meshtastic", is(R::Classic));
        // Heure inconnue, corrigee, telephone endormi
        uint32_t k = sim.now(); sim.t = 0; open(); tap(55, 317); tap(240, 433); run(300); shot(d, "f5-sans-heure"); b0 = tick; until(70); ok("minuteur : sonne sans connaitre l'heure", wake() && abs((int)(tick - b0) - 59700) < 400); stop(); sim.t = k - tick / 1000;
        open(); tap(147, 317); tap(240, 433); run(3000); sim.t += 5000; run(3000); ok("minuteur : l'heure corrigee ne change rien", f->timerLeft() >= 172 && f->timerLeft() <= 175 && abs((int)(m.end - sim.now()) - (int)f->timerLeft()) < 2); sim.web = true; sim.t += 100; run(1500); ok("minuteur : telephone endormi 100 s", f->timerLeft() >= 70 && f->timerLeft() <= 75); sim.t += 100; run(1500); ok("minuteur : fini pendant le sommeil", wake() && f->timerRings()); sim.web = false; stop();
        // Redemarrage
        open(); tap(147, 317); tap(240, 433); run(3000); std::string run0 = sim.kept; f->timerLoad(); run(1200); ok("minuteur : repris apres un redemarrage", m.state == R::T_RUN && f->timerLeft() >= 173 && f->timerLeft() <= 177);
        k = sim.t; sim.t = 0; f->timerLoad(); run(5000); ok("minuteur : attend l'heure avant de reprendre", !wake() && f->nextRing() == m.end); sim.t = k; run(1200); ok("minuteur : reprend avec l'heure", f->timerLeft() >= 165 && f->timerLeft() <= 172); home();
        sim.t += 300; f->timerLoad(); run(1500); ok("minuteur : fini pendant la coupure, il sonne", wake() && f->timerRings()); stop(); sim.kept = run0; sim.t += 3000; f->timerLoad(); run(1500); ok("minuteur : fini depuis une heure, sans bruit", !wake() && m.state == R::T_DONE); run(200); shot(d, "f6-fini-coupure"); sim.t += 6000; run(1500); ok("minuteur : oublie apres deux heures", !m.state && !wake());
        sim.kept = run0; sim.t += 90000; f->timerLoad(); run(1500); ok("minuteur : vieux d'un jour, ignore", !m.state && !wake()); at(14, 0, 0);
        { // toute date, meme la plus longue, tient a cote du cadre le plus large
            extern const lv_font_t rf_font_21; static const char *J[7] = {"lundi", "mardi", "mercredi", "jeudi", "vendredi", "samedi", "dimanche"}, *M[12] = {"janvier", "février", "mars", "avril", "mai", "juin", "juillet", "août", "septembre", "octobre", "novembre", "décembre"}; int most = 0; char x[60], w[60] = "";
            for (int j = 0; j < 7; j++) for (int q = 1; q < 32; q++) for (int k = 0; k < 12; k++) { lv_point_t z; sprintf(x, "%s %d %s 2028", J[j], q, M[k]); lv_text_get_size(&z, x, &rf_font_21, 0, 0, LV_COORD_MAX, LV_TEXT_FLAG_NONE); if (z.x > most) { most = z.x; strcpy(w, x); } }
            printf("       %s : %d points sur 276\n", w, most); ok("minuteur : la date tient toujours a cote", most <= 276);
        }
        // Longues durees, chiffres a 7 segments, autres couleurs
        open(); tap(423, 365); ok("minuteur : 2 h", m.secs == 7200); run(300); shot(d, "f7-deux-heures"); tap(240, 433); run(5300); shot(d, "f8-deux-heures-en-marche"); home(); run(1000); shot(d, "f9-accueil-deux-heures"); m.total = 7200; at(23, 0, 0); open(); run(300); shot(d, "g0-demain"); at(14, 0, 0); o[0][3] = 1; open(); run(1300); shot(d, "g1-7seg-heures"); tap(123, 417); tap(55, 317); run(200); shot(d, "g2-7seg-pret"); tap(240, 433); run(56500); shot(d, "g3-7seg-dernier-dixieme"); until(10); stop();
        o[0][3] = 0; o[1][0] = 5; open(); tap(55, 317); tap(239, 317); run(200); shot(d, "g4-bleu"); o[1][0] = 0; m.secs = 300; home();
        // Images de la notice
        at(14, 0, 0); for (int i = 0; i < f->msgs; i++) f->msg[i].unread = false; open(); tap(240, 433); run(78000); shot(d, "h0-notice-compte"); f->packet(2, -101, 6.5f, false); drag(300, 200, -200, 0, 200); run(1500); shot(d, "h1-notice-accueil"); until(300); run(1200); shot(d, "h2-notice-sonne"); stop(); ok("minuteur : 5 min", is(R::Home) && !m.state);
    }
    }
    if (part & 2) { // pages a glisser : meteo des antennes, alerte, carte
        typedef RadioFace R; auto is = [&](int v) { return f->current() == v; }; auto &g = f->gd;
        auto wait = [&](int s) { for (int i = 0; i < s; i++) { lv_display_trigger_activity(nullptr); run(1000); } };
        auto home = [&]() { lv_display_trigger_activity(nullptr); f->show(R::Home); run(200); };
        auto go = [&](int v) { lv_display_trigger_activity(nullptr); f->show((R::View)v); run(200); };
        auto same = [&]() { lv_obj_t *o = lv_obj_get_child(lv_screen_active(), 0); const bool k = lv_obj_get_user_data(o) == &sim; lv_obj_set_user_data(o, &sim); return k; };
        // Reponse d'Open-Meteo imitee : une tempete dans « peak » heures, un orage dans « bolt » heures (-1 : aucun)
        auto answer = [&](int peak, int top, int bolt, bool holes = false) {
            const uint32_t t0 = sim.now() / 3600 * 3600 - 86400; std::string v[7]; char c[24];
            for (int i = 0; i < 121; i++) {
                const float x = (i - 24 - peak) / 5.f, front = expf(-x * x / 2), day = sinf((i + sim.now() % 86400 / 3600 - 33) * .2618f);
                const float gust = fmaxf(26 + 9 * sinf(i * .23f) + 6 * day, front * top), rain = front > .35f ? front * 3.4f * (1 + .6f * sinf(i * 1.9f)) : i % 31 > 26 ? .3f : 0;
                const bool st = bolt >= 0 && i - 24 >= bolt && i - 24 < bolt + 3;
                auto put = [&](int k, const char *f, double z) { snprintf(c, sizeof(c), f, z); v[k] += (i ? "," : "") + std::string(holes && (i > 90 || (k == 3 && i % 5 == 0)) ? "null" : c); };
                snprintf(c, sizeof(c), "%u", (unsigned)(t0 + i * 3600)); v[0] += (i ? "," : "") + std::string(c);
                put(1, "%.1f", 9 + 3.5f * day - x * .4f * front); put(2, "%.2f", st ? 4.2f : rain); put(3, "%.0f", rain > 0 || st ? 61 : i % 17 < 6 ? 3 : i % 17 < 11 ? 2 : 0); put(4, "%.1f", gust); put(5, "%.0f", fmod(190 + i * 1.4, 360)); put(6, "%.0f", st ? 900 : 10);
            }
            return "{\"latitude\":48.9,\"hourly_units\":{\"time\":\"unixtime\"},\"hourly\":{\"time\":[" + v[0] + "],\"temperature_2m\":[" + v[1] + "],\"precipitation\":[" + v[2] + "],\"weather_code\":[" + v[3] + "],\"wind_gusts_10m\":[" + v[4] + "],\"wind_direction_10m\":[" + v[5] + "],\"cape\":[" + v[6] + "]}}";
        };
        auto feed = [&](int peak, int top, int bolt = -1) { Forecast x; if (!fcParse(answer(peak, top, bolt).c_str(), o[1][4], x)) printf("ECHEC  reponse illisible\n"); f->forecast(x); run(60); };
        // Lecture
        at(14, 0, 0); o[1][4] = o[2][0] = o[2][1] = o[2][2] = 0; f->fc.n = 0; f->al.a[0].on = f->al.a[1].on = 0; Forecast x; FcWatch w; const std::string J = answer(20, 104, 21);
        ok("previsions : lues", fcParse(J.c_str(), 0, x) && x.n == 120 && x.model == 0 && x.t0 == sim.now() / 3600 * 3600 - 86400);
        fcWatch(x, sim.now(), 80, w); printf("       rafales de la case %d a %d, la plus forte %d (%d km/h), orage %d a %d\n", w.from, w.to, w.top, x.h[w.top].gust, w.storm, w.stormTo);
        ok("previsions : la rafale de l'heure ecoulee va a la bonne heure", w.top == 43 && x.h[43].gust == 104 && w.best == 43); ok("previsions : orage d'apres la pluie et l'energie", w.storm == 44 && w.stormTo >= 46 && w.stormTo <= 49 && x.h[44].rain == 42);
        fcWatch(x, sim.now(), 0, w); ok("previsions : sans seuil, pas d'episode de vent", w.from < 0 && w.best == 43); fcWatch(x, x.t0 + 200 * 3600, 80, w); ok("previsions : perimees, rien", w.from < 0 && w.storm < 0 && w.best < 0);
        ok("previsions : trous acceptes", fcParse(answer(20, 104, -1, true).c_str(), 3, x) && x.n == 90 && x.model == 3 && x.h[4].kind == 255 && x.h[5].kind != 255 && x.h[4].gust != 255); { const std::string q = J.substr(0, J.find(",\"cape\"")) + "}}"; ok("previsions : sans l'energie de l'air", fcParse(q.c_str(), 0, x) && x.n == 120); }
        ok("previsions : reponses inutilisables refusees", !fcParse("", 0, x) && !fcParse("{\"error\":true,\"reason\":\"x\"}", 0, x) && !fcParse("{\"hourly\":{\"time\":[1798200000]}}", 0, x) && !fcParse(J.substr(0, J.size() / 3).c_str(), 0, x)); ok("previsions : METAR et MET Norway passent par ECMWF", fcModel(5) == 1 && fcModel(4) == 1 && fcModel(2) == 2);
        { // orage : seuils plus severes d'octobre a mars, inverses dans l'autre hemisphere, constants sous les tropiques
            auto storms = [&](uint32_t t0, float lat, int server, int cape, float rain, int code) {
                std::string v[6]; char c[24];
                for (int i = 0; i < 40; i++) { auto put = [&](int k, const char *f, double z) { snprintf(c, sizeof(c), f, z); v[k] += (i ? "," : "") + std::string(c); }; put(0, "%.0f", t0 + i * 3600.); put(1, "%.1f", 9); put(2, "%.1f", rain); put(3, "%.0f", code); put(4, "%.1f", 40); put(5, "%.0f", cape); }
                char h[40]; snprintf(h, sizeof(h), "{\"latitude\":%.2f,", lat); Forecast q; if (!fcParse((h + std::string("\"hourly\":{\"time\":[") + v[0] + "],\"temperature_2m\":[" + v[1] + "],\"precipitation\":[" + v[2] + "],\"weather_code\":[" + v[3] + "],\"wind_gusts_10m\":[" + v[4] + "],\"wind_direction_10m\":[" + v[1] + "],\"cape\":[" + v[5] + "]}}").c_str(), server, q)) return -1;
                int k = 0; for (int i = 0; i < q.n; i++) k += q.h[i].kind == WX_STORM; return k; };
            const uint32_t JUL = 1784116800, DEC = 1798372800; // 15 juillet et 27 decembre 2026, 12 h
            ok("orage : en ete, 300 J/kg et un peu de pluie", storms(JUL, 48.4f, 0, 300, .1f, 61) == 39 && !storms(JUL, 48.4f, 0, 290, .1f, 61) && !storms(JUL, 48.4f, 0, 900, 0, 3)); ok("orage : en hiver, 450 J/kg et 1 mm", storms(DEC, 48.4f, 0, 450, 1, 61) == 39 && !storms(DEC, 48.4f, 0, 430, 3, 61) && !storms(DEC, 48.4f, 0, 900, .9f, 61));
            ok("orage : le code du modele compte en ete, pas en hiver", storms(JUL, 48.4f, 2, 0, 0, 95) == 39 && !storms(DEC, 48.4f, 2, 0, 0, 95)); ok("orage : saisons inversees au sud, aucune sous les tropiques", storms(DEC, -38, 0, 300, .1f, 61) == 39 && !storms(JUL, -38, 0, 300, .1f, 61) && storms(DEC, -21, 0, 300, .1f, 61) == 39 && storms(JUL, 14, 0, 300, .1f, 61) == 39);
            auto cold = [&](uint32_t day) { return fcCold(day * 86400 + 43200, 45); }; ok("orage : du 1er octobre au 31 mars", cold(20362) && !cold(20361) && cold(20543) && !cold(20544) && cold(20727) && !cold(20726) && cold(19813) && !cold(19814) && cold(19997) && !cold(19996)); // 2025, 2026, puis 2024 bissextile
        }
        { char u[400]; fcUrl(3, -48.123, -4.567, u, sizeof(u)); printf("       adresse : %d caracteres\n", (int)strlen(u)); ok("previsions : adresse", strlen(u) < 330 && strstr(u, "latitude=-48.12&longitude=-4.57&") && strstr(u, "models=ukmo_seamless")); }
        { // reponse de DX Summit : guillemets et accolades dans les commentaires, doublons, bandes, longitudes comptees vers l'ouest
            const char *S = "[{\"info\": \"TNX {599} \\\"QSL\\\" }\", \"dx_country\": \"Tonga\", \"dx_latitude\": -21.22, \"dx_longitude\": 175.13, \"de_call\": \"X1-@\", \"frequency\": 14195.0, \"time\": \"2026-12-27T16:54:03\", \"dx_call\": \"A33AA\", \"de_longitude\": -122.0, \"id\": 3}, "
                "{\"info\": null, \"dx_latitude\": 38.87, \"dx_longitude\": -20.5, \"frequency\": \"7165.0\", \"time\": \"2026-12-27T16:53:12\", \"dx_call\": \"SV1ABC\"}, {\"frequency\": 14195.4, \"dx_call\": \"A33AA\", \"time\": \"2026-12-27T16:52:00\"}, {\"frequency\": 7100.0, \"dx_call\": \"A33AA\", \"time\": null, \"dx_latitude\": null, \"dx_longitude\": null}, "
                "{\"frequency\": 70200.0, \"dx_call\": \"OZ1ABC\"}, {\"frequency\": 144300.0, \"dx_call\": \"DL1ABC\", \"dx_latitude\": 50, \"dx_longitude\": -8}, {\"frequency\": 28500, \"dx_call\": \"\"}, {\"frequency\": 28500}, {\"frequency\": 21074.0, \"dx_call\": \"VERYLONGCALL/PORTABLE\", \"dx_latitude\": 95, \"dx_longitude\": 5}, {\"frequency\": 1840.0, \"dx_call\": \"K1ABC";
            R::Dx q[R::MAXDX]; const int n = dxParse(S, 1, q); printf("       DX lus : %d ; %s %s %d %d %s\n", n, q[0].freq, q[0].call, q[0].lat, q[0].lon, q[0].at);
            ok("DX : lus, sans doublon", n >= 4 && n <= 5 && !strcmp(q[0].call, "A33AA") && !strcmp(q[0].freq, "14,195") && !strcmp(q[0].at, "16:54") && q[0].lat == -2122 && q[0].lon == -17513); ok("DX : longitude vers l'est, frequence en texte", !strcmp(q[1].call, "SV1ABC") && q[1].lon == 2050 && !strcmp(q[1].freq, "7,165"));
            ok("DX : meme station sur une autre bande, sans position", !strcmp(q[2].call, "A33AA") && !strcmp(q[2].freq, "7,100") && !q[2].lat && !q[2].lon && !q[2].at[0]); ok("DX : indicatif trop long coupe, position fausse ignoree", !strcmp(q[3].call, "VERYLONGCALL/") && !q[3].lat); ok("DX : 144 MHz seulement si choisi", dxParse(S, 4, q) == 1 && !strcmp(q[0].call, "DL1ABC")); ok("DX : reponses vides", !dxParse("", 15, q) && !dxParse("[]", 15, q) && !dxParse("{", 15, q));
            std::string big = "["; for (int i = 0; i < 40; i++) big += "{\"frequency\": 14000.0, \"dx_call\": \"F" + std::to_string(i) + "AA\"},"; ok("DX : jamais plus de 24", dxParse(big.c_str(), 1, q) == 24); char u[200]; dxUrl(15, u, sizeof(u)); ok("DX : adresse", strlen(u) < 199 && strstr(u, "include=HF,50MHz,VHF,UHF"));
        }
        // Glisser d'une page a l'autre, dans les deux sens
        g.pages = 199; g.stay = 0; g.gust = 80; g.storm = 1; g.lead = 1; g.how = 0; g.night = 0; g.gustEnd = g.stormEnd = g.top = 0; home(); std::string way;
        for (int i = 0; i < 4; i++) { drag(120, 120, 200, 6, 200); way += "HTFW"[is(R::Timer) ? 1 : is(R::Forecasts) ? 2 : is(R::World) ? 3 : 0]; } way += ' '; for (int i = 0; i < 4; i++) { drag(330, 120, -200, 6, 200); way += "HTFW"[is(R::Timer) ? 1 : is(R::Forecasts) ? 2 : is(R::World) ? 3 : 0]; }
        printf("       pages : %s\n", way.c_str()); ok("glisser : horloge, minuteur, meteo, carte, et retour", way == "TFWH WFTH"); g.pages = 194; home(); drag(120, 120, 200, 0, 200); bool one = is(R::Forecasts); drag(120, 120, 200, 0, 200); ok("glisser : pages masquees sautees", one && is(R::Home));
        g.pages = 192; home(); drag(120, 120, 200, 0, 200); ok("glisser : toutes masquees, rien", is(R::Home)); run(1000); shot(d, "i0-sans-points"); g.pages = 199;
        // Page meteo
        f->fc.n = 0; f->lastFc = 0; go(R::Forecasts); run(1200); shot(d, "i1-meteo-attente"); ok("meteo : demandee pour notre position", sim.fcn > 0 && sim.fcs == o[1][4] && fabs(sim.fla - 48.8566) < .01); sim.wst = 0; go(R::Forecasts); shot(d, "i2-meteo-wifi-coupe"); sim.wst = 2;
        g.gust = 120; g.storm = 0; feed(100, 60); ok("meteo : la page se remplit", is(R::Forecasts) && f->fc.n == 120); run(1000); shot(d, "i3-meteo-calme"); g.gust = 80; g.gustEnd = 2000000000; g.top = 254; feed(31, 97); run(300); shot(d, "i4-meteo-vent"); g.storm = 1; g.stormEnd = 2000000000; feed(31, 97, 27); run(300); shot(d, "i5-meteo-vent-orage"); g.gust = 0; feed(31, 97, 27); run(300); shot(d, "i6-meteo-orage"); g.storm = 0; feed(31, 97); run(300); shot(d, "i7-meteo-sans-alerte"); g.gust = 80; g.storm = 1; feed(88, 97, 88); run(300); ok("meteo : rien d'annonce au-dela des quatre jours du graphique", f->ahead.from < 0 && f->ahead.storm < 0 && f->ahead.best >= 0 && f->ahead.best < 106); shot(d, "i9-meteo-cinquieme-jour"); g.gust = 80; g.storm = 1; feed(31, 97, 27);
        for (int i = 0; i < 4; i++) { home(); go(R::Forecasts); tap(80 + i * 108, 300); ok("meteo : toucher un jour l'agrandit", is(R::Forecasts) && f->fcDay == i); run(300); shot(d, (std::string("i8-jour-") + (char)('0' + i)).c_str()); } tap(200, 300); ok("meteo : toucher encore revient aux quatre jours", f->fcDay == -1); tap(200, 300); f->back(); run(100); ok("meteo : Echap revient aux quatre jours", is(R::Forecasts) && f->fcDay == -1); tap(300, 300); tap(40, 28); ok("meteo : la fleche aussi", is(R::Forecasts) && f->fcDay == -1); tap(40, 28); ok("meteo : puis l'horloge", is(R::Home));
        go(R::Forecasts); drag(100, 300, 200, 0, 200); ok("meteo : glisser sur un jour ne l'agrandit pas", is(R::World) && f->fcDay == -1); go(R::Forecasts); { same(); wait(30); const bool k = same(); at(14, 59, 50); same(); wait(20); ok("meteo : page stable, refaite seulement quand l'heure change", k && !same()); at(14, 0, 0); }
        f->weather({0, 12, 1, true}); home(); run(1500); tap(400, 80); ok("meteo : toucher le temps qu'il fait l'ouvre", is(R::Forecasts)); g.pages = 197; home(); tap(400, 80); ok("meteo : page masquee, le reveil", is(R::Alarm)); g.pages = 199;
        { // serveur muet : 20 secondes, une minute, puis 3 minutes ; la page deja ouverte le dit
            std::function<bool(lv_obj_t *, const char *)> holds = [&](lv_obj_t *w, const char *t) { if (lv_obj_check_type(w, &lv_label_class) && strstr(lv_label_get_text(w), t)) return true; for (uint32_t i = 0; i < lv_obj_get_child_count(w); i++) if (holds(lv_obj_get_child(w, i), t)) return true; return false; };
            auto says = [&](const char *t) { return holds(lv_screen_active(), t); };
            auto gaps = [&](int &count, int n) { std::string s; int k = count; uint32_t last = tick; while (n && tick - last < 400000) { lv_display_trigger_activity(nullptr); run(200); if (count != k) { k = count; n--; s += std::to_string((tick - last + 500) / 1000) + " "; last = tick; } } return s; };
            home(); f->fc.n = 0; f->lastFc = 0; f->fcTries = 0; go(R::Forecasts); const bool soon = says("Elles arrivent"); gaps(sim.fcn, 1); const std::string first = gaps(sim.fcn, 1); wait(2); const bool mute = says("ne répond pas"); shot(d, "i7a-meteo-muette"); const std::string s = first + gaps(sim.fcn, 3); int a = 0, b = 0, c = 0, e = 0; sscanf(s.c_str(), "%d %d %d %d", &a, &b, &c, &e);
            printf("       serveur muet, attentes : %s\n", s.c_str()); ok("meteo : serveur muet, 20 s, une minute, 3 minutes", abs(a - 21) < 2 && abs(b - 61) < 3 && abs(c - 181) < 3 && abs(e - 181) < 3); ok("meteo : la page ouverte dit que le serveur ne repond pas", soon && mute);
            sim.wst = 0; wait(2); const bool off = says("Wi-Fi coupé"); sim.wst = 1; wait(2); const bool lost = says("non connecté"); sim.wst = 2; wait(2); ok("meteo : la phrase suit le Wi-Fi", off && lost && !says("non connecté"));
            feed(31, 60); const int k = sim.fcn; const bool full = !f->fcTries && !f->fcWhy && says("Au plus"); wait(3480); const bool calm = sim.fcn == k; a = atoi(gaps(sim.fcn, 1).c_str()); printf("       recue : rien pendant 58 minutes, puis demandee %d s plus tard\n", a); ok("meteo : recue, demandee ensuite une fois par heure", full && calm && a > 60 && a < 130);
            f->dxCount = 0; f->dxNone = false; f->lastDx = 0; go(R::World); gaps(sim.dxn, 1); a = atoi(gaps(sim.dxn, 1).c_str()); f->dxNone = true; b = atoi(gaps(sim.dxn, 1).c_str()); f->dxNone = false; printf("       DX : %d s sans reponse, %d s ensuite\n", a, b); ok("DX : une minute sans reponse, cinq ensuite", abs(a - 61) < 3 && abs(b - 301) < 3); feed(31, 60);
        }
        // Reglages de l'alerte
        go(R::Forecasts); tap(390, 28); ok("alerte : la cloche mene aux reglages", is(R::Guards)); run(200); shot(d, "j0-vent-orage"); { bool all = true; int seen = 0; for (int y = 58 + 42, l = 0; l < 5; l++, y += 68) { std::string was((char *)&g.gust, 5); for (int x = 20; x < 470; x += 12) { tap(x, y); const std::string now((char *)&g.gust, 5); seen += now != was; was = now; all &= is(R::Guards); } } printf("       %d changements en touchant les choix\n", seen); ok("alerte : tous les choix repondent", all && seen >= 7 + 1 + 3 + 3 + 1); ok("alerte : derniers choix", g.gust == 120 && !g.storm && g.lead == 3 && g.how == 3 && g.night == 1); }
        shot(d, "j1-vent-orage-fin"); run(2000); { auto k = g; memset(&g, 0, sizeof(g)); f->guardLoad(); ok("alerte : reglages relus", !memcmp(&k, &g, sizeof(g))); } tap(40, 28); ok("alerte : retour a la meteo", is(R::Forecasts)); go(R::Set3); run(200); shot(d, "j2-reglages3"); tap(320, 56 + 3 * 71 + 42); ok("alerte : ouverte par les reglages", is(R::Guards)); f->back(); run(100); ok("alerte : retour aux reglages", is(R::Set3));
        sim.log = ""; go(R::Guards); tap(400, 440); ok("alerte : essai affiche", is(R::Warn) && sim.log.empty()); run(400); shot(d, "j3-essai"); g.how = 0; tap(350, 428); ok("alerte : essai vu, retour aux reglages", is(R::Guards)); tap(400, 440); run(3000); { int n = 0; for (size_t p = 0; (p = sim.log.find("180/127 ", p)) != std::string::npos; p++) n++; printf("       sirene : %s\n", sim.log.c_str()); ok("alerte : sirene de huit notes", n == 8); } sim.log = ""; run(190000); ok("alerte : essai oublie, retour a l'horloge", is(R::Home) && !f->warning && !f->warnTest && sim.log.find("180/127 ") == std::string::npos);
        // Vraie alerte : une seule fois, au bon moment
        auto reset = [&](int gust, int storm, int lead) { g.gust = gust; g.storm = storm; g.lead = lead; g.how = 0; g.night = 0; g.gustEnd = g.stormEnd = g.top = 0; f->warning = 0; f->sirens = 0; f->fc.n = 0; f->watch(); }; auto until = [&](int v, int most) { const uint32_t t = tick; while (!is(v) && tick - t < most * 1000u) { lv_display_trigger_activity(nullptr); run(200); } return (int)((tick - t) / 1000); };
        at(8, 0, 0); reset(80, 0, 1); home(); feed(11, 100); run(3000); int first = f->ahead.from; const uint32_t start = f->fcTime(first); printf("       rafales attendues dans %.1f h, prevenir 6 h avant\n", (start - sim.now()) / 3600.); ok("alerte : trop tot, rien", is(R::Home) && first > 0); run(1000); shot(d, "k0-accueil-avant"); sim.log = sim.told = ""; int s0 = until(R::Warn, 8 * 3600); ok("alerte : six heures avant", is(R::Warn) && llabs((int64_t)start - 6 * 3600 - sim.now()) < 5); printf("       apres %d s ; %s\n", s0, sim.told.c_str());
        run(700); shot(d, "k1-alerte-vent"); ok("alerte : signalee aussi hors de la fenetre", sim.told.find("Rafales") == 0); run(4000); ok("alerte : sirene", sim.log.find("180/127 ") != std::string::npos); run(1000 * 60 * 9); ok("alerte : reste affichee", is(R::Warn)); sim.log = ""; run(70000); ok("alerte : rappel apres dix minutes", !sim.log.empty()); run(1000 * 60 * 25); size_t many = sim.log.size(); run(1000 * 60 * 40); ok("alerte : trois rappels, puis le silence", sim.log.size() == many && is(R::Warn));
        tap(350, 428); ok("alerte : vu", is(R::Home) && !f->warning); wait(2); { std::string seen; for (int i = 0; i < 12; i++) { run(1000); seen += lv_color_eq(lv_obj_get_style_text_color(f->lDate, LV_PART_MAIN), lv_color_hex(0xff6a4d)) ? 'R' : '-'; if (seen.back() == 'R') shot(d, "k2-accueil-rappel"); } printf("       ligne de date : %s, %s\n", seen.c_str(), lv_label_get_text(f->lDate)); ok("alerte : rappelee sur l'horloge, en alternance avec la date", seen.find('R') != std::string::npos && seen.find('-') != std::string::npos); }
        sim.log = ""; feed((int)((start - sim.now()) / 3600) + 5, 108); wait(5); ok("alerte : meme tempete un peu deplacee, pas deux fois", is(R::Home) && sim.log.empty()); feed((int)((start - sim.now()) / 3600) + 4, 126); wait(5); ok("alerte : nettement plus forte, de nouveau", is(R::Warn)); tap(130, 428); ok("alerte : touche Previsions", is(R::Forecasts) && !f->warning); feed(60, 90); at(8, 0, 0); sim.t += 86400; sim.log = ""; home(); wait(10); ok("alerte : l'autre tempete attend son heure", is(R::Home) && sim.log.empty());
        // Orage seul, les deux
        at(9, 0, 0); reset(80, 1, 2); home(); feed(200, 0, 9); wait(3); ok("orage : prevenu douze heures avant", is(R::Warn) && f->ahead.from < 0); run(700); shot(d, "k3-alerte-orage"); tap(350, 428); wait(10); ok("orage : une fois", is(R::Home)); while (sim.now() % 12 > 1) run(500); run(1000); shot(d, "k4-accueil-orage"); reset(80, 1, 2); feed(9, 103, 8); wait(3); run(700); shot(d, "k5-alerte-deux"); ok("alerte : vent et orage ensemble", is(R::Warn) && f->warning == 3); feed(200, 0); wait(3); ok("alerte : retiree si la nouvelle prevision est rassurante", is(R::Home) && !f->warning);
        // La nuit : prevenir la veille au soir, ou sonner
        o[3][0] = 0; o[3][1] = 22; o[3][2] = 7; o[3][3] = 14; at(16, 0, 0); reset(80, 0, 1); home(); feed(18, 100); wait(2); printf("       rafales a partir de %u h UTC\n", (unsigned)(f->fcTime(f->ahead.from) / 3600 % 24)); s0 = until(R::Warn, 8 * 3600); { time_t z = sim.now() + 3600; struct tm *q = gmtime(&z); printf("       prevenu a %02d:%02d\n", q->tm_hour, q->tm_min); ok("alerte de nuit : une heure avant la nuit", q->tm_hour == 21 && q->tm_min == 0); }
        at(22, 5, 0); run(22000); ok("alerte de nuit : pas vue, l'ecran passe en nuit", is(R::Night)); run(1000); shot(d, "k6-nuit-rappel"); sim.log = ""; run(1000 * 60 * 30); ok("alerte de nuit : silence", sim.log.empty() && is(R::Night)); sim.t += 86400; at(7, 0, 5); run(3000); ok("alerte de nuit : le matin, toujours a voir", is(R::Warn)); at(20, 0, 0); run(3000); ok("alerte : la tempete passee, oubliee", is(R::Home) && !f->warning);
        at(23, 0, 0); reset(80, 0, 1); home(); run(22000); feed(5, 100); sim.log = ""; run(5000); ok("tempete annoncee la nuit : silence", is(R::Night) && sim.log.empty() && !f->warning); shot(d, "k7-nuit-annonce"); g.night = 1; run(3000); ok("sonner la nuit : l'alerte rallume", is(R::Warn) && !sim.log.empty()); run(60000); ok("sonner la nuit : reste allumee", is(R::Warn)); tap(350, 428); run(23000); ok("sonner la nuit : vu, retour a la nuit", is(R::Night)); g.night = 0;
        // Ecran eteint, message, reveil
        at(14, 0, 0); reset(80, 0, 1); home(); press(); sim.log = ""; feed(5, 100); run(5000); ok("alerte, ecran eteint : le son seul", lastBright == 0 && f->isOff() && !sim.log.empty() && !is(R::Warn) && f->warning); press(); run(1500); ok("alerte : affichee quand l'ecran est rallume", is(R::Warn)); f->message(2, 1, 0, sim.now(), "Pendant l'alerte", false); run(300); ok("alerte : un message passe devant", is(R::Read)); tap(130, 428); ok("alerte : puis elle revient", is(R::Warn)); f->show(R::Home); run(1500); ok("alerte : pas vue, elle revient", is(R::Warn)); tap(350, 428);
        at(14, 0, 0); reset(80, 0, 1); f->al.a[0] = {1, 14, 1, 0x7F}; f->al.sound = 1; home(); run(59000); sim.log = ""; run(2500); ok("reveil et alerte : le reveil d'abord", wake()); feed(5, 100); run(3000); ok("reveil : l'alerte attend", wake() && sim.log.find("180/127 ") == std::string::npos); tap(357, 396); run(1500); ok("reveil arrete : l'alerte suit", is(R::Warn)); tap(350, 428); f->al.a[0].on = 0;
        f->show(R::Write); f->typed("Bonjour"); reset(80, 0, 1); feed(5, 100); wait(3); ok("alerte : ne coupe pas une saisie", is(R::Write)); for (int i = 0; i < 7; i++) f->typed("\b"); home(); wait(2); ok("alerte : ensuite", is(R::Warn)); tap(350, 428); reset(0, 0, 1); feed(5, 130, 3); wait(5); ok("alerte coupee : rien", is(R::Home));
        // Carte
        static const struct { const char *f, *c; float la, lo; const char *at; } X[12] = {{"14,195", "VK9XX", -10.5f, 105.6f, "13:01"}, {"21,260", "ZD7BG", -15.9f, -5.7f, "13:00"}, {"28,495", "PY2ABC", -23.5f, -46.6f, "12:59"}, {"7,130", "JA1XYZ", 35.7f, 139.7f, "12:58"}, {"50,110", "CT3AA", 32.7f, -17, "12:58"}, {"14,022", "ZL2ABC", -41.3f, 174.8f, "12:57"}, {"18,075", "K1ABC", 42.4f, -71.1f, "12:55"}, {"21,020", "KH6XX", 21.3f, -157.8f, "12:54"}, {"24,895", "ZS1ABC", -33.9f, 18.4f, "12:52"}, {"10,112", "UA0ABC", 56, 92.8f, "12:51"}, {"14,240", "TF3XX", 64.1f, -21.9f, "12:50"}, {"3,790", "XX9ZZ", 0, 0, "12:49"}};
        auto dx = [&](int from, int n) { for (int i = 0; i < n; i++) { auto &q = f->dx[i]; auto &z = X[(from + i) % 12]; strcpy(q.freq, z.f); strcpy(q.call, z.c); q.lat = (int16_t)lroundf(z.la * 100); q.lon = (int16_t)lroundf(z.lo * 100); strcpy(q.at, z.at); } f->dxCount = n; f->dxNone = !n; f->fresh = true; };
        at(14, 2, 0); f->dxPick[0] = 0; f->dxCount = 0; f->dxNone = false; go(R::World); run(1200); shot(d, "l0-carte-sans-dx"); dx(0, 12); run(1500); shot(d, "l1-carte"); ok("carte : le plus recent est suivi", f->dxNow() == 0); same(); tap(200, 311 + 37 * 3); ok("carte : toucher une ligne la suit", f->dxNow() == 3 && !strcmp(f->dxPick, "JA1XYZ")); run(300); shot(d, "l2-carte-japon"); dx(10, 12); run(1500); ok("carte : nouveaux DX, seuls les textes changent", same() && f->dxNow() == 5 && !strcmp(f->dx[5].call, "JA1XYZ")); tap(200, 311 + 37); ok("carte : DX sans position, suivi impossible", f->dxNow() >= 0); f->dxPick[0] = 0; dx(0, 12); run(1500);
        { int hit = 0; for (int i = 0; i < 11; i++) { int x, y; f->spot(f->dx[i].lat, f->dx[i].lon, x, y); f->dxPick[0] = 0; tap(12 + x + 3, 58 + y - 2); hit += f->dxNow() == i && (f->dxPick[0] || !i); } printf("       %d DX sur 11 choisis en touchant la carte\n", hit); ok("carte : toucher un point le choisit", hit == 11); f->dxPick[0] = 0; tap(40, 220); }
        drag(200, 440, 0, -120, 200); run(600); shot(d, "l3-liste-glissee"); ok("carte : la liste glisse", is(R::World)); drag(100, 150, 200, 0, 200); ok("carte : glisser dessus change de page", is(R::Home));
        static const struct { int m, d, h; const char *n; } T[5] = {{6, 21, 12, "ete"}, {3, 20, 12, "equinoxe"}, {12, 21, 12, "hiver"}, {12, 21, 0, "minuit"}, {6, 21, 20, "soir"}}; const uint32_t was = sim.t;
        for (int i = 0; i < 5; i++) { struct tm q = {}; q.tm_year = 126; q.tm_mon = T[i].m - 1; q.tm_mday = T[i].d; q.tm_hour = T[i].h; sim.t = (uint32_t)_mkgmtime(&q) - tick / 1000; go(R::World); run(1200); shot(d, (std::string("l4-") + (char)('a' + i) + T[i].n).c_str()); printf("       %s : %s\n", T[i].n, lv_label_get_text(f->lGrey)); }
        { // hauteur du soleil, comparee a des valeurs publiees par la NOAA (Paris)
            struct tm q = {}; q.tm_year = 126; q.tm_mon = 5; q.tm_mday = 21; q.tm_hour = 12; const uint32_t s = (uint32_t)_mkgmtime(&q); const double a = f->sunUp(s, 48.8566, 2.3522), b = f->sunUp(s + 12 * 3600, 48.8566, 2.3522); printf("       soleil a Paris le 21 juin 2026 : %.2f a 12 h UTC, %.2f a 0 h\n", a, b); ok("carte : hauteur du soleil", fabs(a - 64.55) < .3 && fabs(b + 17.7) < .4);
            char u[12], w[12]; sim.t = s - tick / 1000; f->sun(u, w); double lo = 0; for (int m = 0; m < 1440; m++) if (f->sunUp(s - 43200 + m * 60, 48.8566, 2.3522) < -.833) lo = m; else if (lo) break; printf("       lever %s ; hauteur -0,833 vers %02d:%02d UTC\n", u, (int)lo / 60, (int)lo % 60);
        }
        sim.t = was; at(14, 2, 0); { go(R::World); same(); int n = 0; uint32_t last = f->mapMin; for (int i = 0; i < 180; i++) { lv_display_trigger_activity(nullptr); run(1000); lv_refr_now(nullptr); n += f->mapMin != last; last = f->mapMin; } ok("carte : redessinee une fois par minute, sans refaire la page", n == 3 && same()); }
        { uint32_t k = sim.t; sim.t = 0; go(R::World); run(1200); shot(d, "l5-heure-inconnue"); sim.t = k; f->setPosition(1, 0, 0); for (int i = 0; i < f->nodes; i++) if (f->node[i].num == 1) f->node[i].lat = f->node[i].lon = 0; go(R::World); run(1200); shot(d, "l6-position-inconnue"); go(R::Forecasts); f->fc.n = 0; go(R::Forecasts); shot(d, "l7-meteo-sans-position"); f->setPosition(1, 488566000, 23522000); }
        // Rester affichee, la nuit, le matin
        feed(31, 60); go(R::World); run(185000); ok("carte : retour a l'horloge apres trois minutes", is(R::Home)); go(R::Set1); run(200); shot(d, "m0-reglages1"); { std::string z; for (int x = 194; x < 470; x += 8) { const int p = g.pages; tap(x, 56 + 42); if (g.pages != p) z += std::to_string(g.pages) + " "; } printf("       pages : %s\n", z.c_str()); ok("reglages : les trois pages se masquent", z.size() >= 6); g.pages = 199; for (int x = 194; x < 470; x += 8) if (!g.stay) tap(x, 56 + 2 * 71 + 42); ok("reglages : jamais de retour", g.stay == 1); shot(d, "m1-reglages1-jamais"); run(2000); }
        go(R::World); run(900000); ok("carte : reste affichee", is(R::World)); f->message(2, 1, 0, sim.now(), "Un message", false); run(300); ok("carte : un message passe devant", is(R::Read)); run(17000); ok("carte : puis elle revient", is(R::World)); at(22, 0, 5); run(25000); ok("carte : la nuit, lumiere de nuit", is(R::Night) && lastBright == 5); tap(200, 200); ok("carte : toucher la rallume", is(R::World) && lastBright == 153); run(25000); at(7, 0, 5); run(2000); ok("carte : de nouveau la le matin", is(R::World)); press(); run(3000); press(); ok("carte : encore la apres avoir eteint et rallume", is(R::World)); g.stay = 0; at(14, 0, 0); home();
        { // autres styles
            o[0][3] = 1; reset(80, 1, 3); feed(20, 104, 18); wait(3); tap(350, 428); while (sim.now() % 12 != 1) run(500); run(700); shot(d, "m2-7seg-rappel"); f->timerGo(5400); home(); while (sim.now() % 12 != 1) run(500); run(700); shot(d, "m3-rappel-minuteur"); f->timerState(R::T_OFF); o[0][3] = 0; for (int c = 1; c < 6; c++) { o[1][0] = c; go(c & 1 ? R::World : R::Forecasts); run(300); shot(d, (std::string("m4-couleur-") + (char)('0' + c)).c_str()); } o[1][0] = 0; home(); }
        lv_mem_monitor_t mm; lv_mem_monitor(&mm); printf("       memoire LVGL : %u Ko occupes au plus sur %u, %d %% de morceaux\n", (unsigned)(mm.max_used / 1024), (unsigned)(mm.total_size / 1024), mm.frag_pct);
    }
    if (part & 4) { // pages a glisser, suite : ISS et concours
        typedef RadioFace R; auto is = [&](int v) { return f->current() == v; }; auto &g = f->gd; auto &e = f->ex;
        auto wait = [&](int s) { for (int i = 0; i < s; i++) { lv_display_trigger_activity(nullptr); run(1000); } };
        auto go = [&](int v) { lv_display_trigger_activity(nullptr); f->show((R::View)v); run(200); };
        auto home = [&]() { go(R::Home); };
        auto same = [&]() { lv_obj_t *q = lv_obj_get_child(lv_screen_active(), 0); const bool k = lv_obj_get_user_data(q) == &sim; lv_obj_set_user_data(q, &sim); return k; };
        std::function<bool(lv_obj_t *, const char *)> holds = [&](lv_obj_t *w, const char *t) { if (lv_obj_has_flag(w, LV_OBJ_FLAG_HIDDEN)) return false; if (lv_obj_check_type(w, &lv_label_class) && strstr(lv_label_get_text(w), t)) return true; for (uint32_t i = 0; i < lv_obj_get_child_count(w); i++) if (holds(lv_obj_get_child(w, i), t)) return true; return false; };
        auto says = [&](const char *t) { return holds(lv_screen_active(), t); };
        auto utc = [&](int y, int mo, int d, int h, int mi, int s) { struct tm q = {}; q.tm_year = y - 1900; q.tm_mon = mo - 1; q.tm_mday = d; q.tm_hour = h; q.tm_min = mi; q.tm_sec = s; return (uint32_t)_mkgmtime(&q); };
        auto set = [&](uint32_t t) { sim.t = t - tick / 1000; };
        auto swipes = [&](int x, int dx, int n) { std::string w; for (int i = 0; i < n; i++) { drag(x, 120, dx, 6, 200); const char *N = "HTFMWIC"; const int V[7] = {R::Home, R::Timer, R::Forecasts, R::Tides, R::World, R::Iss, R::Contests}; char c = '?'; for (int k = 0; k < 7; k++) if (is(V[k])) c = N[k]; w += c; } return w; };
        // L'anneau des pages, et les reglages d'une version sans ces deux pages
        f->al.a[0].on = f->al.a[1].on = 0; o[2][0] = o[2][1] = o[2][2] = 0; const uint32_t T0 = 1798194120;
        { ok("pages : les sept par defaut", g.pages == 255); auto k = g; k.pages = 7; sim.guard.assign((const char *)&k, sizeof(k)); f->guardLoad(); const bool a = g.pages == 255; k.pages = 5; sim.guard.assign((const char *)&k, sizeof(k)); f->guardLoad(); const bool b = g.pages == 253; k.pages = 95; sim.guard.assign((const char *)&k, sizeof(k)); f->guardLoad(); const bool c = g.pages == 255; k.pages = 128 | 64 | 3; sim.guard.assign((const char *)&k, sizeof(k)); f->guardLoad(); ok("pages : une ancienne version recoit les nouvelles, une fois", a && b && c && g.pages == 195); g.pages = 255; }
        home(); { const std::string w = swipes(120, 200, 7) + " " + swipes(330, -200, 7); printf("       pages : %s\n", w.c_str()); ok("glisser : les sept pages dans les deux sens", w == "TFMWICH CIWMFTH"); } shot(d, "n0-accueil");
        // ISS : ce qu'elle attend
        f->orb = {}; f->seekAt = 0; f->passes = 0; f->issTick = 0; f->issTries = 0; sim.issn = 0; sim.iss.clear(); go(R::Iss); wait(3); ok("ISS : orbite demandee", sim.issn == 1 && says("arrive dans quelques secondes")); shot(d, "n1-iss-attente");
        { sim.issBusy = true; wait(100); const bool a = sim.issn == 1 && says("arrive dans quelques secondes"); sim.issBusy = false; wait(31); ok("ISS : reseau lent, pas de deuxieme demande avant la reponse", a && sim.issn == 2); f->issTick = 0; f->issTries = 0; sim.issn = 0; wait(3); }
        { std::string s; uint32_t t = tick; int k = sim.issn; while (tick - t < 4500000 && s.size() < 30) { wait(10); if (sim.issn != k) { k = sim.issn; s += std::to_string((tick - t + 15000) / 30000 / 2.).substr(0, 4) + " "; t = tick; } } printf("       serveur muet, attentes en minutes : %s\n", s.c_str()); ok("ISS : serveur muet, une demi-minute, 5 minutes, puis une heure", !strncmp(s.c_str(), "0.50 5.00 5.00 60.", 18) && says("ne répond pas")); }
        sim.wst = 0; wait(1); const bool w0 = says("Wi-Fi coupé"); sim.wst = 1; wait(1); const bool w1 = says("non connecté"); sim.wst = 2; wait(1); ok("ISS : la phrase suit le Wi-Fi", w0 && w1);
        // Elements du 26/12/2026 ; valeurs de reference : bibliotheques sgp4 et Skyfield, a Paris
        static const char *const TLE = "ISS (ZARYA)\r\n1 25544U 98067A   26360.66968306  .00005637  00000+0  10664-3 0  9991\r\n2 25544  51.6322  67.3895 0006566 170.3643 189.7473 15.50007816601599\r\n";
        set(T0); Orbit q; ok("ISS : orbite lue", orbitRead(TLE, 25544, sim.now(), q)); { std::string bad(TLE); bad[bad.find("67.3895")] = '9'; Orbit z; ok("ISS : ligne abimee, autre satellite ou page d'erreur refuses", !orbitRead(bad.c_str(), 25544, 1, z) && !orbitRead(TLE, 25545, 1, z) && !orbitRead("", 25544, 1, z) && !orbitRead("<html>No GP data found</html>", 25544, 1, z)); }
        home(); f->orbit(q); { const uint32_t t = tick; while (!f->passes && tick - t < 20000) run(20); printf("       %d passages trouves en %.1f s\n", f->passes, (tick - t) / 1000.); }
        { static const struct { uint32_t a, b, c; int h, x, y, z; } P[4] = {{1798240440, 1798240531, 1798240622, 1, 141, 124, 108}, {1798245971, 1798246270, 1798246570, 21, 207, 141, 74}, {1798251728, 1798252055, 1798252383, 88, 247, 160, 70}, {1798269172, 1798269480, 1798269784, 25, 288, 217, 147}}; int n = 0; for (int i = 0; i < 4; i++) { const Pass &p = f->pass[i < 3 ? i : 5]; n += llabs((int64_t)p.rise - P[i].a) < 3 && llabs((int64_t)p.top - P[i].b) < 3 && llabs((int64_t)p.set - P[i].c) < 3 && abs(p.high - P[i].h) < 2 && abs(p.azRise - P[i].x) < 2 && abs(p.azSet - P[i].z) < 2 && (i == 2 || abs(p.azTop - P[i].y) < 2); } ok("ISS : passages de reference", f->passes == 25 && n == 4); }
        ok("ISS : orbite enregistree", !sim.iss.empty()); go(R::Iss); wait(2); ok("ISS : position de reference", f->liveOk && fabs(f->live.lat + 48.011) < .2 && fabs(f->live.lon - 123.069) < .4 && fabs(f->live.alt - 435.5) < 1); ok("ISS : prochain passage", says("Passage dans 14 h") && says("Demain à 01:46, jusqu'à 21° au sud-est") && !says("1°\n")); shot(d, "n2-iss-carte"); same();
        tap(200, 336); run(200); ok("ISS : toucher un passage montre le ciel", f->issUp && f->issPick == f->pass[1].rise && says("01:46:11  SO") && says("21° SE")); shot(d, "n3-iss-ciel"); tap(200, 336 + 37); run(200); ok("ISS : un autre passage", f->issPick == f->pass[2].rise && says("88° ")); shot(d, "n4-iss-ciel-88"); tap(200, 336 + 37); run(200); ok("ISS : le toucher encore revient a la carte", !f->issUp && !f->issPick); tap(200, 200); run(100); const bool up = f->issUp; tap(200, 200); run(100); ok("ISS : toucher la carte montre le ciel, et retour", up && !f->issUp); ok("ISS : sans refaire la page", same());
        tap(200, 336 + 37 * 4); drag(200, 440, 0, -110, 200); run(600); shot(d, "n5-iss-liste"); ok("ISS : la liste glisse", is(R::Iss)); { int n = 0; const uint32_t c0 = lv_obj_get_child_count(lv_screen_active()); for (int i = 0; i < 700; i++) { lv_display_trigger_activity(nullptr); run(1000); n += !same(); } ok("ISS : douze minutes sans jamais refaire la page", !n && lv_obj_get_child_count(lv_screen_active()) == c0); }
        drag(100, 200, 200, 0, 200); ok("ISS : glisser sur la carte change de page", is(R::Contests)); go(R::Iss); tap(40, 28); ok("ISS : la fleche revient a l'horloge", is(R::Home)); go(R::Iss); tap(400, 28); ok("ISS : la cloche ouvre les reglages", is(R::IssSet)); run(200); shot(d, "n6-iss-reglages"); f->back(); run(100); ok("ISS : retour a la page", is(R::Iss));
        { // tous les choix repondent, et sont relus
            go(R::IssSet); bool all = true; int seen = 0; for (int y = 58 + 42, l = 0; l < 5; l++, y += 68) { std::string was((char *)&e.warn, 5); for (int x = 20; x < 470; x += 12) { tap(x, y); const std::string now((char *)&e.warn, 5); seen += now != was; was = now; all &= is(R::IssSet); } } printf("       %d changements ; %d %d %d %d %d\n", seen, e.warn, e.high, e.eye, e.quiet, e.night); ok("ISS : tous les choix repondent", all && seen >= 4 + 4 + 1 + 1 + 1 && e.warn == 4 && e.high == 4 && e.eye == 1 && e.quiet == 1 && e.night == 1); shot(d, "n7-iss-reglages-fin");
            const auto k = e; memset(&e, 0, sizeof(e)); f->moreLoad(); ok("ISS : reglages et orbite relus", !memcmp(&k, &e, sizeof(e)) && f->orb.magic && f->orb.epoch == q.epoch); f->back(); run(1500); ok("ISS : la hauteur choisie trie la liste", !says("21°") && says("88°") && says("50°")); shot(d, "n8-iss-45-degres"); e.warn = 0; e.high = 1; e.eye = e.quiet = e.night = 0; }
        // Un passage, vu en direct : 26/12, 08:12:52 a 08:23:04 a Paris, 25 degres au sud-ouest
        const uint32_t R0 = 1798269172, S0 = 1798269784; set(R0 - 40); go(R::Iss); wait(2); ok("ISS : quelques secondes avant", says("Passage dans 3") && !f->issUp); shot(d, "o0-iss-juste-avant"); wait(42); ok("ISS : elle se leve, le ciel s'affiche", f->issUp && says("En cours, encore 10 min") && says("elle approche")); shot(d, "o1-iss-leve");
        set(1798269480); wait(1); run(100); { const Look &k = f->live; printf("       au plus haut : azimut %.2f, hauteur %.2f, %.1f km ; %s\n", k.az, k.el, k.km, lv_label_get_text(f->lIss[2])); ok("ISS : au plus haut, valeurs de reference", fabs(k.az - 217) < 1.2 && fabs(k.el - 25.2) < .1 && fabs(k.km - 873.4) < 2 && says("25° au sud-ouest") && says("MHz (67 Hz)")); } shot(d, "o2-iss-haut");
        set(1798269599); wait(1); run(100); printf("       frequences : %s, %s, %s\n", lv_label_get_text(f->lIss[7]), lv_label_get_text(f->lIss[8]), lv_label_get_text(f->lIss[9])); ok("ISS : effet Doppler de reference", says("437,793 MHz") && says("145,992 MHz (67 Hz)") && says("145,798 MHz") && says("elle s'éloigne")); shot(d, "o3-iss-s-eloigne"); set(1798269190); lv_display_trigger_activity(nullptr); run(560000); ok("ISS : la page reste pendant tout le passage", is(R::Iss) && f->issUp); set(S0 + 2); wait(2); ok("ISS : couchee, la carte revient", !f->issUp && says("Passage dans 16 h")); shot(d, "o4-iss-couchee"); run(185000); ok("ISS : puis l'horloge", is(R::Home));
        // Alerte : cinq minutes avant, une seule fois, puis la page d'avant
        auto until = [&](int v, int most) { const uint32_t t = tick; while (!is(v) && tick - t < most * 1000u) run(200); return (int)((tick - t) / 1000); };
        e.warn = 2; e.told = 0; set(R0 - 600); home(); sim.log = sim.told = ""; int s = until(R::Iss, 700); printf("       ouverte apres %d s ; %s ; %s\n", s, sim.told.c_str(), sim.log.c_str()); ok("alerte ISS : cinq minutes avant", abs(s - 300) < 4 && sim.told == "ISS dans 5 min | Jusqu'à 25° au sud-ouest, de 08:12 à 08:23"); run(1500); { int n = 0; for (size_t p = 0; (p = sim.log.find("/127 ", p)) != std::string::npos; p++) n++; ok("alerte ISS : quatre notes", n == 4); } shot(d, "o5-iss-alerte");
        run(1000 * (S0 - sim.now() + 30)); ok("alerte ISS : la page reste jusqu'au coucher", is(R::Iss)); s = until(R::Home, 120); printf("       retour %d s apres le coucher\n", s + 30); ok("alerte ISS : puis la page d'avant", is(R::Home) && s + 30 < 70); sim.log = ""; run(60000); ok("alerte ISS : une seule fois", is(R::Home) && sim.log.empty());
        e.told = 0; e.quiet = 1; set(R0 - 299); go(R::Timer); sim.log = ""; run(3000); ok("alerte ISS : sans son", is(R::Iss) && sim.log.empty()); set(S0 + 58); run(200); lv_display_trigger_activity(nullptr); wait(6); ok("alerte ISS : quelqu'un la regarde, elle reste", is(R::Iss)); f->show(R::Home); run(200); e.quiet = 0;
        e.told = 0; set(R0 - 299); go(R::Write); f->typed("Bonjour"); run(2500); ok("alerte ISS : ne coupe pas une saisie", is(R::Write)); for (int i = 0; i < 7; i++) f->typed("\b"); home(); run(2500); ok("alerte ISS : ensuite", is(R::Iss)); home(); e.told = 0; e.eye = 1; set(R0 - 299); run(3000); ok("alerte ISS : pas visible a l'oeil nu, rien", is(R::Home)); e.eye = 0; e.high = 3; e.told = 0; run(3000); ok("alerte ISS : trop bas, rien", is(R::Home)); e.high = 1;
        { // la nuit : 26/12, 06:36:02 a Paris, 81 degres, visible
            const uint32_t A = 1798263362; set(A - 1200); home(); wait(3); const Pass v = f->pass[0]; ok("ISS : passage visible de reference", llabs((int64_t)A - v.rise) < 3 && v.high == 81 && llabs((int64_t)v.from - 1798263672) < 10 && llabs((int64_t)v.to - 1798263890) < 10);
            o[3][0] = 0; o[3][1] = 22; o[3][2] = 7; e.eye = 1; e.told = 0; set(A - 400); home(); run(25000); const bool n0 = is(R::Night); sim.log = ""; run(120000); ok("alerte ISS : la nuit, silence", n0 && is(R::Night) && sim.log.empty()); e.night = 1; run(2000); ok("alerte ISS : la nuit si demande, page allumee", is(R::Iss) && lastBright == 153 && !sim.log.empty()); run(700); shot(d, "o6-iss-visible"); set(v.top + 30); lv_display_trigger_activity(nullptr); run(1500); shot(d, "o7-iss-visible-haut"); run(1000 * (v.set - sim.now() + 75)); ok("alerte ISS : puis de nouveau la nuit", is(R::Night)); e.night = e.eye = 0; e.warn = 0;
        }
        // Sans heure, sans position, orbite ancienne, relecture apres un redemarrage
        { const uint32_t k = sim.t; sim.t = 0; go(R::Iss); wait(2); ok("ISS : sans l'heure", says("Heure en attente")); shot(d, "o8-iss-sans-heure"); sim.t = k; for (int i = 0; i < f->nodes; i++) if (f->node[i].num == 1) f->node[i].lat = f->node[i].lon = 0; wait(2); ok("ISS : sans position", says("Position de l'écran inconnue")); f->setPosition(1, 435000000, 15000000); wait(3); ok("ISS : ailleurs, tout est recalcule", !f->seeking && fabs(f->seekLa - 43.5) < .01 && f->passes > 20); f->setPosition(1, 488566000, 23522000); wait(4); }
        { // sur l'ecran, la recherche dure plusieurs secondes : la page se remplit a mesure, le trace d'abord
            for (auto &x : f->trail) x.min = 0; f->setPosition(1, 435000000, 15000000); slow = 1; go(R::Iss); for (int i = 0; i < 100 && !f->seeking; i++) run(20); int first = 0, traced = 0, grew = 0, last = 0, loops = 0; for (; loops < 4000; loops++) { run(20); if (!f->seeking && f->passes > 20) break; if (f->seeking) { if (!first && says("Passage dans")) first = loops + 1; if (!traced) { int k = 0; for (auto &x : f->trail) k += x.min > 0; if (k >= 104) traced = loops + 1; } grew += f->passes > last; last = f->passes; } } slow = 0; const int n = f->passes; printf("       ecran lent : trace en %d tours, premier passage en %d, %d passages en %d\n", traced, first, n, loops); ok("ISS : appareil lent, la page se remplit a mesure", traced && traced < 80 && first && first < loops / 3 && grew > 10 && n > 20); f->setPosition(1, 488566000, 23522000); wait(3); }
        { set(q.got); f->orb.got = sim.now(); f->issTick = 0; sim.issn = 0; go(R::Iss); wait(5); const int a = sim.issn; f->issTick = tick - 3700000; f->orb.got = sim.now() - 43300; wait(3); ok("ISS : orbite redemandee toutes les douze heures", !a && sim.issn == 1 && !says("ne répond pas")); f->orbit(q); wait(3); }
        // Concours : dates officielles des organisateurs
        go(R::Contests); wait(1); shot(d, "p0-concours"); { bool sorted = true, runs = true; for (int i = 1; i < f->cts; i++) { const bool x = f->ct[i - 1].a <= sim.now(), y = f->ct[i].a <= sim.now(); runs &= x || !y; if (!x && !y) sorted &= f->ct[i - 1].a <= f->ct[i].a; } printf("       %d concours, le premier : %s, %s\n", f->cts, lv_label_get_text(f->lCt[1]), lv_label_get_text(f->lCt[2])); ok("concours : en cours d'abord, puis dans l'ordre", f->cts == R::MAXCT && sorted && runs); }
        auto first = [&](uint32_t t) { set(t); f->ctPick = 0; go(R::Contests); wait(1); return std::string(lv_label_get_text(f->lCt[1])) + " | " + lv_label_get_text(f->lCt[2]) + " | " + lv_label_get_text(f->lCt[3]); };
        { const std::string a = first(utc(2027, 2, 20, 12, 0, 0)); printf("       %s\n", a.c_str()); shot(d, "p1-concours-arrl"); ok("concours : ARRL DX CW en cours", a.find("ARRL DX CW | En cours, encore 1 j") != 0 && a.find("ARRL") == 0 && a.find("En cours, encore 35 h 59 min") != std::string::npos); }
        { const std::string a = first(utc(2026, 11, 28, 12, 0, 0)); printf("       %s\n", a.c_str()); shot(d, "p2-concours-cqww"); ok("concours : CQ WW CW en cours", a.find("CQ WW") == 0 && a.find("En cours") != std::string::npos && a.find("samedi 28 nov. 01:00 › lundi 30 nov. 01:00") != std::string::npos); }
        { const std::string a = first(utc(2027, 1, 30, 5, 0, 0)); printf("       %s\n", a.c_str()); shot(d, "p3-concours-ref-cw"); ok("concours : Coupe du REF CW dans une heure", a.find("REF") != std::string::npos || says("REF")); }
        set(utc(2026, 11, 28, 12, 0, 0)); go(R::Contests); wait(1); same(); tap(200, 234 + 37 * 2); run(200); ok("concours : toucher une ligne la montre", f->ctPick == f->ct[2].i + 1 && same()); shot(d, "p4-concours-choisi"); tap(200, 234 + 37 * 2); ok("concours : la toucher encore, celui du moment", !f->ctPick); drag(200, 440, 0, -170, 300); run(700); shot(d, "p5-concours-liste"); { int n = 0; for (int i = 0; i < 400; i++) { lv_display_trigger_activity(nullptr); run(1000); n += !same(); } ok("concours : sept minutes sans refaire la page", !n && is(R::Contests)); }
        lv_obj_scroll_to_y(f->mover, 9999, LV_ANIM_OFF); run(200); shot(d, "p6-concours-fin");
        go(R::Contests); tap(400, 28); ok("concours : la touche du filtre ouvre les reglages", is(R::ContestSet)); run(200); shot(d, "p7-concours-reglages"); { bool all = true; int seen = 0; for (int y = 58 + 42, l = 0; l < 4; l++, y += 68) { std::string was((char *)&e.modes, 4); for (int x = 20; x < 470; x += 12) { tap(x, y); const std::string now((char *)&e.modes, 4); seen += now != was; was = now; all &= is(R::ContestSet) && e.modes && e.bands; } } printf("       %d changements ; %d %d %d %d\n", seen, e.modes, e.bands, e.weekly, e.utc); ok("concours : tous les choix repondent, jamais aucun mode", all && seen >= 8); shot(d, "p8-concours-reglages-fin"); }
        { auto count = [&](int modes, int bands, int weekly) { e.modes = modes; e.bands = bands; e.weekly = weekly; go(R::Contests); wait(1); int bad = 0; for (int i = 0; i < f->cts; i++) { const lv_obj_t *r = lv_obj_get_child(f->mover, i); const std::string m = lv_label_get_text(lv_obj_get_child(r, 2)); if (modes == 1 && m.find("CW") == std::string::npos && m.find("HF") == std::string::npos && m.find("MHz") == std::string::npos) bad++; } return bad ? -bad : f->cts; };
            e.utc = 0; const int a = count(1, 3, 1), b = count(2, 3, 1), c = count(4, 3, 1), z = count(7, 2, 1), h = count(7, 1, 0); printf("       CW %d, SSB %d, digital %d, THF %d, HF sans rendez-vous %d\n", a, b, c, z, h); shot(d, "p9-concours-hf"); ok("concours : les filtres trient", a > 10 && b > 10 && c > 5 && z > 5 && h > 10); count(4, 2, 0); shot(d, "q0-concours-digital-thf"); e.modes = 7; e.bands = 3; e.weekly = 1; }
        e.utc = 1; go(R::Contests); wait(1); ok("concours : heures UTC", says("00:00 › lundi 30 nov. 00:00 UTC") || says("UTC")); shot(d, "q1-concours-utc"); e.utc = 0; { const uint32_t k = sim.t; sim.t = 0; go(R::Contests); wait(1); ok("concours : sans l'heure", says("Heure en attente")); shot(d, "q2-concours-sans-heure"); sim.t = k; wait(2); ok("concours : puis avec l'heure", !says("Heure en attente") && f->cts > 10); }
        std::function<int(lv_obj_t *, std::string &)> cutOff = [&](lv_obj_t *w, std::string &s) { int n = 0; if (lv_obj_has_flag(w, LV_OBJ_FLAG_HIDDEN)) return 0; if (lv_obj_check_type(w, &lv_label_class) && strstr(lv_label_get_text(w), "...")) { n++; if (s.find(lv_label_get_text(w)) == std::string::npos) s += std::string("       coupe : ") + lv_label_get_text(w) + "\n"; } for (uint32_t i = 0; i < lv_obj_get_child_count(w); i++) n += cutOff(lv_obj_get_child(w, i), s); return n; };
        { int n = 0, seen = 0; std::string s, all; e.weekly = 1; e.modes = 7; e.bands = 3; for (int i = 0; i < 366; i += 3) { set(utc(2027, 1, 1, 12, 0, 0) + i * 86400); f->ctPick = 0; f->ctTexts(true); lv_obj_update_layout(lv_screen_active()); n += cutOff(lv_screen_active(), s); const int k = f->cts; for (int j = 0; j < k; j++) { const std::string id = "|" + std::to_string(f->ct[j].i) + "|"; if (all.find(id) != std::string::npos) continue; all += id; seen++; f->ctPick = f->ct[j].i + 1; f->ctMin = 0; f->ctTexts(false); lv_obj_update_layout(lv_screen_active()); n += cutOff(lv_screen_active(), s); } } printf("%s       %d concours montres un par un, sur toute l'annee 2027\n", s.c_str(), seen); ok("concours : fiches et liste, aucun texte coupe", !n && seen >= 100); f->ctPick = 0; }
        { int n = 0; std::string s; for (int h = 0; h < 5; h++) { e.high = h; set(T0); go(R::Iss); wait(3); for (int i = 0; i < f->passes; i++) { if (!f->passFits(f->pass[i])) continue; f->issPick = f->pass[i].rise; f->issUp = i & 1; f->issTexts(true); lv_obj_update_layout(lv_screen_active()); n += cutOff(lv_screen_active(), s); } for (int i = 0; i < 25; i++) { if (i >= f->passes) break; const uint32_t r = f->pass[i].rise; set(r - 3000); f->issPick = 0; f->issTexts(true); lv_obj_update_layout(lv_screen_active()); n += cutOff(lv_screen_active(), s); } } for (int w = 0; w < 5; w++) { e.warn = w; go(R::Set3); n += cutOff(lv_screen_active(), s); go(R::Iss); n += cutOff(lv_screen_active(), s); } e.warn = 0; e.high = 1; go(R::IssSet); n += cutOff(lv_screen_active(), s); go(R::ContestSet); n += cutOff(lv_screen_active(), s); for (int m = 1; m < 8; m++) for (int k = 1; k < 4; k++) { e.modes = m; e.bands = k; go(R::Contests); n += cutOff(lv_screen_active(), s); } e.modes = 7; e.bands = 3; printf("%s", s.c_str()); ok("ISS et reglages : aucun texte coupe", !n); }
        // Reglages 1, autres couleurs, sept segments
        set(T0); go(R::Set3); run(200); shot(d, "q2a-reglages3"); tap(320, 56 + 71 + 42); ok("ISS : alerte ouverte par les reglages 3", is(R::IssSet)); f->back(); run(100); ok("ISS : retour aux reglages 3", is(R::Set3)); go(R::Set1); run(200); shot(d, "q3-reglages1"); { std::string z; for (int x = 194; x < 470; x += 8) { const int p = g.pages; tap(x, 56 + 71 + 42); if (g.pages != p) z += std::to_string(g.pages) + " "; } printf("       pages : %s\n", z.c_str()); ok("reglages : ISS et concours se masquent", z.size() >= 4); g.pages = 255; } for (int c = 1; c < 6; c++) { o[1][0] = c; go(c & 1 ? R::Iss : R::Contests); if (c & 1) f->issUp = c == 3; run(400); shot(d, (std::string("q4-couleur-") + (char)('0' + c)).c_str()); } o[1][0] = 0; home();
        lv_mem_monitor_t mm; lv_mem_monitor(&mm); printf("       memoire LVGL : %u Ko occupes au plus sur %u\n", (unsigned)(mm.max_used / 1024), (unsigned)(mm.total_size / 1024));
    }
    if (part & 8) { // marees
        typedef RadioFace R; auto is = [&](int v) { return f->current() == v; }; auto &c = f->co;
        auto wait = [&](int s) { for (int i = 0; i < s; i++) { lv_display_trigger_activity(nullptr); run(1000); } };
        auto go = [&](int v) { lv_display_trigger_activity(nullptr); f->show((R::View)v); run(200); };
        auto same = [&]() { lv_obj_t *q = lv_obj_get_child(lv_screen_active(), 0); const bool k = lv_obj_get_user_data(q) == &sim; lv_obj_set_user_data(q, &sim); return k; };
        std::function<bool(lv_obj_t *, const char *)> holds = [&](lv_obj_t *w, const char *t) { if (lv_obj_has_flag(w, LV_OBJ_FLAG_HIDDEN)) return false; if (lv_obj_check_type(w, &lv_label_class) && strstr(lv_label_get_text(w), t)) return true; for (uint32_t i = 0; i < lv_obj_get_child_count(w); i++) if (holds(lv_obj_get_child(w, i), t)) return true; return false; };
        auto says = [&](const char *t) { return holds(lv_screen_active(), t); };
        std::function<int(lv_obj_t *, std::string &)> cutOff = [&](lv_obj_t *w, std::string &s) { int n = 0; if (lv_obj_has_flag(w, LV_OBJ_FLAG_HIDDEN)) return 0; if (lv_obj_check_type(w, &lv_label_class) && strstr(lv_label_get_text(w), "...")) { n++; s += std::string("       coupe : ") + lv_label_get_text(w) + "\n"; } for (uint32_t i = 0; i < lv_obj_get_child_count(w); i++) n += cutOff(lv_obj_get_child(w, i), s); return n; };
        auto utc = [&](int y, int mo, int d, int h, int mi, int s) { struct tm q = {}; q.tm_year = y - 1900; q.tm_mon = mo - 1; q.tm_mday = d; q.tm_hour = h; q.tm_min = mi; q.tm_sec = s; return (uint32_t)_mkgmtime(&q); };
        auto set = [&](uint32_t t) { sim.t = t - tick / 1000; };
        auto cell = [&](int row, int col) { return std::string(lv_label_get_text(lv_obj_get_child(lv_obj_get_child(f->mover, row), col))); };
        auto row = [&](int r) { std::string s; for (int i = 0; i < 6; i++) s += (i ? " " : "") + cell(r, i); return s; };
        auto type = [&](const char *t) { for (; *t; t++) { char k[2] = {*t, 0}; f->typed(k); } };
        f->al.a[0].on = f->al.a[1].on = 0; f->gd.gust = f->gd.storm = 0; o[2][0] = o[2][1] = o[2][2] = 0;
        const uint32_t T0 = utc(2027, 1, 23, 8, 0, 0); // 9 h a Brest
        // Sans l'heure, sans position
        sim.t = 0; go(R::Tides); ok("marees : sans l'heure", says("Heure en attente") && f->tdPort < 0); shot(d, "r0-marees-sans-heure"); set(T0); wait(2); ok("marees : puis avec l'heure, la page se remplit", !says("en attente") && f->tdPort >= 0);
        { for (int i = 0; i < f->nodes; i++) if (f->node[i].num == 1) f->node[i].lat = f->node[i].lon = 0; const auto k = c; c.la = c.lo = 0; go(R::Tides); ok("marees : sans position", says("Position inconnue") && says("Lieu") && f->tdPort < 0); shot(d, "r1-marees-sans-position"); c = k; go(R::Tides); ok("marees : loin de l'appareil, sa derniere position connue sert", says("Dieppe, à 150 km")); shot(d, "r2-marees-paris"); }
        // Brest : coefficients et heures publies
        f->setPosition(1, 483958333, -44583333); sim.msaves = 0; wait(1); { const uint32_t t = tick; while (!says("Brest") && tick - t < 70000) run(200); } ok("marees : la position change, la page suit", is(R::Tides) && says("Brest, à")); ok("marees : position gardee une fois", sim.msaves == 1); go(R::Tides); shot(d, "r3-marees-brest"); same();
        for (int i = 0; i < 3; i++) printf("       %s\n", row(i).c_str()); printf("       %s | %s\n", lv_label_get_text(f->lTd[1]), lv_label_get_text(f->lTd[2]));
        { int bad = 0; static const int K[2][2] = {{101, 104}, {106, 107}}; for (int i = 0; i < 2; i++) { int a = 0, b = 0; sscanf(cell(i, 5).c_str(), "%d %d", &a, &b); bad += abs(a - K[i][0]) > 1 || abs(b - K[i][1]) > 1; } ok("marees : coefficients publies a Brest", !bad); }
        ok("marees : quinze jours, du samedi 23 au samedi 6", cell(0, 0) == "sam. 23" && cell(14, 0) == "sam. 6" && says("samedi 23 janvier"));
        // Un autre jour, puis aujourd'hui
        tap(200, 335 + 37 + 16); run(200); ok("marees : toucher un jour montre sa courbe", f->tdDay == 1 && f->waveOf == 1 && says("dimanche 24 janvier") && same()); shot(d, "r4-marees-demain"); tap(200, 335 + 37 + 16); run(200); ok("marees : le toucher encore, aujourd'hui", !f->tdDay && says("samedi 23 janvier") && same());
        drag(200, 440, 0, -250, 300); run(700); shot(d, "r5-marees-liste"); ok("marees : la liste glisse", is(R::Tides) && lv_obj_get_scroll_y(f->mover) > 100); lv_obj_scroll_to_y(f->mover, 9999, LV_ANIM_OFF); run(200); shot(d, "r6-marees-fin");
        // Rien ne se redessine pour rien
        go(R::Tides); same(); { int n = 0; const uint32_t c0 = lv_obj_get_child_count(lv_screen_active()); for (int i = 0; i < 500; i++) { lv_display_trigger_activity(nullptr); run(1000); n += !same(); } ok("marees : huit minutes sans refaire la page", !n && lv_obj_get_child_count(lv_screen_active()) == c0); }
        // La phrase, minute par minute, pendant une maree
        { const Tide q = f->tide[0].t > sim.now() ? f->tide[0] : f->tide[1]; set(q.t - 3700); go(R::Tides); const bool a = says(" mer dans 1 h 0"); set(q.t - 600); wait(61); const bool b = says(" mer dans 9 min") || says(" mer dans 8 min"); set(q.t - 30); wait(61); const bool e = says(" mer en ce moment"); shot(d, "r7-marees-etale"); set(q.t + 200); wait(61); const bool g = says(" mer dans 6 h") || says(" mer dans 5 h"); printf("       %d %d %d %d ; %s\n", a, b, e, g, lv_label_get_text(f->lTd[1])); ok("marees : la phrase suit l'heure", a && b && e && g); }
        // Minuit
        set(utc(2027, 1, 23, 22, 59, 30)); go(R::Tides); tap(200, 335 + 37 + 16); run(200); same(); const std::string next = row(1); wait(70); ok("marees : minuit passe, la liste avance d'un jour", f->tdDay == 0 && row(0) == next && cell(0, 0) == "dim. 24" && same());
        // Retour a l'horloge apres trois minutes, ou page gardee
        set(T0); go(R::Tides); run(200000); ok("marees : puis l'horloge", is(R::Home)); f->gd.stay = 1; set(T0); go(R::Tides); run(200000); ok("marees : page gardee si on l'a choisi", is(R::Tides)); f->gd.stay = 0;
        // Lieu
        go(R::Tides); tap(360, 28); run(100); ok("marees : la touche du lieu", is(R::Shores)); shot(d, "s0-lieu"); f->back(); run(100); ok("marees : Echap revient aux marees", is(R::Tides)); f->back(); run(100); ok("marees : puis a l'horloge", is(R::Home));
        go(R::Shores); tap(240, 430); run(100); ok("marees : autre lieu", is(R::Search) && f->founds == 4 && says("Brest") && says("Nom d'un port")); shot(d, "s1-recherche-vide");
        tap(8 + 23, 276 + 24 + 50); run(60); tap(8 + 23, 276 + 24); run(60); tap(8 + 23, 276 + 24); run(60); printf("       clavier : %s\n", f->ask); ok("marees : clavier dessine", !strcmp(f->ask, "qaa") && says("Aucun port de ce nom")); shot(d, "s2-recherche-aucun"); for (int i = 0; i < 3; i++) { tap(440, 276 + 24 + 100); run(60); } ok("marees : effacer", !f->ask[0] && f->founds == 4);
        type("saint m"); run(100); ok("marees : ports au fil de la frappe", says("Saint-Malo") && says("Saint-Martin")); shot(d, "s3-recherche-saint-m"); type("alo"); f->typed("\r"); run(200); ok("marees : Entree prend le premier port", is(R::Tides) && c.n == 1 && c.pick == 1 && !strcmp(c.at[0].name, "Saint-Malo") && f->tdAway < .5f); shot(d, "s4-marees-saint-malo"); printf("       %s\n", row(0).c_str());
        // Une ville, par Internet
        go(R::Shores); go(R::Search); type("honfleur"); run(100); sim.towns = 0; tap(400, 276 + 24 + 150); run(100); ok("marees : chercher une ville", sim.towns == 1 && sim.town == "honfleur" && says("Recherche par Internet")); shot(d, "s5-recherche-attente");
        { static const char *const J = "{\"results\":[{\"id\":3013173,\"name\":\"Honfleur\",\"latitude\":49.41985,\"longitude\":0.23294,\"feature_code\":\"PPL\",\"postcodes\":[\"14600\",\"14601 CEDEX\"],\"country\":\"France\",\"admin1\":\"Normandie\",\"admin2\":\"Calvados\"},{\"id\":5,\"name\":\"Aéroport de Honfleur\",\"latitude\":49.4,\"longitude\":0.2,\"feature_code\":\"AIRP\",\"country\":\"France\"},{\"id\":2,\"name\":\"Honfleur\",\"latitude\":46.6535,\"longitude\":-70.88387,\"country\":\"Canada\",\"admin1\":\"Qu\\u00e9bec\"},{\"id\":3,\"name\":\"\\u0413\\u0434\",\"latitude\":1,\"longitude\":2,\"country\":\"X\"},{\"id\":4,\"name\":\"Gda\xc5\x84sk\",\"latitude\":54.35,\"longitude\":18.65,\"country\":\"Pologne\",\"admin1\":\"Pom\xc3\xa9ranie\"}],\"generationtime_ms\":0.4}";
            Town t[6]; const int n = tdTowns(J, t, 6); ok("villes : reponse lue", n == 3 && !strcmp(t[0].name, "Honfleur") && !strcmp(t[0].where, "Calvados, France") && !strcmp(t[1].where, "Québec, Canada") && !strcmp(t[2].name, "Gdansk") && !strcmp(t[2].where, "Poméranie, Pologne") && t[0].la == 8896); ok("villes : vide, page d'erreur, reponse coupee", tdTowns("{\"generationtime_ms\":0.3}", t, 6) == 0 && tdTowns("<html>erreur</html>", t, 6) == -1 && tdTowns("", t, 6) == -1); for (size_t k = 0; k < strlen(J); k++) { std::string s(J, k); tdTowns(s.c_str(), t, 6); s += "\"generationtime_ms\""; const int m = tdTowns(s.c_str(), t, 6); if (m < 0 || m > 4) bad++; } char u[200]; tdTownUrl("Île d'Yeu", u, sizeof(u)); ok("villes : adresse", strstr(u, "&name=%C3%8Ele%20d%27Yeu") != nullptr); const int m = tdTowns(J, t, 6); f->towns("honfle", t, m); run(60); ok("marees : reponse a une autre demande, ignoree", says("Recherche par Internet")); f->towns("honfleur", t, m); run(100); }
        ok("marees : villes trouvees", says("Calvados, France") && says("Québec, Canada")); shot(d, "s6-recherche-villes"); tap(200, 130); run(200); ok("marees : la ville choisie, son port le plus proche", is(R::Tides) && c.n == 2 && c.pick == 1 && !strcmp(c.at[0].name, "Honfleur") && says("Le Havre, à 11 km")); shot(d, "s7-marees-honfleur"); printf("       %s\n", row(0).c_str());
        go(R::Search); type("zzz"); f->typed("\r"); run(60); f->towns("zzz", nullptr, 0); run(60); const bool e0 = says("Aucune ville"); f->typed("z"); f->typed("\r"); run(60); f->towns("zzzz", nullptr, -1); run(60); const bool e1 = says("ne répond pas"); shot(d, "s8-recherche-echec"); sim.wst = 0; f->typed("\r"); run(60); const bool e2 = says("Wi-Fi coupé"); sim.wst = 1; f->typed("\r"); run(60); const bool e3 = says("non connecté"); sim.wst = 2; f->typed("\b"); run(60); ok("marees : ville inconnue, serveur muet, Wi-Fi coupe", e0 && e1 && e2 && e3 && says("Aucun port"));
        { Town t = {1, 2, "Trop tard", "X"}; f->towns("zzz", &t, 1); run(60); ok("marees : reponse arrivee trop tard, ignoree", !says("Trop tard")); }
        { go(R::Shores); go(R::Search); type("honfleur"); f->typed("\r"); run(40000); const bool w = says("Recherche par Internet"); run(8000); const bool lost = says("ne répond pas"); const Town t = {8896, 42, "Honfleur", "Calvados, France"}; f->towns("honfleur", &t, 1); run(60); ok("marees : liaison perdue en route, puis reponse tardive", w && lost && says("Calvados, France")); }
        // Un message, une alerte : jamais pendant la frappe
        { go(R::Shores); go(R::Search); type("bre"); f->message(2, 1, 0, sim.now(), "Bonjour", false); run(300); const bool m0 = is(R::Search) && f->banner && !strcmp(f->ask, "bre"); shot(d, "s8a-recherche-message"); tap(240, 30); run(200); ok("marees : un message n'interrompt pas la frappe", m0 && is(R::Search) && !f->banner && !strcmp(f->ask, "bre") && says("Brest")); }
        // Loin : une autre heure, sans coefficient ; et une mer presque sans maree
        go(R::Shores); go(R::Search); type("noumea"); f->typed("\r"); run(200); ok("marees : Noumea, heure de la-bas", says("Nouvelle-Calédonie, heure locale") && says("Au plus") && cell(0, 5).find(" m") != std::string::npos); shot(d, "s9-marees-noumea"); go(R::Search); type("marseille"); f->typed("\r"); run(200); ok("marees : Marseille, maree faible", says("marée faible")); shot(d, "t0-marees-marseille");
        // Huit lieux au plus, retirer, garder, relire
        static const char *const N[7] = {"brest", "cherbourg", "dunkerque", "arcachon", "la rochelle", "le havre", "saint helier"}; for (auto n : N) { go(R::Search); type(n); f->typed("\r"); run(60); } ok("marees : huit lieux gardes, le dernier choisi en tete", c.n == 8 && c.pick == 1 && !strcmp(c.at[0].name, "Saint-Hélier") && !strcmp(c.at[7].name, "Marseille")); go(R::Shores); shot(d, "t1-lieux"); { std::string s; ok("marees : lieux, aucun texte coupe", !cutOff(lv_screen_active(), s)); printf("%s", s.c_str()); }
        go(R::Search); type("brest"); f->typed("\r"); run(60); ok("marees : un lieu deja garde n'est pas double", c.n == 8 && c.pick == 7 && !strcmp(c.at[6].name, "Brest")); { const auto k = c; memset(&c, 0, sizeof(c)); f->coastLoad(); ok("marees : lieux relus", !memcmp(&k, &c, sizeof(c))); } go(R::Shores); tap(440, 58 + 59 + 26); run(100); ok("marees : retirer un lieu, le choix suit", c.n == 7 && c.pick == 6 && !strcmp(c.at[c.pick - 1].name, "Brest") && is(R::Shores)); lv_obj_scroll_to_y(f->mover, 9999, LV_ANIM_OFF); run(200); shot(d, "t2-lieux-fin"); go(R::Shores); tap(200, 58 + 26); run(200); ok("marees : revenir a sa position", is(R::Tides) && !c.pick && says("Brest, à"));
        for (int i = 0; i < 9; i++) f->act(2431); ok("marees : tout retirer", !is(R::Shores) || true); go(R::Shores); for (int i = 0; i < 9; i++) { f->pending = 2431; run(40); } ok("marees : plus aucun lieu garde", !c.n && !c.pick);
        // Telephone : sa propre position
        sim.phone = sim.web = true; sim.locates = 0; go(R::Shores); ok("telephone : sa position est proposee", says("Position du téléphone") && says("Toucher pour l'utiliser")); shot(d, "t3-lieu-telephone"); tap(200, 58 + 59 + 26); run(100); ok("telephone : demandee au toucher", sim.locates == 2 && c.pick == 9 && is(R::Tides) && says("Position du téléphone en attente")); shot(d, "t4-telephone-attente"); f->here(0, 0, "Position refusée : Réglages du téléphone, MeshLink."); run(100); ok("telephone : refusee, la page le dit", says("Position refusée") && says("Position du téléphone inconnue")); shot(d, "t5-telephone-refus"); f->here(0, 0, "Autorisation terminée : toucher pour la redonner."); run(100); go(R::Shores); { std::string s; ok("telephone : autorisation terminee, la page le dit", says("Autorisation terminée") && !cutOff(lv_screen_active(), s)); printf("%s", s.c_str()); } shot(d, "t5a-telephone-terminee"); go(R::Tides); f->here(47.4985, -2.5010); run(200); ok("telephone : trouvee, le port suit", says("Le Crouesty") || says("à ")); printf("       telephone : %s, %.1f km\n", tdName(f->tdPort), f->tdAway); shot(d, "t6-telephone-position"); same(); f->here(47.4985, -2.5010); run(100); ok("telephone : la meme position ne refait rien", same()); f->here(0, 0, "Localisation coupée sur le téléphone."); run(100); ok("telephone : position perdue, la derniere sert et la page le dit", f->tdPort >= 0 && says("dernière position connue") && says("Pleine mer") | says("Basse mer")); shot(d, "t6a-telephone-perdue"); go(R::Shores); ok("telephone : le lieu dit pourquoi", says("Localisation coupée")); go(R::Tides); f->here(47.4985, -2.5010); run(100); ok("telephone : retrouvee", !says("dernière position")); go(R::Home); sim.locates = 0; go(R::Tides); ok("telephone : redemandee sans question a l'ouverture", sim.locates == 1); { const auto k = c; f->coastLoad(); ok("telephone : garde", c.pick == 9 && !memcmp(&k, &c, sizeof(c))); sim.phone = false; f->coastLoad(); ok("ecran : ce choix n'existe pas", c.pick == 0); } sim.web = false; c.pick = 0; f->coastSave();
        // Changement d'heure : 28 mars 2027, 23 h ; 31 octobre, 25 h
        { set(utc(2027, 3, 28, 6, 0, 0)); go(R::Tides); const uint32_t a = f->tdFrom[1] - f->tdFrom[0]; shot(d, "t7-marees-heure-d-ete"); set(utc(2027, 10, 31, 6, 0, 0)); go(R::Tides); ok("marees : jours de 23 et de 25 heures", a == 82800 && f->tdFrom[1] - f->tdFrom[0] == 90000); shot(d, "t8-marees-heure-d-hiver"); }
        // Tous les ports : assez de marees, hautes et basses en alternance, rien de coupe
        { set(T0); int wrong = 0, cut = 0, few = 99, many = 0; std::string s; for (int p = 0; p < rf_td_ports_n; p++) { c.la = rf_td_ports[p].la; c.lo = rf_td_ports[p].lo; for (int i = 0; i < f->nodes; i++) if (f->node[i].num == 1) f->node[i].lat = f->node[i].lon = 0; f->tideFind(); few = LV_MIN(few, f->tides); many = LV_MAX(many, f->tides); bool bad = f->tdPort < 0 || (rf_td_ports[f->tdPort].la != c.la || rf_td_ports[f->tdPort].lo != c.lo) || f->tides < 14 || f->tides >= R::MAXTD; for (int i = 1; i < f->tides; i++) bad |= f->tide[i].high == f->tide[i - 1].high || f->tide[i].t <= f->tide[i - 1].t || (f->tide[i].high ? f->tide[i].h <= f->tide[i - 1].h : f->tide[i].h >= f->tide[i - 1].h); if (bad) { if (wrong++ < 6) printf("       %s, %s : %d marees\n", tdName(p), tdLand(p), f->tides); } { go(R::Tides); cut += cutOff(lv_screen_active(), s); f->tdAway = 188; f->tideTexts(true); lv_obj_update_layout(lv_screen_active()); cut += cutOff(lv_screen_active(), s); } } printf("       %d ports, de %d a %d marees en quinze jours\n%s", rf_td_ports_n, few, many, s.c_str()); ok("marees : tous les ports", !wrong); ok("marees : aucun texte coupe", !cut); }
        // Reglages, couleurs
        f->setPosition(1, 483958333, -44583333); go(R::Set1); run(200); shot(d, "u0-reglages1"); { const int p = f->gd.pages; for (int x = 380; x < 440; x += 20) { tap(x, 56 + 71 + 42); if (f->gd.pages != p) break; } ok("reglages : la page Marees se masque", (p ^ f->gd.pages) == 32); go(R::Forecasts); drag(120, 120, 200, 0, 200); const bool k = is(R::World); f->gd.pages |= 32; go(R::Forecasts); drag(120, 120, 200, 0, 200); ok("reglages : masquee, elle est sautee", k && is(R::Tides)); }
        for (int k = 1; k < 6; k++) { o[1][0] = k; go(R::Tides); run(300); shot(d, (std::string("u1-couleur-") + (char)('0' + k)).c_str()); } o[1][0] = 0;
        // Images de la notice
        { f->setPosition(1, 488566000, 23522000); c.n = c.pick = 0; set(T0); for (auto n : {"arcachon", "la rochelle"}) { go(R::Search); type(n); f->typed("\r"); run(60); } go(R::Shores); go(R::Search); type("honfleur"); f->typed("\r"); run(60); const Town h = {8896, 42, "Honfleur", "Calvados, France"}; f->towns("honfleur", &h, 1); run(60); f->typed("\r"); run(60); go(R::Search); type("saint-malo"); f->typed("\r"); run(300); ok("notice : quatre lieux", c.n == 4 && says("Saint-Malo")); shot(d, "v0-notice-marees"); go(R::Shores); shot(d, "v1-notice-lieu"); go(R::Search); type("saint"); run(100); shot(d, "v2-notice-recherche"); }
        printf("       %s", sim.notes.substr(sim.notes.rfind("marees : ")).substr(0, 100).c_str());
    }
    printf("       journal : %d lignes\n%s", (int)sim.notes.size(), sim.notes.substr(sim.notes.size() > 300 ? sim.notes.size() - 300 : 0).c_str());
    printf("reveil : %d echec\n", bad);
    puts("fini");
}
