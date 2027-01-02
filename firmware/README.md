# Firmware de l'écran

`radioface/` contient la façade MeshLink. `appliquer.py` l'ajoute aux sources de device-ui, l'interface officielle de Meshtastic.

1. `git clone --recurse-submodules --branch v2.7.26.54e0d8d https://github.com/meshtastic/firmware fw`
2. Télécharger les sources de [device-ui, commit 1c45ebc](https://github.com/meshtastic/device-ui/archive/1c45ebc7433acb8ba3fe96a6f7deca9c43fa54cf.zip) dans `ui/device-ui`, et copier `TFTView_320x240.cpp`, `TFTView_320x240.h`, `LGFX_INDICATOR.h`, `ViewController.cpp` et `LogRotate.cpp` d'origine dans `ui/orig`.
3. `python appliquer.py ui/device-ui ui/orig fw` (`fw` : les stations et la position ne se perdent plus quand leur enregistrement échoue ou que le courant est coupé)
4. Dans `fw/platformio.ini`, section `[device-ui_base]`, remplacer l'adresse de device-ui par `symlink://../ui/device-ui`.
5. Sous Windows, retirer `-flto` de `fw/variants/esp32/esp32-common.ini`.
6. Dans `fw`, avec PlatformIO : `pio run -e seeed-sensecap-indicator-tft -t buildprog`, puis `python assembler.py`.

Sous Windows, le compilateur échoue (« CreateProcess: No such file or directory ») si les chemins sont longs. Travailler à la racine d'un lecteur créé avec `subst M: dossier`, avec `PLATFORMIO_PACKAGES_DIR=M:\p`.

`buzzer/` contient le programme du second processeur (RP2040), qui fait sonner le réveil. Dans ce dossier : `pio run -e buzzer`. Le fichier `.uf2` obtenu se copie sur le lecteur `RPI-RP2`, ou se donne à `assembler.py`. Commandes reçues de l'ESP32 (trames COBS, 115200 bauds) : `0xA1` + durée en ms (uint32), fréquence (uint16) et rapport cyclique (uint8) facultatifs ; `0xA2` arrête ; `0xA4` cherche un GPS sur la prise Grove I2C (broche 21, 9600 bauds), dont les phrases GGA repartent dans des trames `0xB6`. Par USB : `v` version, `b` bip, `g` recherche du GPS, ou une phrase NMEA pour simuler un GPS.

`carte.py` fabrique `radioface/rf_world.c`, la carte du monde (côtes, lacs et villes de Natural Earth au 1:50 000 000, simplifiés). Il ne sert qu'à la refaire.

`marees.py` fabrique `radioface/rf_tides.c`, la table des ports de la page Marées, d'après une copie de la [Slackwater Tide Database](https://github.com/openwatersio/slackwater-database) ; `marees-noms.txt` corrige ou traduit les noms. Ils ne servent qu'à la refaire. Le calcul est dans `radioface/Tides.h`, sans dépendance.

`clavier/` fabrique ce que propose le clavier, et ne sert qu'à le refaire, depuis ce dossier : `rendu.py` met en pages (`p0.html` à `p7.html`) les smileys de la police EmojiOne Color SVGinOT 1.3 installée sur le PC (fontTools), à photographier avec un navigateur, fond transparent, en `s0.png` à `s7.png` ; `paquet.py` les range dans `radioface/rf_smileys.c` et `app/core/fonts/smileys.bin` (numpy et Pillow), `mots.py` fabrique `radioface/rf_words.c` d'après `base.txt`, avec un dictionnaire Hunspell qui contrôle seulement l'orthographe.

`simulateur.cpp` dessine toutes les vues de la façade dans des images, sur le PC et sans appareil. Il se compile avec LVGL 9.3.0 et les fichiers de `radioface/`.

| Fichier publié | Adresse d'écriture |
|---|---|
| `MeshLink-ecran-1.08-complet.bin` | 0x0 |
| `MeshLink-ecran-1.08-ota.bin` | 0x5D0000 |
| `MeshLink-ecran-1.08-fichiers.bin` | 0x670000 |
| `MeshLink-ecran-1.08-mise-a-jour.bin` (réglages conservés) | 0x10000 |
| `MeshLink-ecran-1.08-buzzer.uf2` | second processeur, lecteur `RPI-RP2` |
