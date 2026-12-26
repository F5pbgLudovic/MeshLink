// MeshLink V1.00 - (c) 2026 F5PBG - GPL v3. Indices solaires, DX et meteo par Internet.
#pragma once
#include "RadioFace.h"
void faceNetFetch(bool solar, uint8_t dxBands); // lance la lecture en tache de fond
void faceNetFlare(void);
void faceNetWeather(int server, double lat, double lon, uint32_t now);
int faceNetWifi(void);                  // niveau Wi-Fi de 1 a 4, 0 si non connecte
void faceNetPoll(RadioFace *f);         // recopie les resultats, depuis la tache graphique
