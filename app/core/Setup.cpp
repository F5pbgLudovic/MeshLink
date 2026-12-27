// MeshLink - (c) 2026 F5PBG - GPL v3
#include "Setup.h"
#include "Wire.h"
#include <atomic>
#include <map>
#include <math.h>
#include <mutex>
#include <new>
#include <random>
#include <stdlib.h>
#include <time.h>
static const int PORT = 4403;
static const uint64_t RAK4631 = 9;
static uint32_t ticks(void) { return (uint32_t)std::chrono::duration_cast<std::chrono::milliseconds>(std::chrono::steady_clock::now().time_since_epoch()).count(); }
static std::mutex gate, one;
static std::string step;
static std::atomic<bool> leave{false};
void deviceLeave(void) { leave = true; }
static void nap(int ms) { for (const uint32_t t0 = ticks(); ticks() - t0 < (uint32_t)ms && !leave;) std::this_thread::sleep_for(std::chrono::milliseconds(ms < 100 ? ms : 100)); }
static void say(const std::string &s) { std::lock_guard<std::mutex> l(gate); step = s; }
std::string gatewayStep(void) { std::lock_guard<std::mutex> l(gate); return step; }

static std::string frame(const std::string &m) { return std::string({(char)0x94, (char)0xC3, (char)(m.size() >> 8), (char)m.size()}) + m; }
// Une conversation directe avec l'appareil : ses reglages, puis des ordres
struct Talk {
    Wire w;
    std::string in;
    uint32_t me = 0;
    uint64_t hw = 0;
    std::string version;
    In owner, place, about; // about : ce que ce modele sait faire
    std::map<int, In> config, module;
    std::map<int, In> channel;
    std::map<uint32_t, In> answers, replies; // replies : reponses a une question, sans les accuses de reception
    bool done = false, bad = false;
    ~Talk() { if (w.live() && w.write(frame(Out().u(4, 1).s))) w.finish(leave ? 3000 : 1000); }
    void handle(const std::string &m)
    {
        const In r(m);
        if (!r.ok) { bad = true; return; }
        auto first = [](const In &c, std::map<int, In> &to) { if (!c.f.empty()) { In v(c.f[0].d); if (v.ok) to[c.f[0].n] = v; } };
        if (r.has(3)) me = (uint32_t)In(r.d(3)).u(1);
        else if (r.has(4)) { const In n(r.d(4)); if ((uint32_t)n.u(1) == me) { owner = In(n.d(2)); place = In(n.d(3)); } }
        else if (r.has(5)) first(In(r.d(5)), config);
        else if (r.has(9)) first(In(r.d(9)), module);
        else if (r.has(10)) { const In c(r.d(10)); channel[(int)c.u(1)] = c; }
        else if (r.has(13)) { about = In(r.d(13)); hw = about.u(9); version = about.d(1); }
        else if (r.has(7)) { if (r.u(7) == 69420) done = true; }
        else if (r.has(2)) { const In d(In(r.d(2)).d(4)); if ((d.u(1) == 5 || d.u(1) == 6) && d.u(6)) { answers[(uint32_t)d.u(6)] = d; if (d.u(1) == 6) replies[(uint32_t)d.u(6)] = In(d.d(2)); } }
    }
    bool pump(void)
    {
        char b[4096];
        const int n = w.read(b, sizeof(b));
        if (n < 0) return false;
        in.append(b, n);
        for (;;) {
            const size_t s = in.find((char)0x94);
            in.erase(0, s == std::string::npos ? in.size() : s);
            if (in.size() < 4) return true;
            const size_t len = (uint8_t)in[2] << 8 | (uint8_t)in[3];
            if ((uint8_t)in[1] != 0xC3 || len > 512) { in.erase(0, 1); continue; }
            if (in.size() < 4 + len) return true;
            handle(in.substr(4, len));
            in.erase(0, 4 + len);
        }
    }
    bool open(const std::string &a) // lit les seuls reglages
    {
        if (a.compare(0, 3, "COM") ? !w.tcp(a, 4000, PORT) : !w.com(a)) return false;
        uint32_t t0 = ticks(), asked = 0;
        while (!done && !leave && ticks() - t0 < 20000) {
            if (!asked || ticks() - asked > 8000) {
                asked = ticks() | 1;
                w.write(std::string(32, (char)0xC3));
                nap(100);
                if (!w.write(frame(Out().u(3, 69420).s))) return false;
            }
            if (!pump()) return false;
        }
        return done && !bad && me;
    }
    uint32_t order(const In &m, bool question)
    {
        static std::mt19937 g(std::random_device{}());
        const uint32_t id = (uint32_t)(g() & 0x7fffffff) | 1;
        const std::string d = Out().u(1, 6).b(2, m.bytes()).u(3, question).s;
        w.write(frame(Out().b(1, Out().fix(2, me).b(4, d).fix(6, id).u(10, 1).s).s));
        return id;
    }
    bool admin(const In &m, int seconds, bool question = false) // faux : refuse, su seulement si la question est posee ; certaines versions ne confirment pas : le resultat est relu ensuite
    {
        const uint32_t id = order(m, question), t0 = ticks();
        // Le programme se ferme : tout envoyer sans s'attarder, mais pas d'un bloc, l'appareil ne garde que quatre ordres en attente
        while (!answers.count(id) && ticks() - t0 < (!leave ? seconds * 1000u : seconds > 5 ? 8000u : 400u)) if (!pump()) break;
        return !refusal(id);
    }
    uint32_t refusal(uint32_t id) const // 32 et plus : l'appareil ne veut pas de cet ordre
    {
        const auto a = answers.find(id);
        const uint32_t e = a != answers.end() && a->second.u(1) == 5 ? (uint32_t)In(a->second.d(2)).u(3) : 0;
        return e >= 32 ? e : 0;
    }
    bool locked(void) { return config[8].u(4); } // reglable a distance seulement
    // Messages predefinis et sonnerie : lus a part, absents de certains modeles
    In texts[2];
    bool told[2] = {};
    void askTexts(void)
    {
        const bool ask[2] = {module.count(7) && !(about.u(12) & 0x40), module.count(3) && !(about.u(12) & 4)};
        uint32_t id[2];
        for (int i = 0; i < 2; i++) if (ask[i]) id[i] = order(In().set(i ? 14 : 10, 1), true);
        for (const uint32_t t0 = ticks(); ticks() - t0 < 1500 && ((ask[0] && !replies.count(id[0])) || (ask[1] && !replies.count(id[1])));) if (!pump()) return;
        for (int i = 0; i < 2; i++) if (ask[i] && replies.count(id[i]) && replies[id[i]].has(i ? 15 : 11)) { told[i] = true; texts[i] = In().put(1, 2, 0, replies[id[i]].d(i ? 15 : 11)); }
    }
};

