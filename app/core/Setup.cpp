// MeshLink V1.00 - (c) 2026 F5PBG - GPL v3
#include "Setup.h"
#include "Wire.h"
#include <map>
#include <math.h>
#include <mutex>
#include <new>
#include <random>
#include <stdlib.h>
#include <time.h>
static const int PORT = 4403, SHARED = 4404;
static const uint64_t RAK4631 = 9;
static uint32_t ticks(void) { return (uint32_t)std::chrono::duration_cast<std::chrono::milliseconds>(std::chrono::steady_clock::now().time_since_epoch()).count(); }
static void nap(int ms) { std::this_thread::sleep_for(std::chrono::milliseconds(ms)); }
static std::mutex gate, one;
static std::string step;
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
    In owner, place;
    std::map<int, In> config, module;
    std::map<int, In> channel;
    std::map<uint32_t, In> answers;
    bool done = false, bad = false;
    ~Talk() { if (w.s != INVALID_SOCKET) w.write(frame(Out().u(4, 1).s)); }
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
        else if (r.has(13)) { const In d(r.d(13)); hw = d.u(9); version = d.d(1); }
        else if (r.has(7)) { if (r.u(7) == 69420) done = true; }
        else if (r.has(2)) { const In d(In(r.d(2)).d(4)); if ((d.u(1) == 5 || d.u(1) == 6) && d.u(6)) answers[(uint32_t)d.u(6)] = d; }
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
        if (!w.tcp(a, 4000, PORT)) return false;
        uint32_t t0 = ticks(), asked = 0;
        while (!done && ticks() - t0 < 20000) {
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
    void admin(const In &m, int seconds) // certaines versions ne confirment pas : le resultat est relu ensuite
    {
        static std::mt19937 g(std::random_device{}());
        const uint32_t id = (uint32_t)(g() & 0x7fffffff) | 1;
        const std::string d = Out().u(1, 6).b(2, m.bytes()).s;
        w.write(frame(Out().b(1, Out().fix(2, me).b(4, d).fix(6, id).u(10, 1).s).s));
        for (const uint32_t t0 = ticks(); ticks() - t0 < (uint32_t)seconds * 1000 && !answers.count(id);) if (!pump()) return;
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
struct Hold { // la liaison habituelle s'efface, celle du PC aussi
    Mesh &m;
    std::string pc;
    Hold(Mesh &x) : m(x)
    {
        m.hold = true;
        m.restart();
        for (int i = 0; m.running() && m.state != Mesh::Paused && i < 100; i++) nap(100);
        const auto l = m.scan(SHARED, true);
        if (!l.empty()) { pc = l[0]; tell(300); nap(1500); }
    }
    void tell(uint32_t v)
    {
        Wire w;
        if (pc.empty() || !w.tcp(pc, 3000, SHARED)) return;
        w.write(frame(Out().u(100, v).s));
        nap(300);
    }
    ~Hold()
    {
        tell(1);
        m.hold = false;
        m.restart();
    }
};
static bool reach(Mesh &m, Talk &t, int seconds, std::string &address)
{
    const uint32_t t0 = ticks();
    for (int turn = 0;; turn++) {
        std::vector<std::string> l;
        if (!address.empty()) l.push_back(address);
        if (address.empty() || turn % 4 == 3) for (auto &a : m.scan(PORT, true)) if (a != address) l.push_back(a); // son adresse a pu changer
        for (auto &a : l) {
            t.~Talk();
            new (&t) Talk();
            if (t.open(a) && t.hw == RAK4631) { if (a != address) { address = a; if (m.found) m.found(a); } return true; }
        }
        if (ticks() - t0 > (uint32_t)seconds * 1000) return false;
        nap(1000);
    }
}
static const char *LOST = "Boîtier introuvable. Vérifiez qu'il est alimenté et que ce téléphone est sur le même réseau Wi-Fi.";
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
std::string gatewayRead(Mesh &m, Gateway &g)
{
    std::lock_guard<std::mutex> l(one);
    say("Lecture du boîtier");
    Hold h(m);
    Talk t;
    std::string a = m.address;
    if (!reach(m, t, 20, a)) { m.log("reglage : boitier introuvable"); return LOST; }
    read(t, g);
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
    if (!reach(m, t, 20, a)) return LOST;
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
    std::string a = m.address;
    auto now = [] { return In().fix(43, (uint32_t)time(nullptr)); };
    for (int turn = 1;; turn++) {
        {
            Talk t;
            if (!reach(m, t, 60, a)) return LOST;
            if (!t.config.count(6) || !t.config.count(1) || !t.config.count(2) || !t.config.count(4) || !t.module.count(1)) return "Le boîtier n'a pas donné tous ses réglages. Rien n'a été modifié, recommencez.";
            t.admin(now(), 2);
            t.admin(In().set(64, 1), 3);
            const Orders o = wanted(t, g);
            for (size_t i = 0; i < o.size(); i++) {
                say("Écriture : " + o[i].first + ", " + std::to_string(i + 1) + " sur " + std::to_string(o.size()));
                t.admin(o[i].second, 3);
            }
            double la, lo;
            if (g.source == 0 && (g.place != placeText(t.place) || sourceOf(t.config[2])) && placeOf(g.place, la, lo)) t.admin(In().msg(41, In().fix(1, (uint32_t)(int32_t)lround(la * 1e7)).fix(2, (uint32_t)(int32_t)lround(lo * 1e7)).set(5, 1)), 3);
            t.admin(In().set(65, 1), 5);
        }
        if (!h.pc.empty()) h.tell(300); // le PC attend encore
        say("Redémarrage du boîtier");
        nap(9000);
        say("Relecture");
        Talk t;
        if (!reach(m, t, 90, a)) return "Les réglages sont envoyés, mais le boîtier ne répond plus. Attendez une minute puis relisez-les.";
        t.admin(now(), 2);
        const auto d = differences(t, g);
        m.address = a;
        if (d.empty()) { m.log("reglage : boitier regle, relu, conforme"); return ""; }
        std::string n;
        for (auto &x : d) n += (n.empty() ? "" : ", ") + x;
        m.log(("reglage : a refaire : " + n).c_str());
        if (turn == 3) return "Réglages non conservés par le boîtier : " + n + ".";
    }
}
