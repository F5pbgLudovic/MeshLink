// MeshLink - (c) 2026 F5PBG - GPL v3
// Trames Meshtastic : protobuf reduit au necessaire, prise reseau ou port serie.
#pragma once
#include <chrono>
#include <stdint.h>
#include <string.h>
#include <string>
#include <thread>
#include <vector>
#ifdef _WIN32
#include <winsock2.h>
#include <ws2tcpip.h>
#include <iphlpapi.h>
#include <windows.h>
#define closesock closesocket
#ifndef SIO_TCP_SET_ACK_FREQUENCY
#define SIO_TCP_SET_ACK_FREQUENCY _WSAIOW(IOC_VENDOR, 23)
#endif
std::string serialPort(void); // windows/main.cpp : port USB de l'ecran, vide si absent
#else
#include <arpa/inet.h>
#include <errno.h>
#include <fcntl.h>
#include <net/if.h>
#include <ifaddrs.h>
#include <netinet/in.h>
#include <netinet/tcp.h>
#include <sys/select.h>
#include <sys/socket.h>
#include <unistd.h>
#define closesock close
typedef int SOCKET;
#define INVALID_SOCKET (-1)
#endif

// ---------------------------------------------------------------- protobuf, juste ce qu'il faut
struct Out {
    std::string s;
    void var(uint64_t v) { while (v > 127) { s += (char)(v | 128); v >>= 7; } s += (char)v; }
    Out &u(int n, uint64_t v) { if (v) { var(n << 3); var(v); } return *this; }
    Out &fix(int n, uint32_t v) { var(n << 3 | 5); s.append((const char *)&v, 4); return *this; }
    Out &b(int n, const std::string &v) { var(n << 3 | 2); var(v.size()); s += v; return *this; }
};
struct In { // message lu : dernier exemplaire de chaque champ ; les champs inconnus sont conserves par bytes()
    struct F { int n; uint64_t v; std::string d; int w; };
    std::vector<F> f;
    bool ok = true;
    In(void) {}
    In(const std::string &s)
    {
        size_t p = 0;
        auto var = [&]() { uint64_t v = 0; for (int k = 0; k < 64; k += 7) { if (p >= s.size()) { ok = false; return v; } uint8_t c = s[p++]; v |= (uint64_t)(c & 127) << k; if (c < 128) return v; } ok = false; return v; };
        while (ok && p < s.size()) {
            const uint64_t k = var();
            F x = {(int)(k >> 3), 0, "", (int)(k & 7)};
            const int w = k & 7, len = w == 5 ? 4 : w == 1 ? 8 : 0;
            if (w == 0) x.v = var();
            else if (len) { if (s.size() - p < (size_t)len) { ok = false; break; } memcpy(&x.v, &s[p], len); p += len; }
            else if (w == 2) { const uint64_t n = var(); if (!ok || n > s.size() - p) { ok = false; break; } x.d = s.substr(p, n); p += n; }
            else ok = false;
            if (ok) f.push_back(std::move(x));
        }
        if (!ok) f.clear();
    }
    const F *get(int n) const { for (size_t i = f.size(); i--;) if (f[i].n == n) return &f[i]; return nullptr; }
    bool has(int n) const { return get(n); }
    uint64_t u(int n) const { auto *x = get(n); return x ? x->v : 0; }
    std::string d(int n) const { auto *x = get(n); return x ? x->d : std::string(); }
    float fl(int n) const { uint32_t v = (uint32_t)u(n); float r; memcpy(&r, &v, 4); return r; }
    // Modification : valeur nulle = champ absent, comme le veut proto3
    In &put(int n, int w, uint64_t v, const std::string &d)
    {
        size_t at = f.size();
        for (size_t i = f.size(); i--;) if (f[i].n == n) { f.erase(f.begin() + i); at = i; }
        f.insert(f.begin() + at, F{n, v, d, w});
        return *this;
    }
    In &drop(int n) { for (size_t i = f.size(); i--;) if (f[i].n == n) f.erase(f.begin() + i); return *this; }
    In &set(int n, uint64_t v) { return v ? put(n, 0, v, "") : drop(n); }
    In &fix(int n, uint32_t v) { return put(n, 5, v, ""); }
    In &real(int n, float x) { uint32_t v; memcpy(&v, &x, 4); return x ? put(n, 5, v, "") : drop(n); }
    In &str(int n, const std::string &s) { return s.empty() ? drop(n) : put(n, 2, 0, s); }
    In &msg(int n, const In &m) { return put(n, 2, 0, m.bytes()); }
    std::string bytes(void) const
    {
        Out o;
        for (auto &x : f) {
            if (x.w == 2) { o.b(x.n, x.d); continue; }
            o.var((uint64_t)x.n << 3 | x.w);
            if (x.w == 0) o.var(x.v);
            else o.s.append((const char *)&x.v, x.w == 5 ? 4 : 8);
        }
        return o.s;
    }
};

