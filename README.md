# MeshLink V1.08

**Français** · [English](#english) · Aide : [français](AIDE.md), [English](HELP.md) · [Versions](CHANGELOG.md) · [Télécharger](https://github.com/F5pbgLudovic/MeshLink/releases/latest)

MeshLink installe et règle sous Windows un petit poste **Meshtastic** complet, sans ligne de commande :

- un écran tactile **Seeed SenseCAP Indicator D1L / D1Pro** (version LoRa), qui reçoit une interface d'horloge et de messagerie pensée pour les radioamateurs ;
- une passerelle **RAK10720 WisMesh Ethernet MQTT Gateway**, qui relie l'écran au réseau par Internet.

La même interface existe pour l'ordinateur et pour le téléphone Android. Les trois s'utilisent en même temps.

![Écran](docs/ecran-principal.png)

> Projet indépendant, sans lien avec Meshtastic, Seeed Studio, RAKwireless ou Gaulix. Essayé avec un écran D1L et une passerelle RAK10720 en 868 MHz (Europe). La région réglée est toujours EU_868.

## Installer

1. Téléchargez **[MeshLink.exe](https://github.com/F5pbgLudovic/MeshLink/releases/latest/download/MeshLink.exe)** et lancez-le. C'est le seul fichier nécessaire sur l'ordinateur (Windows 10 et 11) : il installe l'écran, règle les appareils et contient l'interface pour PC.
2. Sur un téléphone Android (8 et suivants), ouvrez **[PhoneMeshLink.apk](https://github.com/F5pbgLudovic/MeshLink/releases/latest/download/PhoneMeshLink.apk)**, ou photographiez le code affiché dans la page Applications de MeshLink. Si Google Play Protect propose de l'analyser, acceptez : [ce qu'il faut savoir](AIDE.md#11-en-cas-de-problème).

Les programmes ne sont pas signés par une autorité payante : Windows peut afficher « Windows a protégé votre ordinateur » (Informations complémentaires, puis Exécuter quand même), et Android demande d'autoriser l'installation depuis le navigateur.

La suite, pas à pas, est dans **[l'aide](AIDE.md#2-première-installation)**, avec les solutions [en cas de problème](AIDE.md#11-en-cas-de-problème).

## L'écran

- **Une horloge au repos**, et chaque message en grand à son arrivée, avec la station, la distance et le cap. Réponse au clavier français, avec accents, smileys et mots proposés, à la voix sur le téléphone, ou par des phrases toutes prêtes. En jaune, les messages pour vous ; en bleu, les vôtres.
- **Pour les radioamateurs** : S-mètre, locator, balises NCDXF, indices de propagation expliqués, état des bandes HF, tempêtes solaires et derniers DX.
- **Deux réveils**, avec le buzzer de l'écran, dont une sonnerie en morse.
- **La nuit**, l'affichage baisse, passe au rouge ou au bleu, ou s'éteint. Le bouton du dessus éteint tout d'un appui.
- **Cinq menus de réglages.** L'interface Meshtastic d'origine reste complète et accessible.

![Styles](docs/ecran-styles.png)

![Réveil et météo](docs/ecran-reveil.png)

### Sept pages à glisser après l'horloge

- **Minuteur**, jusqu'à 24 heures.
- **Météo des antennes** : vent, rafales, pluie et orage, heure par heure pendant quatre jours.
- **Marées** de 2 200 ports : pleines et basses mers de quinze jours, hauteurs et coefficients, calculées sans Internet.
- **Carte du jour et de la nuit**, avec la ligne grise et les derniers DX.
- **Passages de l'ISS** : trajet dans le ciel, et fréquences corrigées de l'effet Doppler.
- **Concours** en cours et à venir : bandes, modes et ce qu'il faut envoyer.
- **Stations entendues en DMR et en C4FM** : les dernières du pays choisi, sur BrandMeister et sur le réflecteur YSF-France.

Un appui long les fait défiler toutes seules, de 15 secondes à 5 minutes par page.

![Minuteur](docs/ecran-minuteur.png)

![Météo des antennes, alerte et carte](docs/ecran-pages.png)

![Marées, lieu et recherche d'un autre lieu](docs/ecran-marees.png)

![ISS sur la carte, ISS dans le ciel et concours](docs/ecran-iss-concours.png)

![Stations entendues et choix du pays](docs/ecran-stations.png)

La météo, les indices, les DX, l'ISS et les stations entendues demandent le Wi-Fi sur l'écran, ou Internet sur l'ordinateur et le téléphone. Les marées ne servent ni à naviguer, ni à préparer une sortie à pied : [leur précision](AIDE.md#marées).

### Alerte de vent et d'orage

L'écran peut prévenir 3 à 24 heures avant de fortes rafales ou un orage possible, pour abaisser ou débrancher les antennes à temps. Ce sont des prévisions, et non une détection de la foudre : l'alerte manque des orages et en annonce qui ne viennent pas. Ses réglages et ses résultats, comparés à de vrais relevés, sont dans [l'aide](AIDE.md#9-lalerte-de-vent-et-dorage).

## L'ordinateur et le téléphone

![Ordinateur et téléphone](docs/applications.png)

- **MeshLink** (Windows) installe l'écran, règle les deux appareils, relit chaque réglage et vérifie les liaisons.
- **MeshLink PC** montre l'interface de l'écran dans une fenêtre, avec le clavier de l'ordinateur et les notifications.
- **`PhoneMeshLink.apk`** la montre sur toute la hauteur du téléphone, qui se relie directement à la passerelle, sans dépendre de l'ordinateur. Le réveil et le minuteur sonnent même application fermée.
- **Tous les réglages de Meshtastic** de la passerelle se font depuis l'ordinateur ou le téléphone, puis sont relus et contrôlés.
- **Deux réseaux au choix** : [Gaulix](https://gaulix.fr), réseau francophone (compte à demander à l'association), ou le serveur public de Meshtastic, sans compte.
- **Mises à jour** automatiques ou manuelles, prises dans les [Releases](https://github.com/F5pbgLudovic/MeshLink/releases) de ce dépôt. Sur l'ordinateur, leur empreinte SHA-256 est contrôlée. Sur le téléphone, MeshLink annonce la nouvelle version, et c'est vous qui l'ouvrez depuis le navigateur.

![Réglages de Meshtastic](docs/parametres.png)

## À savoir

- La position est diffusée sur le réseau et peut paraître sur des cartes publiques : indiquez un locator ou le centre de votre ville. Tout ce qui est envoyé, et à qui, est décrit dans [Vie privée et sécurité](AIDE.md#12-vie-privée-et-sécurité).
- Par Ethernet, la passerelle ne demande aucun mot de passe et rien n'est chiffré : à n'utiliser que sur un réseau local de confiance, sans ouvrir le port 4403 vers Internet.
- Sur l'écran, le Wi-Fi coupe le Bluetooth. La portée radio ne change pas. La carte SD n'est pas utilisable avec Meshtastic.
- Le programme interne de la passerelle n'est pas modifié. L'écran peut [revenir en arrière](AIDE.md#13-revenir-en-arrière).

## Compiler

- **Application Windows**, d'abord : `python app/build-windows.py` (Python, paquet `ziglang`, sources de LVGL 9.3.0).
- **Logiciel** : `.\build.ps1` (compilateur C# fourni avec Windows) ; il intègre l'application Windows.
- **Application Android** : `python app/build-android.py` (JDK 17, Gradle, SDK et NDK Android, sources de LVGL 9.3.0).
- **Firmware** : voir [firmware/README.md](firmware/README.md).

Licence [GPL v3](LICENSE). Composants et données tiers : [THIRD-PARTY-NOTICES.md](THIRD-PARTY-NOTICES.md).

---

## English

[Français](README.md) · **[Help in English](HELP.md)** · [Versions](CHANGELOG.md) · [Download](https://github.com/F5pbgLudovic/MeshLink/releases/latest)

MeshLink installs and sets up a small, complete **Meshtastic** station from Windows, with no command line:

- a **Seeed SenseCAP Indicator D1L / D1Pro** touchscreen (LoRa version), running a clock and messaging interface made for radio amateurs;
- a **RAK10720 WisMesh Ethernet MQTT Gateway**, linking the screen to the network over the Internet.

The same interface is available for Windows and Android, and all three work at the same time. **The interface is in French**; the [help](HELP.md) translates its labels.

### Install

1. Download **[MeshLink.exe](https://github.com/F5pbgLudovic/MeshLink/releases/latest/download/MeshLink.exe)** and run it. It is the only file you need on the PC (Windows 10 and 11): it installs the screen, sets up the devices and contains the PC interface.
2. On an Android phone (8 or later), open **[PhoneMeshLink.apk](https://github.com/F5pbgLudovic/MeshLink/releases/latest/download/PhoneMeshLink.apk)**, or scan the QR code shown by MeshLink. If Google Play Protect offers to scan it, accept: [what to know](HELP.md#11-troubleshooting).

The programs are not signed by a paid authority: Windows may say it protected your PC (More info, then Run anyway), and Android asks you to allow installation from the browser. The [help](HELP.md#2-first-installation) goes through each step, with a [troubleshooting table](HELP.md#11-troubleshooting).

### Features

- **Screen**: clock when idle, incoming messages in full screen with distance and bearing, French keyboard with accents, emoji and suggested words, dictation on the phone, ready-made phrases, S-meter, locator, NCDXF beacons, propagation indices with explanations, HF band conditions, solar storms, DX spots, two alarms, night mode. The complete original Meshtastic interface stays available.
- **Six pages to swipe after the clock**: countdown timer, four days of weather for your antennas, fifteen days of tides for 2,200 ports (not for navigation), day and night map with the grey line and DX spots, ISS passes with Doppler-corrected frequencies, amateur radio contests running and coming up.
- **Wind and thunderstorm alert**, 3 to 24 hours ahead. These are forecasts, not lightning detection: do not rely on them alone. [Settings and measured results](HELP.md#9-wind-and-thunderstorm-alert).
- **MeshLink PC** (Windows) and **PhoneMeshLink** (Android) show the same interface. The phone connects straight to the gateway and never needs the PC.
- **All Meshtastic settings** of the gateway, from the PC or the phone, read back and checked.
- **Networks**: [Gaulix](https://gaulix.fr) (French-speaking, account needed) or the public Meshtastic server. The region is always EU_868.
- **Updates** automatic or manual, from the Releases of this repository. On the PC, their SHA-256 digest is checked. On the phone, MeshLink tells you about the new version and you open it from the browser.

### Good to know

- Your position is broadcast on the network and may appear on public maps: enter a locator or your town centre. See [Privacy and security](HELP.md#12-privacy-and-security).
- Over Ethernet the gateway asks for no password and nothing is encrypted: use it on a trusted local network only, and never open port 4403 to the Internet.
- On the screen, Wi-Fi turns Bluetooth off. The radio range does not change.
- To build the programs, see [Compiler](#compiler) and [firmware/README.md](firmware/README.md).

Independent project, not affiliated with Meshtastic, Seeed Studio, RAKwireless or Gaulix. Tested with one D1L screen and one 868 MHz RAK10720 gateway. [GPL v3](LICENSE) licence.