// ---------------------------------------------------------------- etat voulu
static const char *CH[3] = {"Fr_Balise", "Fr_EMCOM", "Fr_BlaBla"};
static int sourceOf(const In &c) { return c.u(3) ? 0 : c.u(13) == 1 ? 1 : 2; }
static bool leftover(Talk &t, int i) { return t.channel.count(i) && t.channel[i].u(3) && !In(t.channel[i].d(2)).d(3).compare(0, 3, "Fr_"); }
typedef std::vector<std::pair<std::string, In>> Orders;
static Orders wanted(Talk &t, const Gateway &g) // a partir de l'etat lu : ce qui n'est pas cite ici est conserve
{
    Orders r;
    auto add = [&](const char *n, int k, const In &m) { r.push_back({n, In().msg(k, m)}); };
    add("nom", 32, In().str(2, g.call).str(3, g.shortName).set(6, t.owner.u(6)));
    add("radio", 34, In().msg(6, In(t.config[6]).set(1, 1).set(2, g.gaulix ? 7 : 0).set(7, 3).set(8, 3).set(9, 1).set(10, 27).set(11, 0).set(13, 1).real(14, g.gaulix ? 869.4625f : 0).set(104, 0).set(105, 1)));
    add("appareil", 34, In().msg(1, In(t.config[1]).set(1, 0).str(11, "CET-1CEST,M3.5.0,M10.5.0/3")));
    add("position", 34, In().msg(2, In(t.config[2]).set(1, 43200).set(3, g.source == 0).set(13, g.source == 1 ? 1 : 2)));
    add("réseau", 34, In().msg(4, In(t.config[4]).set(6, 1)));
    for (int i = 0; i < 8; i++) {
        const std::string name = g.gaulix && i < 3 ? CH[i] : "";
        In c;
        c.set(1, i);
        if (!i || !name.empty()) c.msg(2, In().put(2, 2, 0, std::string(1, 1)).str(3, name).set(5, 1).set(6, 1).msg(7, In().set(1, i ? 0 : 13))).set(3, i ? 2 : 1);
        else if (!leftover(t, i)) continue; // canal ajoute par l'utilisateur, ou vide : on n'y touche pas
        char n[12];
        snprintf(n, sizeof(n), "canal %d", i);
        add(n, 33, c);
    }
    In q(t.module[1]);
    q.set(1, 1).str(2, g.gaulix ? "mqtt.gaulix.fr" : "mqtt.meshtastic.org").set(5, !g.gaulix).set(7, 0).str(8, "msh/EU_868").set(9, 0).set(10, 1).msg(11, In().set(1, 3600).set(2, 13).set(3, 1));
    if (!g.gaulix) q.str(3, "meshdev").str(4, "large4cats"); // compte public, publie par Meshtastic
    else if (!g.user.empty()) q.str(3, g.user).str(4, g.pass);
    add("Internet", 35, In().msg(1, q));
    return r;
}
static std::vector<std::string> differences(Talk &t, const Gateway &g) // avec ce que l'appareil a vraiment enregistre
{
    std::vector<std::string> bad;
    auto need = [&](bool ok, const std::string &n) { if (!ok) bad.push_back(n); };
    const In l(t.config[6]), q(t.module[1]);
    need(t.owner.d(2) == g.call && t.owner.d(3) == g.shortName, "nom");
    need(l.u(2) == (g.gaulix ? 7u : 0u) && l.u(7) == 3 && l.u(9) && !l.u(104) && fabsf(l.fl(14) - (g.gaulix ? 869.4625f : 0)) < .001f, "radio");
    need(sourceOf(t.config[2]) == g.source, "position");
    for (int i = 0; i < 8; i++) {
        if (i && !(g.gaulix && i < 3) && !leftover(t, i)) continue;
        const std::string name = g.gaulix && i < 3 ? CH[i] : "";
        const In c(t.channel[i]), s(c.d(2));
        need(c.u(3) == (!i ? 1u : !name.empty() ? 2u : 0u) && (!c.u(3) || (s.d(3) == name && s.u(5) && s.u(6))), "canal " + std::to_string(i));
    }
    need(t.config[4].u(6) && q.u(1) && q.d(2) == (g.gaulix ? "mqtt.gaulix.fr" : "mqtt.meshtastic.org") && !q.u(5) == g.gaulix && (!g.gaulix || g.user.empty() || (q.d(3) == g.user && q.d(4) == g.pass)), "Internet");
    return bad;
}

