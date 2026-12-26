// MeshLink - (c) 2026 F5PBG - GPL v3
// Reglages de l'appareil relie, par le reseau local ou l'USB. Gateway : le formulaire simple, meme travail que src/Setup.cs, reserve a la passerelle.
// Device : tous les reglages de Meshtastic, pour les pages de Params.cpp.
#pragma once
#include "Mesh.h"
#include <map>
#include <string>
#include <vector>

struct Gateway {
    std::string call, shortName, place; // place : locator, ou "latitude, longitude" ; inchangee = position conservee
    std::string user, pass;             // compte Gaulix ; vides = garder celui de l'appareil
    bool gaulix = true;
    int source = 0;                     // position : 0 fixe, 1 GPS branche, 2 recue d'une application
    bool hasAccount = false;            // lu : un compte est enregistre
    std::string about;                  // lu : version
};
// Bloquants, hors de la tache graphique. Rendent un texte d'erreur, vide si tout va bien.
// Le compte va directement a l'appareil : il ne passe jamais par le PC, n'est ni garde ni ecrit au journal.
std::string gatewayRead(Mesh &m, Gateway &g);
std::string gatewayWrite(Mesh &m, const Gateway &g);
std::string gatewayChanges(Mesh &m, const Gateway &g, std::vector<std::string> &names); // essais : ce que l'ecriture changerait, sans rien ecrire
std::string gatewayStep(void);                                                          // avancement, a afficher
bool placeOf(const std::string &s, double &la, double &lo);
std::string gatewayCheck(const Gateway &g);

enum Part { Owner = 32, Channel = 33, Config = 34, Module = 35, Canned = 36, Ringtone = 37 }; // numeros des ordres d'ecriture de Meshtastic
struct Device {
    std::string version;                             // "2.6.11"
    int level = 0;                                   // la meme, 20611
    uint32_t number = 0, hardware = 0, excluded = 0; // excluded : modules absents de ce modele
    bool wifi = false, ethernet = false, bluetooth = false, stops = false;
    std::map<std::pair<int, int>, std::string> part; // contenu de chaque reglage ; mots de passe et cle privee remplaces par "*"
};
struct Change {
    int kind, number;        // Part, puis numero de la config, du module ou du canal
    std::vector<int> path;   // champs, du plus exterieur au plus interieur
    int nth = -1;            // champ repete : rang
    int wire = 0;            // 0 nombre, 2 texte ou octets, 5 quatre octets
    uint64_t v = 0;
    std::string d;
    bool open = false;       // valeur laissee au choix de l'appareil : elle doit seulement avoir change
};
struct Lost { int change; bool refused; }; // rang de ce que l'appareil n'a pas garde ; refused : il l'a refuse, sinon il a choisi une autre valeur
std::string deviceRead(Mesh &m, Device &d);
// who : numero de l'appareil lu ; rien n'est envoye a un autre
std::string deviceWrite(Mesh &m, uint32_t who, const std::vector<Change> &l, Device &d, std::vector<Lost> &lost);
std::string deviceOrder(Mesh &m, uint32_t who, int order, uint64_t v, bool restarts);
void deviceLeave(void); // le programme se ferme : ne plus attendre
