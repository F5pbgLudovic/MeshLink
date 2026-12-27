# Composants tiers

| Composant | Usage | Licence |
|---|---|---|
| [Meshtastic firmware](https://github.com/meshtastic/firmware) 2.7.26 (54e0d8d) | base du firmware de l'écran | GPL-3.0 |
| [Meshtastic device-ui](https://github.com/meshtastic/device-ui) (1c45ebc) | interface d'origine, à laquelle MeshLink ajoute sa façade | GPL-3.0 |
| [LVGL](https://github.com/lvgl/lvgl) 9.3.0 | affichage de l'écran et des applications | MIT |
| [SenseCAP Indicator RP2040](https://github.com/Seeed-Solution/SenseCAP_Indicator_RP2040) 1.0.1, Seeed Studio | base du programme du buzzer | GPL-3.0 |
| [Arduino-Pico](https://github.com/earlephilhower/arduino-pico) | programme du buzzer | LGPL-2.1 |
| [PacketSerial](https://github.com/bakercp/PacketSerial) 1.4.0 | programme du buzzer | MIT |
| [Sensirion Core, I2C SGP40, I2C SCD4x, Gas Index Algorithm](https://github.com/Sensirion) | programme du buzzer, capteurs | BSD-3-Clause |
| [Seeed_Arduino_AHT20](https://github.com/Seeed-Studio/Seeed_Arduino_AHT20) | programme du buzzer, capteur | MIT |
| [Barlow](https://github.com/jpt/barlow) | caractères de l'écran | SIL OFL 1.1, `firmware/radioface/Barlow-OFL.txt` |
| [stb_truetype](https://github.com/nothings/stb) | tracé des caractères dans les applications | MIT ou domaine public |
| [Lucide](https://lucide.dev) 0.460 | icônes de l'écran | ISC, `firmware/radioface/Lucide-LICENSE.txt` |
| [Natural Earth](https://www.naturalearthdata.com) 1:50m | côtes, lacs et villes de la carte | domaine public |
| [esptool](https://github.com/espressif/esptool) 5.7.0 | écriture de l'écran, téléchargé à la première utilisation | GPL-2.0 ou ultérieure |
| Pilote CH340 de WCH | liaison USB de l'écran, téléchargé du catalogue Microsoft si besoin | propriétaire, non redistribué |

Données affichées par l'écran quand le Wi-Fi est actif : indices solaires de [hamqsl.com](https://www.hamqsl.com) (N0NBH), tempêtes solaires de [NOAA SWPC](https://www.swpc.noaa.gov), DX de [dxsummit.fi](https://www.dxsummit.fi), orbite de l'ISS de [CelesTrak](https://celestrak.org) ou de l'[AMSAT](https://www.amsat.org), météo du serveur choisi :

- [Open-Meteo](https://open-meteo.com) (CC BY 4.0, usage non commercial), pour les modèles de Météo-France, de l'ECMWF, du DWD et du Met Office, et pour toutes les prévisions de la page Météo ;
- [MET Norway](https://api.met.no) (CC BY 4.0) ;
- METAR de l'[Aviation Weather Center](https://aviationweather.gov) de la NOAA (domaine public).

Les passages de l'ISS sont calculés avec le modèle public SGP4 (Spacetrack Report n° 3, révisé par Vallado, Crawford, Hujsak et Kelso en 2006). Les dates des concours sont calculées d'après les règlements publiés par leurs organisateurs.

Meshtastic® est une marque de Meshtastic LLC. MeshLink n'est ni affilié à ce projet ni approuvé par lui.
