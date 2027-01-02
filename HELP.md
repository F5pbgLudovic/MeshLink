# MeshLink 1.08: help

*[Français](AIDE.md) · [Overview](README.md#english) · [Versions](CHANGELOG.md) · [Download](https://github.com/F5pbgLudovic/MeshLink/releases/latest)*

MeshLink installs and sets up a small Meshtastic station for radio amateurs: a touchscreen and a gateway linked to the Internet. The same interface is available on the PC and on the phone.

**The interface is in French.** This page quotes the French labels « like this », followed by their meaning. The [glossary](#14-glossary-of-the-main-french-labels) lists the main ones.

**Contents**

1. [What you need](#1-what-you-need)
2. [First installation](#2-first-installation)
3. [Everyday use of the screen](#3-everyday-use-of-the-screen)
4. [The sliding pages](#4-the-sliding-pages)
5. [Screen settings](#5-screen-settings)
6. [On the PC](#6-on-the-pc)
7. [On the phone](#7-on-the-phone)
8. [Meshtastic settings](#8-meshtastic-settings)
9. [Wind and thunderstorm alert](#9-wind-and-thunderstorm-alert)
10. [Updates](#10-updates)
11. [Troubleshooting](#11-troubleshooting)
12. [Privacy and security](#12-privacy-and-security)
13. [Going back](#13-going-back)
14. [Glossary of the main French labels](#14-glossary-of-the-main-french-labels)

## 1. What you need

| Item | Model or version |
|---|---|
| Screen | Seeed SenseCAP Indicator **D1L** or **D1Pro** (the versions with a LoRa radio) |
| Gateway, called « boîtier » in the apps | RAK10720 WisMesh Ethernet MQTT Gateway, 868 MHz |
| PC | Windows 10 or 11, and USB cables that carry data |
| Phone, optional | Android 8 or later |
| Network | an Ethernet port on your router for the gateway; 2.4 GHz Wi-Fi, optional, for the screen |

The screen talks to the gateway by radio. The gateway talks to other stations by radio and over the Internet. The PC and the phone talk to the gateway over your home network.

The region is always EU_868. Two networks to choose from:

- **[Gaulix](https://gaulix.fr)**, a French-speaking network with the channels Fr_Balise, Fr_EMCOM and Fr_BlaBla. It needs an account, given by the association.
- **The public Meshtastic server**, no account.

## 2. First installation

1. **Screw the antenna onto the gateway before powering it.** Transmitting without an antenna can damage the radio. The D1L screen has no antenna to screw on; if yours came with a separate antenna (the « for Meshtastic » version), screw it on too.
2. Download **[MeshLink.exe](https://github.com/F5pbgLudovic/MeshLink/releases/latest/download/MeshLink.exe)** and run it. If Windows says it protected your PC, click « More info », then « Run anyway »: the program is not signed by a paid authority.
3. Plug the screen and the gateway into the PC over USB. A gateway already in service can stay where it is, connected to your router: MeshLink finds it on the network.

**« Appareils » page (devices)**

![Devices page](docs/appareils.png)

4. If the driver is missing, click « Installer le pilote USB », accept the Windows request, then unplug the screen and plug it back in.
5. For a first installation, tick « Sauvegarder d'abord tout l'écran » (back up the whole screen first): it takes 13 minutes and lets you [go back](#13-going-back).
6. Click « Installer l'interface MeshLink ». If the screen already runs Meshtastic with its display, its settings are kept; otherwise its content is replaced, after a question.

**« Réglages » page (settings)**

![Settings page](docs/reglages.png)

| Field | What to enter |
|---|---|
| « Indicatif ou nom » | your callsign, 39 characters at most |
| « Nom court » | short names, 1 to 4 characters, different for the screen and the gateway |
| « Position publique » | a locator (JN18eu) or a latitude and longitude (48.85, 2.35). Only the centre of the square is transmitted |
| « Position de la passerelle » | same as the screen, an RAK12500 GPS fitted in the gateway, or a position sent by the Meshtastic app |
| « Réseau » | Gaulix with your account, or the public server. Leave both boxes empty to keep an account already saved |
| « Wi-Fi de l'écran » | optional: weather, propagation indices, DX and ISS. It turns off the screen's Bluetooth, without changing the radio range |

7. Click « Régler les appareils ». The devices restart, then MeshLink reads their settings back to check them.
8. Connect the gateway to your router by Ethernet, if not already done.
9. **« Vérification » page (check)**: MeshLink listens to both devices for two minutes, without sending any message. Orange lines show what is missing.
10. **« Applications » page**: « Ouvrir l'interface » opens the PC interface, and a QR code installs the phone app.

The screen can now leave the PC: it only needs a USB power supply, within radio range of the gateway.

## 3. Everyday use of the screen

![Home page and messages](docs/ecran-principal.png)

### Home page

| Touch | To open |
|---|---|
| the time | the alarms |
| the weather symbol | the forecast |
| the wind or the morning temperature, top left | the forecast |
| the solar indices, at the top | their explanation |
| the time left on a timer | the timer |
| « Messages », « Écrire » (write), « Stations », « Radio », « Réglages » (settings) | these pages |

The top line shows, from left to right:

- **wind**: the strongest gust expected in the next 24 hours, and its time. Orange close to your alert threshold, red above it;
- **morning**: the lowest temperature between 6 and 9 a.m. the next day; before 6 a.m., that of the same day;
- **solar indices**;
- **Wi-Fi**: the first five letters of the network name, then its level. The symbol is crossed out when not connected.

A dash replaces the wind and the temperature until the forecast arrives. On the PC and the phone, a green light means the device is connected, a red one that it is not. In front of it, « LAN »: connected straight to the gateway; « Tél. »: through the phone; « USB »: to the screen; « Att. »: waiting for its turn.

Your Meshtastic name, the long name of the device, is above the S-meter. A bell and the time of the next alarm replace the word « Locale » when it is due within 24 hours.

Colours of the indices: green when quiet, orange for a class C flare or a Kp of 4, yellow for class M or a Kp of 5 and 6, red for class X or a Kp of 7 and above.

### Messages

- An incoming message fills the screen, with the station, channel, distance and bearing. « Répondre » (reply) opens the keyboard.
- **Yellow**: a message for you, private or quoting your callsign. **Blue**: a message you sent.
- **Write to everyone**: « Écrire ». Each touch of the top button moves to the next channel.
- **Write privately**: open « Stations » and touch the station.
- **Accents**: hold your finger on a letter, then touch the accent you want. These letters carry a small reminder in their corner. The « éèà » key shows them all.
- **Emoji**: the 🙂 key opens four pages of 32 pictures; « ‹ » and « › » move between them, « abc » returns to the letters. An emoji takes the room of four letters or more in the length of a message.
- **Suggested words**: from the first letters, up to four French words appear above the keyboard. Touch one to complete yours. The names of the stations heard are suggested too. Nothing is sent or remembered: the word list is in the device.
- **Dictate, on the phone**: touch the microphone, to the right of the phrases, and speak. The text is added to the message; check it before sending. The phone's own voice typing does the listening, usually Google's, under its own terms: MeshLink has no access to the microphone and only receives the text. While you type a word, the suggested words take the place of the microphone; it returns after a space.
- **Confirm before sending**: « envoyer » (send) shows the message and its recipient. « Envoyer » sends it, « Annuler » (cancel) returns to it for correction. On the computer, the Enter key asks, then confirms; Esc cancels.
- Four ready-made phrases are added with one touch. They make way for the suggested words while you type and return after a space. To change one, type your text, end it with a space, then hold your finger on the phrase to replace.

![Suggested words, accents and emoji](docs/ecran-clavier.png)

- The last 30 messages are kept.
- After reading a message, the list stays where you left it. All lists do the same; they start from the top again once you have gone back to the clock or to another page.

### Stations

Distance, bearing and last time heard. « Par radio »: received directly over the air. « Par Internet »: came through the gateway. « Entendue »: heard, by a path not known yet.

### Radio

Propagation indices, HF band conditions, NCDXF beacons on the air, latest DX, solar storms and Q codes. « Explications » tells what each index means. Choose the content in « Réglages » > « Radio ».

### Alarms

Touch the time. Two alarms with their days, four kinds of ring and a snooze of 5, 10 or 15 minutes. In Morse, the screen sends CQ DE and your callsign. If nobody answers for 5 minutes it stops, then tries three more times.

### Night and top button

- At night the display dims, turns red or blue, or goes off, at the times you choose. « Essayer 2 min » shows the effect in daytime, even if you change page. Messages make no sound at night.
- **The top button** turns the screen off with a short press, and on again with the next one. In between nothing wakes it, but alarms still ring.

### Original Meshtastic interface

It stays complete: « Réglages » > « Meshtastic ». A tab on the right returns to the clock. Its « Screen Timeout » setting is the delay before returning to the clock.

## 4. The sliding pages

Swipe **right** for the next page, **left** to go back:

**Clock › Timer › Weather › Tides › Map › ISS › Contests › DMR and C4FM**

From the clock, swiping left goes straight to the stations heard on DMR and C4FM. The arrow at the top left returns to the clock, and so do three minutes without touching the screen. Each page can be hidden in « Réglages » > « Horloge ».

### Automatic page change

Hold your finger for one second on the clock or on a sliding page, then choose **15 s, 30 s, 1 min, 2 min or 5 min**. The pages then follow one another by themselves until you next touch the screen; that touch stops them and opens nothing. The Timer page is skipped: a running timer shows on the clock. On the PC, a right click offers the same choices.

A message, a ring or an alert comes first, then the pages go on. At night, the night display takes over until the morning, unless you start the page change during the night.

### Timer

![Timer](docs/ecran-minuteur.png)

- Pick a preset time, or set it in minutes and hours, up to 24 hours. Hold a button to go faster. The time can still change while it is running.
- The button at the top right chooses the ring.
- The time left is shown on the clock, day and night.
- At the end: « Arrêter » (stop), « + 1 min » or « Relancer » (restart). If nobody answers, it stops ringing after 5 minutes.
- The countdown goes on if the device restarts.

### Weather and map

![Antenna weather, alert and map](docs/ecran-pages.png)

- **Weather for your antennas**: four days of forecasts. Touch a day to see it hour by hour, touch again to go back. The bell opens the settings of the [alert](#9-wind-and-thunderstorm-alert).
- **Map**: day, night and grey line, your square and the latest DX spots. Touch a spot, on the map or in the list, to see its path, distance and bearing. This page uses UTC.

### Tides

![Tides, place and search for another place](docs/ecran-marees.png)

- Time and height of **high and low water** (« pleines mers », « basses mers ») for fifteen days, with the French tide coefficient for ports on the French Atlantic and Channel coasts. Touch a day to see its curve, touch it again to return to today. Far from home, times are those of the port.
- **The place** starts as the port nearest to the screen or, on the PC and the phone, to the connected device. The button at the top right lets you choose another one: « Autre lieu » (another place), then the first letters of a port. There are 2,200 of them worldwide.
- **A town that is not in the list**: type its name and touch « chercher » (search). It is found over the Internet, then MeshLink takes the nearest port. The last eight places stay in the list; the cross removes one.
- **On the phone**, « Position du téléphone » (phone position) follows you around, if you allow it.
- **Accuracy**: everything is worked out in the device, without the Internet. Compared with the times published for January 2027, the difference at spring tides is 3 minutes and 8 cm in Brest, and stays below 10 minutes and 30 cm in Cherbourg, La Rochelle and Saint-Malo. At neap tides, or in Le Havre where high water lasts a long time, the time of high water can differ by half an hour, sometimes more. Wind and air pressure also change times and heights.
- In a gulf, a river or an estuary, high water comes later than at the nearest port.
- **Do not use it for navigation, nor for walking on the foreshore**: use official tide tables, in France those of [SHOM](https://maree.shom.fr).

### ISS and contests

![ISS on the map, ISS in the sky and contests](docs/ecran-iss-concours.png)

- **ISS**: where the International Space Station is now, and its passes over your square for the next four days. Each line gives the time, height above the horizon, direction and duration; « visible » means to the naked eye, if the sky is clear. Touch a pass to see its path in the sky; touch the drawing to switch between the sky and the map.
- During a pass, the frequencies follow the Doppler shift. Repeater: transmit on 145.990 MHz with a 67 Hz tone, listen on 437.800 MHz. Voice: 145.800 MHz. These radios are sometimes off: see [ariss.org](https://www.ariss.org).
- **Contests**: those running now and coming up. Touch a line for the dates, bands, modes and what to send. Major contests are in colour, weekly events in grey. The button at the top right chooses modes, bands and local time or UTC.
- Contest dates are worked out from each organiser's rules, without the Internet: check with the organiser before taking part.

### Stations heard on DMR and C4FM

![Stations heard and choice of country](docs/ecran-stations.png)

- The latest stations of a country, **most recent at the top**: time, callsign, first name or radio, group (TG on DMR, DG-ID on C4FM) and mode. Green means on the air now (« en cours »). Scroll the list to go back in time: it holds 500 stations, until the device is switched off.
- The button at the top right chooses **the country** (France at first, 13 countries or « Tous », all) and the modes. French overseas territories count as France.
- **DMR**: the BrandMeister network, live. The list starts filling when you open the page.
- **C4FM**: the YSF-France reflector, read again every 30 seconds. Foreign stations only appear if they use this reflector.
- These are stations passing through these networks, not those your antenna receives. D-STAR is not available.
- The Internet is needed. Data is read only while the page is displayed, and for two minutes afterwards. On the phone, allow about 8 MB per hour.

## 5. Screen settings

Five menus at the bottom of the « Réglages » page. The starting value is in bold.

**« Horloge » (clock)**

| Setting | Choices |
|---|---|
| « Format » | **24 h**, 12 h |
| « Secondes » (show seconds) | **Yes**, No |
| « Heure principale » (main time) | **Local**, UTC |
| « Chiffres » (digits) | **Modern**, 7 segments |
| « Sous l'heure » (below the time) | **Date**, Sun, Last message |
| « Pages, en glissant le doigt » (sliding pages) | Timer, Weather, Map, ISS, Contests, Tides: **all** |
| « Stations entendues » (stations heard) | **« DMR et C4FM »**, page shown or hidden |
| « Retour à l'horloge » (back to the clock) | **After 3 min**, Never |

**« Style »**

| Setting | Choices |
|---|---|
| « Couleur de l'afficheur » (display colour) | **Amber**, Green, Ice, White, Red, Blue |
| « S-mètre » | **Needle**, Bars, Both |
| « Cadran » (dial) | **Modern**, Light, Dark |
| « Le S-mètre indique » (the S-meter shows) | **Signal**, Signal-to-noise ratio, Traffic |

**« Alertes »**

| Setting | Choices |
|---|---|
| « Messages affichés » (messages shown) | **All**, BlaBla channel + private, Private |
| « Présentation » | **Full screen**, Banner |
| « Reste affiché » (stays on screen) | 15 s, **1 min**, 5 min, Until read |
| « Réponses des robots » (replies from bots) | **Show**, Hide |
| « À l'arrivée » (on arrival) | **Sound and light**, Nothing, Sound, Light |
| « Passages de l'ISS » | **No alert**, or 2, 5, 10, 15 minutes ahead |
| « Vent et orage » | see [the alert](#9-wind-and-thunderstorm-alert) |
| « À la place de l'heure » (instead of the time) | see [wind instead of the time](#wind-instead-of-the-time) |

**« Nuit » (night)**

| Setting | Choices |
|---|---|
| « La nuit » | **Dim**, Red, Blue, Off, Same as daytime |
| « Commence à », « Finit à » (starts, ends) | 0 h to 23 h: **22 h** and **7 h** |
| « Luminosité de l'heure la nuit » (night brightness) | 1 to 20: **14** |
| « Un message rallume l'écran » (a message wakes the screen) | **Yes** (for the « Reste affiché » time), No, or 30 seconds to 10 minutes |

**« Radio »**

| Setting | Choices |
|---|---|
| « Sur l'accueil » (home page), 3 at most | **UTC**, **Locator**, **Sun**, Indices, Stations |
| « Page radio », 2 at most | **Propagation**, **Beacons**, DX, Q codes |
| « Distances » | **km**, miles |
| « Bandes DX » (when DX is chosen) | **HF**, **50 MHz**, **144 MHz**, **UHF** |
| « Wi-Fi » | **Yes**, No |
| « Position transmise » (transmitted position) | **fixed locator**, GPS, or the gateway's (« Ethernet ») |
| « Météo à droite de l'heure » (weather beside the time) | **Yes**, No, and the server: **Météo-France**, ECMWF, DWD, Met Office, MET Norway, METAR |

The GPS is a 9600 baud receiver plugged into the screen's Grove I2C port. Leave the GPS off in Meshtastic. This has not been tried yet with a real receiver.

## 6. On the PC

![PC and phone](docs/applications.png)

« Ouvrir l'interface », in MeshLink, opens **MeshLink PC**. It finds the gateway on the network by itself.

| Key | Effect |
|---|---|
| ← and → | previous or next page (with the mouse: drag with the button held) |
| the keyboard, Enter, Ctrl + V | write, send, paste |
| Tab, on the « Écrire » page | take the first suggested word |
| Esc | go back |
| F11 | full screen |
| right click | menu: always on top, automatic page change, log, quit |

A sixth menu, « Appli », holds what is specific to the PC:

| Setting | Choices |
|---|---|
| « Appareil relié » (connected device) | **Ethernet gateway**, Screen over USB |
| « Toujours au premier plan » (always on top) | Yes, **No** |
| « Taille de la fenêtre » (window size) | Small, **Medium**, Large, Full screen |
| « Message reçu, fenêtre derrière une autre » (message while the window is hidden) | **Notification**, Nothing |
| « À la fermeture de la fenêtre » (when the window is closed) | **Quit**, Stay near the clock |
| « Démarrer avec Windows » (start with Windows) | Yes, **No** |
| « Mises à jour » (updates) | **Automatic**, Manual, « Chercher » (look now) |

Alarms, timer and alerts only ring while the program is open, even reduced near the Windows clock.

## 7. On the phone

1. Scan the QR code of the « Applications » page, or open **[PhoneMeshLink.apk](https://github.com/F5pbgLudovic/MeshLink/releases/latest/download/PhoneMeshLink.apk)** on the phone. Android asks you to allow installation from the browser. If Google Play Protect offers to scan the app, accept, then install it.
2. Connect the phone to the **Wi-Fi of the router the gateway is plugged into**. It finds the gateway by itself and does not need the PC.

| « Appli » menu | Choices |
|---|---|
| « Quand l'application n'est plus à l'écran » (when the app is not on screen) | Stay connected, **Disconnect** |
| « Message reçu à ce moment-là » (message received then) | **Notification**, Nothing |
| « Écran du téléphone » (phone screen) | Always on, **Normal sleep** |
| « MeshLink PC ouvert en même temps » (MeshLink PC open at the same time) | **Goes through this phone**, Waits for its turn |
| « Boîtier : nom, réseau, compte, position » | « Régler le boîtier » (set up the gateway) |
| « Mises à jour » (updates) | **Automatic**, Manual, « Chercher » (look now) |
| « Journal de diagnostic » (diagnostic log) | « Envoyer » (send) |

Alarms and timer ring even when the app is closed. To receive messages while the app is not on screen, choose « Rester relié » (stay connected).

### All at the same time

The screen, the PC and the phone work together. The gateway accepts one program at a time on the network: when the phone is connected, MeshLink PC goes through it, then connects directly as soon as the phone app closes. There is nothing to set up.

## 8. Meshtastic settings

![Meshtastic settings](docs/parametres.png)

On the PC and the phone, « Réglages » > « Meshtastic » sets the whole gateway: user, position, power, LoRa, channels and keys, network, Bluetooth, security, Internet (MQTT), telemetry and other modules. « Entretien » (maintenance) restarts it, shuts it down, forgets the stations heard, backs up or restores its settings, or returns to factory settings.

- Changes wait in a list. « Enregistrer » (save) sends them together; the gateway restarts once, then everything is read back.
- A warning comes before anything that can cut the link or isolate the station.
- The list of settings is checked for Meshtastic 2.6.11 and 2.7.26.

### Gateway Bluetooth

On the PC and the phone, « Réglages » > « Radio » > « Bluetooth » shows whether it is on (« En marche ») or off (« Coupé »). The key opens its settings: on or off, and a six-digit password. « Voir et enregistrer » (review and save) sends them to the gateway, which restarts.

- MeshLink does not use Bluetooth. Unless you use the Meshtastic app over Bluetooth, turn it off: with the factory code 123456, anyone in range can read your messages, write in your name and change the settings.
- When you turn it back on, MeshLink asks for a password other than 123456. A phone that was already paired may have to be paired again.

### Screen Bluetooth

![Screen Bluetooth](docs/ecran-bluetooth.png)

On the screen, « Réglages » > « Radio » > « Bluetooth » sets the Bluetooth of the screen itself, not of the gateway. It is off at first, and is only useful to set up the screen with the Meshtastic app of a phone.

1. Touch « En marche » (on), type a six-digit password, then « Enregistrer et redémarrer » (save and restart).
2. The screen restarts and shows the password. The clock and the Wi-Fi are stopped meanwhile: Meshtastic cannot do both at once.
3. To come back, keep your finger on the blue logo. The screen restarts, then once more to turn the Wi-Fi back on.

The screen keeps its own settings, in its original Meshtastic interface.

## 9. Wind and thunderstorm alert

« Réglages » > « Alertes » > « Vent et orage », or the bell of the weather page.

| Setting | Choices |
|---|---|
| Warn if gusts reach | No, 50, 60, 70, **80**, 90, 100 or 120 km/h |
| Warn if a thunderstorm is possible | **Yes**, No |
| How long ahead | 3, **6**, 12 or 24 hours |
| When it warns | **Sound and light**, Nothing, Sound, Light |
| If it is due at night | **Warn the evening before**, Ring at night |

The alert stays on screen until you touch « Vu » (seen), with three reminders ten minutes apart. On the PC and the phone it is off at first, so as not to ring together with the screen; it only works while MeshLink PC is open, or while the phone app is on screen or set to stay connected.

**These are forecasts, renewed every hour, not lightning detection.** The gust shown is the middle value of four models: Météo-France, ECMWF, DWD and Met Office. If that request fails, the chosen server's own value is used. It is the strongest gust of the hour, not the average wind. Thunderstorms are judged from the rain and the energy of the air, because models rarely announce them directly. Here is what each model alone would have given in 2025 and 2026, compared with reports from French airfields, using forecasts a few hours ahead:

| Chosen server | Gusts of 80 km/h, September to May (19 days, 4 airfields) | Thunderstorms, June to August (186 days, 8 airfields) | Thunderstorms, October to March (20 days, 4 airfields) |
|---|---|---|---|
| Météo-France | 14 days announced, 9 false alerts | 60 days out of 100 announced | 6 days announced |
| ECMWF, MET Norway, METAR | 12 days announced, no false alert | 76 out of 100 | 3 |
| DWD | 17 days announced, 13 false alerts | 70 out of 100 | 4 |
| Met Office | 11 days announced, 12 false alerts | 65 out of 100 | 2 |

For wind, most false alerts were within 10 km/h of the limit. For thunderstorms, a little more than one alert out of two was right in summer; in winter they are rare and badly forecast, with two or three false alerts per season. A day or more ahead, all these forecasts are less reliable. **Do not rely on this alert alone to protect your equipment.**

### Wind instead of the time

When gusts of 110 km/h or more are forecast within 24 hours, their speed replaces the time for 10 seconds, without any sound, then the time comes back. This repeats every five minutes as long as such wind is forecast. A possible thunderstorm is shown the same way, right after the wind if both are expected.

Everything is set in « Réglages » > « Alertes » > « À la place de l'heure », or with the « Horloge » key of the « Vent et orage » page:

| Setting | Choices |
|---|---|
| « Montrer les rafales d'au moins » (show gusts of at least) | No, 70, 80, 90, 100, **110**, 120 or 130 km/h |
| « Montrer un orage possible » (show a possible thunderstorm) | **Yes**, No |
| « Pendant » (for) | 5, **10**, 20, 30 seconds or 1 minute |
| « Toutes les » (every) | 1, **5**, 15, 30 minutes or 1 hour |
| « Combien de temps avant » (how long ahead) | Now, 3, 6, 12 or **24** hours |

« Essayer » (try) shows the result, then returns to the settings; « (exemple) » appears if nothing is forecast. At night, the alert keeps the night colour and brightness; it does not appear if the screen is off. It also works on the PC and the phone, each with its own settings. It is separate from the alert that rings: you can use either one alone.

## 10. Updates

| Program | How |
|---|---|
| MeshLink | when it opens; the new version is used the next time you run it. Setting in the « Applications » page |
| MeshLink PC | when it opens, then every day; it restarts by itself when you are not using it |
| Phone | once a day, MeshLink tells you about the new version. Touch « Télécharger » (download), then open the file received by the browser. Your settings are kept |
| Screen | never by itself: plug it into the PC over USB, open MeshLink, then click « Mettre à jour l'interface de l'écran ». Your settings are kept |

To look right away: « Réglages » > « Appli » > « Mises à jour » > « Chercher ». On the PC, a file is only installed if its SHA-256 digest is the one given by GitHub. On the phone, Android refuses an update that does not carry the same signature.

## 11. Troubleshooting

| What you see | What to try |
|---|---|
| Screen « Non branché » (not plugged in) | another cable: many USB cables only charge |
| « Branché, mais il manque le pilote USB » (driver missing) | « Installer le pilote USB », then unplug and replug the screen |
| Gateway « Introuvable » (not found) | check its power supply and Ethernet cable; the PC must be on the same network. Wait a minute, then « Lire les appareils » (read the devices) |
| The screen installation stops | unplug and replug the screen, then start again: an interrupted write can be done again without harm |
| The gateway « n'a pas pu se relier au serveur Internet avec ce compte Gaulix » (could not log in) | check the user name and password; the other settings are saved |
| « Appareil introuvable » on the phone (device not found) | connect it to the Wi-Fi of the router the gateway is plugged into, not to a guest network or mobile data |
| « Pris par un autre programme » (taken by another program) | another Meshtastic app is using the gateway. Close it, or touch the interface to take the place back |
| « Heure en attente du réseau » (waiting for the time) | the screen waits for two stations to give the same time. With Wi-Fi it gets the time from the Internet |
| Wi-Fi symbol crossed out | check the name and password; the screen only knows 2.4 GHz Wi-Fi |
| No weather, DX or indices | the screen needs Wi-Fi, the PC and the phone need the Internet. A server that does not answer is asked again by itself |
| « sans réponse » on the DMR and C4FM page (no answer) | the site is not answering; MeshLink asks again by itself. If nothing else is shown, no station of that country has transmitted yet |
| « Position à régler » in red on the clock (position to be set) | the device no longer has a position, and MeshLink has none to give back. Without it there is no weather or wind. Touch the alert, choose your locator, then « Transmettre » |
| « Position remise » on the clock (position restored) | the device had lost its position, for example after a power cut: MeshLink gave it back, nothing to do |
| « Position inconnue » on the Tides page (position unknown) | the device has not given its position yet: choose a port with the « Lieu » (place) button |
| « Position du téléphone inconnue » (phone position unknown) | turn on the phone's location and allow it for MeshLink in the Android settings. An approximate position is enough |
| « dernière position connue » on the Tides page (last known position) | the position is no longer allowed, or location is turned off. Touch the place, then « Position du téléphone ». Answer « While using the app » so that you do not have to do it again |
| A dash instead of the SFI | hamqsl.com is not giving this value for now; it will come back by itself |
| The screen stays black | a short press on the top button |
| No sound | « Essayer le buzzer », in the « Appareils » page. Messages make no sound at night |
| Google Play Protect offers to scan the phone app | this is normal: the app is not on the Play Store, so Google does not always know it. Accept the scan, then install it. Its [source code is public](https://github.com/F5pbgLudovic/MeshLink); take it only from this GitHub page |
| Google Play Protect flags the app as harmful | this happens with 1.03 and 1.04, because they installed their own updates. Since 1.05 the app no longer does: install the latest version over the old one. Keep Play Protect turned on |
| The phone alarm does not ring | allow MeshLink notifications and exclude it from Android battery saving |
| Update: « ce dossier est protégé » (protected folder) | move MeshLink.exe to a folder of yours, such as Documents |

**Report a problem**: open a request on the [Issues page](https://github.com/F5pbgLudovic/MeshLink/issues), in English or French, with the version, the device, what you did and what was displayed. The log helps a lot: « Ouvrir le journal » in MeshLink, right click in MeshLink PC, « Journal de diagnostic » on the phone. It holds no password, but read it first: it may contain your callsign and addresses of your network. Never publish a password or a channel key.

## 12. Privacy and security

- **Position**: it is broadcast on the network and may appear on public maps. Enter a locator or your town centre. The screen always transmits the centre of a square. A gateway that takes its position from a GPS or from the app transmits the exact or approximate point, depending on the precision set for each channel (13 bits, about 3 km, with MeshLink's settings).
- **Weather**: the position, rounded to about 1 km, is sent to the chosen server and to Open-Meteo for the forecasts. To send nothing: turn the weather off in « Réglages » > « Radio », hide the weather page in « Réglages » > « Horloge » and set both alerts to « Non ».
- **Tides**: they are worked out in the device. If you search for a town, only the name you typed is sent, to Open-Meteo. The phone only asks for its position if you choose « Position du téléphone »: it is approximate, stays in the phone and is never transmitted.
- **DMR and C4FM**: the page reads public information from brandmeister.network and ysf-france.fr. Nothing about you or your station is sent. When hidden, it asks for nothing.
- **ISS**: passes are worked out in the device. The orbit comes from CelesTrak or AMSAT, which do not receive your position.
- **Passwords**: they go straight to the device. MeshLink does not display them, nor write them to the disk or to its log.
- **Updates**: the programs ask GitHub, unless set to manual, and send nothing about you or your station. On the PC, driver, tools and updates are only installed after their digest has been checked. On the phone, MeshLink installs nothing by itself.
- **Local network**: over Ethernet, the gateway asks for no password and exchanges are not encrypted; this is how Meshtastic works. Never open port 4403 to the Internet. The phone's sharing (port 4404) carries no password or key, but a device on the local network can use it to read and send messages; it can be turned off in « Réglages » > « Appli ».

## 13. Going back

- **« Restaurer une sauvegarde »** puts the screen back exactly as it was in a backup made with MeshLink. Keep this file to yourself: it holds the screen's keys and passwords.
- **The [official flasher](https://flasher.meshtastic.org)** installs the original Meshtastic.
- The buzzer depends on the screen's second processor. MeshLink installs Seeed Studio's program there, with the ring and the reading of a Grove GPS added. A backup does not include this program; [the original](https://github.com/Seeed-Solution/SenseCAP_Indicator_RP2040/releases/tag/v1.0.1) is published by Seeed Studio.
- The gateway keeps its original program: MeshLink only changes its settings.

## 14. Glossary of the main French labels

| French | English | French | English |
|---|---|---|---|
| Accueil | Home | Minuteur | Timer |
| Annuler | Cancel | Mises à jour | Updates |
| Appareils | Devices | Non lus | Unread |
| Arrêter | Stop | Orage | Thunderstorm |
| Carte | Map | Passerelle, boîtier | Gateway |
| Chercher | Look for | Rafales | Gusts |
| Concours | Contests | Réglages | Settings |
| Coucher, lever | Set, rise | Répondre | Reply |
| Démarrer | Start | Réveil | Alarm |
| Écran | Screen | Sauvegarde | Backup |
| Écrire | Write | Sonnerie | Ring |
| Enregistrer | Save | Stations | Stations |
| Envoyer | Send | Vent | Wind |
| Fermer | Close | Vérification | Check |
| Horloge | Clock | Vu | Seen |

---

Independent project, not affiliated with Meshtastic, Seeed Studio, RAKwireless or Gaulix. [GPL v3](LICENSE) licence. 73 from F5PBG.
