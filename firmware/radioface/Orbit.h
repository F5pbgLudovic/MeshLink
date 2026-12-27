// MeshLink - (c) 2026 F5PBG - GPL v3
// Passages de la Station spatiale internationale (ISS) : lecture des elements d'orbite, modele SGP4, visee depuis le sol, recherche des passages.
// SGP4 : Spacetrack Report no 3 revu par D. Vallado en 2006 (AIAA 2006-6753), orbites basses seulement. Sans dependance : verifie sur PC.
#pragma once
#include <math.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

// got : heure de reception ; epoch : secondes UTC ; angles en degres ; mm : tours par jour
struct Orbit { uint32_t magic, got; double epoch, inc, node, ecc, arg, ma, mm, drag; };

static inline int32_t dayOf(int y, int m, int d) // jours depuis le 1er janvier 1970
{
    y -= m <= 2;
    const int e = (y >= 0 ? y : y - 399) / 400;
    const unsigned q = (unsigned)(y - e * 400), n = (153 * (m + (m > 2 ? -3 : 9)) + 2) / 5 + d - 1;
    return e * 146097 + (int32_t)(q * 365 + q / 4 - q / 100 + n) - 719468;
}
// Les deux lignes du satellite num, ou qu'elles soient dans la reponse ; leur chiffre de controle doit etre juste
static inline bool orbitRead(const char *s, int num, uint32_t now, Orbit &o)
{
    auto sum = [](const char *l) {
        int n = 0;
        for (int i = 0; i < 68; i++) n += l[i] >= '0' && l[i] <= '9' ? l[i] - '0' : l[i] == '-';
        return n % 10 == l[68] - '0';
    };
    auto num8 = [](const char *l, int at, int n, bool dot) { // colonnes comptees a partir de 1 ; dot : virgule sous-entendue au debut
        char b[20] = "0.";
        memcpy(b + (dot ? 2 : 0), l + at - 1, n);
        b[n + (dot ? 2 : 0)] = 0;
        return atof(b);
    };
    char k[12];
    snprintf(k, sizeof(k), "1 %05d", num);
    for (const char *a = strstr(s, k); a; a = strstr(a + 1, k)) {
        const char *b = strchr(a, '\n');
        if (!b || b - a < 69 || strlen(++b) < 69 || b[0] != '2' || memcmp(a + 1, b + 1, 6) || !sum(a) || !sum(b)) continue;
        const int y = (int)num8(a, 19, 2, false);
        char m[12]; // trainee : « 10664-3 » vaut 0,10664 fois 10 puissance -3
        snprintf(m, sizeof(m), "0.%.5se%.2s", a + 54, a + 59);
        Orbit r = {0, now, (dayOf(y < 57 ? 2000 + y : 1900 + y, 1, 1) - 1 + num8(a, 21, 12, false)) * 86400.0, num8(b, 9, 8, false), num8(b, 18, 8, false), num8(b, 27, 7, true), num8(b, 35, 8, false), num8(b, 44, 8, false), num8(b, 53, 11, false), (a[53] == '-' ? -1 : 1) * atof(m)};
        if (r.mm < 11 || r.mm > 17 || r.ecc > .1 || r.inc <= 0 || r.inc >= 180) continue; // pas une orbite basse
        o = r;
        return true;
    }
    return false;
}

