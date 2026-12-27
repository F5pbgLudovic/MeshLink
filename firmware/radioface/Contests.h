// MeshLink - (c) 2026 F5PBG - GPL v3
// Concours radioamateurs : dates calculees d'apres la regle fixee par chaque organisateur (« dernier week-end complet d'octobre »...), sans Internet.
// Regles relevees en decembre 2026 sur les sites des organisateurs. Heures UTC. Sans dependance : verifie sur PC avec les calendriers officiels.
#pragma once
#include "Orbit.h" // dayOf
#include <stdint.h>

enum { CT_NTH, CT_FULL, CT_LAST, CT_DATE, CT_WEEK }; // regles, expliquees plus bas
enum { CM_CW = 1, CM_SSB = 2, CM_RTTY = 4, CM_PSK = 8, CM_FT = 16, CM_ANY = 32 };
enum { CB_HF, CB_80_10, CB_80_20, CB_80_40, CB_160, CB_10, CB_HF_2M, CB_50, CB_144, CB_432, CB_THF, CB_UHF, CB_SHF };
static const char *const CT_BANDS[] = {"160 à 10 m", "80 à 10 m", "80 à 20 m", "80 et 40 m", "160 m", "10 m", "160 à 2 m", "50 MHz", "144 MHz", "432 MHz", "144 MHz et plus", "432 MHz et plus", "1296 MHz et plus"};
// start : minutes apres 0 h UTC du jour donne par la regle, negatif pour la veille ; mins : duree ; rank : 1 grand concours, 2 autre, 3 rendez-vous regulier ; give : ce qu'une station francaise envoie
struct Contest { const char *name; uint8_t rule, month, wday, day; int16_t start; uint16_t mins; uint8_t mode, band, rank; const char *give; };
#define NTH(m, w, d) CT_NTH, m, w, d // premier jour w de la semaine (0 : dimanche) a partir du d du mois ; m = 0 : tous les mois
#define SAT(m, d) CT_NTH, m, 6, d
#define FULL(m, w) CT_FULL, m, 6, w  // samedi du dernier week-end complet du mois, ou w semaines plus tot
#define LAST(m) CT_LAST, m, 6, 0     // dernier samedi du mois
#define DATE(m, d) CT_DATE, m, 0, d
#define WEEK(w) CT_WEEK, 0, w, 0
#define AT(d, h) ((d) * 1440 + (h) * 60)
static const char CT_NUM[] = "RST + numéro", CT_CQ[] = "RST + zone CQ (14 en France)", CT_ITU[] = "RST + zone UIT (27 en France)", CT_LOC[] = "locator à 4 caractères", CT_AGE[] = "RST + âge", CT_DEP[] = "RST + département", CT_THF[] = "RST + numéro + locator";
static const Contest CONTESTS[] = {
    {"Straight Key Night", DATE(1, 1), AT(0, 0), 1440, CM_CW, CB_HF, 2, "RST et prénom, manipulateur à main"},
    {"SARTG Nouvel An", DATE(1, 1), AT(0, 8), 180, CM_RTTY, CB_80_40, 2, "RST + numéro + prénom + vos vœux"},
    {"AGCW Nouvel An", DATE(1, 1), AT(0, 9), 180, CM_CW, CB_80_20, 2, CT_NUM},
    {"ARRL RTTY Roundup", SAT(1, 2), AT(0, 18), 1800, CM_RTTY, CB_80_10, 1, CT_NUM}, // jamais le 1er janvier
    {"UBA PSK63", SAT(1, 8), AT(0, 12), 1440, CM_PSK, CB_80_10, 2, CT_NUM},
    {"DARC 10 m", NTH(1, 0, 8), AT(0, 9), 120, CM_CW | CM_SSB, CB_10, 2, CT_NUM},
    {"REF cumulatif", SAT(1, 8), AT(1, 6), 300, CM_ANY, CB_UHF, 2, CT_THF},
    {"HA DX", SAT(1, 15), AT(0, 12), 1440, CM_CW | CM_SSB, CB_HF, 2, CT_NUM},
    {"REF cumulatif", SAT(1, 15), AT(1, 6), 300, CM_ANY, CB_144, 2, CT_THF},
    {"BARTG Sprint", SAT(1, 22), AT(0, 12), 1440, CM_RTTY, CB_80_10, 2, "numéro seul, sans RST"},
    {"CQ 160 m CW", FULL(1, 0), AT(-1, 22), 2880, CM_CW, CB_160, 1, CT_CQ},
    {"Championnat REF CW", FULL(1, 0), AT(0, 6), 2160, CM_CW, CB_80_10, 1, CT_DEP},
    {"UBA DX SSB", LAST(1), AT(0, 13), 1440, CM_SSB, CB_80_10, 2, CT_NUM},
    {"EU DX", SAT(2, 1), AT(0, 12), 1440, CM_CW | CM_SSB, CB_HF, 2, "RST + code de région (FR + 2 chiffres)"},
    {"REF cumulatif", SAT(2, 1), AT(1, 6), 300, CM_ANY, CB_UHF, 2, CT_THF},
    {"CQ WPX RTTY", SAT(2, 8), AT(0, 0), 2880, CM_RTTY, CB_80_10, 1, CT_NUM},
    {"PACC", SAT(2, 8), AT(0, 12), 1440, CM_CW | CM_SSB, CB_HF, 2, CT_NUM},
    {"REF cumulatif", SAT(2, 8), AT(1, 6), 300, CM_ANY, CB_144, 2, CT_THF},
    {"ARRL DX CW", SAT(2, 15), AT(0, 0), 2880, CM_CW, CB_HF, 1, "RST + puissance"},
    {"CQ 160 m SSB", LAST(2), AT(-1, 22), 2880, CM_SSB, CB_160, 1, CT_CQ},
    {"Championnat REF SSB", FULL(2, 0), AT(0, 6), 2160, CM_SSB, CB_80_10, 1, CT_DEP},
    {"UBA DX CW", LAST(2), AT(0, 13), 1440, CM_CW, CB_80_10, 2, CT_NUM},
    {"ARRL DX SSB", SAT(3, 1), AT(0, 0), 2880, CM_SSB, CB_HF, 1, "RS + puissance"},
    {"National THF", SAT(3, 1), AT(0, 14), 1440, CM_ANY, CB_THF, 1, CT_THF},
    {"EA PSK63", SAT(3, 8), AT(0, 12), 1440, CM_PSK, CB_80_10, 2, CT_NUM},
    {"YOTA", DATE(3, 10), AT(0, 10), 720, CM_CW | CM_SSB, CB_80_10, 2, CT_AGE},
    {"BARTG HF RTTY", SAT(3, 15), AT(0, 2), 2880, CM_RTTY, CB_80_10, 1, "RST + numéro + heure UTC"},
    {"Russian DX", SAT(3, 15), AT(0, 12), 1440, CM_CW | CM_SSB, CB_HF, 2, CT_NUM},
    {"REF courte durée", SAT(3, 15), AT(1, 6), 300, CM_ANY, CB_144, 2, CT_THF},
    {"CQ WPX SSB", FULL(3, 0), AT(0, 0), 2880, CM_SSB, CB_HF, 1, "RS + numéro"},
    {"EA RTTY", SAT(4, 1), AT(0, 12), 1440, CM_RTTY, CB_80_10, 2, CT_NUM},
    {"SP DX", SAT(4, 1), AT(0, 15), 1440, CM_CW | CM_SSB, CB_HF, 2, CT_NUM},
    {"JIDX CW", SAT(4, 8), AT(0, 7), 1800, CM_CW, CB_HF, 2, CT_CQ},
    {"OK-OM DX SSB", SAT(4, 8), AT(0, 12), 1440, CM_SSB, CB_HF, 2, CT_NUM},
    {"CQMM DX", SAT(4, 15), AT(0, 9), 2340, CM_CW, CB_80_10, 2, "RST + continent (EU)"},
    {"REF courte durée CW", SAT(4, 15), AT(1, 5), 300, CM_CW, CB_144, 2, CT_THF},
    {"SP DX RTTY", SAT(4, 22), AT(0, 12), 1440, CM_RTTY, CB_80_10, 2, CT_NUM},
    {"Helvetia", FULL(4, 0), AT(0, 13), 1440, CM_CW | CM_SSB, CB_HF, 2, CT_NUM},
    {"ARI DX", SAT(5, 1), AT(0, 12), 1440, CM_CW | CM_SSB | CM_RTTY, CB_HF, 2, CT_NUM},
    {"Concours du printemps", SAT(5, 1), AT(0, 14), 1440, CM_ANY, CB_THF, 1, CT_THF},
    {"King of Spain CW", SAT(5, 15), AT(0, 12), 1440, CM_CW, CB_HF, 2, CT_NUM},
    {"REF courte durée", SAT(5, 15), AT(1, 5), 300, CM_ANY, CB_UHF, 2, CT_THF},
    {"CQ WPX CW", FULL(5, 0), AT(0, 0), 2880, CM_CW, CB_HF, 1, CT_NUM},
    {"Championnat REF THF", SAT(6, 1), AT(0, 14), 1440, CM_ANY, CB_THF, 1, CT_THF},
    {"Field Day CW", SAT(6, 1), AT(0, 15), 1440, CM_CW, CB_HF, 2, CT_NUM},
    {"ARRL Digital", SAT(6, 1), AT(0, 18), 1800, CM_FT, CB_HF, 2, CT_LOC},
    {"DDFM 50 MHz", SAT(6, 8), AT(0, 14), 1440, CM_ANY, CB_50, 2, CT_THF},
    {"All Asian DX CW", SAT(6, 15), AT(0, 0), 2880, CM_CW, CB_HF, 2, CT_AGE},
    {"IARU 50 MHz, F8SH", SAT(6, 15), AT(0, 14), 1440, CM_ANY, CB_50, 1, CT_THF},
    {"King of Spain SSB", SAT(6, 22), AT(0, 12), 1440, CM_SSB, CB_HF, 2, CT_NUM},
    {"RAC Canada Day", DATE(7, 1), AT(0, 0), 1440, CM_CW | CM_SSB, CB_HF_2M, 2, CT_NUM},
    {"Rallye points hauts", SAT(7, 1), AT(0, 14), 1440, CM_ANY, CB_THF, 1, CT_THF},
    {"IARU HF", SAT(7, 8), AT(0, 12), 1440, CM_CW | CM_SSB, CB_HF, 1, CT_ITU},
    {"Bol d'or des QRP", SAT(7, 15), AT(0, 14), 1440, CM_ANY, CB_THF, 2, CT_THF},
    {"YOTA", DATE(7, 20), AT(0, 10), 720, CM_CW | CM_SSB, CB_80_10, 2, CT_AGE},
    {"IOTA", FULL(7, 0), AT(0, 12), 1440, CM_CW | CM_SSB, CB_80_10, 1, "RST + numéro + réf. IOTA depuis une île"},
    {"Champ. d'Europe HF", SAT(8, 1), AT(0, 12), 720, CM_CW | CM_SSB, CB_HF, 2, "RST + année de 1re licence (2 chiffres)"},
    {"Concours d'été", SAT(8, 1), AT(0, 14), 1440, CM_ANY, CB_THF, 2, CT_THF},
    {"WAE DX CW", SAT(8, 8), AT(0, 0), 2880, CM_CW, CB_80_10, 1, "RST + numéro, et des QTC"},
    {"SARTG RTTY, 1 sur 3", SAT(8, 15), AT(0, 0), 480, CM_RTTY, CB_80_10, 2, CT_NUM},
    {"SARTG RTTY, 2 sur 3", SAT(8, 15), AT(0, 16), 480, CM_RTTY, CB_80_10, 2, CT_NUM},
    {"SARTG RTTY, 3 sur 3", SAT(8, 15), AT(1, 8), 480, CM_RTTY, CB_80_10, 2, CT_NUM},
    {"YO DX HF", SAT(8, 22), AT(0, 12), 1440, CM_CW | CM_SSB, CB_80_10, 2, CT_NUM},
    {"WW Digi DX", FULL(8, 0), AT(0, 12), 1440, CM_FT, CB_HF, 1, CT_LOC},
    {"Trophée F8TD", FULL(8, 0), AT(1, 4), 540, CM_ANY, CB_SHF, 2, CT_THF},
    {"All Asian DX SSB", SAT(9, 1), AT(0, 0), 2880, CM_SSB, CB_80_10, 2, "RS + âge"},
    {"Field Day SSB", SAT(9, 1), AT(0, 13), 1440, CM_SSB, CB_HF, 2, "RS + numéro"},
    {"IARU 144 MHz", SAT(9, 1), AT(0, 14), 1440, CM_ANY, CB_144, 1, CT_THF},
    {"WAE DX SSB", SAT(9, 8), AT(0, 0), 2880, CM_SSB, CB_80_10, 1, "RS + numéro, et des QTC"},
    {"SAC CW", SAT(9, 15), AT(0, 12), 1440, CM_CW, CB_80_10, 2, CT_NUM},
    {"CQ WW RTTY", FULL(9, 0), AT(0, 0), 2880, CM_RTTY, CB_80_10, 1, CT_CQ},
    {"YU DX", FULL(9, 0), AT(0, 12), 1440, CM_CW | CM_SSB, CB_80_10, 2, CT_NUM},
    {"Oceania DX SSB", SAT(10, 1), AT(0, 6), 1440, CM_SSB, CB_HF, 2, "RS + numéro"},
    {"IARU UHF", SAT(10, 1), AT(0, 14), 1440, CM_ANY, CB_UHF, 1, CT_THF},
    {"Oceania DX CW", SAT(10, 8), AT(0, 6), 1440, CM_CW, CB_HF, 2, CT_NUM},
    {"SAC SSB", SAT(10, 8), AT(0, 12), 1440, CM_SSB, CB_80_10, 2, "RS + numéro"},
    {"JARL WW RTTY", SAT(10, 15), AT(0, 0), 2880, CM_RTTY, CB_80_10, 2, CT_AGE},
    {"WAG", SAT(10, 15), AT(0, 15), 1440, CM_CW | CM_SSB, CB_80_10, 2, CT_NUM},
    {"REF courte durée", SAT(10, 15), AT(1, 5), 300, CM_ANY, CB_UHF, 2, CT_THF},
    {"CQ WW DX SSB", FULL(10, 0), AT(0, 0), 2880, CM_SSB, CB_HF, 1, "RS + zone CQ (14 en France)"},
    {"Ukrainian DX", SAT(11, 1), AT(0, 12), 1440, CM_CW | CM_SSB, CB_HF, 2, CT_NUM},
    {"Mémorial Marconi", SAT(11, 1), AT(0, 14), 1440, CM_CW, CB_144, 1, CT_THF},
    {"WAE DX RTTY", SAT(11, 8), AT(0, 0), 2880, CM_RTTY, CB_80_10, 1, "RST + numéro, et des QTC"},
    {"JIDX SSB", SAT(11, 8), AT(0, 7), 1800, CM_SSB, CB_HF, 2, "RS + zone CQ (14 en France)"},
    {"OK-OM DX CW", SAT(11, 8), AT(0, 12), 1440, CM_CW, CB_HF, 2, CT_NUM},
    {"LZ DX", FULL(11, 1), AT(0, 12), 1440, CM_CW | CM_SSB, CB_80_10, 2, CT_ITU},
    {"REF 160 m", SAT(11, 15), AT(0, 17), 420, CM_CW, CB_160, 1, CT_DEP},
    {"REF courte durée", SAT(11, 15), AT(1, 6), 300, CM_ANY, CB_144, 2, CT_THF},
    {"CQ WW DX CW", FULL(11, 0), AT(0, 0), 2880, CM_CW, CB_HF, 1, CT_CQ},
    {"ARRL 160 m", SAT(12, 1), AT(-1, 22), 2520, CM_CW, CB_160, 1, "RST seul"},
    {"Rencontres UFT 1/3", SAT(12, 1), AT(0, 5), 180, CM_CW, CB_80_10, 2, "RST + numéro UFT, ou NM"},
    {"Rencontres UFT 2/3", SAT(12, 1), AT(0, 15), 180, CM_CW, CB_80_10, 2, "RST + numéro UFT, ou NM"},
    {"Rencontres UFT 3/3", SAT(12, 1), AT(1, 7), 180, CM_CW, CB_80_10, 2, "RST + numéro UFT, ou NM"},
    {"REF courte durée", SAT(12, 1), AT(1, 6), 300, CM_ANY, CB_144, 2, CT_THF},
    {"ARRL 10 m", SAT(12, 8), AT(0, 0), 2880, CM_CW | CM_SSB, CB_10, 1, CT_NUM},
    {"OK DX RTTY", SAT(12, 15), AT(0, 0), 1440, CM_RTTY, CB_80_10, 2, CT_CQ},
    {"9A DX", SAT(12, 15), AT(0, 14), 1440, CM_CW | CM_SSB, CB_HF, 2, CT_ITU},
    {"REF courte durée CW", SAT(12, 15), AT(1, 6), 300, CM_CW, CB_144, 2, CT_THF},
    {"DARC Noël", DATE(12, 26), AT(0, 8) + 30, 150, CM_CW | CM_SSB, CB_80_40, 2, CT_NUM},
    {"Stew Perry 160 m", FULL(12, 0), AT(0, 15), 1440, CM_CW, CB_160, 2, CT_LOC},
    {"YOTA", DATE(12, 30), AT(0, 10), 720, CM_CW | CM_SSB, CB_80_10, 2, CT_AGE},
    {"SST", WEEK(1), AT(0, 0), 60, CM_CW, CB_HF, 3, "prénom + pays, 20 mots/min au plus"},
    {"MST", WEEK(1), AT(0, 13), 60, CM_CW, CB_HF, 3, "prénom + numéro, 25 mots/min au plus"},
    {"OK1WC", WEEK(1), AT(0, 16) + 30, 60, CM_CW, CB_80_40, 3, CT_NUM},
    {"MST", WEEK(1), AT(0, 19), 60, CM_CW, CB_HF, 3, "prénom + numéro, 25 mots/min au plus"},
    {"MST", WEEK(2), AT(0, 3), 60, CM_CW, CB_HF, 3, "prénom + numéro, 25 mots/min au plus"},
    {"CWT", WEEK(3), AT(0, 13), 60, CM_CW, CB_HF, 3, "prénom + numéro CWops, ou pays"},
    {"FT8 144 MHz", NTH(0, 3, 1), AT(0, 17), 240, CM_FT, CB_144, 3, "report et locator"},
    {"FT8 432 MHz", NTH(0, 3, 8), AT(0, 17), 240, CM_FT, CB_432, 3, "report et locator"},
    {"CWT", WEEK(3), AT(0, 19), 60, CM_CW, CB_HF, 3, "prénom + numéro CWops, ou pays"},
    {"CWT", WEEK(4), AT(0, 3), 60, CM_CW, CB_HF, 3, "prénom + numéro CWops, ou pays"},
    {"CWT", WEEK(4), AT(0, 7), 60, CM_CW, CB_HF, 3, "prénom + numéro CWops, ou pays"},
    {"SST", WEEK(5), AT(0, 20), 60, CM_CW, CB_HF, 3, "prénom + pays, 20 mots/min au plus"},
};
#undef NTH
#undef SAT
#undef FULL
#undef LAST
#undef DATE
#undef WEEK
#undef AT
enum { CONTEST_N = sizeof(CONTESTS) / sizeof(CONTESTS[0]) };

