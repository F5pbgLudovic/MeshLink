# MeshLink 1.08 : aide

*[English](HELP.md) · [Présentation](README.md) · [Versions](CHANGELOG.md) · [Télécharger](https://github.com/F5pbgLudovic/MeshLink/releases/latest)*

MeshLink installe et règle un petit poste Meshtastic pour radioamateurs : un écran tactile et une passerelle reliée à Internet. La même interface existe sur l'ordinateur et sur le téléphone.

**Sommaire**

1. [Ce qu'il faut](#1-ce-quil-faut)
2. [Première installation](#2-première-installation)
3. [L'écran au quotidien](#3-lécran-au-quotidien)
4. [Les pages à glisser](#4-les-pages-à-glisser)
5. [Les réglages de l'écran](#5-les-réglages-de-lécran)
6. [Sur l'ordinateur](#6-sur-lordinateur)
7. [Sur le téléphone](#7-sur-le-téléphone)
8. [Les réglages de Meshtastic](#8-les-réglages-de-meshtastic)
9. [L'alerte de vent et d'orage](#9-lalerte-de-vent-et-dorage)
10. [Mises à jour](#10-mises-à-jour)
11. [En cas de problème](#11-en-cas-de-problème)
12. [Vie privée et sécurité](#12-vie-privée-et-sécurité)
13. [Revenir en arrière](#13-revenir-en-arrière)

## 1. Ce qu'il faut

| Élément | Modèle ou version |
|---|---|
| Écran | Seeed SenseCAP Indicator **D1L** ou **D1Pro** (les versions avec radio LoRa) |
| Passerelle, appelée « boîtier » dans les applications | RAK10720 WisMesh Ethernet MQTT Gateway, 868 MHz |
| Ordinateur | Windows 10 ou 11, et des câbles USB qui transmettent les données |
| Téléphone, facultatif | Android 8 ou plus récent |
| Réseau | une prise Ethernet de la box pour la passerelle ; un Wi-Fi 2,4 GHz, facultatif, pour l'écran |

L'écran parle à la passerelle par radio. La passerelle parle aux autres stations par radio et par Internet. L'ordinateur et le téléphone parlent à la passerelle par le réseau de la maison.

La région réglée est toujours EU_868. Deux réseaux au choix :

- **[Gaulix](https://gaulix.fr)**, réseau francophone, avec les canaux Fr_Balise, Fr_EMCOM et Fr_BlaBla. Il faut un compte, à demander à l'association.
- **Le serveur public de Meshtastic**, sans compte.

## 2. Première installation

1. **Vissez l'antenne de la passerelle avant de l'alimenter.** Émettre sans antenne peut abîmer la radio. L'écran D1L n'a pas d'antenne à visser ; si le vôtre est livré avec une antenne séparée (version « for Meshtastic »), vissez-la aussi.
2. Téléchargez **[MeshLink.exe](https://github.com/F5pbgLudovic/MeshLink/releases/latest/download/MeshLink.exe)** et lancez-le. Si Windows affiche « Windows a protégé votre ordinateur », cliquez sur « Informations complémentaires », puis « Exécuter quand même » : le programme n'est pas signé par une autorité payante.
3. Branchez l'écran et la passerelle à l'ordinateur en USB. Une passerelle déjà en service peut rester à sa place, reliée à la box : MeshLink la trouve sur le réseau.

**Page Appareils**

![Page Appareils](docs/appareils.png)

4. Si le pilote manque, cliquez sur « Installer le pilote USB », acceptez la demande de Windows, puis débranchez et rebranchez l'écran.
5. Pour une première installation, cochez « Sauvegarder d'abord tout l'écran » : comptez 13 minutes. Vous pourrez ainsi [revenir en arrière](#13-revenir-en-arrière).
6. Cliquez sur « Installer l'interface MeshLink ». Si l'écran a déjà Meshtastic avec affichage, ses réglages sont conservés ; sinon son contenu est remplacé, après une question.

**Page Réglages**

![Page Réglages](docs/reglages.png)

| Champ | Ce qu'il faut mettre |
|---|---|
| Indicatif ou nom | votre indicatif, 39 caractères au plus |
| Noms courts | 1 à 4 caractères, différents pour l'écran et la passerelle |
| Position publique | un locator (JN18eu) ou une latitude et une longitude (48.85, 2.35). Seul le centre du carré est transmis |
| Position de la passerelle | la même que l'écran, un GPS RAK12500 monté dans son boîtier, ou une position envoyée par l'application Meshtastic |
| Réseau | Gaulix avec votre compte, ou le serveur public. Un compte déjà enregistré se garde en laissant les deux cases vides |
| Wi-Fi de l'écran | facultatif : météo, indices de propagation, DX et ISS. Il coupe le Bluetooth de l'écran, sans changer la portée radio |

7. Cliquez sur « Régler les appareils ». Ils redémarrent, puis MeshLink relit leurs réglages pour les contrôler.
8. Reliez la passerelle à la box par Ethernet, si ce n'est pas déjà fait.
9. **Page Vérification** : MeshLink écoute les deux appareils pendant deux minutes, sans envoyer de message. Les lignes orange indiquent ce qui manque.
10. **Page Applications** : « Ouvrir l'interface » pour l'ordinateur, et un code à photographier pour le téléphone.

L'écran peut maintenant quitter l'ordinateur : une prise USB suffit, à portée radio de la passerelle.

## 3. L'écran au quotidien

![Accueil et messages](docs/ecran-principal.png)

### Accueil

| Touchez | Pour ouvrir |
|---|---|
| l'heure | les réveils |
| le dessin de la météo | les prévisions |
| le vent ou la température du matin, en haut à gauche | les prévisions |
| les indices solaires, en haut | leur explication |
| le temps restant d'un minuteur | le minuteur |
| Messages, Écrire, Stations, Radio, Réglages | ces pages |

Le bandeau du haut montre, de gauche à droite :

- **le vent** : la plus forte rafale attendue dans les 24 heures, et son heure. Orange à l'approche du seuil de votre alerte, rouge au-delà ;
- **le matin** : la température la plus basse entre 6 h et 9 h, le lendemain ; avant 6 h, celle du jour même ;
- **les indices solaires** ;
- **le Wi-Fi** : les cinq premières lettres du nom du réseau, puis son niveau. Le sigle est barré s'il n'est pas connecté.

Un tiret remplace le vent et la température tant que les prévisions ne sont pas arrivées. Sur l'ordinateur et le téléphone, un voyant vert indique que l'appareil est relié, un rouge qu'il ne l'est pas. Devant lui, « LAN » : relié directement à la passerelle ; « Tél. » : par le téléphone ; « USB » : à l'écran ; « Att. » : attend son tour.

Votre identifiant Meshtastic, le nom long de l'appareil, est au-dessus du S-mètre. Une cloche et l'heure du prochain réveil prennent la place du mot « Locale » quand il doit sonner dans les 24 heures.

Couleurs des indices : vert au calme, orange pour une éruption de classe C ou un Kp de 4, jaune pour la classe M ou un Kp de 5 et 6, rouge pour la classe X ou un Kp de 7 et plus.

### Messages

- Un message reçu s'affiche en grand, avec la station, le canal, la distance et le cap. « Répondre » ouvre le clavier.
- **Jaune** : un message pour vous, privé ou qui cite votre indicatif. **Bleu** : un message que vous avez envoyé.
- **Écrire à tous** : bouton « Écrire ». La touche du haut change de canal à chaque appui.
- **Écrire en privé** : ouvrez « Stations » et touchez votre correspondant.
- **Accents** : gardez le doigt sur une lettre, puis touchez l'accent voulu. Les lettres concernées portent un petit rappel dans leur coin. La touche « éèà » les montre tous.
- **Smileys** : la touche 🙂 ouvre quatre pages de 32 dessins ; « ‹ » et « › » passent de l'une à l'autre, « abc » revient aux lettres. Un smiley compte pour quatre lettres ou plus dans la longueur du message.
- **Mots proposés** : dès les premières lettres, jusqu'à quatre mots s'affichent au-dessus du clavier, avec leurs accents. Touchez-en un pour finir le vôtre. Les noms des stations entendues sont proposés aussi. Rien n'est envoyé ni retenu : la liste des mots est dans l'appareil.
- **Dicter, sur le téléphone** : touchez le micro, à droite des phrases, et parlez. Le texte s'ajoute au message ; relisez-le avant d'envoyer. C'est la dictée vocale du téléphone qui écoute, le plus souvent celle de Google, selon ses propres règles : MeshLink n'a pas accès au micro et ne reçoit que le texte. Pendant la frappe d'un mot, les mots proposés prennent la place du micro ; il revient après une espace.
- **Confirmer l'envoi** : « envoyer » montre le message et son destinataire. « Envoyer » le fait partir, « Annuler » y revient pour le corriger. Sur l'ordinateur, la touche Entrée demande puis confirme, Échap annule.
- Quatre phrases toutes prêtes s'ajoutent d'un appui. Elles laissent la place aux mots proposés pendant la frappe et reviennent après une espace. Pour en changer une, écrivez votre texte, terminez par une espace, puis gardez le doigt sur la phrase à remplacer.

![Mots proposés, accents et smileys](docs/ecran-clavier.png)

- Les 30 derniers messages sont gardés.
- Après la lecture d'un message, la liste reste où vous l'aviez laissée. Toutes les listes font de même ; elles repartent du haut quand vous êtes repassé par l'horloge ou une autre page.

### Stations

Distance, cap et dernière écoute de chaque station. « Par radio » : reçue directement par les ondes. « Par Internet » : arrivée par la passerelle. « Entendue » : l'écran ne sait pas encore par quel chemin.

### Radio

Indices de propagation, état des bandes HF, balises NCDXF en émission, derniers DX, tempête solaire et code Q. « Explications » dit ce que signifie chaque indice. Le contenu se choisit dans Réglages > Radio.

### Réveils

Touchez l'heure. Deux réveils, avec leurs jours, quatre sonneries et une répétition après 5, 10 ou 15 minutes. En morse, l'écran envoie CQ DE et votre indicatif. Sans réponse pendant 5 minutes, il se tait, puis recommence trois fois.

### Nuit et bouton du dessus

- La nuit, l'affichage baisse, passe au rouge ou au bleu, ou s'éteint, aux heures de votre choix. « Essayer 2 min » montre l'effet en plein jour, même si vous changez de page. Un message ne sonne pas la nuit.
- **Le bouton du dessus** éteint l'écran d'un appui bref et le rallume au suivant. Entre les deux, rien ne le rallume, mais les sonneries restent actives.

### Interface Meshtastic d'origine

Elle reste complète : Réglages > « Meshtastic ». Un onglet à droite ramène à l'horloge. Son réglage « Screen Timeout » fixe le délai de retour à l'horloge.

## 4. Les pages à glisser

Glissez le doigt **vers la droite** pour passer à la page suivante, **vers la gauche** pour revenir :

**Horloge › Minuteur › Météo › Marées › Carte › ISS › Concours › DMR et C4FM**

Depuis l'horloge, glisser vers la gauche mène directement aux stations entendues en DMR et en C4FM. La flèche en haut à gauche ramène à l'horloge, comme trois minutes sans toucher l'écran. Chaque page peut se masquer dans Réglages > Horloge.

### Défilement automatique

Gardez le doigt une seconde sur l'horloge ou une page à glisser, puis choisissez **15 s, 30 s, 1 min, 2 min ou 5 min**. Les pages se suivent alors toutes seules, jusqu'au prochain appui sur l'écran ; cet appui arrête le défilement et n'ouvre rien. La page Minuteur est sautée : un minuteur en marche se voit sur l'horloge. Sur l'ordinateur, le défilement se choisit aussi par un clic droit.

Un message, une sonnerie ou une alerte passe devant, puis le défilement reprend. La nuit, l'affichage de nuit prend sa place jusqu'au matin, sauf si vous le lancez pendant la nuit.

### Minuteur

![Minuteur](docs/ecran-minuteur.png)

- Choisissez une durée toute prête, ou réglez-la par minutes et par heures, jusqu'à 24 heures. Gardez le doigt sur une touche pour aller plus vite. La durée peut encore changer pendant le décompte.
- La touche en haut à droite choisit la sonnerie.
- Le temps restant s'affiche sur l'horloge, de jour comme de nuit.
- À la fin : « Arrêter », « + 1 min » ou « Relancer ». Sans réponse, la sonnerie s'arrête après 5 minutes.
- Le décompte continue si l'appareil redémarre.

### Météo, carte

![Météo des antennes, alerte et carte](docs/ecran-pages.png)

- **Météo des antennes** : quatre jours de prévisions. Touchez un jour pour le voir heure par heure, touchez encore pour revenir. La cloche ouvre les réglages de [l'alerte](#9-lalerte-de-vent-et-dorage).
- **Carte** : le jour, la nuit et la ligne grise, votre carré et les derniers DX. Touchez un DX, sur la carte ou dans la liste, pour voir son trajet, sa distance et son cap. L'heure de cette page est en UTC.

### Marées

![Marées, lieu et recherche d'un autre lieu](docs/ecran-marees.png)

- L'heure et la hauteur des **pleines et des basses mers** pendant quinze jours, avec le coefficient pour les ports français de l'Atlantique et de la Manche. Touchez un jour pour voir sa courbe, touchez-le encore pour revenir à aujourd'hui. Loin de chez vous, les heures sont celles du port.
- **Le lieu** est au départ le port le plus proche de l'écran ou, sur l'ordinateur et le téléphone, de l'appareil relié. La touche en haut à droite permet d'en choisir un autre : « Autre lieu », puis les premières lettres d'un port. Il y en a 2 200 dans le monde, dont une centaine en France et outre-mer.
- **Une ville qui n'est pas dans la liste** : écrivez son nom et touchez « chercher ». Elle est trouvée par Internet, puis MeshLink prend le port le plus proche. Les huit derniers lieux restent dans la liste ; la croix en retire un.
- **Sur le téléphone**, « Position du téléphone » suit vos déplacements, si vous l'autorisez.
- **Précision** : tout est calculé dans l'appareil, sans Internet. Comparé aux horaires publiés pour janvier 2027, l'écart en grande marée est de 3 minutes et 8 cm à Brest, et reste sous 10 minutes et 30 cm à Cherbourg, à La Rochelle et à Saint-Malo. En petite marée, ou au Havre où la mer reste haute longtemps, l'heure de la pleine mer peut s'écarter d'une demi-heure, parfois davantage. Le vent et la pression changent aussi l'heure et la hauteur.
- Dans un golfe, une rivière ou un estuaire, la mer est pleine plus tard qu'au port le plus proche.
- **Ne vous en servez ni pour naviguer, ni pour une sortie à pied** : prenez les horaires officiels, en France ceux du [SHOM](https://maree.shom.fr).

### ISS, concours

![ISS sur la carte, ISS dans le ciel et concours](docs/ecran-iss-concours.png)

- **ISS** : où se trouve la Station spatiale internationale, et ses passages chez vous pendant quatre jours. Chaque ligne donne l'heure, la hauteur au-dessus de l'horizon, le sens et la durée ; « visible » veut dire à l'œil nu, si le ciel est dégagé. Touchez un passage pour voir son trajet dans le ciel ; touchez le dessin pour passer du ciel à la carte.
- Pendant un passage, les fréquences suivent l'effet Doppler. Relais : émettre sur 145,990 MHz avec un sous-ton de 67 Hz, écouter sur 437,800 MHz. Voix : 145,800 MHz. Ces radios sont parfois arrêtées : leur état est sur [ariss.org](https://www.ariss.org).
- **Concours** : ceux qui ont lieu et ceux qui viennent. Touchez une ligne pour voir les dates, les bandes, les modes et ce qu'il faut envoyer. En couleur, les plus grands ; en gris, les rendez-vous de chaque semaine. La touche en haut à droite choisit les modes, les bandes et l'heure affichée.
- Les dates des concours sont calculées d'après la règle de chaque organisateur, sans Internet : vérifiez-les chez lui avant de participer.

### Stations entendues en DMR et en C4FM

![Stations entendues et choix du pays](docs/ecran-stations.png)

- Les dernières stations d'un pays, **la plus récente en haut** : heure, indicatif, prénom ou poste, groupe (TG en DMR, DG-ID en C4FM) et mode. En vert, celles qui émettent. Glissez la liste pour remonter dans le temps : elle garde 500 stations, jusqu'à l'arrêt de l'appareil.
- La touche en haut à droite choisit **le pays** (France au départ, 13 pays ou « Tous ») et les modes. L'outre-mer est compté avec la France.
- **DMR** : le réseau BrandMeister, en direct. La liste commence à se remplir quand vous ouvrez la page.
- **C4FM** : le réflecteur YSF-France, relu toutes les 30 secondes. Les stations étrangères n'y sont que si elles passent par ce réflecteur.
- Ce sont les stations passées par ces réseaux, et non celles que votre antenne reçoit. Le D-STAR n'est pas proposé.
- Il faut Internet. La lecture a lieu seulement pendant que la page est affichée, et deux minutes après. Sur le téléphone, comptez environ 8 Mo par heure.

## 5. Les réglages de l'écran

Cinq menus, en bas de la page Réglages. La valeur de départ est en gras.

**Horloge**

| Réglage | Choix |
|---|---|
| Format | **24 h**, 12 h |
| Secondes | **Oui**, Non |
| Heure principale | **Locale**, UTC |
| Chiffres | **Modernes**, 7 segments |
| Sous l'heure | **Date**, Soleil, Dernier message |
| Pages, en glissant le doigt | Minuteur, Météo, Carte, ISS, Concours, Marées : **toutes** |
| Stations entendues | **DMR et C4FM**, page montrée ou masquée |
| Retour à l'horloge | **Après 3 min**, Jamais |

**Style**

| Réglage | Choix |
|---|---|
| Couleur de l'afficheur | **Ambre**, Vert, Glace, Blanc, Rouge, Bleu |
| S-mètre | **Aiguille**, Barres, Les deux |
| Cadran | **Moderne**, Clair, Sombre |
| Le S-mètre indique | **Signal**, Rapport S/B, Trafic |

**Alertes**

| Réglage | Choix |
|---|---|
| Messages affichés | **Tous**, BlaBla + privés, Privés |
| Présentation | **Plein écran**, Bandeau |
| Reste affiché | 15 s, **1 min**, 5 min, Jusqu'à lecture |
| Réponses des robots | **Afficher**, Masquer |
| À l'arrivée | **Son et lumière**, Rien, Son, Lumière |
| Passages de l'ISS | **Pas d'alerte**, ou 2, 5, 10, 15 minutes avant |
| Vent et orage | voir [l'alerte](#9-lalerte-de-vent-et-dorage) |
| À la place de l'heure | voir [le vent à la place de l'heure](#le-vent-à-la-place-de-lheure) |

**Nuit**

| Réglage | Choix |
|---|---|
| La nuit | **Faible**, Rouge, Bleu, Éteint, Comme le jour |
| Commence à, Finit à | de 0 h à 23 h : **22 h** et **7 h** |
| Luminosité de l'heure la nuit | 1 à 20 : **14** |
| Un message rallume l'écran | **Oui** (pendant la durée « Reste affiché » du menu Alertes), Non, ou de 30 secondes à 10 minutes |

**Radio**

| Réglage | Choix |
|---|---|
| Sur l'accueil, 3 au plus | **UTC**, **Locator**, **Soleil**, Indices, Stations |
| Page radio, 2 au plus | **Propagation**, **Balises**, DX, Code Q |
| Distances | **km**, milles |
| Bandes DX (si DX est choisi) | **HF**, **50 MHz**, **144 MHz**, **UHF** |
| Wi-Fi | **Oui**, Non |
| Position transmise | **locator fixe**, GPS, ou celle de la passerelle (« Ethernet ») |
| Météo à droite de l'heure | **Oui**, Non, et le serveur : **Météo-France**, ECMWF, DWD, Met Office, MET Norway, METAR |

Le GPS est un récepteur à 9600 bauds branché sur la prise Grove I2C de l'écran. Laissez le GPS coupé dans Meshtastic. Cette fonction n'a pas encore été essayée avec un vrai récepteur.

## 6. Sur l'ordinateur

![Ordinateur et téléphone](docs/applications.png)

« Ouvrir l'interface », dans MeshLink, ouvre **MeshLink PC**. Il trouve tout seul la passerelle sur le réseau.

| Touche | Effet |
|---|---|
| ← et → | page précédente ou suivante (à la souris : glisser, bouton enfoncé) |
| le clavier, Entrée, Ctrl + V | écrire, envoyer, coller |
| Tab, dans la page Écrire | prendre le premier mot proposé |
| Échap | revenir |
| F11 | plein écran |
| clic droit | menu : toujours au premier plan, défilement des pages, journal, quitter |

Un sixième menu, « Appli », règle ce qui est propre à l'ordinateur :

| Réglage | Choix |
|---|---|
| Appareil relié | **Boîtier Ethernet**, Écran en USB |
| Toujours au premier plan | Oui, **Non** |
| Taille de la fenêtre | Petite, **Moyenne**, Grande, Plein écran |
| Message reçu, fenêtre derrière une autre | **Notification**, Rien |
| À la fermeture de la fenêtre | **Quitter**, Rester près de l'heure |
| Démarrer avec Windows | Oui, **Non** |
| Mises à jour | **Automatiques**, Manuelles, Chercher |

Réveil, minuteur et alertes ne sonnent que si le programme est ouvert, même réduit près de l'heure.

## 7. Sur le téléphone

1. Photographiez le code de la page Applications, ou ouvrez **[PhoneMeshLink.apk](https://github.com/F5pbgLudovic/MeshLink/releases/latest/download/PhoneMeshLink.apk)** sur le téléphone. Android demande d'autoriser l'installation depuis le navigateur. Si Google Play Protect propose d'analyser l'application, touchez « Analyser l'appli », puis « Installer ».
2. Reliez le téléphone au **Wi-Fi de la box où la passerelle est branchée**. Il la trouve tout seul et n'a pas besoin de l'ordinateur.

| Menu « Appli » | Choix |
|---|---|
| Quand l'application n'est plus à l'écran | Rester relié, **Se déconnecter** |
| Message reçu à ce moment-là | **Notification**, Rien |
| Écran du téléphone | Toujours allumé, **Veille normale** |
| MeshLink PC ouvert en même temps | **Passe par ce téléphone**, Attend son tour |
| Boîtier : nom, réseau, compte, position | « Régler le boîtier » |
| Mises à jour | **Automatiques**, Manuelles, Chercher |
| Journal de diagnostic | « Envoyer » |

Le réveil et le minuteur sonnent même application fermée. Pour recevoir les messages quand l'application n'est plus à l'écran, choisissez « Rester relié ».

### Tout en même temps

L'écran, l'ordinateur et le téléphone s'utilisent ensemble. La passerelle n'accepte qu'un programme à la fois sur le réseau : quand le téléphone y est relié, MeshLink PC passe par lui, puis se relie directement dès que l'application du téléphone se ferme. Il n'y a rien à régler.

## 8. Les réglages de Meshtastic

![Réglages de Meshtastic](docs/parametres.png)

Sur l'ordinateur et le téléphone, Réglages > « Meshtastic » règle toute la passerelle : utilisateur, position, alimentation, LoRa, canaux et clés, réseau, Bluetooth, sécurité, Internet (MQTT), télémétrie et autres modules. « Entretien » permet de la redémarrer, de l'éteindre, d'oublier les stations entendues, de sauvegarder ou restaurer ses réglages, et de revenir aux réglages d'usine.

- Les modifications attendent dans une liste. « Enregistrer » les envoie ensemble ; la passerelle redémarre une seule fois, puis tout est relu.
- Un avertissement précède ce qui peut couper la liaison ou isoler la station.
- La liste des réglages est contrôlée pour Meshtastic 2.6.11 et 2.7.26.

### Bluetooth de la passerelle

Sur l'ordinateur et le téléphone, Réglages > Radio > « Bluetooth » montre s'il est en marche ou coupé. La touche ouvre ses réglages : marche ou arrêt, et mot de passe de six chiffres. « Voir et enregistrer » les envoie à la passerelle, qui redémarre.

- MeshLink ne se sert pas du Bluetooth. Si vous n'utilisez pas l'application Meshtastic en Bluetooth, coupez-le : avec le code d'usine 123456, toute personne à portée peut lire vos messages, écrire à votre place et changer les réglages.
- En le remettant en marche, MeshLink vous demande un autre mot de passe que 123456. Un téléphone déjà associé peut avoir à l'être de nouveau.

### Bluetooth de l'écran

![Bluetooth de l'écran](docs/ecran-bluetooth.png)

Sur l'écran, Réglages > Radio > « Bluetooth » règle le Bluetooth de l'écran lui-même, pas celui de la passerelle. Il est coupé au départ, et ne sert qu'à régler l'écran avec l'application Meshtastic d'un téléphone.

1. Touchez « En marche », tapez un mot de passe de six chiffres, puis « Enregistrer et redémarrer ».
2. L'écran redémarre et montre le mot de passe. L'horloge et le Wi-Fi sont arrêtés pendant ce temps : Meshtastic ne sait pas faire les deux à la fois.
3. Pour revenir, gardez le doigt sur le logo bleu. L'écran redémarre, puis une seconde fois pour remettre le Wi-Fi.

L'écran garde ses propres réglages, dans son interface Meshtastic d'origine.

## 9. L'alerte de vent et d'orage

Réglages > Alertes > Vent et orage, ou la cloche de la page Météo.

| Réglage | Choix |
|---|---|
| Prévenir si des rafales atteignent | Non, 50, 60, 70, **80**, 90, 100 ou 120 km/h |
| Prévenir si un orage est possible | **Oui**, Non |
| Combien de temps avant | 3, **6**, 12 ou 24 heures |
| À l'alerte | **Son et lumière**, Rien, Son, Lumière |
| Si c'est pendant la nuit | **Prévenir la veille au soir**, Sonner la nuit |

L'alerte reste affichée jusqu'à ce que vous touchiez « Vu », avec trois rappels à dix minutes d'intervalle. Sur l'ordinateur et le téléphone, elle est coupée au départ, pour ne pas sonner en même temps que l'écran ; elle ne prévient que si MeshLink PC est ouvert, ou si l'application du téléphone est affichée ou réglée pour rester reliée.

**Ce sont des prévisions, renouvelées toutes les heures, et non une détection de la foudre.** La rafale affichée est la valeur du milieu de quatre modèles : Météo-France, ECMWF, DWD et Met Office. Si cette demande échoue, celle du serveur choisi la remplace. Il s'agit de la rafale la plus forte de l'heure, pas du vent moyen. L'orage est jugé d'après la pluie et l'énergie de l'air, car les modèles l'annoncent rarement eux-mêmes. Voici ce que chaque modèle seul aurait donné en 2025 et 2026, comparé aux relevés d'aérodromes français, avec des prévisions à quelques heures :

| Serveur choisi | Rafales de 80 km/h, de septembre à mai (19 jours, 4 aérodromes) | Orages, de juin à août (186 jours, 8 aérodromes) | Orages, d'octobre à mars (20 jours, 4 aérodromes) |
|---|---|---|---|
| Météo-France | 14 jours annoncés, 9 fausses alertes | 60 jours sur 100 annoncés | 6 jours annoncés |
| ECMWF, MET Norway, METAR | 12 jours annoncés, aucune fausse alerte | 76 sur 100 | 3 |
| DWD | 17 jours annoncés, 13 fausses alertes | 70 sur 100 | 4 |
| Met Office | 11 jours annoncés, 12 fausses alertes | 65 sur 100 | 2 |

Pour le vent, la plupart des fausses alertes étaient à moins de 10 km/h du seuil. Pour l'orage, un peu plus d'une alerte sur deux était juste en été ; en hiver, les orages sont rares et mal prévus, avec deux ou trois fausses alertes par saison. À un jour ou plus, toutes ces prévisions sont moins sûres. **Ne comptez pas sur cette seule alerte pour protéger votre matériel.**

### Le vent à la place de l'heure

Quand des rafales d'au moins 110 km/h sont prévues dans les 24 heures, leur vitesse prend la place de l'heure pendant 10 secondes, sans aucun bruit, puis l'heure revient. Cela recommence toutes les cinq minutes tant que ce vent est prévu. Un orage possible se montre de la même façon, juste après le vent s'il y a les deux.

Tout se règle dans Réglages > Alertes > À la place de l'heure, ou par la touche « Horloge » de la page Vent et orage :

| Réglage | Choix |
|---|---|
| Montrer les rafales d'au moins | Non, 70, 80, 90, 100, **110**, 120 ou 130 km/h |
| Montrer un orage possible | **Oui**, Non |
| Pendant | 5, **10**, 20, 30 secondes ou 1 minute |
| Toutes les | 1, **5**, 15, 30 minutes ou 1 heure |
| Combien de temps avant | En cours, 3, 6, 12 ou **24** heures |

« Essayer » montre le résultat, puis ramène au réglage ; « (exemple) » s'affiche si rien n'est prévu. La nuit, l'alerte garde la couleur et la lumière de nuit ; elle ne se montre pas si l'écran est éteint. Cette alerte marche aussi sur l'ordinateur et le téléphone, chacun avec ses réglages. Elle est indépendante de celle qui sonne : l'une peut servir sans l'autre.

## 10. Mises à jour

| Programme | Comment |
|---|---|
| MeshLink | à l'ouverture ; la nouvelle version sert au lancement suivant. Réglage dans la page Applications |
| MeshLink PC | à l'ouverture, puis chaque jour ; il se relance seul quand vous ne l'utilisez pas |
| Téléphone | une fois par jour, MeshLink annonce la nouvelle version. Touchez « Télécharger », puis ouvrez le fichier reçu par le navigateur. Vos réglages sont conservés |
| Écran | jamais seul : branchez-le en USB, ouvrez MeshLink, puis cliquez sur « Mettre à jour l'interface de l'écran ». Vos réglages sont conservés |

Pour chercher tout de suite : Réglages > Appli > Mises à jour > « Chercher ». Sur l'ordinateur, un fichier n'est installé que si son empreinte SHA-256 est celle annoncée par GitHub. Sur le téléphone, Android refuse une mise à jour qui ne porte pas la même signature.

## 11. En cas de problème

| Ce que vous voyez | À essayer |
|---|---|
| L'écran est « Non branché » | un autre câble : beaucoup de câbles USB ne font que charger |
| « Branché, mais il manque le pilote USB » | « Installer le pilote USB », puis débrancher et rebrancher l'écran |
| Passerelle « Introuvable » | vérifiez son alimentation et son câble Ethernet ; l'ordinateur doit être sur le même réseau. Attendez une minute, puis « Lire les appareils » |
| L'installation de l'écran s'arrête | débranchez et rebranchez l'écran, puis recommencez : une écriture coupée se refait sans dommage |
| La passerelle « n'a pas pu se relier au serveur Internet avec ce compte Gaulix » | vérifiez l'identifiant et le mot de passe ; les autres réglages sont enregistrés |
| « Appareil introuvable » sur le téléphone | reliez-le au Wi-Fi de la box où la passerelle est branchée, pas à un Wi-Fi invité ni à la 4G |
| « Pris par un autre programme » | une autre application Meshtastic utilise la passerelle. Fermez-la, ou touchez l'interface pour reprendre la place |
| « Heure en attente du réseau » | l'écran attend que deux stations donnent la même heure. Avec le Wi-Fi, il la reçoit d'Internet |
| Sigle Wi-Fi barré | vérifiez le nom et le mot de passe ; l'écran ne connaît que le Wi-Fi 2,4 GHz |
| Pas de météo, de DX ou d'indices | il faut le Wi-Fi sur l'écran, ou Internet sur l'ordinateur et le téléphone. Un serveur qui ne répond pas est redemandé tout seul |
| « sans réponse » dans la page DMR et C4FM | le site ne répond pas ; MeshLink le redemande tout seul. S'il n'y a rien d'autre, c'est qu'aucune station du pays n'a encore émis |
| « Position à régler » en rouge sur l'horloge | l'appareil n'a plus de position, et MeshLink n'en a pas à lui rendre. Sans elle, ni météo ni vent. Touchez l'alerte, choisissez votre locator, puis « Transmettre » |
| « Position remise » sur l'horloge | l'appareil avait perdu sa position, par exemple après une coupure de courant : MeshLink la lui a rendue, rien à faire |
| « Position inconnue » dans la page Marées | l'appareil n'a pas encore donné sa position : choisissez un port avec la touche « Lieu » |
| « Position du téléphone inconnue » | activez la localisation du téléphone et autorisez-la pour MeshLink dans les réglages d'Android. Une position approchée suffit |
| « dernière position connue » dans la page Marées | la position n'est plus permise, ou la localisation est coupée. Touchez le lieu, puis « Position du téléphone ». Répondez « Lorsque vous utilisez l'appli » pour ne plus avoir à le refaire |
| Un tiret à la place du SFI | hamqsl.com ne donne pas cette valeur pour l'instant ; elle reviendra seule |
| L'écran reste noir | un appui bref sur le bouton du dessus |
| Aucun son | « Essayer le buzzer », dans la page Appareils. Les messages ne sonnent pas la nuit |
| Google Play Protect propose d'analyser l'application du téléphone | c'est normal : elle n'est pas sur le Play Store, Google ne la connaît donc pas toujours. Touchez « Analyser l'appli », puis « Installer ». Son [code est public](https://github.com/F5pbgLudovic/MeshLink) ; prenez-la seulement sur cette page GitHub |
| Google Play Protect signale l'application comme « dangereuse » | c'est le cas de la 1.03 et de la 1.04, parce qu'elles installaient elles-mêmes leurs mises à jour. Depuis la 1.05, l'application ne le fait plus : installez la dernière version par-dessus. Gardez Play Protect activé |
| Le réveil du téléphone ne sonne pas | autorisez les notifications de MeshLink et retirez-le des économies de batterie d'Android |
| Mise à jour : « ce dossier est protégé » | déplacez MeshLink.exe dans un dossier à vous, par exemple Documents |

**Signaler un problème** : ouvrez une demande sur la [page Issues](https://github.com/F5pbgLudovic/MeshLink/issues), avec la version, l'appareil, ce que vous avez fait et ce qui s'est affiché. Le journal aide beaucoup : « Ouvrir le journal » dans MeshLink, clic droit dans MeshLink PC, « Journal de diagnostic » sur le téléphone. Il ne contient aucun mot de passe, mais relisez-le : il peut contenir votre indicatif et des adresses de votre réseau. Ne publiez jamais un mot de passe ni une clé de canal.

## 12. Vie privée et sécurité

- **Position** : elle est diffusée sur le réseau et peut paraître sur des cartes publiques. Indiquez un locator ou le centre de votre ville. L'écran transmet toujours le centre d'un carré. Une passerelle qui prend sa position d'un GPS ou de l'application transmet le point exact ou approché, selon la précision réglée pour chaque canal (13 bits, environ 3 km, avec les réglages de MeshLink).
- **Météo** : la position, arrondie à 1 km environ, est envoyée au serveur choisi et à Open-Meteo pour les prévisions. Pour ne rien envoyer : coupez la météo dans Réglages > Radio, masquez la page Météo dans Réglages > Horloge et mettez les deux alertes sur Non.
- **Marées** : elles sont calculées dans l'appareil. Si vous cherchez une ville, seul le nom écrit est envoyé, à Open-Meteo. Le téléphone ne demande sa position que si vous choisissez « Position du téléphone » : elle est approchée, reste dans le téléphone et n'est jamais transmise.
- **DMR et C4FM** : la page lit des informations publiques sur brandmeister.network et ysf-france.fr. Rien sur vous ni sur votre station n'est envoyé. Masquée, elle ne demande rien.
- **ISS** : les passages sont calculés dans l'appareil. L'orbite vient de CelesTrak ou de l'AMSAT, qui ne reçoivent pas votre position.
- **Mots de passe** : ils vont directement dans l'appareil. MeshLink ne les affiche pas et ne les écrit ni sur le disque ni dans son journal.
- **Mises à jour** : les programmes interrogent GitHub, sauf si elles sont manuelles, sans rien envoyer sur vous ou votre station. Sur l'ordinateur, pilote, outils et mises à jour ne sont installés qu'après contrôle de leur empreinte. Sur le téléphone, MeshLink n'installe rien lui-même.
- **Réseau local** : par Ethernet, la passerelle ne demande aucun mot de passe et les échanges ne sont pas chiffrés ; c'est le fonctionnement de Meshtastic. N'ouvrez jamais le port 4403 vers Internet. Le partage du téléphone (port 4404) ne transmet ni mots de passe ni clés, mais un appareil du réseau local peut s'en servir pour lire et envoyer des messages ; il se coupe dans Réglages > Appli.

## 13. Revenir en arrière

- **« Restaurer une sauvegarde »** remet l'écran dans l'état exact d'une sauvegarde faite avec MeshLink. Gardez ce fichier pour vous : il contient les clés et les mots de passe de l'écran.
- **Le [flasher officiel](https://flasher.meshtastic.org)** remet le Meshtastic d'origine.
- Le buzzer dépend du second processeur de l'écran. MeshLink y met le programme de Seeed Studio, auquel il ajoute la sonnerie et la lecture d'un GPS Grove. Une sauvegarde ne contient pas ce programme ; [l'original](https://github.com/Seeed-Solution/SenseCAP_Indicator_RP2040/releases/tag/v1.0.1) est publié par Seeed Studio.
- La passerelle garde son programme d'origine : MeshLink ne change que ses réglages.

---

Projet indépendant, sans lien avec Meshtastic, Seeed Studio, RAKwireless ou Gaulix. Licence [GPL v3](LICENSE). 73 de F5PBG.
