// MeshLink V1.00 - (c) 2026 F5PBG - GPL v3
// Dessin vectoriel de la facade : LVGL place les elements sur 480 x 480, ce module les trace a la taille reelle de la fenetre.
#pragma once
#include <stdint.h>
#include <vector>
struct Canvas {
    int step = 0, size = 0, height = 0; // largeur = 60 x step points ; step = 8 : taille du petit ecran
    std::vector<uint32_t> px;     // 0xFFRRGGBB
    bool dirty = false;
};
extern Canvas canvas;
void drawInit(void);              // apres lv_init, avant la creation de l'affichage
void drawResize(int step, int tall = 480); // tall : hauteur de la facade, 480 a 1200, multiple de 8
