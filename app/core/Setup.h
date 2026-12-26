// MeshLink V1.00 - (c) 2026 F5PBG - GPL v3
// Reglages de la passerelle par le reseau local. Meme travail que src/Setup.cs, reserve a la passerelle.
#pragma once
#include "Mesh.h"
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
