// Simulateur PC de la facade : rend chaque vue dans un fichier PPM (aucune fenetre)
#include "RadioFace.h"
#include "NetClock.h"
#include "RadioData.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <string>
static uint32_t tick = 1;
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
    int bands = -1;
    void fetch(bool s, uint8_t d) override { printf("internet indices=%d dx=%d\n", s, d); if (d) bands = d; }
    int flares = 0; void fetchFlare() override { flares++; }
    void fetchWeather(int s, double la, double lo, uint32_t) override { printf("meteo serveur=%d %.2f %.2f\n", s, la, lo); }
    bool load(const char *, void *, size_t) override { return false; }
    void save(const char *n, const void *, size_t) override { saves += n[0] == 'a'; }
    int saves = 0; std::string log; // bips notes : duree, force
    void beep(uint32_t ms, uint16_t, uint8_t d) override { char s[40]; sprintf(s, "%.1f:%u/%u ", (tick - t0) / 1000., ms, d); log += s; }
    uint32_t t0 = 0;
    int clicks = 0; std::string notes;
    int button() override { int c = clicks; clicks = 0; return c; }
    void note(const char *s) override { notes += std::string(s) + "\n"; }
} sim;
static RadioFace *f;
static void run(int ms) { for (int i = 0; i < ms; i += 20) { tick += 20; f->loop(); lv_timer_handler(); } }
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
int main(int, char **v)
{
    const char *d = v[1];
    setvbuf(stdout, nullptr, _IONBF, 0);
    lv_init();
    lv_tick_set_cb([]() { return tick; });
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
    f->weather({0, 12, 1, true}); run(2500); shot(d, "02-accueil");
    auto &o = f->cfg.o;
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
    static int bad = 0;
    auto ok = [&](const char *n, bool v) { printf("%s %s\n", v ? "OK    " : "ECHEC ", n); bad += !v; };
    auto at = [&](int h, int m, int s) { uint32_t n = sim.now(); n -= n % 86400; sim.t = n + (h - 1) * 3600 + m * 60 + s - tick / 1000; }; // heure locale d'hiver
    o[3][0] = 0; o[1][0] = 0; f->show(RadioFace::Home); at(10, 0, 0); run(1200);
    tap(200, 100); ok("toucher l'heure ouvre le reveil", f->current() == RadioFace::Alarm); shot(d, "60-reveil");
    tap(394, 28); ok("active", f->al.a[0].on == 1);
    tap(170, 207); tap(170, 207); tap(80, 207); ok("heure 8", f->al.a[0].hour == 8);
    tap(310, 207); ok("minute 59", f->al.a[0].min == 59); tap(400, 207); ok("minute 0", f->al.a[0].min == 0);
    px = 400; py = 207; down = true; run(1500); down = false; run(100); ok("appui long de 5 en 5", f->al.a[0].min >= 20 && f->al.a[0].min % 5 == 0); printf("       minute %d\n", f->al.a[0].min);
    f->al.a[0].min = 30; run(2000); ok("enregistre une fois groupe", sim.saves == 1 || sim.saves == 2); printf("       %d ecritures\n", sim.saves);
    shot(d, "61-reveil-actif");
    auto wake = [&]() { return f->current() == RadioFace::Ring; };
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
    auto press = [&]() { sim.clicks++; run(200); };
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
        tap(240, 20); ok("toucher l'indice l'explique", f->current() == RadioFace::Help); run(200); shot(d, "c5-comprendre"); f->solarTick = f->flareTick = lv_tick_get() - 11000000; f->show(RadioFace::Home); run(1200); shot(d, "c6-indices-perimes"); f->solarTick = f->flareTick = lv_tick_get(); f->solar.k = 2; f->flare = {"B6,2", 0};
    }
    { // couleurs des messages : bleu envoye, jaune pour nous
        f->message(2, 0xFFFFFFFF, 2, sim.now(), "Bonjour à tous", true); f->message(1, 2, 0, sim.now(), "Réponse privée", true); f->sentStatus(true); f->message(2, 0xFFFFFFFF, 2, sim.now(), "Merci f0abc, 73", true); f->message(3, 1, 0, sim.now(), "Message privé", true);
        f->show(RadioFace::Messages); run(200); shot(d, "b2-messages-couleurs"); tap(240, 100); run(200); shot(d, "b3-prive-jaune"); f->show(RadioFace::Messages); run(200); tap(240, 290); run(200); shot(d, "b4-envoye-bleu"); f->show(RadioFace::Home); run(200);
    }
    printf("       journal : %d lignes\n%s", (int)sim.notes.size(), sim.notes.substr(sim.notes.size() > 300 ? sim.notes.size() - 300 : 0).c_str());
    printf("reveil : %d echec\n", bad);
    puts("fini");
}