// ---------------------------------------------------------------- position
bool placeOf(const std::string &in, double &la, double &lo)
{
    std::string s;
    for (char c : in) if (c != ' ' || !s.empty()) s += c;
    while (!s.empty() && s.back() == ' ') s.pop_back();
    auto up = [](char c) { return c >= 'a' && c <= 'z' ? (char)(c - 32) : c; };
    if (s.size() == 4 || s.size() == 6) {
        for (auto &c : s) c = up(c);
        const bool l = s.size() == 6;
        if (s[0] >= 'A' && s[0] <= 'R' && s[1] >= 'A' && s[1] <= 'R' && isdigit((uint8_t)s[2]) && isdigit((uint8_t)s[3]) && (!l || (s[4] >= 'A' && s[4] <= 'X' && s[5] >= 'A' && s[5] <= 'X'))) {
            lo = (s[0] - 'A') * 20 - 180 + (s[2] - '0') * 2 + (l ? (s[4] - 'A' + .5) / 12 : 1);
            la = (s[1] - 'A') * 10 - 90 + (s[3] - '0') + (l ? (s[5] - 'A' + .5) / 24 : .5);
            return true;
        }
    }
    const bool dot = s.find('.') != std::string::npos && s.find(' ') == std::string::npos; // 48.85,2.35
    for (size_t i = 1; i < s.size() && !dot; i++) // virgule entre deux chiffres : decimale
        if (s[i] == ',' && i + 1 < s.size() && isdigit((uint8_t)s[i - 1]) && isdigit((uint8_t)s[i + 1])) s[i] = '.';
    for (auto &c : s) if (c == ',' || c == ';') c = ' ';
    char *e, *f;
    la = strtod(s.c_str(), &e);
    if (e == s.c_str()) return false;
    lo = strtod(e, &f);
    return f != e && !*f && fabs(la) <= 90 && fabs(lo) <= 180;
}
static std::string placeText(const In &p)
{
    if (!p.has(1)) return "";
    double la = (int32_t)p.u(1) / 1e7 + 90, lo = (int32_t)p.u(2) / 1e7 + 180;
    const char s[7] = {(char)('A' + (int)(lo / 20)), (char)('A' + (int)(la / 10)), (char)('0' + (int)(fmod(lo, 20) / 2)), (char)('0' + (int)fmod(la, 10)), (char)('a' + (int)(fmod(lo, 2) * 12)), (char)('a' + (int)(fmod(la, 1) * 24)), 0};
    return s;
}
static size_t letters(const std::string &s) { return s.size(); } // l'appareil compte des octets
std::string gatewayCheck(const Gateway &g)
{
    double a, b;
    if (g.call.empty() || letters(g.call) > 39) return "Saisissez votre indicatif ou votre nom (39 caractères au plus).";
    if (g.shortName.empty() || letters(g.shortName) > 4) return "Le nom court doit faire 1 à 4 caractères.";
    if (letters(g.user) > 63 || letters(g.pass) > 31) return "Compte Gaulix : 63 caractères au plus pour l'identifiant, 31 pour le mot de passe.";
    if (g.gaulix && g.user.empty() != g.pass.empty()) return "Compte Gaulix : remplissez l'identifiant et le mot de passe, ou laissez les deux vides.";
    if (g.source == 0 && !placeOf(g.place, a, b)) return "Position : indiquez un locator (JN18) ou une latitude et une longitude (48.85, 2.35).";
    return "";
}

