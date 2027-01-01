// MeshLink - (c) 2026 F5PBG - GPL v3
// Smileys en couleurs dans tous les textes : polices LVGL de secours, une par taille
#pragma once
#include "lvgl.h"
#ifdef __cplusplus
extern "C" {
#endif
extern const lv_font_t rf_smile_18, rf_smile_21, rf_smile_25, rf_smile_35, rf_smile_key; // rf_smile_key : touches du clavier, grands smileys et lettres de 25
int rfSmile(uint32_t code, uint32_t next);         // rang du dessin, -1 : inconnu, -2 : signe invisible (variante, liaison, couleur de peau)
void rfSmileDraw(int i, int size, uint8_t *argb); // le dessin i, a cette taille : bleu, vert, rouge, opacite
#ifdef __cplusplus
}
#endif