static inline int32_t ctDay(const Contest &c, int y, int m) // jour de l'edition, en jours depuis 1970 (un jeudi)
{
    auto on = [](int32_t d, int w) { return d + (w - (d + 4) % 7 + 7) % 7; }; // premier jour w a partir de d
    const int32_t next = dayOf(m > 11 ? y + 1 : y, m > 11 ? 1 : m + 1, 1); // 1er du mois suivant
    switch (c.rule) {
    case CT_DATE: return dayOf(y, m, c.day);
    case CT_NTH: return on(dayOf(y, m, c.day), c.wday);
    case CT_LAST: return on(next - 7, c.wday);
    default: return on(next - 8, 6) - 7 * c.day; // CT_FULL : le dimanche est encore dans le mois
    }
}
static inline void ctNext(const Contest &c, uint32_t now, uint32_t &a, uint32_t &b) // edition en cours ou, sinon, la prochaine : debut et fin
{
    const int32_t today = now / 86400;
    int y = 1970 + today / 366, m = 1;
    while (dayOf(y + 1, 1, 1) <= today) y++;
    while (m < 12 && dayOf(y, m + 1, 1) <= today) m++;
    for (int i = -1;; i++) {
        int32_t d;
        if (c.rule == CT_WEEK) d = today - (today + 4) % 7 + c.wday + 7 * i;
        else if (c.month) d = ctDay(c, y + i, c.month);
        else { const int q = y * 12 + m - 1 + i; d = ctDay(c, q / 12, q % 12 + 1); }
        a = (uint32_t)(d * 86400LL + c.start * 60);
        b = a + c.mins * 60u;
        if (b > now) return;
    }
}
