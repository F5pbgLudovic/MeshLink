# Versions de MeshLink

*[Présentation](README.md) · Aide : [français](AIDE.md), [English](HELP.md) · [Télécharger / Download](https://github.com/F5pbgLudovic/MeshLink/releases)*

Une version comprend toujours MeshLink (Windows), MeshLink PC, l'application Android et l'interface de l'écran. *Each version includes MeshLink (Windows), MeshLink PC, the Android app and the screen interface.*

La dernière version contient tout ce que les précédentes ont apporté : inutile de les installer. Le code source de chacune reste dans les [étiquettes du dépôt](https://github.com/F5pbgLudovic/MeshLink/tags). *The latest version includes everything below, so there is no need to install earlier ones; the source code of each version stays under the repository tags.*

## 1.06 (2026-12-30)

**À réinstaller sur l'écran** : branchez-le en USB, ouvrez MeshLink, puis « Mettre à jour l'interface de l'écran ».

- Nouvelle page à glisser, **Marées** : heures et hauteurs des pleines et des basses mers pendant quinze jours, courbe du jour et coefficients. Tout est calculé dans l'appareil, sans Internet, pour 2 200 ports.
- Le lieu est au départ le port le plus proche de l'appareil. Tout autre lieu se choisit par son nom : un port, ou une ville trouvée par Internet.
- Sur le téléphone, la page peut suivre votre position, si vous l'autorisez. Cette position reste dans le téléphone.
- Corrigé : la page Appareils de MeshLink demandait de visser une antenne sur l'écran, qui n'en a pas besoin. Seule celle de la passerelle est à visser.

*New sliding page, **Tides**: times and heights of high and low water for fifteen days, curve of the day and French tide coefficients, worked out in the device without the Internet for 2,200 ports. The nearest port is used at first; any other place can be chosen by its name, and on the phone the page can follow your position if you allow it. Fixed: MeshLink asked you to screw an antenna onto the screen, which does not need one. The screen must be updated over USB.*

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

- Cinq pages à glisser après l'horloge :
  - minuteur jusqu'à 24 heures, avec le temps restant sur l'horloge ; sur le téléphone, il sonne même application fermée ;
  - météo des antennes sur quatre jours, heure par heure : vent, rafales, pluie et orage ;
  - carte du jour et de la nuit, avec la ligne grise et les derniers DX : trajet, distance et cap ;
  - passages de l'ISS pendant quatre jours, position en direct et fréquences corrigées de l'effet Doppler ;
  - une centaine de concours : temps restant, bandes, modes et ce qu'il faut envoyer.
- Alerte de vent et d'orage, 3 à 24 heures avant, et alerte de passage de l'ISS.
- Corrigé : l'aperçu de la nuit pendant 2 minutes revenait parfois aussitôt à l'accueil.
- Corrigé : la vérification finale des réglages Meshtastic pouvait perdre quelques lignes si un autre programme se reliait à la passerelle.
- Corrigé : les indices de propagation étaient tous ignorés quand hamqsl.com ne donnait pas le flux solaire.

*Five pages to swipe after the clock: countdown timer, antenna weather, day and night map, ISS passes, contests. Wind and thunderstorm alert, ISS pass alert. Fixes for the night preview, the settings check and the propagation indices. The screen must be updated over USB.*

## 1.02 (2026-12-27)

- Le téléphone se relie toujours directement à la passerelle, sans l'ordinateur. Quand les deux applications sont ouvertes, c'est MeshLink PC qui passe par le téléphone.
- Plus rien à autoriser dans le pare-feu de Windows.
- L'ordinateur peut régler la passerelle pendant que le téléphone est relié.
- Ce partage se règle sur le téléphone : Réglages > Application.
- Corrigé : ouvrir l'application du téléphone pendant un réglage fait sur l'ordinateur ne le fait plus échouer.

*The phone always connects straight to the gateway; when both apps are open, MeshLink PC goes through the phone. Nothing to allow in the Windows firewall any more.*

## 1.01 (2026-12-27)

- Tous les réglages Meshtastic de la passerelle sur l'ordinateur et le téléphone, envoyés ensemble, puis relus et contrôlés.
- Liaison avec la passerelle en 2 secondes environ, au lieu de 7 à 21.
- Un mauvais compte Gaulix est signalé tout de suite.
- MeshLink trouve la passerelle même quand MeshLink PC vient de s'y relier.
- MeshLink PC défile régulièrement à la molette, même vite.
- Corrigé : l'ordinateur et le téléphone se reprenaient la passerelle sans fin.
- Corrigé : sur Android, le mot de passe Gaulix s'affichait en clair pendant la saisie.
- Corrigé : avec deux passerelles sur le même réseau, un réglage pouvait partir vers l'autre.
- Corrigé : sur Android, une mise à jour automatique pouvait commencer pendant un réglage.

*All Meshtastic settings of the gateway on the PC and the phone. Connects in about 2 seconds. Fixes the PC and the phone endlessly taking the gateway from each other, and the Gaulix password shown while typing on Android.*

## 1.00 (2026-12-26)

- Première version : installation de l'écran, réglage des deux appareils, vérification des liaisons.
- Interface de l'écran : horloge, messages, S-mètre, stations, propagation, DX, météo, réveils, mode nuit. L'interface Meshtastic d'origine reste accessible.
- La même interface sur l'ordinateur et le téléphone, utilisables en même temps que l'écran.
- Réseau Gaulix ou serveur public de Meshtastic.
- Sauvegarde complète de l'écran proposée avant l'installation.
- Mises à jour automatiques ou manuelles, avec contrôle de l'empreinte SHA-256.

*First version: screen installation, setup of both devices, link check, and the same interface on the screen, the PC and the phone.*
