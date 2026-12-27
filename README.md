# MeshLink V1.03

**FR** · [English below](#english)

MeshLink installe et règle sous Windows un petit poste **Meshtastic** complet, sans ligne de commande :

- un écran tactile **Seeed SenseCAP Indicator D1L / D1Pro** (version LoRa), qui reçoit une interface d'horloge et de messagerie pensée pour les radioamateurs ;
- une passerelle **RAK10720 WisMesh Ethernet MQTT Gateway**, qui relie l'écran au réseau par Internet.

![Écran](docs/ecran-principal.png)

> Projet indépendant, sans lien avec Meshtastic, Seeed Studio, RAKwireless ou Gaulix. Essayé avec un écran D1L et une passerelle RAK10720 en 868 MHz (Europe). La région réglée est toujours EU_868.

## Installer

1. Téléchargez **[MeshLink.exe](https://github.com/F5pbgLudovic/MeshLink/releases/latest/download/MeshLink.exe)** et lancez-le. C'est le seul fichier nécessaire sur l'ordinateur (Windows 10 et 11) : il installe l'écran, règle les appareils et contient l'interface pour PC.
2. Sur un téléphone Android, ouvrez **[PhoneMeshLink.apk](https://github.com/F5pbgLudovic/MeshLink/releases/latest/download/PhoneMeshLink.apk)**, ou photographiez le code affiché dans la page Applications de MeshLink.

Les programmes ne sont pas signés par une autorité payante : Windows peut afficher « Windows a protégé votre ordinateur » (Informations complémentaires, puis Exécuter quand même), et Android demande d'autoriser l'installation depuis le navigateur.

L'écran s'installe une première fois en USB, depuis l'ordinateur. Le boîtier Ethernet se règle depuis l'ordinateur ou le téléphone.

## L'écran

- **Au repos, une horloge** : chiffres modernes ou 7 segments, heure locale ou UTC, date, soleil ou dernier message.
- **Un message arrive, il s'affiche en grand**, avec la station, la distance et le cap. On répond avec un clavier français ou des phrases toutes prêtes. En jaune, les messages qui vous sont destinés (privés, ou qui citent votre indicatif) ; en bleu, ceux que vous avez envoyés.
- **S-mètre** : arc moderne, aiguille sur cadran clair ou sombre, ou barres. Il indique le signal, le rapport signal/bruit ou le trafic.
- **Radioamateur** : locator, lever et coucher du soleil, balises NCDXF en émission, code Q et, avec le Wi-Fi, indices de propagation expliqués, état des bandes HF, tempêtes solaires (échelles NOAA) et derniers DX en HF, 50 MHz, 144 MHz ou UHF.
- **Indices solaires en haut de l'accueil**, avec le Wi-Fi : Kp et classe de l'éruption en cours, en vert au calme (A et B), orange (C), jaune (M) ou rouge (X). Un toucher ouvre les explications.
- **Météo**, avec le Wi-Fi : soleil ou nuage et température à droite de l'heure. Serveur au choix : Météo-France, ECMWF, DWD, Met Office, MET Norway ou METAR.
- **Position** : un locator fixe, à régler sur l'écran, ou celui que donne un récepteur GPS branché sur la prise Grove I2C (fonction jamais essayée avec un vrai récepteur), ou celui de la passerelle, qui peut recevoir sa position par Ethernet. Dans tous les cas, seul le centre du carré est transmis.
- **Wi-Fi** : sigle avec le niveau reçu et nom du réseau, en haut à droite. Le sigle est barré quand l'écran n'est pas connecté.
- **Son à l'arrivée d'un message** : deux notes brèves, à couper dans Réglages > Alertes (son et lumière, son, lumière ou rien). Il se tait pendant les heures de nuit.
- **Deux réveils** : heure, jours, répétition après 5, 10 ou 15 minutes, sonnerie progressive, forte, en morse (CQ DE et votre indicatif) ou lumière seule. Touchez l'heure pour les régler. L'écran doit rester alimenté et connaître l'heure.
- **Un minuteur** : glissez le doigt vers la droite sur l'horloge, et vers la gauche pour revenir. Dix durées toutes prêtes, ou la vôtre, en heures et en minutes, jusqu'à 24 heures. Il se met en pause, et sa sonnerie est au choix. Le temps restant s'affiche sur l'horloge, de jour comme de nuit. À la fin, une touche ajoute une minute ou relance la même durée.
- **Météo des antennes**, avec le Wi-Fi : glissez encore vers la droite, ou touchez le dessin de la météo. Quatre jours de prévisions, heure par heure : température, pluie, vent, rafales et risque d'orage. Touchez un jour pour le détailler.
- **Alerte de vent et d'orage** : l'écran prévient quelques heures avant des rafales de 50 à 120 km/h, au choix, ou un orage possible, pour abaisser ou débrancher les antennes à temps. Voir [ses réglages et ses limites](#alerte-de-vent-et-dorage).
- **Carte du jour et de la nuit** : page suivante. Le monde avec la limite entre le jour et la nuit, la ligne grise, votre carré et, avec le Wi-Fi, les derniers DX. Touchez un DX, sur la carte ou dans la liste, pour voir son trajet, sa distance et son cap.
- **Passages de l'ISS**, avec le Wi-Fi : page suivante. Où se trouve la Station spatiale internationale en ce moment, et ses passages chez vous pendant quatre jours : heure, hauteur, direction, et ceux qui se voient à l'œil nu. Touchez un passage pour voir son trajet dans le ciel et les fréquences des radios de bord, corrigées de l'effet Doppler. Une alerte peut ouvrir cette page 2 à 15 minutes avant un passage ; elle est coupée au départ.
- **Concours** : dernière page à glisser. Les concours radioamateurs en cours et à venir : temps restant, bandes, modes et ce qu'il faut envoyer. Une centaine de concours français et internationaux, à trier par mode et par bande. Les dates sont calculées d'après la règle de chaque organisateur, sans Internet : vérifiez-les chez lui avant de participer.
- **La nuit**, l'affichage baisse, passe au rouge ou au bleu, ou s'éteint. Elle commence et finit à l'heure de votre choix. La luminosité se règle sur 20 niveaux, avec un essai de 2 minutes en plein jour, et ne descend jamais à zéro. Un message rallume l'écran de 30 secondes à 10 minutes, ou pas du tout.
- **Le bouton du dessus** éteint l'écran d'un appui bref et le rallume au suivant. Entre les deux, ni un message, ni le toucher, ni une sonnerie ne le rallument ; les sons restent actifs.
- **Cinq menus de réglages** : Horloge, Style, Alertes, Nuit, Radio.
- **Rien n'est retiré à Meshtastic** : le bouton « Meshtastic » des réglages ouvre l'interface d'origine complète (nœuds, carte, canaux, outils, paramètres). Un onglet à droite ramène à l'horloge.

![Styles](docs/ecran-styles.png)

![Minuteur](docs/ecran-minuteur.png)

![Météo des antennes, alerte et carte](docs/ecran-pages.png)

![ISS sur la carte, ISS dans le ciel et concours](docs/ecran-iss-concours.png)

![Réveil et météo](docs/ecran-reveil.png)

Dans l'interface Meshtastic d'origine, le réglage « Screen Timeout » fixe désormais le délai de retour à l'horloge. Pour remplacer une phrase toute prête, écrivez votre texte puis faites un appui long sur la phrase.

### Alerte de vent et d'orage

Réglages > Alertes > Vent et orage. L'écran prévient 3, 6, 12 ou 24 heures avant, avec le son, la lumière ou les deux. L'alerte reste affichée jusqu'à ce que vous touchiez « Vu », avec trois rappels à dix minutes d'intervalle. Si le vent ou l'orage est prévu pour la nuit, l'écran prévient une heure avant qu'elle commence, ou sonne en pleine nuit si vous préférez. Au départ, il prévient 6 heures avant des rafales de 80 km/h ou un orage possible.

Ce sont des prévisions, renouvelées toutes les heures, et non une détection de la foudre. Les rafales viennent directement du modèle choisi. L'orage est jugé d'après la pluie et l'énergie de l'air, car les modèles l'annoncent rarement eux-mêmes. Voici ce que cela aurait donné en 2025 et 2026, comparé aux relevés d'aérodromes français, avec des prévisions à quelques heures :

| Serveur choisi | Rafales de 80 km/h, de septembre à mai (19 jours, 4 aérodromes) | Orages, de juin à août (186 jours, 8 aérodromes) | Orages, d'octobre à mars (20 jours, 4 aérodromes) |
|---|---|---|---|
| Météo-France | 14 jours annoncés, 9 fausses alertes | 60 jours sur 100 annoncés | 6 jours annoncés |
| ECMWF, MET Norway, METAR | 12 jours annoncés, aucune fausse alerte | 76 sur 100 | 3 |
| DWD | 17 jours annoncés, 13 fausses alertes | 70 sur 100 | 4 |
| Met Office | 11 jours annoncés, 12 fausses alertes | 65 sur 100 | 2 |

Pour le vent, la plupart des fausses alertes étaient à moins de 10 km/h du seuil. Pour l'orage, un peu plus d'une alerte sur deux était juste en été ; en hiver, les orages sont rares et mal prévus, avec deux ou trois fausses alertes par saison. À un jour ou plus, toutes ces prévisions sont moins sûres. **Ne comptez pas sur cette seule alerte pour protéger votre matériel.**

## Le logiciel Windows

![Appareils](docs/appareils.png)

1. **Appareils** : vissez les antennes LoRa, branchez l'écran et la passerelle en USB. Une passerelle déjà en service peut rester à sa place : MeshLink la trouve sur le réseau local et la règle par Ethernet. MeshLink propose le pilote USB s'il manque, puis installe l'interface de l'écran et le programme du buzzer, qui sert au réveil, au minuteur et aux messages. Si l'écran a déjà Meshtastic avec affichage, ses réglages sont conservés ; sinon son contenu est remplacé, et une sauvegarde complète est possible avant.
2. **Réglages** : indicatif, noms courts, position, réseau, Wi-Fi facultatif. Chaque réglage est relu dans l'appareil après écriture. La position de la passerelle peut être fixe, venir d'un module GPS RAK12500 ajouté dans son boîtier, ou être reçue par Ethernet de l'application Meshtastic.
3. **Vérification** : Ethernet, serveur Internet, liaison radio dans les deux sens, stations entendues.

4. **Applications** : ouvre l'interface pour PC, affiche le code à photographier pour le téléphone, et règle les mises à jour.

![Applications](docs/page-applications.png)

Un seul fichier `MeshLink.exe`, pour Windows 10 et 11, sans installation.

## La même interface sur l'ordinateur et le téléphone

![Ordinateur et téléphone](docs/applications.png)

- **MeshLink PC** (Windows 10 et 11), par le bouton « Ouvrir l'interface » de MeshLink : l'interface de l'écran dans une fenêtre, reliée à la passerelle par Ethernet ou à l'écran en USB. Clavier de l'ordinateur, notifications, taille au choix, premier plan permanent, démarrage avec Windows. Le doigt se remplace par la souris, bouton enfoncé ; les flèches gauche et droite du clavier changent aussi de page. Le réveil et le minuteur sonnent tant que le programme est ouvert, même réduit près de l'heure. MeshLink la range dans `%LOCALAPPDATA%\MeshLink` ; `MeshLinkPC.exe` peut aussi se télécharger seul.
- **`PhoneMeshLink.apk`** (Android 8 et suivants) : la même interface sur toute la hauteur du téléphone, avec les derniers messages sous le S-mètre. Le téléphone doit être sur le même réseau local (Wi-Fi) que la passerelle ; il n'a pas besoin de l'ordinateur. Il se déconnecte quand on quitte l'application, ou reste relié si on le choisit. Le réveil et le minuteur sonnent même application fermée.
- **Régler le boîtier depuis le téléphone** : Réglages > Application > Régler le boîtier. Indicatif, nom court, réseau, compte Gaulix et position sont écrits, puis relus pour contrôle. Le compte va directement du téléphone au boîtier.

Sur l'ordinateur et le téléphone, l'alerte de vent et d'orage est coupée au départ, pour ne pas sonner en même temps que l'écran. Elle se choisit dans Réglages > Alertes, et ne prévient que si MeshLink PC est ouvert, ou si l'application du téléphone est affichée ou réglée pour rester reliée.

### Tous les réglages de Meshtastic

![Réglages de Meshtastic](docs/parametres.png)

Réglages > Meshtastic, sur l'ordinateur comme sur le téléphone, donne tous les réglages de la passerelle : utilisateur, appareil, position, alimentation, LoRa, canaux et clés, réseau, Bluetooth, sécurité, Internet (MQTT), télémétrie, voisins et autres modules. On peut aussi la redémarrer, l'éteindre, oublier les stations entendues, sauvegarder puis restaurer ses réglages, ou revenir aux réglages d'usine.

- Les modifications attendent dans une liste, avec l'ancienne et la nouvelle valeur. « Enregistrer » les envoie ensemble : la passerelle redémarre une seule fois, puis MeshLink relit ses réglages et signale ce qu'elle a refusé ou corrigé.
- Un avertissement précède ce qui peut couper la liaison ou isoler la station du réseau.
- Seuls les réglages que connaît la version de Meshtastic de l'appareil sont montrés (liste contrôlée pour 2.6.11 et 2.7.26).
- Le mot de passe et la clé privée enregistrés ne sont jamais affichés.

L'écran garde ses propres réglages : son bouton « Meshtastic » les ouvre.

Réglages > Application règle ce qui est propre à l'ordinateur ou au téléphone.

L'écran, l'ordinateur et le téléphone s'utilisent en même temps. L'écran parle à la passerelle par radio. Le téléphone se relie toujours directement à la passerelle, sans dépendre de l'ordinateur. La passerelle n'accepte qu'un programme à la fois sur le réseau : quand les deux applications sont ouvertes, MeshLink PC passe donc par le téléphone (port 4404), puis se relie directement dès que celui-ci se ferme. Il n'y a rien à régler, ni dans les programmes ni dans le pare-feu de Windows.

Ce partage ne transmet ni mots de passe ni clés de canaux, mais tout appareil du réseau local peut s'en servir pour lire et envoyer des messages, comme avec la passerelle elle-même. Il se coupe sur le téléphone, dans Réglages > Application : MeshLink PC attend alors que le téléphone se ferme. Si le réseau empêche l'ordinateur de joindre le téléphone, il lui laisse la passerelle et la redemande de temps en temps.

## Mises à jour

Elles viennent de la page [Releases](https://github.com/F5pbgLudovic/MeshLink/releases) de ce dépôt. Elles sont automatiques, ou manuelles au choix, avec une recherche à la demande.

- **MeshLink** (page Applications) : la nouvelle version est prise à l'ouverture et sert au lancement suivant.
- **MeshLink PC** (Réglages > Application) : recherche à l'ouverture puis chaque jour ; elle se relance seule quand vous ne l'utilisez pas.
- **Android** (Réglages > Application) : recherche une fois par jour. Android demande une confirmation, au moins la première fois.
- **Écran** : jamais seul. Une nouvelle version de MeshLink propose « Mettre à jour l'interface de l'écran » quand il est branché en USB ; les réglages sont conservés.

Un fichier n'est installé que si son empreinte SHA-256 est celle annoncée par GitHub.

### Deux réseaux au choix

- **[Gaulix](https://gaulix.fr)**, réseau francophone : canaux Fr_Balise, Fr_EMCOM et Fr_BlaBla. Il faut un compte, à demander à l'association.
- **Serveur public Meshtastic** : sans compte.

### Vie privée

- La position est diffusée sur le réseau et peut paraître sur des cartes publiques : indiquez le centre de votre ville ou un locator. Une passerelle qui prend sa position d'un GPS ou de l'application transmet le point exact ou approché, selon la précision réglée pour chaque canal (13 bits, environ 3 km, avec les réglages de MeshLink), et non le centre d'un carré.
- Avec la météo, l'écran, l'ordinateur et le téléphone envoient la position, arrondie à 1 km environ, au serveur choisi. Les prévisions viennent d'Open-Meteo, qui reçoit la même position arrondie. Pour ne rien envoyer : coupez la météo dans Réglages > Radio, masquez la page Météo dans Réglages > Horloge et mettez les deux alertes sur Non.
- Les passages de l'ISS sont calculés dans l'appareil. L'orbite vient de CelesTrak, ou de l'AMSAT s'il ne répond pas ; votre position ne leur est pas envoyée.
- Les mots de passe vont directement dans l'appareil. MeshLink ne les affiche pas et ne les écrit ni sur le disque ni dans son journal.
- Les programmes interrogent GitHub pour les mises à jour, sauf si elles sont manuelles. Ils n'envoient aucune information sur vous ou votre station.
- MeshLink ne télécharge que des fichiers dont il vérifie l'empreinte SHA-256 : pilote CH340 (catalogue Microsoft), esptool (Espressif), firmware et mises à jour (ce dépôt).

### Revenir en arrière

« Restaurer une sauvegarde » remet l'écran dans l'état exact d'une sauvegarde faite avec MeshLink. Le [flasher officiel](https://flasher.meshtastic.org) remet le Meshtastic d'origine.

Le buzzer dépend du second processeur de l'écran. MeshLink remplace son programme par la même version de Seeed Studio, à laquelle il ajoute la sonnerie : capteurs, carte SD et prises Grove fonctionnent comme avant. Une sauvegarde de l'écran ne contient pas ce programme ; [l'original](https://github.com/Seeed-Solution/SenseCAP_Indicator_RP2040/releases/tag/v1.0.1) est publié par Seeed Studio. Il remplace aussi le programme GPS de Seeed Studio : un GPS Grove à 9600 bauds se choisit dans Réglages > Radio > Position, sans activer le GPS dans Meshtastic.

## Limites

- Wi-Fi et Bluetooth ne marchent pas ensemble sur l'écran : le Wi-Fi coupe le Bluetooth. La portée LoRa ne change pas.
- La carte SD de l'écran n'est pas utilisable avec Meshtastic.
- Le firmware de la passerelle n'est pas modifié.
- Par Ethernet, la passerelle ne demande aucun mot de passe et les échanges ne sont pas chiffrés : c'est le fonctionnement de Meshtastic. À n'utiliser que sur un réseau local de confiance, sans ouvrir le port 4403 vers Internet. Un seul programme à la fois peut s'y connecter ; MeshLink PC et le téléphone se partagent cette place.

## Compiler

- **Application Windows**, d'abord : `python app/build-windows.py` (Python, paquet `ziglang`, sources de LVGL 9.3.0).
- **Logiciel** : `.\build.ps1` (compilateur C# fourni avec Windows) ; il intègre l'application Windows.
- **Application Android** : `python app/build-android.py` (JDK 17, Gradle, SDK et NDK Android, sources de LVGL 9.3.0).
- **Firmware** : voir [firmware/README.md](firmware/README.md).

Licence [GPL v3](LICENSE). Composants tiers : [THIRD-PARTY-NOTICES.md](THIRD-PARTY-NOTICES.md).

---

## English

MeshLink sets up a small, complete **Meshtastic** station from Windows, with no command line: a **Seeed SenseCAP Indicator D1L / D1Pro** touchscreen (LoRa version) running a clock and messaging interface made for radio amateurs, and a **RAK10720 WisMesh Ethernet MQTT Gateway** linking it to the network over the Internet. The user interface is in French.

- **Screen**: clock when idle, incoming messages in full screen with distance and bearing, S-meter, Maidenhead locator, sunrise and sunset, NCDXF beacons, propagation indices with explanations, HF band conditions, NOAA solar storm scales, live Kp and solar flare class, DX spots by band and weather (Wi-Fi), message colours (yellow for you, blue for sent), fixed locator, Grove GPS or the gateway's position (GPS never tried with a real receiver), Wi-Fi level and network name, optional message sound, two alarms and a countdown timer (swipe right on the clock) with the built-in buzzer, a weather page for your antennas (four days of hourly wind, gusts, rain and thunderstorm risk, with an alert 3 to 24 hours ahead), a live day and night world map with the grey line, your square and the latest DX spots, an ISS page (live position, passes over your square for four days, naked-eye visibility, Doppler-corrected radio frequencies, optional alert), an amateur radio contest page (running and upcoming contests, bands, modes and what to send), night mode with 20 brightness levels and free start and end times, screen on/off with the top button, five settings menus. The complete original Meshtastic interface stays available from the settings.
- **Windows program**: finds the devices (the gateway over USB or your local Ethernet network), installs the USB driver if needed, flashes the screen, writes the settings and reads them back, then checks Ethernet, server and radio links. One `.exe`, Windows 10 and 11, which also contains the PC interface.
- **Install**: download [MeshLink.exe](https://github.com/F5pbgLudovic/MeshLink/releases/latest/download/MeshLink.exe) and, for Android, [PhoneMeshLink.apk](https://github.com/F5pbgLudovic/MeshLink/releases/latest/download/PhoneMeshLink.apk).
- **Updates**: from the Releases page of this repository, automatic or manual, checked against the SHA-256 digest given by GitHub.
- **PC and phone apps**: MeshLink PC (Windows 10 and 11, opened from MeshLink) and `PhoneMeshLink.apk` (Android 8 or later) show the same interface, linked to the gateway over your local network. Screen, PC and phone work at the same time: the phone always connects straight to the gateway and never needs the PC. The gateway accepts one network client, so when both apps are open the Windows app goes through the phone (port 4404, trusted networks only), then connects directly as soon as the phone app closes. Nothing to set up, not even in the Windows firewall.
- **All Meshtastic settings** of the gateway, on the PC and on the phone (Réglages > Meshtastic): user, device, position, power, LoRa, channels and keys, network, Bluetooth, security, MQTT, telemetry and the other modules, plus reboot, backup, restore and factory reset. Changes are sent together, then read back and checked. Settings list checked for firmware 2.6.11 and 2.7.26.
- **Networks**: [Gaulix](https://gaulix.fr) (French-speaking network, account needed) or the public Meshtastic server. Region is always EU_868.
- **Privacy**: your position is public on the network, so enter your town centre or a locator. When the weather is on, the screen sends its position, rounded to about 1 km, to the weather server you choose. Passwords go straight to the device and are never displayed, logged or saved on the computer.

Independent project, not affiliated with Meshtastic, Seeed Studio, RAKwireless or Gaulix. Tested with one D1L screen and one 868 MHz RAK10720 gateway.