struct Sgp4 {
    double t0 = 0, ec, ar, in, mo, no, bs, n, ao, con41, con42, c1, c4, c5, x1m, x7m, mdot, adot, ndot, omg, xmc, nodecf, t2, xlc, ayc, delmo, eta, sinmo, d2, d3, d4, t3, t4, t5, sini, cosi;
    bool low;
    static constexpr double RE = 6378.135, XKE = 0.0743669161331734132, J2 = 0.001082616, J3 = -0.00000253881, J4 = -0.00000165597, PI2 = 6.283185307179586;
    void init(const Orbit &o)
    {
        const double R = PI2 / 360, X23 = 2. / 3;
        t0 = o.epoch;
        ec = o.ecc; ar = o.arg * R; in = o.inc * R; mo = o.ma * R; no = o.node * R; bs = o.drag;
        const double nk = o.mm * PI2 / 1440;
        cosi = cos(in); sini = sin(in);
        const double c2 = cosi * cosi, om = 1 - ec * ec, rt = sqrt(om), ak = pow(XKE / nk, X23), d1 = .75 * J2 * (3 * c2 - 1) / (rt * om);
        double del = d1 / (ak * ak);
        const double ad = ak * (1 - del * del - del * (1. / 3 + 134 * del * del / 81));
        del = d1 / (ad * ad);
        n = nk / (1 + del);
        ao = pow(XKE / n, X23);
        const double po = ao * om, rp = ao * (1 - ec);
        con42 = 1 - 5 * c2;
        con41 = -con42 - c2 - c2;
        low = rp < 220 / RE + 1;
        double sf = 78 / RE + 1, qz = pow((120 - 78) / RE, 4);
        const double per = (rp - 1) * RE;
        if (per < 156) {
            sf = per < 98 ? 20 : per - 78;
            qz = pow((120 - sf) / RE, 4);
            sf = sf / RE + 1;
        }
        const double pv = 1 / (po * po), ts = 1 / (ao - sf);
        eta = ao * ec * ts;
        const double e2 = eta * eta, ee = ec * eta, ps = fabs(1 - e2), co = qz * pow(ts, 4), co1 = co / pow(ps, 3.5);
        const double cc2 = co1 * n * (ao * (1 + 1.5 * e2 + ee * (4 + e2)) + .375 * J2 * ts / ps * con41 * (8 + 3 * e2 * (8 + e2)));
        c1 = bs * cc2;
        const double cc3 = ec > 1e-4 ? -2 * co * ts * J3 / J2 * n * sini / ec : 0;
        x1m = 1 - c2;
        c4 = 2 * n * co1 * ao * om * (eta * (2 + .5 * e2) + ec * (.5 + 2 * e2) - J2 * ts / (ao * ps) * (-3 * con41 * (1 - 2 * ee + e2 * (1.5 - .5 * ee)) + .75 * x1m * (2 * e2 - ee * (1 + e2)) * cos(2 * ar)));
        c5 = 2 * co1 * ao * om * (1 + 2.75 * (e2 + ee) + ee * e2);
        const double c4i = c2 * c2, t1 = 1.5 * J2 * pv * n, tb = .5 * t1 * J2 * pv, tc = -.46875 * J4 * pv * pv * n;
        mdot = n + .5 * t1 * rt * con41 + .0625 * tb * rt * (13 - 78 * c2 + 137 * c4i);
        adot = -.5 * t1 * con42 + .0625 * tb * (7 - 114 * c2 + 395 * c4i) + tc * (3 - 36 * c2 + 49 * c4i);
        const double xh = -t1 * cosi;
        ndot = xh + (.5 * tb * (4 - 19 * c2) + 2 * tc * (3 - 7 * c2)) * cosi;
        omg = bs * cc3 * cos(ar);
        xmc = ec > 1e-4 ? -X23 * co * bs / ee : 0;
        nodecf = 3.5 * om * xh * c1;
        t2 = 1.5 * c1;
        const double dn = fabs(cosi + 1) > 1.5e-12 ? 1 + cosi : 1.5e-12;
        xlc = -.25 * J3 / J2 * sini * (3 + 5 * cosi) / dn;
        ayc = -.5 * J3 / J2 * sini;
        delmo = pow(1 + eta * cos(mo), 3);
        sinmo = sin(mo);
        x7m = 7 * c2 - 1;
        const double q = c1 * c1, u = (d2 = 4 * ao * ts * q) * ts * c1 / 3;
        d3 = (17 * ao + sf) * u;
        d4 = .5 * u * ao * ts * (221 * ao + 31 * sf) * c1;
        t3 = d2 + 2 * q;
        t4 = .25 * (3 * d3 + c1 * (12 * d2 + 10 * q));
        t5 = .2 * (3 * d4 + 12 * c1 * d3 + 6 * d2 * d2 + 15 * q * (2 * d2 + q));
    }
    // Position en km et vitesse en km/s, repere TEME, t minutes apres l'epoque
    bool at(double t, double *r, double *v) const
    {
        const double xm = mo + mdot * t, t22 = t * t;
        double ag = ar + adot * t, mm = xm, ta = 1 - c1 * t, te = bs * c4 * t, tl = t2 * t22;
        const double nd = fmod(no + ndot * t + nodecf * t22, PI2);
        if (!low) {
            const double q = 1 + eta * cos(xm), d = omg * t + xmc * (q * q * q - delmo);
            mm += d;
            ag -= d;
            ta -= t22 * (d2 + t * (d3 + t * d4));
            te += bs * c5 * (sin(mm) - sinmo);
            tl += t22 * t * (t3 + t * (t4 + t * t5));
        }
        const double am = pow(XKE / n, 2. / 3) * ta * ta, nm = XKE / pow(am, 1.5);
        double e = ec - te;
        if (e >= 1 || e < -.001) return false;
        if (e < 1e-6) e = 1e-6;
        mm += n * tl;
        const double ax = e * cos(ag), w = 1 / (am * (1 - e * e)), ay = e * sin(ag) + w * ayc, u = fmod(mm + ag + w * xlc * ax, PI2); // Kepler
        double E = u, s = 0, c = 1;
        for (int i = 0; i < 10; i++) {
            s = sin(E); c = cos(E);
            double d = (u - ay * c + ax * s - E) / (1 - c * ax - s * ay);
            d = d > .95 ? .95 : d < -.95 ? -.95 : d;
            E += d;
            if (fabs(d) < 1e-12) break;
        }
        s = sin(E); c = cos(E);
        const double ec1 = ax * c + ay * s, es = ax * s - ay * c, l2 = ax * ax + ay * ay, pl = am * (1 - l2);
        if (pl < 0) return false;
        const double rl = am * (1 - ec1), rd = sqrt(am) * es / rl, rv = sqrt(pl) / rl, b = sqrt(1 - l2), q = es / (1 + b);
        const double su0 = am / rl * (s - ay - ax * q), cu0 = am / rl * (c - ax + ay * q), s2 = 2 * cu0 * su0, k2 = 1 - 2 * su0 * su0;
        const double p1 = .5 * J2 / pl, p2 = p1 / pl, mr = rl * (1 - 1.5 * p2 * b * con41) + .5 * p1 * x1m * k2;
        const double su = atan2(su0, cu0) - .25 * p2 * x7m * s2, xn = nd + 1.5 * p2 * cosi * s2, xi = in + 1.5 * p2 * cosi * sini * k2;
        const double mv = rd - nm * p1 * x1m * s2 / XKE, rf = rv + nm * p1 * (x1m * k2 + 1.5 * con41) / XKE;
        const double ss = sin(su), cs = cos(su), sn = sin(xn), cn = cos(xn), si = sin(xi), ci = cos(xi), mx = -sn * ci, my = cn * ci;
        const double U[3] = {mx * ss + cn * cs, my * ss + sn * cs, si * ss}, V[3] = {mx * cs - cn * ss, my * cs - sn * ss, si * cs};
        for (int i = 0; i < 3; i++) { r[i] = mr * U[i] * RE; v[i] = (mv * U[i] + rf * V[i]) * RE * XKE / 60; }
        return mr >= 1;
    }
};