// ---------------------------------------------------------------- deroulement
struct Hold { // la liaison habituelle s'efface ; un telephone qui tient l'appareil le laisse, tant que door reste ouverte
    Mesh &m;
    Wire door;
    std::string refused; // un autre MeshLink regle deja l'appareil
    bool held = false;
    Hold(Mesh &x) : m(x)
    {
        if (m.paused && !m.phone) refused = "Le programme MeshLink se sert de l'appareil en ce moment. Réessayez dans un instant.";
        else if (m.yield) refused = "MeshLink PC règle l'appareil en ce moment. Réessayez dans un instant.";
        if (!refused.empty()) return;
        const bool direct = m.state == Mesh::Connected && !m.relayed, other = m.phone ? (bool)m.relayed : !direct; // relie directement : personne d'autre ne tient l'appareil
        held = m.hold = true;
        m.restart();
        for (int i = 0; m.running() && m.state != Mesh::Paused && i < 100 && !leave; i++) nap(100);
        if (other) ask();
    }
    bool ask(void) // faux : le telephone est lui-meme en train de le regler
    {
        char b[2048];
        if (m.serial || (door.live() && door.read(b, sizeof(b)) >= 0)) return true; // deja demande
        door.shut();
        if (!m.borrow(door, 2500)) return true; // aucun telephone
        door.write(frame(Out().u(100, 300).s));
        std::string in;
        for (const uint32_t t0 = ticks(); ticks() - t0 < 5000 && !leave;) {
            const int n = door.read(b, sizeof(b));
            if (n < 0) break;
            in.append(b, n);
            if (in.find(frame(Out().u(101, 1).s)) != std::string::npos) { m.log("reglage : le telephone laisse l'appareil"); nap(300); return true; }
            if (in.find(frame(Out().u(101, 2).s)) == std::string::npos) continue;
            refused = "Le téléphone règle l'appareil en ce moment. Réessayez dans un instant.";
            break;
        }
        door.shut();
        return refused.empty();
    }
    ~Hold()
    {
        if (!held) return;
        door.shut(); // le telephone reprend l'appareil
        m.hold = false;
        m.restart();
    }
};
static bool stranger; // un autre appareil repond a sa place
static bool reach(Mesh &m, Hold &h, Talk &t, int seconds, std::string &address, uint32_t who = 0) // il refuse toute liaison jusqu'a 21 s apres l'arrivee d'un programme ; who : celui-la et aucun autre
{
    const uint32_t t0 = ticks();
    stranger = false;
    for (int turn = 0; h.refused.empty(); turn++) {
        std::vector<std::string> l;
#ifdef _WIN32
        if (m.serial) l.push_back(serialPort()); // l'ecran, branche en USB
        else
#endif
        {
            if (!address.empty()) l.push_back(address);
            if (address.empty() || turn % 4 == 3) for (auto &a : m.scan(PORT)) if (a != address) l.push_back(a); // son adresse a pu changer
        }
        for (auto &a : l) {
            t.~Talk();
            new (&t) Talk();
            if (a.empty() || leave) continue;
            if (!t.open(a)) { if (t.w.closed && !h.ask()) return false; continue; } // un telephone vient de s'ouvrir et de prendre l'appareil
            if (t.hw != RAK4631 && !m.serial) continue;
            if (who && t.me != who) { stranger |= m.serial || a == address; continue; }
            if (!m.serial && a != address) { address = a; if (m.found) m.found(a); }
            return true;
        }
        if (leave || (stranger && turn > 2) || ticks() - t0 > (uint32_t)seconds * 1000) return false; // ailleurs non plus
        nap(1000);
    }
    return false;
}
static std::string gone(Mesh &m, Hold &h)
{
    if (!h.refused.empty()) return h.refused;
    if (stranger) return "Un autre appareil répond à la place de celui qui a été lu. Rien n'a été modifié : relisez d'abord ses réglages.";
    return m.serial ? "Écran introuvable. Vérifiez que son câble USB est branché et qu'il est allumé." :
        m.phone ? "Boîtier introuvable. Vérifiez qu'il est alimenté et que ce téléphone est sur le même réseau Wi-Fi." : "Boîtier introuvable. Vérifiez qu'il est alimenté et relié au même réseau que cet ordinateur.";
}
static void read(Talk &t, Gateway &g)
{
    const In q(t.module[1]);
    g.call = t.owner.d(2);
    g.shortName = t.owner.d(3);
    g.gaulix = q.d(2) != "mqtt.meshtastic.org";
    g.hasAccount = q.d(2) == "mqtt.gaulix.fr" && !q.d(3).empty();
    g.source = sourceOf(t.config[2]);
    g.place = placeText(t.place);
    g.user = g.pass = "";
    g.about = "Meshtastic " + t.version.substr(0, t.version.rfind('.'));
}
static In now(void) { return In().fix(43, (uint32_t)time(nullptr)); }
static const char *LOCKED = "Cet appareil est réglable à distance seulement : il refuse les réglages faits ici.";
static uint32_t last; // boitier du formulaire
static std::string sent(const char *what) { return std::string("Les réglages sont envoyés, mais ") + what + " ne répond plus. Attendez une minute puis relisez-les."; }
std::string gatewayRead(Mesh &m, Gateway &g)
{
    std::lock_guard<std::mutex> l(one);
    say("Lecture du boîtier");
    Hold h(m);
    if (!h.refused.empty()) return h.refused;
    Talk t;
    std::string a = m.address;
    if (!reach(m, h, t, 30, a)) { m.log("reglage : boitier introuvable"); return gone(m, h); }
    read(t, g);
    last = t.me;
    m.address = a;
    m.log("reglage : boitier lu");
    return "";
}
std::string gatewayChanges(Mesh &m, const Gateway &g, std::vector<std::string> &names)
{
    std::lock_guard<std::mutex> l(one);
    Hold h(m);
    Talk t;
    std::string a = m.address;
    if (!reach(m, h, t, 30, a)) return gone(m, h);
    names = differences(t, g);
    for (auto &x : wanted(t, g))
        for (int k : {34, 35}) {
            if (!x.second.has(k)) continue;
            const In c(x.second.d(k));
            auto &now = k == 34 ? t.config : t.module;
            if (now[c.f[0].n].bytes() != c.f[0].d) names.push_back(x.first + " (détail)");
        }
    return "";
}
std::string gatewayWrite(Mesh &m, const Gateway &g)
{
    std::string e = gatewayCheck(g);
    if (!e.empty()) return e;
    std::lock_guard<std::mutex> l(one);
    say("Lecture du boîtier");
    Hold h(m);
    if (!h.refused.empty()) return h.refused;
    std::string a = m.address;
    int cuts = 0; // un telephone vient de s'ouvrir et a pris l'appareil au milieu : tout redire, l'appareil n'a peut-etre rien enregistre
    for (int turn = 1;; turn++) {
        bool denied = false, cut = false;
        {
            Talk t;
            if (!reach(m, h, t, 60, a, last)) return turn > 1 || cuts ? sent("le boîtier") : gone(m, h);
            last = t.me;
            if (t.locked()) return LOCKED;
            if (!t.config.count(6) || !t.config.count(1) || !t.config.count(2) || !t.config.count(4) || !t.module.count(1)) return "Le boîtier n'a pas donné tous ses réglages. Rien n'a été modifié, recommencez.";
            t.admin(now(), 2);
            t.admin(In().set(64, 1), 3);
            const Orders o = wanted(t, g);
            for (size_t i = 0; i < o.size(); i++) {
                say("Écriture : " + o[i].first + ", " + std::to_string(i + 1) + " sur " + std::to_string(o.size()));
                const bool net = o[i].second.has(35); // Internet : l'appareil essaie d'abord ce serveur et ce compte
                if (!t.admin(o[i].second, net ? 20 : 3, net)) denied = true;
            }
            double la, lo;
            if (g.source == 0 && (g.place != placeText(t.place) || sourceOf(t.config[2])) && placeOf(g.place, la, lo)) t.admin(In().msg(41, In().fix(1, (uint32_t)(int32_t)lround(la * 1e7)).fix(2, (uint32_t)(int32_t)lround(lo * 1e7)).set(5, 1)), 3);
            t.admin(In().set(65, 1), 5);
            cut = t.w.closed;
        }
        if (cut) h.ask();
        say("Redémarrage du boîtier");
        nap(9000);
        if (cut && ++cuts < 4) { m.log("reglage : coupe par un autre programme, recommence"); turn--; continue; }
        say("Relecture");
        Talk t;
        if (!reach(m, h, t, 90, a, last)) return sent("le boîtier");
        t.admin(now(), 2);
        const auto d = differences(t, g);
        m.address = a;
        if (d.empty()) { m.log("reglage : boitier regle, relu, conforme"); return ""; }
        std::string n;
        for (auto &x : d) n += (n.empty() ? "" : ", ") + x;
        m.log(("reglage : a refaire : " + n + (denied ? ", serveur ou compte refuse" : "")).c_str());
        if (denied && d.size() == 1) return std::string("Le boîtier n'a pas pu se relier au serveur Internet ") + (g.gaulix ? "avec ce compte Gaulix. Vérifiez l'identifiant et le mot de passe" : "de Meshtastic") + ". Le reste est enregistré.";
        if (turn == 3) return "Réglages non conservés par le boîtier : " + n + ".";
    }
}

