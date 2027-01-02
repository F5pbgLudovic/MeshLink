// MeshLink - (c) 2026 F5PBG - GPL v3
#include "Mesh.h"
#include "RadioFace.h"
#include "Wire.h"
#include <algorithm>
#include <math.h>
#include <random>
#include <time.h>
static const int PORT = 4403;
static const uint32_t RAK4631 = 9;
static uint32_t ticks(void) { return (uint32_t)std::chrono::duration_cast<std::chrono::milliseconds>(std::chrono::steady_clock::now().time_since_epoch()).count(); }
static uint32_t dice(void) { static std::mt19937 g(std::random_device{}()); static std::mutex m; std::lock_guard<std::mutex> l(m); return (uint32_t)(g() & 0x7fffffff) | 1; }
struct Mesh::Io : Wire {};
static std::string frame(const std::string &m) { return std::string({(char)0x94, (char)0xC3, (char)(m.size() >> 8), (char)m.size()}) + m; }
// Propre a MeshLink : le telephone se presente, puis le redit pour montrer qu'il est toujours la
static const std::string HI = frame(Out().u(102, 1).s), BUSY = frame(Out().u(102, 2).s); // il prete sa liaison, ou la garde pour lui
static bool isPrivate(uint32_t a) { return a >> 24 == 10 || a >> 16 == 0xC0A8 || a >> 20 == 0xAC1; }
static std::vector<uint32_t> ownAddresses(void)
{
    std::vector<uint32_t> r;
#ifdef _WIN32
    ULONG n = 32768;
    std::vector<char> b(n);
    auto *a = (IP_ADAPTER_ADDRESSES *)b.data();
    if (GetAdaptersAddresses(AF_INET, GAA_FLAG_INCLUDE_GATEWAYS, nullptr, a, &n) == NO_ERROR)
        for (; a; a = a->Next)
            if (a->OperStatus == IfOperStatusUp && a->FirstGatewayAddress)
                for (auto *u = a->FirstUnicastAddress; u; u = u->Next) r.push_back(ntohl(((sockaddr_in *)u->Address.lpSockaddr)->sin_addr.s_addr));
#else
    ifaddrs *l = nullptr;
    if (!getifaddrs(&l)) {
        for (ifaddrs *i = l; i; i = i->ifa_next)
            if (i->ifa_addr && i->ifa_addr->sa_family == AF_INET && !(i->ifa_flags & IFF_LOOPBACK) && (!strncmp(i->ifa_name, "wlan", 4) || !strncmp(i->ifa_name, "eth", 3))) // jamais le reseau mobile
                 r.push_back(ntohl(((sockaddr_in *)i->ifa_addr)->sin_addr.s_addr));
        freeifaddrs(l);
    }
#endif
    return r;
}
static bool nearby(SOCKET s, uint32_t from) // un voisin du reseau local, jamais quelqu'un du reseau mobile
{
    sockaddr_in a = {};
    socklen_t n = sizeof(a);
    if (from >> 24 == 127) return true; // ce meme appareil
    if (!isPrivate(from) || getsockname(s, (sockaddr *)&a, &n)) return false;
    const uint32_t own = ntohl(a.sin_addr.s_addr);
    for (uint32_t x : ownAddresses()) if (x == own && (x ^ from) < 256) return true;
    return false;
}