// Vue d'un lieu : azimut et hauteur en degres, distance en km, vitesse d'eloignement en km/s. Sous la station : lat, lon, alt. lit : eclairee par le soleil ; sun : hauteur du soleil au lieu
struct Look { double az, el, km, away, lat, lon, alt, sun; bool lit; };
static inline bool orbitLook(const Sgp4 &s, double t, double la, double lo, Look &k)
{
    double r[3], v[3];
    if (!s.at((t - s.t0) / 60, r, v)) return false;
    const double R = Sgp4::PI2 / 360, d = (t - 946728000) / 86400, T = d / 36525; // jours depuis le 1er janvier 2000 a midi
    const double g = fmod(67310.54841 + (876600 * 3600. + 8640184.812866) * T + .093104 * T * T, 86400) / 86400 * Sgp4::PI2, c = cos(g), n = sin(g); // rotation de la Terre
    const double w = 7.292115e-5, x = c * r[0] + n * r[1], y = -n * r[0] + c * r[1], z = r[2], vx = c * v[0] + n * v[1] + w * y, vy = -n * v[0] + c * v[1] - w * x, vz = v[2];
    const double A = 6378.137, E2 = .00669437999014, sa = sin(la * R), ca = cos(la * R), so = sin(lo * R), co = cos(lo * R), N = A / sqrt(1 - E2 * sa * sa);
    const double dx = x - N * ca * co, dy = y - N * ca * so, dz = z - N * (1 - E2) * sa;
    const double e = -so * dx + co * dy, o = -sa * co * dx - sa * so * dy + ca * dz, u = ca * co * dx + ca * so * dy + sa * dz;
    k.km = sqrt(dx * dx + dy * dy + dz * dz);
    k.az = atan2(e, o) / R;
    if (k.az < 0) k.az += 360;
    k.el = asin(u / k.km) / R;
    k.away = (dx * vx + dy * vy + dz * vz) / k.km;
    const double p = sqrt(x * x + y * y);
    double f = atan2(z, p * (1 - E2)), h = 0;
    for (int i = 0; i < 3; i++) { const double q = A / sqrt(1 - E2 * sin(f) * sin(f)); h = p / cos(f) - q; f = atan2(z, p * (1 - E2 * q / (q + h))); }
    k.lat = f / R;
    k.lon = atan2(y, x) / R;
    k.alt = h;
    const double L = (280.460 + .9856474 * d) * R, G = (357.528 + .9856003 * d) * R, l = L + (1.915 * sin(G) + .020 * sin(2 * G)) * R, ob = 23.439 * R; // soleil, a un centieme de degre
    const double X = cos(l), Y = cos(ob) * sin(l), Z = sin(ob) * sin(l), sx = c * X + n * Y, sy = -n * X + c * Y;
    k.sun = asin(ca * co * sx + ca * so * sy + sa * Z) / R;
    const double q = x * sx + y * sy + z * Z;
    k.lit = q > 0 || x * x + y * y + z * z - q * q > 6371. * 6371.;
    return true;
}

