// MeshLink - (c) 2026 F5PBG - GPL v3
// Coeur commun aux applications Windows et Android : relie la facade a Meshtastic, a Internet et aux fichiers.
#pragma once
#include "Mesh.h"
#include "RadioFace.h"
#include <string>
#define VERSION "1.08"

// Ce que chaque systeme fournit
struct Platform {
    std::string dir;                                                         // dossier des reglages, avec le separateur final
    virtual bool get(const std::string &url, std::string &out) = 0;          // lecture HTTPS, depuis une tache de fond
    virtual bool post(const std::string &url, const std::string &body, std::string &out) = 0; // envoi, meme reponse ; les connexions restent ouvertes d'une demande a l'autre
    virtual void notify(const std::string &title, const std::string &text) = 0;
    virtual void sound(bool on) = 0;                                         // ouvre ou ferme la sortie audio, alimentee par toneFill
    virtual bool option(int i, RadioFace::Host::Option &o) = 0;
    virtual void setOption(int i, int v) = 0;
    virtual bool foreground(void) = 0;                                       // fenetre visible et active
    virtual void copy(const std::string &s, bool secret) = 0;                // presse-papiers ; secret : hors de l'historique et des autres appareils
    virtual void paste(void) = 0;                                            // son texte revient par face->typed
    virtual bool locate(int) { return false; }                               // position du telephone, voir RadioFace::Host ; elle revient par face->here
    virtual bool dictate(bool) { return false; }                             // dictee vocale du telephone ; le texte revient par face->spoken
    virtual const char *icon(void) = 0;                                      // dessin de la touche Appli, police ml_icons_28
    virtual ~Platform() {}
};
struct Pointer { int x = 0, y = 0; bool down = false, seen = false, late = false; };                    // en points de la facade
extern Pointer pointer;
void appPress(bool down);                                                     // appui ou relachement ; un appui tres bref n'est jamais perdu
extern Mesh mesh;
extern RadioFace *face;
extern float dim;                                                            // luminosite voulue, 0 a 1

void appFiles(Platform *p, bool demo);                                       // d'abord : donne acces aux reglages et au journal
void appInit(void);
void appLoop(void);                                                          // toutes les 10 a 30 ms, tache graphique
void appWheel(int points);                                                   // molette, a la position du pointeur
void appClose(void);
void appCopy(const std::string &s, bool secret);
void appPaste(void);
void appLog(const char *s);
void toneFill(int16_t *out, int n);                                          // 44100 Hz, mono
bool appLoad(const char *name, std::string &s);
void appSave(const char *name, const std::string &s);
std::string appReport(void);                                                 // diagnostic, sans message ni donnee privee