// ---------------------------------------------------------------- vie de la liaison
void Mesh::start(void)
{
#ifdef _WIN32
    WSADATA w;
    WSAStartup(MAKEWORD(2, 2), &w);
#endif
    worker = std::thread([this] { run(); });
    if (phone) server = std::thread([this] { lend(); }); // le PC n'ecoute rien : aucune demande du pare-feu de Windows
}
void Mesh::stop(void)
{
    quit = true;
    if (worker.joinable()) worker.join();
    if (server.joinable()) server.join();
    quit = false;
}
void Mesh::wait(int ms) { for (const uint32_t t0 = ticks(); ticks() - t0 < (uint32_t)ms && !quit && !again;) std::this_thread::sleep_for(std::chrono::milliseconds(100)); } // a l'horloge : une pause de 100 ms peut durer le double
bool Mesh::rest(void) { return paused || hold || yield; }
bool Mesh::once(uint32_t id)
{
    std::lock_guard<std::mutex> l(shelf);
    for (uint32_t x : seen) if (x == id) return false;
    seen.push_back(id);
    if (seen.size() > 200) seen.erase(seen.begin());
    return true;
}
std::vector<std::string> Mesh::scan(int port, int ms)
{
    std::vector<uint32_t> l;
    if (here) { for (uint32_t x = (here & 0xffffff00) + 1, end = x + (port == door ? 3 : 1); x < end; x++) if (port != door || x != here) l.push_back(x); }
    else for (uint32_t a : ownAddresses())
        if (isPrivate(a))
            for (uint32_t x = (a & 0xffffff00) + 1; (x & 255) < 255; x++) if (x != a) l.push_back(x);
    std::vector<std::pair<std::string, SOCKET>> t;
    for (uint32_t x : l) {
        char s[20];
        snprintf(s, sizeof(s), "%u.%u.%u.%u", x >> 24, x >> 16 & 255, x >> 8 & 255, x & 255);
        if (port == door && stranger(s)) continue;
        SOCKET q = Wire::begin(s, port);
        if (q != INVALID_SOCKET) t.push_back({s, q});
    }
    std::vector<std::string> ok;
    // Un seul telephone prete sa liaison : le premier qui repond suffit. Les appareils Meshtastic peuvent etre plusieurs
    for (const uint32_t t0 = ticks(); ticks() - t0 < (uint32_t)ms && !quit && !(port == door && !ok.empty());) {
        std::this_thread::sleep_for(std::chrono::milliseconds(50));
        for (auto &q : t) {
            if (q.second == INVALID_SOCKET) continue;
            fd_set w;
            FD_ZERO(&w); FD_SET(q.second, &w);
            timeval z = {0, 0};
            int err = 1;
            socklen_t n = sizeof(err);
            if (select((int)q.second + 1, nullptr, &w, nullptr, &z) != 1) continue;
            if (!getsockopt(q.second, SOL_SOCKET, SO_ERROR, (char *)&err, &n) && !err) ok.push_back(q.first);
            closesock(q.second);
            q.second = INVALID_SOCKET;
        }
    }
    for (auto &q : t) if (q.second != INVALID_SOCKET) closesock(q.second);
    char s[80];
    snprintf(s, sizeof(s), "recherche : %d adresses essayees, %d %s", (int)t.size(), (int)ok.size(), port == door ? "telephone(s) MeshLink" : "appareil(s) Meshtastic");
    log(s);
    return ok;
}
std::string Mesh::search(void)
{
    for (auto &a : scan(PORT)) { // la passerelle, pas l'ecran en Wi-Fi
        Io x;
        wait(500);
        if (quit || rest() || !x.tcp(a, 4000, PORT)) continue;
        hw = 0;
        if (session(x, false) && hw == RAK4631) return a;
    }
    return "";
}
bool Mesh::stranger(const std::string &a) { const auto k = strangers.find(a); return k != strangers.end() && (int32_t)(ticks() - k->second) < 0; }
int Mesh::knock(Wire &x, const std::string &a) // un telephone MeshLink se presente aussitot ; tout autre programme sur ce port est laisse tranquille
{
    bool in = false;
    for (int i = 0; i < 2 && !in && !quit; i++) in = x.tcp(a, 1200, door, true); // en veille, un telephone peut manquer le premier appel
    std::string b;
    char r[256];
    for (const uint32_t t0 = ticks(); in && ticks() - t0 < 3000;) {
        const int n = x.read(r, sizeof(r));
        if (n < 0) { x.shut(); return 0; } // il se ferme a l'instant
        b.append(r, n);
        if (b.find(HI) != std::string::npos) return 1;
        if (b.find(BUSY) != std::string::npos) return 2;
    }
    x.shut();
    if (in) strangers[a] = ticks() + (a == lender ? 15000 : 600000);
    return 0;
}
int Mesh::borrow(Wire &x, int ms)
{
    if (!ms) return lender.empty() || stranger(lender) ? 0 : knock(x, lender);
    for (int i = 0; i < 3 && !quit; i++) { // de nouveau si le premier a repondre n'etait pas un telephone MeshLink
        const auto l = scan(door, ms);
        if (l.empty()) break;
        for (auto &a : l)
            if (const int k = knock(x, a)) {
                if (a != lender && met) met(a);
                lender = a;
                return k;
            }
    }
    return 0;
}
void Mesh::run(void)
{
    int misses = 0;
    int fights = 0;     // liaisons prises par un autre, coup sur coup
    uint32_t lost = 0;  // derniere coupure d'une liaison directe
    uint32_t until = 0; // place laissee a un autre jusque-la
    bool taken = false; // liaison prise par un autre : un telephone, sans doute, qui la prete
    bool look = true;   // PC : a l'ouverture et apres une coupure, regarder si un telephone tient deja l'appareil
    while (!quit) {
        if (again.exchange(false)) { until = 0; taken = false; look = true; } // l'utilisateur est la : reprendre l'appareil
        if (rest()) {
            if (state != Paused) log("appareil laisse a un autre");
            state = Paused;
            until = 0;
            taken = false;
            wait(300);
            continue;
        }
        const bool com = serial, later = until && (int32_t)(ticks() - until) < 0;
        if (state != Taken || !later) state = Searching;
        relayed = queued = false;
        Io x;
        bool open = false;
#ifdef _WIN32
        if (com) {
            const std::string p = serialPort();
            open = !p.empty() && x.com(p);
        } else
#endif
        {
            if (phone && !here && ownAddresses().empty()) { state = Away; wait(3000); continue; }
            // Le PC s'assure d'abord qu'aucun telephone ne tient l'appareil : il ne le lui prend jamais. Refus immediat quand l'application est fermee
            const int holder = taken || !phone ? borrow(x, taken && state != Taken ? phone ? 1000 : 2500 : look ? 1000 : 0) : 0;
            relayed = holder == 1;
            look = false;
            if (quit || again || rest()) continue;
            if (holder == 2) { // attendre qu'il s'en aille, sans jamais le deranger
                log("le telephone tient l'appareil, sans preter sa liaison : attente");
                queued = true;
                state = Taken;
                char r[256];
                for (uint32_t heard = ticks(); !quit && !again && !rest() && ticks() - heard < 60000;) {
                    const int n = x.read(r, sizeof(r));
                    if (n < 0) break;
                    if (n) heard = ticks();
                }
                taken = false;
                until = 0;
                fights = 0;
                look = true;
                wait(300);
                continue;
            }
            if (relayed) open = true;
            else if (taken && !phone && ticks() - lost < 10000) { wait(500); continue; } // il est peut-etre encore en train de s'ouvrir
            else if (later) {
                if (state != Taken) log("place laissee a l'autre programme");
                state = Taken;
                wait(5000);
                continue;
            } else {
                taken = false;
                if (address.empty()) { address = search(); if (!address.empty()) { found(address); wait(500); } }
                open = !address.empty() && x.tcp(address, 4000, PORT);
            }
        }
        if (quit) break;
        if (open) {
            state = Connecting;
            const uint32_t t0 = ticks();
            session(x, true);
            if (state == Connected) misses = 0;
            state = Searching;
            if (quit || again || rest()) continue;
            x.shut();
            look = true;
            if (relayed) {
                log("le telephone ne prete plus sa liaison");
                taken = relayed = false;
                until = lost = 0;
                fights = 0;
                wait(phone ? 300 : 600); // un autre telephone qui passait par le meme prend la suite et prete sa liaison
                continue;
            }
            lost = ticks() | 1;
            // L'appareil n'accepte qu'un programme : quand un autre arrive, il ferme lui-meme la liaison du precedent
            taken = x.closed && !com;
            log(taken ? "liaison prise par un autre programme" : "liaison coupee");
            if (taken) {
                fights = ticks() - t0 > courtesy * 3 / 2 ? 1 : fights + 1;
                // S'il ne prete pas sa liaison, lui laisser la place, chaque fois plus longtemps, au lieu de se la disputer sans fin. Le telephone la reprend d'abord deux fois
                const int more = fights - (phone ? 2 : 0);
                until = more > 0 ? (ticks() + courtesy * std::min(more, 5)) | 1 : 0;
            }
            wait(phone ? 1000 : taken ? 300 : 10000);
            continue;
        }
        if (lost && ticks() - lost < 60000 && !com) { wait(3000); continue; } // il etait la a l'instant : occupe par un autre, ou il redemarre
        state = Nothing;
        if (++misses % 3 == 0 && !com) address.clear(); // son adresse a pu changer
        wait(misses < 3 ? 3000 : 30000);
    }
}
bool Mesh::send(const std::string &m)
{
    std::lock_guard<std::mutex> l(out);
    if (!io) return false;
    return io->write(frame(m));
}
// any = faux : ne lire que les reglages, pour savoir quel appareil repond
bool Mesh::session(Io &x, bool any)
{
    { std::lock_guard<std::mutex> l(out); io = &x; }
    complete = false;
    if (any) { std::lock_guard<std::mutex> l(shelf); kept.clear(); stations.clear(); }
    std::string b;
    char r[4096];
    uint32_t start = ticks(), news = start, asked = 0, beat = start, heard = start;
    bool ok = false, ready = false;
    const uint32_t nonce = any ? 100000 + dice() % 1000000000 : 69420;
    while (!quit && !again && !rest()) {
        const uint32_t t = ticks();
        if (!complete && (!asked || (t - news > 8000 && t - asked > 8000))) {
            asked = t | 1;
            { std::lock_guard<std::mutex> l(out); x.write(std::string(32, (char)0xC3)); }
            std::this_thread::sleep_for(std::chrono::milliseconds(100));
            if (!send(Out().u(3, nonce).s)) break;
        }
        if (!complete && (t - start > 60000 || (!relayed && t - start > 12000 && t - news > 9000)) /* le telephone peut etre lui-meme en train de se relier */) break;
        const int n = x.read(r, sizeof(r));
        if (n < 0) break;
        if (n) heard = ticks();
        else if (relayed && ticks() - heard > 60000) break; // le telephone se manifeste toutes les 20 s : il est parti sans prevenir, hors du Wi-Fi
        b.append(r, n);
        for (;;) {
            size_t s = b.find((char)0x94);
            if (s == std::string::npos) { b.clear(); break; }
            b.erase(0, s); // texte de service : ignore
            if (b.size() < 4) break;
            const size_t len = (uint8_t)b[2] << 8 | (uint8_t)b[3];
            if ((uint8_t)b[1] != 0xC3 || len > 512) { b.erase(0, 1); continue; }
            if (b.size() < 4 + len) break;
            const std::string m = b.substr(4, len);
            b.erase(0, 4 + len);
            const In q(m);
            if (q.has(7) && q.u(7) == nonce) complete = true;
            if (!q.has(2)) news = ticks();
            if (any || q.has(13)) handle(m);
            if (any && phone) keep(m);
        }
        if (complete && !any) { ok = true; break; }
        if (complete && !ready) {
            ready = ok = true;
            state = Connected;
            turn++;
            char l[90];
            snprintf(l, sizeof(l), "connecte en %u ms, materiel %u, %s", (unsigned)(ticks() - start), (unsigned)hw, serial ? "USB" : relayed ? "par le telephone" : "Ethernet");
            log(l);
        }
        if (ready && ticks() - beat > 240000) { beat = ticks(); if (!send(std::string("\x3a\x00", 2))) break; } // garde la liaison ouverte
    }
    send(Out().u(4, 1).s); // deconnexion propre
    { std::lock_guard<std::mutex> l(out); io = nullptr; }
    if (!any) std::this_thread::sleep_for(std::chrono::milliseconds(200));
    return ok;
}
void Mesh::setBlue(RadioFace *f, int on)
{
    if (blue == on) return;
    blue = on;
    if (f->current() == RadioFace::Set5) f->show(RadioFace::Set5);
}
void Mesh::handle(const std::string &m)
{
    const In r(m);
    if (r.has(3)) {
        const uint32_t n = mine = (uint32_t)In(r.d(3)).u(1);
        post([this, n](RadioFace *f) { me = n; f->setOwn(n); });
    } else if (r.has(4)) {
        const In n(r.d(4)), u(n.d(2)), p(n.d(3));
        const uint32_t num = (uint32_t)n.u(1), heard = (uint32_t)n.u(5);
        const std::string s = u.d(3), l = u.d(2);
        const int32_t la = (int32_t)p.u(1), lo = (int32_t)p.u(2);
        const uint8_t via = n.u(8) ? 2 : 1;
        post([=](RadioFace *f) { f->setNode(num, s.c_str(), l.c_str(), heard, via); f->setPosition(num, la, lo); });
    } else if (r.has(5)) {
        const In c(r.d(5));
        if (c.has(2)) { const int on = In(c.d(2)).u(3) != 0; post([this, on](RadioFace *) { fixed = on; }); }
        if (c.has(6)) { const uint32_t h = (uint32_t)In(c.d(6)).u(8); if (h) hops = h; }
        if (c.has(7)) { const int on = In(c.d(7)).u(1) != 0; post([this, on](RadioFace *f) { setBlue(f, on); }); }
    } else if (r.has(10)) {
        const In c(r.d(10));
        const uint8_t i = (uint8_t)c.u(1);
        const bool on = c.u(3) != 0;
        const std::string n = In(c.d(2)).d(3);
        post([=](RadioFace *f) { f->setChannel(i, n.c_str(), on); });
    } else if (r.has(13)) {
        const In d(r.d(13));
        hw = (uint32_t)d.u(9);
        const std::string v = d.d(1);
        post([this, v](RadioFace *) { version = v; });
    } else if (r.has(2)) packet(r.d(2));
}
void Mesh::packet(const std::string &s)
{
    const In p(s), d(p.d(4));
    const uint32_t from = (uint32_t)p.u(1), to = (uint32_t)p.u(2), id = (uint32_t)p.u(6), rx = (uint32_t)p.u(7);
    const int port = (int)d.u(1);
    const std::string in = d.d(2);
    const bool old = relayed && !complete; // message anterieur, redit par le telephone
    const uint32_t clock = (uint32_t)time(nullptr), when = rx > 1700000000 && rx < clock + 600 ? rx : clock;
    if (port == 5 && d.u(6)) { // accuse de reception d'un envoi
        const uint32_t about = (uint32_t)d.u(6), err = (uint32_t)In(in).u(3);
        post([=, this](RadioFace *f) {
            for (size_t i = 0; i < waiting.size(); i++)
                if (waiting[i].first == about) {
                    // Sur un canal, personne n'a repete par radio : le message est tout de meme parti par Internet
                    const bool ok = !err || (err == 5 && !waiting[i].second);
                    waiting.erase(waiting.begin() + i);
                    f->sentStatus(ok);
                    char l[60];
                    snprintf(l, sizeof(l), "envoi %s, code %u", ok ? "confirme" : "en echec", (unsigned)err);
                    log(l);
                    return;
                }
        });
    }
    if (from == mine && port == 1 && relayed && !in.empty()) { // ecrit sur le telephone, qui parle au nom du meme appareil
        const uint8_t ch = (uint8_t)p.u(3);
        if (id && !once(id)) return; // ou ici meme, et il revient
        post([=, this](RadioFace *f) { if (onText && !onText({from, to, when, ch, in, true}, old)) return; f->message(from, to, ch, when, in.c_str(), true); f->sentStatus(true); });
        return;
    }
    if (from == mine || !from) return;
    const int32_t rssi = (int32_t)p.u(12);
    const float snr = p.fl(8);
    const bool mqtt = p.u(14) != 0;
    if (!old) post([=, this](RadioFace *f) { (mqtt ? internet : radio)++; f->packet(from, mqtt ? 0 : rssi, mqtt ? 0 : snr, mqtt); });
    if (id && !once(id)) return;
    if (port == 1 && !in.empty()) {
        const uint8_t ch = (uint8_t)p.u(3);
        if (to != 0xFFFFFFFF && to != mine) return;
        post([=, this](RadioFace *f) {
            if (onText && !onText({from, to, when, ch, in, false}, old)) return;
            f->message(from, to, ch, when, in.c_str(), clock > when + 600); // arrive pendant que l'application etait fermee : range sans alerte
        });
    } else if (port == 4) {
        const In u(in);
        const std::string sn = u.d(3), ln = u.d(2);
        post([=](RadioFace *f) { f->setNode(from, sn.c_str(), ln.c_str(), 0); });
    } else if (port == 3) {
        const In q(in);
        const int32_t la = (int32_t)q.u(1), lo = (int32_t)q.u(2);
        post([=](RadioFace *f) { f->setPosition(from, la, lo); });
    }
}
void Mesh::poll(RadioFace *f)
{
    std::vector<std::function<void(RadioFace *)>> l;
    { std::lock_guard<std::mutex> g(gate); l.swap(todo); }
    for (auto &x : l) x(f);
}
bool Mesh::sendText(bool direct, uint32_t node, uint8_t ch, const char *text)
{
    if (state != Connected) return false;
    const uint32_t id = dice(), to = direct ? node : 0xFFFFFFFF;
    const std::string data = Out().u(1, 1).b(2, text).s;
    if (!send(Out().b(1, Out().fix(2, to).u(3, direct ? 0 : ch).b(4, data).fix(6, id).u(9, hops).u(10, 1).s).s)) return false;
    written(to, ch, data, id);
    waiting.push_back({id, direct});
    if (waiting.size() > 20) waiting.erase(waiting.begin());
    if (onText) onText({me, to, (uint32_t)time(nullptr), ch, text, true}, false);
    return true;
}
void Mesh::setPlace(int32_t la, int32_t lo, uint32_t now)
{
    if (state != Connected || !me) return;
    const std::string pos = Out().fix(1, (uint32_t)la).fix(2, (uint32_t)lo).fix(4, now).u(5, 1).s;
    const std::string data = Out().u(1, 6).b(2, Out().b(41, pos).s).s;
    send(Out().b(1, Out().fix(2, me).b(4, data).fix(6, dice()).u(10, 1).s).s);
}

