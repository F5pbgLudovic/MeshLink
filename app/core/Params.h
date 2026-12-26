// MeshLink - (c) 2026 F5PBG - GPL v3
// Tous les reglages de Meshtastic, pour le PC et le telephone : lus dans l'appareil, modifies ici, puis envoyes ensemble et relus.
#pragma once
#include <functional>
#include <string>

void paramsPage(void);                 // dessine la page en cours
void paramsPress(int code);
void paramsTyped(const char *utf8);    // clavier du PC ou texte colle
void paramsLoop(void);                 // tache graphique
int paramsState(void);                 // 0 repos, 1 modifications non enregistrees ou saisie, 2 echange avec l'appareil en cours
void paramsClose(void);                // le programme se ferme
void paramsDemo(bool all);             // appareil fictif ; all : tous les modules, pour les controles
bool paramsPhoto(int i, std::string &name); // prepare la page i pour une image, faux apres la derniere
void paramsTests(const std::function<void(bool, const char *)> &ok);
int paramsTrial(std::string &report, bool all); // essai complet sur un faux appareil : tout modifier, relire, tout remettre ; all faux : lire, puis reecrire une valeur a l'identique
