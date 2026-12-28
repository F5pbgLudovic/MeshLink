# Versions de MeshLink

*[Présentation](README.md) · Aide : [français](AIDE.md), [English](HELP.md) · [Télécharger / Download](https://github.com/F5pbgLudovic/MeshLink/releases)*

Une version comprend toujours MeshLink (Windows), MeshLink PC, l'application Android et l'interface de l'écran. *Each version includes MeshLink (Windows), MeshLink PC, the Android app and the screen interface.*

## 1.05 (2026-12-28)

**Pour le téléphone.** Rien ne change sur l'ordinateur ni sur l'écran, qu'il est inutile de réinstaller.

- Corrigé : Google Play Protect signalait l'application comme « dangereuse », en 1.03 et en 1.04, parce qu'elle installait elle-même ses mises à jour. Elle ne le fait plus, et n'en demande plus le droit.
- Mise à jour : MeshLink annonce la nouvelle version, le navigateur la télécharge et vous ouvrez le fichier. Vos réglages sont conservés.

*For the phone only; nothing changes on the PC or on the screen. Fixed: Google Play Protect flagged 1.03 and 1.04 as harmful because the app installed its own updates. It no longer does, nor asks for that right: MeshLink tells you about the new version, the browser downloads it and you open the file. Your settings are kept.*

## 1.04 (2026-12-28)

**Pour le téléphone.** Rien ne change sur l'ordinateur ni sur l'écran, qu'il est inutile de réinstaller.

- L'application ne s'installe plus sans votre accord : Android vous demande de confirmer chaque mise à jour.
- Application adaptée à Android 16. Sur Android 17, la précédente pouvait être signalée comme conçue pour une version trop ancienne.
- Défaut connu, corrigé en 1.05 : Google Play Protect signale l'application du téléphone, 1.03 et 1.04, comme « dangereuse ».

*For the phone only: the app no longer installs an update without your consent, and it now targets Android 16. Nothing changes on the PC or on the screen. Known issue, fixed in 1.05: Google Play Protect flags the phone app, 1.03 and 1.04, as harmful.*

## 1.03 (2026-12-28)

**À réinstaller sur l'écran** : branchez-le en USB, ouvrez MeshLink, puis « Mettre à jour l'interface de l'écran ».

- Cinq pages à glisser après l'horloge : minuteur, météo des antennes, carte du jour et de la nuit, passages de l'ISS, concours.
- Alerte de vent et d'orage, 3 à 24 heures avant, et alerte de passage de l'ISS.
- Corrigé : l'aperçu de la nuit pendant 2 minutes revenait parfois aussitôt à l'accueil.
- Corrigé : la vérification finale des réglages Meshtastic pouvait perdre quelques lignes si un autre programme se reliait à la passerelle.
- Corrigé : les indices de propagation étaient tous ignorés quand hamqsl.com ne donnait pas le flux solaire.

*Five pages to swipe after the clock: countdown timer, antenna weather, day and night map, ISS passes, contests. Wind and thunderstorm alert, ISS pass alert. Fixes for the night preview, the settings check and the propagation indices. The screen must be updated over USB.*

## 1.02 (2026-12-27)

- Le téléphone se relie toujours directement à la passerelle, sans l'ordinateur. Quand les deux applications sont ouvertes, c'est MeshLink PC qui passe par le téléphone.
- Plus rien à autoriser dans le pare-feu de Windows.
- L'ordinateur peut régler la passerelle pendant que le téléphone est relié.
- Corrigé : ouvrir l'application du téléphone pendant un réglage fait sur l'ordinateur ne le fait plus échouer.

*The phone always connects straight to the gateway; when both apps are open, MeshLink PC goes through the phone. Nothing to allow in the Windows firewall any more.*

## 1.01 (2026-12-27)

- Tous les réglages Meshtastic de la passerelle sur l'ordinateur et le téléphone, envoyés ensemble, puis relus et contrôlés.
- Liaison avec la passerelle en 2 secondes environ, au lieu de 7 à 21.
- Un mauvais compte Gaulix est signalé tout de suite.
- Corrigé : l'ordinateur et le téléphone se reprenaient la passerelle sans fin.
- Corrigé : sur Android, le mot de passe Gaulix s'affichait en clair pendant la saisie.

*All Meshtastic settings of the gateway on the PC and the phone. Connects in about 2 seconds. Fixes the PC and the phone endlessly taking the gateway from each other, and the Gaulix password shown while typing on Android.*

## 1.00 (2026-12-26)

- Première version : installation de l'écran, réglage des deux appareils, vérification des liaisons.
- Interface de l'écran : horloge, messages, S-mètre, stations, propagation, DX, météo, réveils, mode nuit.
- La même interface sur l'ordinateur et le téléphone.
- Mises à jour automatiques ou manuelles.

*First version: screen installation, setup of both devices, link check, and the same interface on the screen, the PC and the phone.*