// ---------------------------------------------------------------- liaison pretee par le telephone
static void push(std::vector<std::string> &l, const std::string &m, size_t most) { l.push_back(m); if (l.size() > most) l.erase(l.begin(), l.begin() + most / 2); }
void Mesh::keep(const std::string &m)
{
    const In r(m);
    std::lock_guard<std::mutex> l(shelf);
    if (r.has(2)) {
        push(fresh, m, 200);
        In p(r.d(2));
        if (In(p.d(4)).u(1) != 1) return;
        if (!p.u(7)) p.fix(7, (uint32_t)time(nullptr)); // l'appareil n'a pas l'heure
        push(texts, Out().b(2, p.bytes()).s, 20);
    }
    else if (r.has(4)) { stations[(uint32_t)In(r.d(4)).u(1)] = m; if (complete) push(fresh, m, 200); }
    else if (r.has(3) || r.has(13)) kept.push_back(m);
    else if (r.has(5)) { const In c(r.d(5)); if (c.has(6)) kept.push_back(m); else if (c.has(2)) kept.push_back(Out().b(5, Out().b(2, Out().u(3, In(c.d(2)).u(3)).s).s).s); else if (c.has(7)) kept.push_back(Out().b(5, Out().b(7, Out().u(1, In(c.d(7)).u(1)).s).s).s); } // position : fixe ou non ; Bluetooth : en marche ou non, sans son code
    else if (r.has(10)) { const In c(r.d(10)); kept.push_back(Out().b(10, Out().u(1, c.u(1)).b(2, Out().b(3, In(c.d(2)).d(3)).s).u(3, c.u(3)).s).s); } // nom du canal, sans sa cle
}
void Mesh::written(uint32_t to, uint8_t ch, const std::string &data, uint32_t id)
{
    once(id); // il reviendra peut-etre, redit par le telephone
    if (!phone || relayed) return;
    const std::string m = Out().b(2, Out().fix(1, mine).fix(2, to).u(3, ch).b(4, data).fix(6, id).fix(7, (uint32_t)time(nullptr)).s).s;
    std::lock_guard<std::mutex> l(shelf);
    push(fresh, m, 200);
    push(texts, m, 20);
}
void Mesh::fromGuest(const std::string &m) // textes et position seulement
{
    const In p(In(m).d(1)), d(p.d(4));
    const std::string in = d.d(2);
    if (d.u(1) == 1 && !in.empty()) {
        const uint32_t to = (uint32_t)p.u(2);
        const uint8_t ch = (uint8_t)p.u(3);
        if (!send(m)) return;
        written(to, ch, p.d(4), (uint32_t)p.u(6));
        post([=, this](RadioFace *f) { const uint32_t t = (uint32_t)time(nullptr); if (onText) onText({me, to, t, ch, in, true}, false); f->message(me, to, ch, t, in.c_str(), true); f->sentStatus(true); });
    } else if (d.u(1) == 6) {
        const In a(in);
        if (a.f.size() == 1 && a.has(41)) send(m);
    }
}
void Mesh::lend(void)
{
    struct Guest { SOCKET s; std::string in; uint32_t nonce, asked, beat; bool ready, holds, told; }; // asked : presentation attendue ; holds : il regle l'appareil ; told : l'appareil lui est laisse
    std::vector<Guest> guests;
    SOCKET entry = INVALID_SOCKET;
    uint32_t round = 0;
    bool busy = false, lends = share;
    auto put = [](SOCKET s, const std::string &f) {
#ifdef _WIN32
        const int flags = 0;
#else
        const int flags = MSG_NOSIGNAL;
#endif
        size_t at = 0;
        for (int i = 0; at < f.size() && i < 20; i++) {
            const int k = (int)::send(s, f.data() + at, (int)(f.size() - at), flags);
            if (k > 0) at += k;
            else std::this_thread::sleep_for(std::chrono::milliseconds(20));
        }
        return at == f.size();
    };
    while (!quit) {
        const int now = state;
        // Application quittee, ou appareil hors d'atteinte : chacun reprend sa liberte. Pendant un reglage ou une reprise de la liaison, garder les autres, qui sans cela prendraient l'appareil
        if (lends != share || relayed || (paused && !hold) || now == Nothing || now == Taken || now == Away) {
            lends = share; // choix change : les autres reviennent, et l'apprennent
            for (auto &p : guests) closesock(p.s);
            guests.clear();
            if (entry != INVALID_SOCKET) closesock(entry);
            entry = INVALID_SOCKET;
            yield = false;
            { std::lock_guard<std::mutex> l(shelf); fresh.clear(); }
            std::this_thread::sleep_for(std::chrono::milliseconds(200));
            continue;
        }
        if (entry == INVALID_SOCKET) {
            sockaddr_in a = {};
            a.sin_family = AF_INET;
            a.sin_port = htons((uint16_t)door);
            a.sin_addr.s_addr = htonl(here);
            entry = socket(AF_INET, SOCK_STREAM, 0);
#ifndef _WIN32
            const int one = 1;
            setsockopt(entry, SOL_SOCKET, SO_REUSEADDR, &one, sizeof(one)); // sinon refuse pendant une minute apres la derniere fermeture
#endif
            if (bind(entry, (sockaddr *)&a, sizeof(a)) || listen(entry, 4)) {
                closesock(entry);
                entry = INVALID_SOCKET;
                if (!busy) log("partage : port 4404 occupe");
                busy = true;
                for (int i = 0; i < 20 && !quit; i++) std::this_thread::sleep_for(std::chrono::milliseconds(100));
                continue;
            }
            busy = false;
        }
        fd_set r;
        FD_ZERO(&r); FD_SET(entry, &r);
        SOCKET top = entry;
        for (auto &p : guests) { FD_SET(p.s, &r); if (p.s > top) top = p.s; }
        timeval t = {0, guests.empty() ? 500000 : 100000}; // seul, le telephone se reveille moins souvent
        const int n = select((int)top + 1, &r, nullptr, nullptr, &t);
        std::vector<std::string> news;
        { std::lock_guard<std::mutex> l(shelf); news.swap(fresh); }
        if (round != turn) { round = turn; for (auto &p : guests) p.asked = p.nonce; } // liaison refaite : noms et canaux ont pu changer
        bool lent = false;
        for (size_t i = 0; i < guests.size();) {
            Guest &p = guests[i];
            bool ok = true;
            if (n > 0 && FD_ISSET(p.s, &r)) {
                char b[2048];
                const int k = (int)recv(p.s, b, sizeof(b), 0);
                if (k <= 0 || p.in.size() > 20000) ok = false;
                else p.in.append(b, k);
            }
            while (ok) {
                const size_t s = p.in.find((char)0x94);
                p.in.erase(0, s == std::string::npos ? p.in.size() : s);
                if (p.in.size() < 4) break;
                const size_t len = (uint8_t)p.in[2] << 8 | (uint8_t)p.in[3];
                if ((uint8_t)p.in[1] != 0xC3 || len > 512) { p.in.erase(0, 1); continue; }
                if (p.in.size() < 4 + len) break;
                const std::string m = p.in.substr(4, len);
                const In q(m);
                if (lends && q.has(1) && state != Connected) break; // la liaison revient dans un instant : ce message attend
                p.in.erase(0, 4 + len);
                if (!lends && !q.has(4) && !q.has(100)) continue;
                if (q.has(3)) p.nonce = p.asked = (uint32_t)q.u(3);
                else if (q.has(4)) ok = false;
                else if (q.has(100)) { // propre a MeshLink : un ordinateur va regler l'appareil ; 1, ou sa liaison fermee, quand il a fini
                    bool own = hold;
                    for (auto &o : guests) own |= &o != &p && o.holds;
                    p.holds = q.u(100) > 1 && !own;
                    p.told = false;
                    if (q.u(100) > 1) log(own ? "reglage demande par l'ordinateur, refuse : l'appareil est deja en cours de reglage" : "appareil laisse a l'ordinateur, qui le regle");
                    if (!p.holds) ok = put(p.s, frame(Out().u(101, q.u(100) > 1 ? 2 : 1).s));
                }
                else if (q.has(1)) fromGuest(m);
            }
            if (ok && p.holds && !p.told && state == Paused) { p.told = true; ok = put(p.s, frame(Out().u(101, 1).s)); } // la place est vraiment libre
            for (auto &x : news) if (ok && p.ready) ok = put(p.s, frame(x));
            if (ok && p.asked && state == Connected) {
                std::vector<std::string> all;
                { std::lock_guard<std::mutex> l(shelf); all = kept; if (p.asked != 69420) { for (auto &x : stations) all.push_back(x.second); all.insert(all.end(), texts.begin(), texts.end()); } }
                all.push_back(Out().u(7, p.asked).s);
                p.asked = 0;
                p.ready = true;
                for (auto &x : all) if (ok) ok = put(p.s, frame(x));
                char l[60];
                snprintf(l, sizeof(l), "partage : ordinateur relie, %d trames", (int)all.size());
                log(l);
            }
            if (ok && ticks() - p.beat > 20000) { p.beat = ticks(); ok = put(p.s, lends ? HI : BUSY); }
            if (ok) { lent |= p.holds; i++; continue; }
            if (p.holds) log("l'ordinateur a fini de regler l'appareil");
            closesock(p.s);
            guests.erase(guests.begin() + i);
        }
        yield = lent;
        if (n > 0 && FD_ISSET(entry, &r)) {
            sockaddr_in a = {};
            socklen_t z = sizeof(a);
            const SOCKET s = accept(entry, (sockaddr *)&a, &z);
            if (s == INVALID_SOCKET) continue;
#ifdef _WIN32
            u_long on = 1;
            ioctlsocket(s, FIONBIO, &on);
#else
            const unsigned gone = 45000;
            fcntl(s, F_SETFL, fcntl(s, F_GETFL, 0) | O_NONBLOCK);
            setsockopt(s, IPPROTO_TCP, TCP_USER_TIMEOUT, &gone, sizeof(gone)); // ordinateur eteint ou en veille : l'oublier
#endif
            if (guests.size() < 4 && nearby(s, ntohl(a.sin_addr.s_addr)) && put(s, lends ? HI : BUSY)) guests.push_back({s, "", 0, 0, ticks(), false, false, false});
            else closesock(s);
        }
    }
    for (auto &p : guests) closesock(p.s);
    if (entry != INVALID_SOCKET) closesock(entry);
}
