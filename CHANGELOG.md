# Versions de MeshLink

*[Présentation](README.md) · Aide : [français](AIDE.md), [English](HELP.md) · [Télécharger / Download](https://github.com/F5pbgLudovic/MeshLink/releases)*

Une version comprend toujours MeshLink (Windows), MeshLink PC, l'application Android et l'interface de l'écran. *Each version includes MeshLink (Windows), MeshLink PC, the Android app and the screen interface.*

La dernière version contient tout ce que les précédentes ont apporté : inutile de les installer. Le code source de chacune reste dans les [étiquettes du dépôt](https://github.com/F5pbgLudovic/MeshLink/tags). *The latest version includes everything below, so there is no need to install earlier ones; the source code of each version stays under the repository tags.*

## 1.08 (2027-01-02)

**À réinstaller sur l'écran** : branchez-le en USB, ouvrez MeshLink, puis « Mettre à jour l'interface de l'écran ».

- **Position perdue, remise toute seule** : si l'écran ou la passerelle perd sa position, par exemple après une coupure de courant, MeshLink la remet dans les trois minutes qui suivent la mise en route et l'annonce sur l'horloge. Il reprend la dernière position de ce même appareil, sinon, sur l'écran, celle de la page Marées, sinon celle de votre autre station au même indicatif.
- **Alerte sur l'horloge** : si MeshLink n'a rien à remettre, ou si la position a été retirée, « Position à régler » s'affiche en rouge en haut à gauche, à la place du vent et de la température. Touchez-la pour choisir votre locator.
- **Stations et position mieux gardées** : une lecture d'Internet pouvait fausser l'enregistrement des stations sur l'écran, qui les perdait alors avec sa position. Il n'enregistre plus jamais pendant une lecture, vérifie ce qu'il a écrit, et garde l'ancien fichier jusque-là, même si le courant s'arrête.

*A lost position comes back by itself: if the screen or the gateway loses its position, for example after a power cut, MeshLink restores it within three minutes of starting and says so on the clock. It uses the last position of that same device, or, on the screen, the one from the Tides page, or that of your other station with the same callsign. Alert on the clock: when MeshLink has nothing to restore, or when the position was removed, « Position à régler » (position to be set) shows in red at the top left, in place of the wind and the temperature. Touch it to choose your locator. Stations and position kept more safely: reading from the Internet could spoil the saving of the stations on the screen, which then lost them along with its position. It no longer saves during such a reading, checks what it has written, and keeps the old file until then, even if the power stops. The screen must be updated over USB.*

## 1.07 (2027-01-01)

**À réinstaller sur l'écran** : branchez-le en USB, ouvrez MeshLink, puis « Mettre à jour l'interface de l'écran ».

- Le bandeau du haut de l'horloge montre la plus forte rafale des 24 heures à venir et son heure, la température du lendemain matin, les indices solaires, puis le Wi-Fi avec les cinq premières lettres du nom du réseau.
- L'identifiant Meshtastic passe au-dessus du S-mètre. L'heure du prochain réveil prend la place du mot « Locale ».
- **Défilement des pages** : gardez le doigt une seconde sur l'horloge ou une page à glisser, puis choisissez 15 s, 30 s, 1, 2 ou 5 min. Les pages se suivent jusqu'au prochain appui. Sur l'ordinateur, le clic droit le propose aussi.
- **Stations entendues en DMR et en C4FM**, nouvelle page à glisser : les dernières stations du pays choisi, la plus récente en haut, et en vert celles qui émettent. Elle lit le réseau BrandMeister en direct et le réflecteur YSF-France, seulement pendant qu'elle est affichée. Le pays et les modes se choisissent par la touche en haut à droite.
- **Vent fort à la place de l'heure** : si des rafales d'au moins 110 km/h sont prévues dans les 24 heures, leur vitesse remplace l'heure pendant 10 secondes, sans bruit, toutes les cinq minutes. Un orage possible se montre de la même façon. Seuil, durée, répétition et avance se choisissent dans Réglages > Alertes > À la place de l'heure.
- **Rafales plus justes** : la valeur affichée est celle du milieu de quatre modèles (Météo-France, ECMWF, DWD, Met Office), au lieu d'un seul, qui annonçait souvent trop fort.
- **Bluetooth de la passerelle** : sur l'ordinateur et le téléphone, Réglages > Radio le montre, le coupe, ou le met en marche avec le mot de passe de votre choix. MeshLink refuse le code d'usine 123456, connu de tous.
- **Bluetooth de l'écran** : même réglage, sur l'écran, avec son propre mot de passe. L'horloge et le Wi-Fi s'arrêtent tant qu'il est en marche, puis reviennent.
- **Clavier avec accents, smileys et mots proposés** : gardez le doigt sur une lettre pour ses accents, touchez 🙂 pour choisir parmi 128 smileys, et touchez un mot proposé pour finir celui que vous commencez. Les smileys reçus s'affichent aussi, en couleurs.
- **Dictée sur le téléphone** : la touche micro, à droite des phrases toutes prêtes, ouvre la dictée vocale d'Android. Le texte s'ajoute au message, à relire avant l'envoi.
- **Confirmation avant l'envoi** : « envoyer » montre le message et son destinataire ; rien ne part sans un second appui sur « Envoyer ».
- **Chaque liste garde sa place** : après un message, une station ou un réglage, vous retrouvez la liste où vous l'aviez laissée. La flèche de la page Écrire ramène à la page d'où vous veniez, plus toujours à l'horloge.

*The top line of the clock now shows the strongest gust of the next 24 hours and its time, the temperature of the next morning, the solar indices, then the Wi-Fi with the first five letters of the network name. The Meshtastic name moves above the S-meter, and the time of the next alarm replaces the word « Locale ». New sliding page: **stations heard on DMR and C4FM**, the latest of the chosen country at the top, those on the air in green, read live from BrandMeister and from the YSF-France reflector while the page is displayed. New: automatic page change: hold your finger for one second on the clock or a sliding page and choose 15 s, 30 s, 1, 2 or 5 min; the pages follow one another until the next touch. On the PC, a right click offers it too. Also new: when gusts of 110 km/h or more are forecast within 24 hours, their speed silently replaces the time for 10 seconds, every five minutes; a possible thunderstorm is shown the same way, and everything can be set. Gusts are now the middle value of four forecast models instead of a single one, which was often too high. On the PC and the phone, Réglages > Radio now shows the gateway's Bluetooth, turns it off, or turns it on with a password of your choice; the factory code 123456 is refused. The screen has the same setting for its own Bluetooth. Every list now stays where you left it when you come back from a message, a station or a setting. The keyboard now has accents (hold a letter), 128 colour emoji and French word suggestions; emoji in incoming messages are displayed too. On the phone, a microphone key opens Android's voice typing. Every message must now be confirmed before it is sent. The screen must be updated over USB.*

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
