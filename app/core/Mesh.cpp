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

// ---------------------------------------------------------------- vie de la liaison
void Mesh::start(void)
{
#ifdef _WIN32
    WSADATA w;
    WSAStartup(MAKEWORD(2, 2), &w);
#endif
    worker = std::thread([this] { run(); });
#ifdef _WIN32
    lender = std::thread([this] { lend(); });
#endif
}
void Mesh::stop(void)
{
    quit = true;
    if (worker.joinable()) worker.join();
    if (lender.joinable()) lender.join();
    quit = false;
}
void Mesh::wait(int ms) { for (const uint32_t t0 = ticks(); ticks() - t0 < (uint32_t)ms && !quit && !again;) std::this_thread::sleep_for(std::chrono::milliseconds(100)); } // a l'horloge : une pause de 100 ms peut durer le double
bool Mesh::rest(void)
{
    const uint32_t y = yield;
    if (y && (int32_t)(ticks() - y) >= 0) yield = 0;
    return paused || hold || yield;
}
std::vector<std::string> Mesh::scan(int port, bool alone)
{
    std::vector<uint32_t> l;
    if (door != 4404) l = {0x7F000001};
    else for (uint32_t a : ownAddresses())
        if (isPrivate(a))
            for (uint32_t x = (a & 0xffffff00) + 1; (x & 255) < 255; x++) if (x != a) l.push_back(x);
    std::vector<std::pair<std::string, SOCKET>> t;
    for (uint32_t x : l) {
        char s[20];
        snprintf(s, sizeof(s), "%u.%u.%u.%u", x >> 24, x >> 16 & 255, x >> 8 & 255, x & 255);
        SOCKET q = Wire::begin(s, port);
        if (q != INVALID_SOCKET) t.push_back({s, q});
    }
    std::vector<std::string> ok;
    // Un seul PC prete sa liaison : le premier qui repond suffit. Les appareils Meshtastic peuvent etre plusieurs
    for (const uint32_t t0 = ticks(); ticks() - t0 < (port == door ? 2500 : 1500) && (alone || !quit) && !(port == door && !ok.empty());) {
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
    if (port == PORT) {
        char s[80];
        snprintf(s, sizeof(s), "recherche : %d adresses essayees, %d appareil(s) Meshtastic", (int)t.size(), (int)ok.size());
        log(s);
    }
    return ok;
}
std::string Mesh::search(int port)
{
    const std::vector<std::string> ok = scan(port);
    if (port == door) return ok.empty() ? "" : ok[0];
    for (auto &a : ok) { // la passerelle, pas l'ecran en Wi-Fi
        Io x;
        wait(500);
        if (quit || rest() || !x.tcp(a, 4000, PORT)) continue;
        hw = 0;
        if (session(x, false) && hw == RAK4631) return a;
    }
    return "";
}
void Mesh::run(void)
{
    int misses = 0;
    int fights = 0; // liaisons prises par un autre, coup sur coup
    uint32_t lost = 0;
    while (!quit) {
        again = false;
        if (rest()) { if (state != Paused) log("appareil laisse a un autre"); state = Paused; wait(300); continue; }
        Io x;
        bool open = false;
        const bool com = serial;
        state = Searching;
#ifdef _WIN32
        if (com) {
            const std::string p = serialPort();
            open = !p.empty() && x.com(p);
        } else
#endif
        {
            if (seek && ownAddresses().empty()) { state = Away; wait(3000); continue; }
            const std::string pc = seek ? search(door) : "";
            relayed = !pc.empty() && x.tcp(pc, 3000, door);
            if (relayed) open = true;
            else if (seek && lost && ticks() - lost < 10000) { wait(1000); continue; } // le PC vient peut-etre de reprendre l'appareil : passer par lui
            else {
            if (address.empty()) { address = search(PORT); if (!address.empty()) { found(address); wait(500); } }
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
            if (!rest() && !again && !quit) {
                x.shut();
                lost = relayed ? 0 : ticks() | 1;
                // L'appareil n'accepte qu'un programme : quand un autre arrive, il ferme lui-meme la liaison du precedent
                const bool taken = x.closed && !relayed && !com;
                if (taken) fights = ticks() - t0 > courtesy * 3 / 2 ? 1 : fights + 1;
                // PC : reprise une fois, le telephone passera ensuite par lui. Telephone : deux fois. Perdue encore : l'autre ne peut pas
                // passer par le PC, lui laisser la place, chaque fois plus longtemps, au lieu de se la disputer sans fin
                const int more = fights - (seek ? 2 : share ? 1 : 0);
                log(!taken ? "liaison coupee" : more > 0 ? "liaison prise par un autre programme, place laissee" : "liaison prise par un autre programme");
                if (taken && more > 0) { state = Taken; wait(courtesy * std::min(more, 5)); }
                else wait(seek ? 1000 : taken ? 15000 : 10000); // tant que l'autre lit sa liste, jusqu'a 21 s, l'appareil refuse toute liaison
            }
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
    std::string f = {(char)0x94, (char)0xC3, (char)(m.size() >> 8), (char)m.size()};
    return io->write(f + m);
}
// any = faux : ne lire que les reglages, pour savoir quel appareil repond
bool Mesh::session(Io &x, bool any)
{
    { std::lock_guard<std::mutex> l(out); io = &x; }
    complete = false;
    if (any) { std::lock_guard<std::mutex> l(shelf); kept.clear(); stations.clear(); }
    std::string b;
    char r[4096];
    uint32_t start = ticks(), news = start, asked = 0, beat = start;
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
        if (!complete && (t - start > 60000 || (!relayed && t - start > 12000 && t - news > 9000)) /* le PC peut etre lui-meme en train de se relier */) break;
        const int n = x.read(r, sizeof(r));
        if (n < 0) break;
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
            if (any && share) keep(m);
        }
        if (complete && !any) { ok = true; break; }
        if (complete && !ready) {
            ready = ok = true;
            state = Connected;
            char l[90];
            snprintf(l, sizeof(l), "connecte en %u ms, materiel %u, %s", (unsigned)(ticks() - start), (unsigned)hw, serial ? "USB" : relayed ? "par le PC" : "Ethernet");
            log(l);
        }
        if (ready && ticks() - beat > 240000) { beat = ticks(); if (!send(std::string("\x3a\x00", 2))) break; } // garde la liaison ouverte
    }
    send(Out().u(4, 1).s); // deconnexion propre
    { std::lock_guard<std::mutex> l(out); io = nullptr; }
    if (!any) std::this_thread::sleep_for(std::chrono::milliseconds(200));
    return ok;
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
        if (c.has(6)) { const uint32_t h = (uint32_t)In(c.d(6)).u(8); if (h) hops = h; }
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
    if (from == mine && port == 1 && relayed && !in.empty()) { // ecrit sur le PC, qui parle au nom du meme appareil
        const uint8_t ch = (uint8_t)p.u(3);
        post([=, this](RadioFace *f) { const uint32_t t = (uint32_t)time(nullptr); if (onText) onText({from, to, t, ch, in, true}); f->message(from, to, ch, t, in.c_str(), true); f->sentStatus(true); });
        return;
    }
    if (from == mine || !from) return;
    const int32_t rssi = (int32_t)p.u(12);
    const float snr = p.fl(8);
    const bool mqtt = p.u(14) != 0;
    post([=, this](RadioFace *f) { (mqtt ? internet : radio)++; f->packet(from, mqtt ? 0 : rssi, mqtt ? 0 : snr, mqtt); });
    if (id) { for (uint32_t x : seen) if (x == id) return; seen.push_back(id); if (seen.size() > 200) seen.erase(seen.begin()); }
    if (port == 1 && !in.empty()) {
        const uint8_t ch = (uint8_t)p.u(3);
        if (to != 0xFFFFFFFF && to != mine) return;
        post([=, this](RadioFace *f) {
            const uint32_t now = (uint32_t)time(nullptr), t = rx > 1700000000 && rx < now + 600 ? rx : now;
            if (onText) onText({from, to, t, ch, in, false});
            f->message(from, to, ch, t, in.c_str(), now - t > 600 && now > t); // arrive pendant que l'application etait fermee : range sans alerte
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
    if (share) { std::lock_guard<std::mutex> l(shelf); fresh.push_back(Out().b(2, Out().fix(1, me).fix(2, to).u(3, ch).b(4, data).fix(6, id).s).s); }
    waiting.push_back({id, direct});
    if (waiting.size() > 20) waiting.erase(waiting.begin());
    if (onText) onText({me, to, (uint32_t)time(nullptr), ch, text, true});
    return true;
}
void Mesh::setPlace(int32_t la, int32_t lo, uint32_t now)
{
    if (state != Connected || !me) return;
    const std::string pos = Out().fix(1, (uint32_t)la).fix(2, (uint32_t)lo).fix(4, now).u(5, 1).s;
    const std::string data = Out().u(1, 6).b(2, Out().b(41, pos).s).s;
    send(Out().b(1, Out().fix(2, me).b(4, data).fix(6, dice()).u(10, 1).s).s);
}

// ---------------------------------------------------------------- liaison pretee au telephone
void Mesh::keep(const std::string &m)
{
    const In r(m);
    std::lock_guard<std::mutex> l(shelf);
    if (r.has(2)) fresh.push_back(m);
    else if (r.has(4)) { stations[(uint32_t)In(r.d(4)).u(1)] = m; if (complete) fresh.push_back(m); }
    else if (r.has(3) || r.has(13)) kept.push_back(m);
    else if (r.has(5)) { const In c(r.d(5)); if (c.has(6)) kept.push_back(m); }
    else if (r.has(10)) { const In c(r.d(10)); kept.push_back(Out().b(10, Out().u(1, c.u(1)).b(2, Out().b(3, In(c.d(2)).d(3)).s).u(3, c.u(3)).s).s); } // nom du canal, sans sa cle
    if (fresh.size() > 200) fresh.erase(fresh.begin(), fresh.begin() + 100);
}
void Mesh::fromPhone(const std::string &m) // textes et position seulement
{
    const In p(In(m).d(1)), d(p.d(4));
    const std::string in = d.d(2);
    if (d.u(1) == 1 && !in.empty()) {
        const uint32_t to = (uint32_t)p.u(2);
        const uint8_t ch = (uint8_t)p.u(3);
        if (!send(m)) return;
        post([=, this](RadioFace *f) { const uint32_t t = (uint32_t)time(nullptr); if (onText) onText({me, to, t, ch, in, true}); f->message(me, to, ch, t, in.c_str(), true); f->sentStatus(true); });
    } else if (d.u(1) == 6) {
        const In a(in);
        if (a.f.size() == 1 && a.has(41)) send(m);
    }
}
void Mesh::lend(void)
{
    struct Phone { SOCKET s; std::string in; uint32_t asked; }; // asked : presentation attendue
    std::vector<Phone> phones;
    SOCKET entry = INVALID_SOCKET;
    auto put = [](SOCKET s, const std::string &m) {
        const std::string f = std::string({(char)0x94, (char)0xC3, (char)(m.size() >> 8), (char)m.size()}) + m;
        size_t at = 0;
        for (int i = 0; at < f.size() && i < 20; i++) {
            const int k = (int)::send(s, f.data() + at, (int)(f.size() - at), 0);
            if (k > 0) at += k;
            else std::this_thread::sleep_for(std::chrono::milliseconds(20));
        }
        return at == f.size();
    };
    while (!quit) {
        if (!share || serial || state == Nothing || state == Taken) { // sinon garde les telephones, meme pendant une reprise de la liaison
            for (auto &p : phones) closesock(p.s);
            phones.clear();
            if (entry != INVALID_SOCKET) closesock(entry);
            entry = INVALID_SOCKET;
            std::this_thread::sleep_for(std::chrono::milliseconds(200));
            continue;
        }
        if (entry == INVALID_SOCKET) {
            sockaddr_in a = {};
            a.sin_family = AF_INET;
            a.sin_port = htons((uint16_t)door);
            if (here) a.sin_addr.s_addr = htonl(0x7F000001);
            entry = socket(AF_INET, SOCK_STREAM, 0);
            if (bind(entry, (sockaddr *)&a, sizeof(a)) || listen(entry, 4)) { closesock(entry); entry = INVALID_SOCKET; log("partage : port 4404 occupe"); for (int i = 0; i < 100 && !quit; i++) std::this_thread::sleep_for(std::chrono::milliseconds(100)); continue; }
            log("partage avec le telephone : pret");
        }
        fd_set r;
        FD_ZERO(&r); FD_SET(entry, &r);
        SOCKET top = entry;
        for (auto &p : phones) { FD_SET(p.s, &r); if (p.s > top) top = p.s; }
        timeval t = {0, 100000};
        const int n = select((int)top + 1, &r, nullptr, nullptr, &t);
        if (n > 0 && FD_ISSET(entry, &r)) {
            sockaddr_in a = {};
            socklen_t z = sizeof(a);
            const SOCKET s = accept(entry, (sockaddr *)&a, &z);
            const uint32_t ip = ntohl(a.sin_addr.s_addr);
            if (s != INVALID_SOCKET && (phones.size() >= 4 || (!isPrivate(ip) && ip >> 24 != 127))) closesock(s);
            else if (s != INVALID_SOCKET) {
#ifdef _WIN32
                u_long on = 1;
                ioctlsocket(s, FIONBIO, &on);
#endif
                phones.push_back({s, "", 0});
            }
        }
        std::vector<std::string> news;
        { std::lock_guard<std::mutex> l(shelf); news.swap(fresh); }
        for (size_t i = 0; i < phones.size();) {
            Phone &p = phones[i];
            bool ok = true;
            if (n > 0 && FD_ISSET(p.s, &r)) {
                char b[2048];
                const int k = (int)recv(p.s, b, sizeof(b), 0);
                if (k <= 0) ok = false;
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
                p.in.erase(0, 4 + len);
                const In q(m);
                if (q.has(3)) p.asked = (uint32_t)q.u(3);
                else if (q.has(4)) ok = false;
                else if (q.has(100)) { // propre a MeshLink : le telephone va regler l'appareil (secondes), 1 quand il a fini
                    const uint32_t v = (uint32_t)std::min<uint64_t>(q.u(100), 300);
                    const bool own = hold && v > 1; // ce PC le regle deja lui-meme : le telephone attendra
                    ok = put(p.s, Out().u(101, own ? 2 : 1).s);
                    if (!own) yield = v > 1 ? (ticks() + v * 1000) | 1 : 0;
                    log(own ? "reglage demande par le telephone, refuse : ce PC regle l'appareil" : v > 1 ? "appareil laisse au telephone, qui le regle" : "le telephone a fini de regler l'appareil");
                }
                else if (q.has(1)) fromPhone(m);
            }
            for (auto &x : news) if (ok) ok = put(p.s, x);
            if (ok && p.asked && state == Connected) {
                std::vector<std::string> all;
                { std::lock_guard<std::mutex> l(shelf); all = kept; if (p.asked != 69420) for (auto &x : stations) all.push_back(x.second); }
                all.push_back(Out().u(7, p.asked).s);
                p.asked = 0;
                for (auto &x : all) if (ok) ok = put(p.s, x);
                char l[60];
                snprintf(l, sizeof(l), "partage : telephone relie, %d trames", (int)all.size());
                log(l);
            }
            if (ok) { i++; continue; }
            closesock(p.s);
            phones.erase(phones.begin() + i);
        }
    }
    for (auto &p : phones) closesock(p.s);
    if (entry != INVALID_SOCKET) closesock(entry);
}