// Un passage : lever, point le plus haut et coucher en secondes UTC ; from, to : pendant quoi elle se voit a l'oeil nu, 0 si jamais ; azimuts et hauteur en degres
struct Pass { uint32_t rise, top, set, from, to; int16_t azRise, azTop, azSet; uint8_t high; };
struct PassFinder { // cherche par petits pas, pour ne pas figer l'ecran
    enum { MAX = 32 };
    Sgp4 s; double la, lo, t, end, back, best; Look k; int n; bool in; Pass p[MAX];
    void start(const Orbit &o, double a, double b, uint32_t from, uint32_t to)
    {
        s.init(o);
        la = a; lo = b; t = back = from; end = to; n = 0; in = false;
    }
    double up(double x) { return orbitLook(s, x, la, lo, k) ? k.el : -90; }
    double cross(double a, double b) // horizon entre a, dessous, et b, dessus, ou l'inverse
    {
        const bool r = up(a) > 0;
        while (fabs(b - a) > .5) { const double m = (a + b) / 2; (up(m) > 0) == r ? a = m : b = m; }
        return (a + b) / 2;
    }
    bool step(void) // faux : fini
    {
        if (n >= MAX || (!in && t >= end)) return false;
        const double e = up(t);
        const Look q = k;
        Pass &x = p[n];
        if (!in) {
            if (e <= 0) { back = t; t += e < -30 ? 300 : e < -12 ? 120 : 40; return true; }
            x = {};
            in = true;
            best = -1;
            if (back < t) t = cross(back, t);
            x.rise = (uint32_t)lround(t);
            up(t);
            x.azRise = (int16_t)lround(k.az) % 360;
            t += 5;
            return true;
        }
        if (e > 0) {
            if (e > best) { best = e; x.top = (uint32_t)t; }
            if (e >= 10 && q.lit && q.sun < -6) { if (!x.from) x.from = (uint32_t)t; x.to = (uint32_t)t; }
            back = t;
            t += 10;
            return true;
        }
        x.set = (uint32_t)lround(cross(back, t));
        up(x.set);
        x.azSet = (int16_t)lround(k.az) % 360;
        for (int i = 8; i; i /= 2) for (int j = -1; j < 2; j += 2) { const double h = up((double)x.top + j * i); if (h > best) { best = h; x.top += j * i; } } // a la seconde
        up(x.top);
        x.azTop = (int16_t)lround(k.az) % 360;
        x.high = (uint8_t)lround(best < 0 ? 0 : best);
        if (x.to < x.from + 20) x.from = x.to = 0;
        if (x.set > x.rise + 20 && best > 0) n++;
        in = false;
        t = back = x.set + 3600; // jamais deux passages en moins d'une heure
        return true;
    }
};
static inline double doppler(double mhz, double away) { return mhz * (1 - away / 299792.458); } // frequence recue
