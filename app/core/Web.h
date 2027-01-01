#pragma once
#include "App.h"
void webFetch(int what, uint8_t bands);     // 1 indices et tempetes, 2 DX, 8 eruption
void webWeather(int server, double la, double lo, uint32_t now);
void webForecast(int server, double la, double lo);
void webTown(const char *name);            // la reponse arrive par RadioFace::towns
void webVoice(int modes, int land);        // stations entendues ; 0 : arreter
bool webIss(void); // faux : la demande precedente est encore en route
void webPoll(RadioFace *f);
void webStart(Platform *p);