// ---------------------------------------------------------------- tous les reglages (pages de Params.cpp)
typedef std::pair<int, int> Id;
static In original(Talk &t, const Id &k)
{
    switch (k.first) {
    case Owner: return In().str(2, t.owner.d(2)).str(3, t.owner.d(3)).set(6, t.owner.u(6)).set(9, t.owner.u(9)); // le reste appartient a l'appareil
    case Channel: return t.channel[k.second];
    case Config: return t.config[k.second];
    case Module: return t.module[k.second];
    default: return t.texts[k.first == Ringtone];
    }
}
static bool present(Talk &t, const Id &k)
{
    switch (k.first) {
    case Owner: return !t.owner.f.empty();
    case Channel: return t.channel.count(k.second);
    case Config: return t.config.count(k.second);
    case Module: return t.module.count(k.second);
    default: return t.told[k.first == Ringtone];
    }
}
static void put(In &m, const Change &c, size_t depth = 0)
{
    const int n = c.path[depth];
    if (depth + 1 < c.path.size()) { In q(m.d(n)); put(q, c, depth + 1); m.msg(n, q); return; }
    if (c.nth >= 0) { // champ repete : tout reecrire ; les vides partent a la fin, pour ne pas decaler les autres rangs
        std::vector<std::string> l;
        for (auto &x : m.f) if (x.n == n) l.push_back(x.d);
        if ((int)l.size() <= c.nth) l.resize(c.nth + 1);
        l[c.nth] = c.d;
        m.drop(n);
        for (auto &x : l) m.f.push_back(In::F{n, 0, x, 2});
    } else if (c.wire == 2) m.str(n, c.d);
    else if (c.wire == 5) { if (c.v) m.fix(n, (uint32_t)c.v); else m.drop(n); }
    else m.set(n, c.v);
}
static std::string valueOf(const In &m, const Change &c, size_t depth = 0) // sous une forme comparable
{
    const int n = c.path[depth];
    if (depth + 1 < c.path.size()) return valueOf(In(m.d(n)), c, depth + 1);
    if (c.nth >= 0) { // une cle retiree decale les suivantes : la chercher partout
        for (auto &x : m.f) if (x.n == n && x.d == c.d) return x.d;
        int k = 0;
        for (auto &x : m.f) if (x.n == n && k++ == c.nth) return x.d;
        return "";
    }
    return c.wire == 2 ? m.d(n) : std::to_string(m.u(n));
}
static bool kept(const In &m, const Change &c, const std::string &before) // l'appareil a bien cette valeur
{
    if (c.nth < 0) return valueOf(m, c) == (c.wire == 2 ? c.d : std::to_string(c.v));
    for (auto &x : m.f) if (x.n == c.path[0] && x.d == (c.d.empty() ? before : c.d)) return !c.d.empty(); // cle ajoutee, ou retiree
    return c.d.empty();
}
static void take(Talk &t, Device &d)
{
    d = Device();
    d.version = t.version.substr(0, t.version.rfind('.'));
    int a = 0, b = 0, c = 0;
    sscanf(t.version.c_str(), "%d.%d.%d", &a, &b, &c);
    d.level = a * 10000 + b * 100 + c;
    d.number = t.me;
    d.hardware = (uint32_t)t.hw;
    d.excluded = (uint32_t)t.about.u(12);
    d.stops = t.about.u(3); d.wifi = t.about.u(4); d.bluetooth = t.about.u(5); d.ethernet = t.about.u(6);
    std::vector<Id> all = {{Owner, 0}, {Canned, 0}, {Ringtone, 0}};
    for (auto &x : t.channel) all.push_back({Channel, x.first});
    for (auto &x : t.config) if (x.first < 9) all.push_back({Config, x.first});
    for (auto &x : t.module) all.push_back({Module, x.first});
    for (auto &k : all) {
        if (!present(t, k)) continue;
        In q = original(t, k);
        const int secret = k == Id{Config, 4} || k == Id{Module, 1} ? 4 : k == Id{Config, 8} ? 2 : 0;
        if (secret && !q.d(secret).empty()) q.str(secret, "*");
        d.part[k] = q.bytes();
    }
}
std::string deviceRead(Mesh &m, Device &d)
{
    std::lock_guard<std::mutex> l(one);
    say("Liaison avec l'appareil");
    Hold h(m);
    if (!h.refused.empty()) return h.refused;
    Talk t;
    std::string a = m.address;
    for (int turn = 0; !turn || (t.w.closed && turn < 3 && h.ask()); turn++) { // coupe par un telephone qui s'ouvre : relire
        if (!reach(m, h, t, 30, a)) { m.log("reglages Meshtastic : appareil introuvable"); return gone(m, h); }
        say("Lecture des réglages");
        t.askTexts();
    }
    take(t, d);
    m.address = a;
    char s[90];
    snprintf(s, sizeof(s), "reglages Meshtastic : appareil lu, version %s, %d parties, absents %x", d.version.c_str(), (int)d.part.size(), (unsigned)d.excluded);
    m.log(s);
    return "";
}
std::string deviceWrite(Mesh &m, uint32_t who, const std::vector<Change> &l, Device &d, std::vector<Lost> &lost)
{
    std::lock_guard<std::mutex> k(one);
    say("Liaison avec l'appareil");
    Hold h(m);
    if (!h.refused.empty()) return h.refused;
    std::string a = m.address;
    bool keys = false; // cles refaites : l'appareil peut changer de numero
    for (auto &c : l) keys |= c.kind == Config && c.number == 8 && c.path[0] == 2;
    int cuts = 0; // un telephone vient de s'ouvrir et a pris l'appareil au milieu : tout redire, l'appareil n'a peut-etre rien enregistre
    for (int turn = 1;; turn++) {
        bool cut = false;
        std::vector<std::string> before;
        std::map<Id, bool> refused;
        {
            Talk t;
            if (!reach(m, h, t, 60, a, who)) return turn > 1 || cuts ? sent("l'appareil") : gone(m, h);
            if (t.locked()) return LOCKED;
            say("Lecture des réglages");
            t.askTexts();
            std::map<Id, In> parts;
            for (auto &c : l) {
                const Id id = {c.kind, c.number};
                if (!present(t, id)) return "L'appareil n'a pas donné tous ses réglages. Rien n'a été modifié, recommencez.";
                if (!parts.count(id)) parts[id] = original(t, id);
                before.push_back(valueOf(original(t, id), c));
                put(parts[id], c);
            }
            for (auto &c : l) if (c.nth >= 0) { auto &f = parts[{c.kind, c.number}].f; for (size_t i = f.size(); i--;) if (f[i].n == c.path[0] && f[i].d.empty()) f.erase(f.begin() + i); }
            // Sans sa cle privee, l'appareil s'en ferait une nouvelle
            if (parts.count({Config, 8}) && t.config[8].has(1) && !t.config[8].has(2)) return "Cet appareil ne communique pas sa clé privée : sa sécurité se règle sur l'appareil lui-même. Rien n'a été modifié.";
            t.admin(now(), 2);
            t.admin(In().set(64, 1), 3);
            int i = 0;
            for (auto &p : parts) {
                say("Écriture, " + std::to_string(++i) + " sur " + std::to_string(parts.size()));
                const bool net = p.first == Id{Module, 1}; // Internet : l'appareil essaie d'abord ce serveur et ce compte
                if (t.admin(p.first.first >= Canned ? In().put(p.first.first, 2, 0, p.second.d(1)) : In().msg(p.first.first, p.first.first == Owner || p.first.first == Channel ? p.second : In().msg(p.first.second, p.second)), net ? 20 : 3, true)) continue;
                refused[p.first] = true;
                m.log(("reglages Meshtastic : partie " + std::to_string(p.first.first) + "/" + std::to_string(p.first.second) + " refusee par l'appareil").c_str());
            }
            t.admin(In().set(65, 1), 5);
            cut = t.w.closed;
        }
        if (leave) return "";
        if (cut) h.ask();
        say("Redémarrage de l'appareil");
        nap(9000);
        if (cut && ++cuts < 4) { m.log("reglages Meshtastic : coupes par un autre programme, recommences"); turn--; continue; }
        say("Vérification");
        Talk t;
        for (int i = 0; !i || (t.w.closed && i < 3 && h.ask()); i++) { // coupe par un telephone qui s'ouvre : relire
            if (i) m.log("reglages Meshtastic : verification coupee par un autre programme, recommencee");
            if (!reach(m, h, t, 90, a, keys && !i ? 0 : who)) return sent("l'appareil");
            who = t.me;
            t.admin(now(), 2);
            t.askTexts();
        }
        m.address = a;
        lost.clear();
        bool missed = false;
        for (size_t i = 0; i < l.size(); i++) {
            const Id id = {l[i].kind, l[i].number};
            const In now = original(t, id);
            const bool same = valueOf(now, l[i]) == before[i];
            if (kept(now, l[i], before[i]) || (l[i].open && !same)) continue;
            lost.push_back({(int)i, refused.count(id) > 0});
            missed |= same && !refused.count(id); // rien n'a change : l'ordre s'est perdu ; sinon l'appareil a choisi une autre valeur
        }
        take(t, d);
        char s[90];
        snprintf(s, sizeof(s), "reglages Meshtastic : %d ecrits, relus, %d non gardes", (int)l.size(), (int)lost.size());
        m.log(s);
        if (!missed || turn == 2) return "";
    }
}
std::string deviceOrder(Mesh &m, uint32_t who, int order, uint64_t v, bool restarts)
{
    std::lock_guard<std::mutex> l(one);
    say("Liaison avec l'appareil");
    Hold h(m);
    if (!h.refused.empty()) return h.refused;
    std::string a = m.address;
    uint64_t refused = 0;
    {
        Talk t;
        if (!reach(m, h, t, 30, a, who)) return gone(m, h);
        if (t.locked()) return LOCKED;
        say("Envoi de l'ordre");
        const uint32_t id = t.order(In().put(order, 0, v, ""), true);
        for (const uint32_t t0 = ticks(); ticks() - t0 < 6000 && !t.answers.count(id);) if (!t.pump()) break;
        refused = t.refusal(id);
        if (t.w.closed && !t.answers.count(id)) return "Un autre programme a pris l'appareil à cet instant. Recommencez.";
        if (order == 25 && !refused) t.admin(In().set(97, 2), 3); // apres une restauration, Meshtastic ne redemarre de lui-meme qu'au bout d'un quart d'heure
    }
    char s[90];
    snprintf(s, sizeof(s), "ordre %d envoye a l'appareil, reponse %u", order, (unsigned)refused);
    m.log(s);
    if (refused) return "L'appareil a refusé cet ordre.";
    if (!restarts) return "";
    say("Redémarrage de l'appareil");
    nap(10000);
    Talk t;
    return leave || reach(m, h, t, 60, a, who) ? "" : "L'appareil ne répond pas encore. Il peut lui falloir une minute de plus.";
}
