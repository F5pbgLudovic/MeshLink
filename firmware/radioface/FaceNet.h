// MeshLink - (c) 2026 F5PBG - GPL v3. Indices solaires, DX et meteo par Internet.
#pragma once
#include "RadioFace.h"
void faceNetStill(int d); // + 1 : plus de nouvelle demande Internet, le temps d'ecrire dans la memoire de l'ecran ; - 1 : fini
bool faceNetCalm(void);   // aucune demande en route : on peut ecrire
void faceNetFetch(bool solar, uint8_t dxBands); // lance la lecture en tache de fond
void faceNetFlare(void);
void faceNetWeather(int server, double lat, double lon, uint32_t now);
void faceNetForecast(int server, double lat, double lon);
void faceNetTown(const char *name); // la reponse arrive par RadioFace::towns
void faceNetVoice(int modes, int land, uint32_t now); // stations entendues ; 0 : arreter. A appeler chaque seconde
bool faceNetIss(void); // faux : la demande precedente est encore en route
int faceNetWifi(void);                  // niveau Wi-Fi de 1 a 4, 0 si non connecte
void faceNetPoll(RadioFace *f, bool ready); // recopie les resultats, depuis la tache graphique ; ready : les stations sont chargees, Internet peut servir