// ---------------------------------------------------------------- prise reseau ou port serie
struct Wire {
    SOCKET s = INVALID_SOCKET;
    bool closed = false; // fermee proprement par l'autre bout, ce n'est pas une panne du reseau
#ifdef _WIN32
    HANDLE h = INVALID_HANDLE_VALUE;
#endif
    bool tcp(const std::string &a, int ms, int port, bool quick = false) // quick : un refus est definitif ; sinon Windows insiste pendant 2 s
    {
        closed = false;
        s = begin(a, port, quick);
        if (s == INVALID_SOCKET) return false;
        fd_set w, e;
        FD_ZERO(&w); FD_ZERO(&e); FD_SET(s, &w); FD_SET(s, &e);
        timeval t = {ms / 1000, ms % 1000 * 1000};
        int err = 1;
        socklen_t n = sizeof(err);
        if (select((int)s + 1, nullptr, &w, &e, &t) > 0 && FD_ISSET(s, &w)) getsockopt(s, SOL_SOCKET, SO_ERROR, (char *)&err, &n);
        if (err) { shut(); return false; }
        int one = 1;
        setsockopt(s, IPPROTO_TCP, TCP_NODELAY, (const char *)&one, sizeof(one));
#ifdef _WIN32
        // La passerelle attend chaque accuse de reception avant la trame suivante ; Windows les retarde de 200 ms : liste lue en 21 s au lieu de 2
        DWORD each = 1, z = 0;
        WSAIoctl(s, SIO_TCP_SET_ACK_FREQUENCY, &each, sizeof(each), nullptr, 0, &z, nullptr, nullptr);
#endif
        return true;
    }
    static SOCKET begin(const std::string &a, int port, bool quick = false) // connexion lancee, sans attendre
    {
        sockaddr_in q = {};
        q.sin_family = AF_INET;
        q.sin_port = htons((uint16_t)port);
        if (inet_pton(AF_INET, a.c_str(), &q.sin_addr) != 1) return INVALID_SOCKET;
        SOCKET x = socket(AF_INET, SOCK_STREAM, 0);
        if (x == INVALID_SOCKET) return x;
#ifdef _WIN32
        u_long on = 1;
        ioctlsocket(x, FIONBIO, &on);
        struct { USHORT delay; UCHAR more; } once = {0xFFFF, 0xFE}; // delai habituel, aucune nouvelle tentative
        DWORD z = 0;
        if (quick) WSAIoctl(x, _WSAIOW(IOC_VENDOR, 17), &once, sizeof(once), nullptr, 0, &z, nullptr, nullptr); // SIO_TCP_INITIAL_RTO
#else
        (void)quick;
        fcntl(x, F_SETFL, fcntl(x, F_GETFL, 0) | O_NONBLOCK);
#endif
        connect(x, (sockaddr *)&q, sizeof(q));
        return x;
    }
    bool com(const std::string &p)
    {
#ifdef _WIN32
        h = CreateFileA(("\\\\.\\" + p).c_str(), GENERIC_READ | GENERIC_WRITE, 0, nullptr, OPEN_EXISTING, 0, nullptr);
        if (h == INVALID_HANDLE_VALUE) return false;
        DCB d = {};
        d.DCBlength = sizeof(d);
        GetCommState(h, &d);
        d.BaudRate = 115200; d.ByteSize = 8; d.Parity = NOPARITY; d.StopBits = ONESTOPBIT;
        d.fBinary = 1; d.fOutxCtsFlow = d.fOutxDsrFlow = d.fDsrSensitivity = d.fOutX = d.fInX = 0;
        d.fDtrControl = DTR_CONTROL_DISABLE; d.fRtsControl = RTS_CONTROL_DISABLE; // CH340 : ne pas redemarrer l'ecran
        COMMTIMEOUTS t = {MAXDWORD, MAXDWORD, 250, 0, 2000};
        SetupComm(h, 65536, 4096);
        return SetCommState(h, &d) && SetCommTimeouts(h, &t);
#else
        (void)p;
        return false;
#endif
    }
    int read(char *b, int n) // 0 : rien pour l'instant, -1 : coupe
    {
#ifdef _WIN32
        if (h != INVALID_HANDLE_VALUE) { DWORD k = 0; return ReadFile(h, b, n, &k, nullptr) ? (int)k : -1; }
#endif
        fd_set r;
        FD_ZERO(&r); FD_SET(s, &r);
        timeval t = {0, 250000};
        const int q = select((int)s + 1, &r, nullptr, nullptr, &t);
        if (q <= 0) return q;
        const int k = (int)recv(s, b, n, 0);
#ifndef _WIN32
        int one = 1;
        setsockopt(s, IPPROTO_TCP, TCP_QUICKACK, &one, sizeof(one)); // meme raison ; a redemander a chaque lecture sous Android
#endif
        if (!k) closed = true;
        return k > 0 ? k : -1;
    }
    bool write(const std::string &d)
    {
#ifdef _WIN32
        if (h != INVALID_HANDLE_VALUE) { DWORD k = 0; return WriteFile(h, d.data(), (DWORD)d.size(), &k, nullptr) && k == d.size(); }
#endif
        size_t at = 0;
        for (int i = 0; at < d.size() && i < 40; i++) {
#ifdef _WIN32
            const int k = ::send(s, d.data() + at, (int)(d.size() - at), 0);
#else
            const int k = (int)::send(s, d.data() + at, d.size() - at, MSG_NOSIGNAL);
#endif
            if (k > 0) at += k;
            else std::this_thread::sleep_for(std::chrono::milliseconds(50));
        }
        return at == d.size();
    }
    void finish(int ms) // l'autre bout lit tout, puis ferme lui-meme ; couper avant lui perdrait les derniers ordres
    {
#ifdef _WIN32
        if (h != INVALID_HANDLE_VALUE) FlushFileBuffers(h);
#endif
        char b[2048];
        const auto t0 = std::chrono::steady_clock::now();
        while (s != INVALID_SOCKET && std::chrono::steady_clock::now() - t0 < std::chrono::milliseconds(ms)) if (read(b, sizeof(b)) < 0) break;
        shut();
    }
    void shut(void)
    {
        if (s != INVALID_SOCKET) closesock(s);
        s = INVALID_SOCKET;
#ifdef _WIN32
        if (h != INVALID_HANDLE_VALUE) CloseHandle(h);
        h = INVALID_HANDLE_VALUE;
#endif
    }
    bool live(void) const
    {
#ifdef _WIN32
        if (h != INVALID_HANDLE_VALUE) return true;
#endif
        return s != INVALID_SOCKET;
    }
    ~Wire() { shut(); }
};
