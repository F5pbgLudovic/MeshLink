// MeshLink - (c) 2026 F5PBG - GPL v3
// Mise a jour de MeshLink PC par la derniere version publiee sur GitHub.
#pragma once
#include <atomic>
#include <functional>
#include <string>
extern std::atomic<bool> updateAuto;
void updateStart(void);              // tache de fond : a l'ouverture puis chaque jour si updateAuto
void updateNow(void);                // recherche demandee
std::string updateText(void);        // titre de la ligne de reglage
int updateReady(void);               // nouveau programme en place : 1 au bon moment, 2 tout de suite
void updateRestart(bool small);
void updateServer(const std::wstring &u); // essais : seulement http://127.0.0.1
void updateTests(const std::function<void(bool, const char *)> &ok);
int webRead(const std::wstring &url, const std::function<bool(const char *, size_t)> &take, const std::string *body = nullptr); // body : a envoyer ; code HTTP, 0 sans reponse
