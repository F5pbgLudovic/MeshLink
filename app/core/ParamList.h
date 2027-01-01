// MeshLink - (c) 2026 F5PBG - GPL v3
// Tous les reglages de Meshtastic, d'apres ses definitions publiees (protobufs 2.5.2 a 2.7.26). Inclus par Params.cpp seulement.
#pragma once

enum Kind : uint8_t { Bool, Not, Num, Time, Real, Pick, Bits, Text, Secret, Addr, Key, Psk, Show, Renew };
struct Field {
    uint8_t path[3];              // champs, du plus exterieur au plus interieur
    Kind kind;
    const char *name;
    const char *note = nullptr;
    const char *choice = nullptr; // "Nom=valeur@version:explication", separes par | ; pour un nombre ou un texte : valeurs proposees
    int lo = 0, hi = 0;           // bornes ; texte : octets au plus
    const char *unit = "";
    int since = 0;                // premiere version de Meshtastic qui le connait
    bool (*when)(void) = nullptr;
    const char *risk = nullptr;   // a lire avant d'enregistrer
    int8_t bad = -1;              // oui ou non : la valeur risquee
    int8_t nth = -1;              // champ repete : rang
    uint8_t other = 0;            // range ailleurs que dans la partie de la page : Canned ou Ringtone
};
struct Section {
    const char *name, *icon;
    int kind, number;
    const Field *f;
    int n;
    uint32_t bit = 0;             // module absent de ce modele
};

// ---------------------------------------------------------------- conditions
static bool hasWifi(void), hasCable(void), fixedIp(void), preset(void), manual(void), fixedPin(void), mapped(void), smart(void), notFirst(void);

// ---------------------------------------------------------------- avertissements
#define RADIO "Réglage radio différent : l'appareil n'entendra plus les stations restées sur l'ancien, votre écran compris."
#define LANCUT "MeshLink ne pourra plus joindre cet appareil par le réseau. Il faudra le brancher en USB pour le rétablir."
#define LANBAD "Une adresse fausse rend l'appareil injoignable. Il faudra le brancher en USB pour la corriger."

// ---------------------------------------------------------------- listes communes
#define SEND "Par défaut=0|15 min=900|30 min=1800|1 h=3600|2 h=7200|3 h=10800|6 h=21600|12 h=43200|24 h=86400|72 h=259200"
#define BRIEF "Par défaut=0|10 s=10|30 s=30|1 min=60|2 min=120|5 min=300|15 min=900|1 h=3600|6 h=21600|24 h=86400"
#define NEVER SEND "|Jamais=2147483647"
#define PIN "Par défaut=0"
#define ANY 2147483647

static const Field OWNER[] = {
    {.path = {2}, .kind = Text, .name = "Nom complet", .note = "Vu de tous. En général l'indicatif, puis le rôle ou la commune.", .hi = 39},
    {.path = {3}, .kind = Text, .name = "Nom court", .note = "1 à 4 caractères, pour les cartes et les petits écrans.", .hi = 4},
    {.path = {9}, .kind = Bool, .name = "Messages privés non lus ici", .note = "Prévient les autres que personne ne lit les messages de cet appareil.", .since = 20608},
    {.path = {6}, .kind = Bool, .name = "Mode radioamateur, sans chiffrement", .risk = "Le mode radioamateur retire le chiffrement de tous vos canaux.", .bad = 1},
};
static const Field DEVICE[] = {
    {.path = {1}, .kind = Pick, .name = "Rôle", .choice = "Client=0:Usage normal : il reçoit, émet, et relaie si c'est utile.|Client muet=1:Il ne relaie rien pour les autres.|Client de base=12@20709:Appareil fixe bien placé : il relaie mieux vos stations favorites.|Client masqué=8:Il n'émet que si c'est nécessaire.|Routeur=2:Il relaie en priorité. À réserver aux points hauts bien dégagés.|Routeur tardif=11@20518:Il relaie toujours, mais après les autres.|Traceur=5:Il envoie sa position en priorité.|Capteur=6:Il envoie ses mesures en priorité.|Objet perdu=9:Il annonce sa position dans un message, pour être retrouvé.|TAK=7:Pour l'application ATAK.|Traceur TAK=10:Position automatique pour ATAK.", .risk = "Le rôle modifie aussi d'autres réglages de l'appareil, comme le rythme de ses annonces."},
    {.path = {6}, .kind = Pick, .name = "Messages relayés pour les autres", .choice = "Tous=0:Tout ce qu'il entend avec le même réglage radio.|Ses canaux=2:Seulement ceux de ses propres canaux.|Stations connues=3:Ses canaux, et les stations de sa liste.|Courants=5@20508:Textes, noms, positions et mesures. Le reste est ignoré.|Tous, sans lecture=1:Comme Tous, sans les décoder.|Aucun=4@20507:Possible pour un capteur ou un traceur seulement."},
    {.path = {7}, .kind = Time, .name = "Annonce de son nom", .choice = "1 h=3600|3 h=10800|6 h=21600|12 h=43200|24 h=86400|72 h=259200", .lo = 3600, .hi = ANY},
    {.path = {11}, .kind = Text, .name = "Fuseau horaire", .choice = "France=CET-1CEST,M3.5.0,M10.5.0/3|UTC=UTC0|Antilles=<-04>4|Guyane=<-03>3|Réunion=<+04>-4|Mayotte=EAT-3|Nouméa=<+11>-11|Tahiti=<-10>10", .hi = 64},
    {.path = {12}, .kind = Not, .name = "Voyant qui clignote"},
    {.path = {13}, .kind = Pick, .name = "Bips de l'appareil", .choice = "Tous=0|Aucun=1|Alertes=2|Touches=3|Messages privés=4@20703", .since = 20611},
    {.path = {10}, .kind = Not, .name = "Triple appui : coupe ou rallume le GPS"},
    {.path = {8}, .kind = Bool, .name = "Taper deux fois vaut un appui", .note = "Si l'appareil a un capteur de mouvement."},
    {.path = {4}, .kind = Num, .name = "Broche du bouton", .choice = PIN, .hi = 255},
    {.path = {5}, .kind = Num, .name = "Broche du buzzer", .choice = PIN, .hi = 255},
};
static const Field POSITION[] = {
    {.path = {3}, .kind = Bool, .name = "Position fixe", .note = "Le lieu se choisit dans Réglages, Radio, Position transmise."},
    {.path = {13}, .kind = Pick, .name = "GPS", .choice = "Arrêté=0|En marche=1|Absent=2"},
    {.path = {1}, .kind = Time, .name = "Envoi de la position", .choice = SEND, .lo = 30, .hi = ANY},
    {.path = {2}, .kind = Bool, .name = "Envoi adapté aux déplacements"},
    {.path = {10}, .kind = Num, .name = "Distance avant un nouvel envoi", .choice = "Par défaut=0|50 m=50|100 m=100|250 m=250|500 m=500|1000 m=1000", .hi = 100000, .unit = " m", .when = smart},
    {.path = {11}, .kind = Time, .name = "Délai avant un nouvel envoi", .choice = BRIEF, .hi = ANY, .when = smart},
    {.path = {5}, .kind = Time, .name = "Relevé du GPS", .choice = BRIEF, .hi = ANY},
    {.path = {7}, .kind = Bits, .name = "Détails joints à la position", .choice = "Altitude=1|Niveau de la mer=2|Géoïde=4|Précision=8|Précision détaillée=16|Satellites=32|Numéro=64|Heure=128|Cap=256|Vitesse=512"},
    {.path = {8}, .kind = Num, .name = "Broche de réception du GPS", .choice = PIN, .hi = 255},
    {.path = {9}, .kind = Num, .name = "Broche d'émission du GPS", .choice = PIN, .hi = 255},
    {.path = {12}, .kind = Num, .name = "Broche de mise en marche du GPS", .choice = PIN, .hi = 255},
};
static const Field POWER[] = {
    {.path = {1}, .kind = Bool, .name = "Économie d'énergie", .note = "L'appareil dort entre deux émissions. À éviter s'il est relié au réseau.", .risk = "L'économie d'énergie peut endormir l'appareil et couper sa liaison avec MeshLink.", .bad = 1},
    {.path = {2}, .kind = Time, .name = "S'éteint une fois sur batterie", .choice = "Jamais=0|1 min=60|5 min=300|15 min=900|1 h=3600|6 h=21600|24 h=86400", .lo = 30, .hi = ANY},
    {.path = {4}, .kind = Time, .name = "Bluetooth coupé au bout de", .choice = BRIEF, .hi = ANY},
    {.path = {8}, .kind = Time, .name = "Éveil au moins pendant", .choice = BRIEF, .hi = ANY},
    {.path = {6}, .kind = Time, .name = "Durée du sommeil profond", .choice = SEND, .hi = ANY},
    {.path = {3}, .kind = Real, .name = "Correction de la tension mesurée", .note = "Rapport du diviseur de la batterie, entre 2 et 6.", .choice = "D'origine=0", .lo = 2, .hi = 6},
    {.path = {9}, .kind = Num, .name = "Capteur de batterie INA", .note = "Son adresse I2C, 64 par exemple.", .choice = "Aucun=0", .hi = 127},
};
static const Field NETWORK[] = {
    {.path = {6}, .kind = Bool, .name = "Ethernet", .when = hasCable, .risk = LANCUT, .bad = 0},
    {.path = {1}, .kind = Bool, .name = "Wi-Fi", .note = "Il coupe le Bluetooth de l'appareil.", .when = hasWifi},
    {.path = {3}, .kind = Text, .name = "Nom du réseau Wi-Fi", .hi = 32, .when = hasWifi},
    {.path = {4}, .kind = Secret, .name = "Mot de passe Wi-Fi", .hi = 64, .when = hasWifi},
    {.path = {7}, .kind = Pick, .name = "Adresse sur le réseau", .choice = "Automatique=0|Fixe=1:Remplissez les quatre lignes suivantes.", .risk = LANBAD, .bad = 1},
    {.path = {8, 1}, .kind = Addr, .name = "Adresse de l'appareil", .when = fixedIp, .risk = LANBAD},
    {.path = {8, 3}, .kind = Addr, .name = "Masque", .choice = "255.255.255.0=255.255.255.0", .when = fixedIp, .risk = LANBAD},
    {.path = {8, 2}, .kind = Addr, .name = "Adresse de la box", .when = fixedIp, .risk = LANBAD},
    {.path = {8, 4}, .kind = Addr, .name = "Serveur DNS", .when = fixedIp, .risk = LANBAD},
    {.path = {5}, .kind = Text, .name = "Serveur d'heure (NTP)", .choice = "Meshtastic=meshtastic.pool.ntp.org|France=fr.pool.ntp.org", .hi = 32},
    {.path = {10}, .kind = Bool, .name = "Échange direct sur le réseau local", .note = "En UDP, entre appareils Meshtastic reliés à la même box.", .since = 20519},
    {.path = {11}, .kind = Bool, .name = "IPv6", .since = 20610},
    {.path = {9}, .kind = Text, .name = "Journal envoyé à un serveur (rsyslog)", .note = "Adresse et port, 192.168.0.10:514 par exemple.", .hi = 32},
};
static const Field DISPLAY[] = {
    {.path = {1}, .kind = Time, .name = "Écran allumé pendant", .choice = "Par défaut=0|15 s=15|30 s=30|1 min=60|5 min=300|10 min=600|1 h=3600|Toujours=4294967295", .hi = ANY},
    {.path = {3}, .kind = Time, .name = "Pages qui défilent toutes les", .choice = "Non=0|5 s=5|10 s=10|15 s=15|30 s=30|1 min=60", .hi = 86400},
    {.path = {6}, .kind = Pick, .name = "Unités", .choice = "Métriques=0|Milles et pieds=1"},
    {.path = {12}, .kind = Pick, .name = "Heure", .choice = "24 h=0|12 h=1", .since = 20521},
    {.path = {5}, .kind = Bool, .name = "Image retournée"},
    {.path = {9}, .kind = Bool, .name = "Titres en gras"},
    {.path = {10}, .kind = Bool, .name = "S'allume au toucher ou au mouvement"},
    {.path = {13}, .kind = Bool, .name = "Noms complets dans les listes", .since = 20710},
    {.path = {14}, .kind = Bool, .name = "Messages en bulles", .since = 20719},
    {.path = {8}, .kind = Pick, .name = "Présentation", .choice = "Normale=0|Deux couleurs=1|Inversée=2|Couleur=3"},
    {.path = {11}, .kind = Pick, .name = "Boussole tournée de", .choice = "0°=0|90°=1|180°=2|270°=3|0° inversée=4|90° inversée=5|180° inversée=6|270° inversée=7"},
    {.path = {7}, .kind = Pick, .name = "Type de petit écran", .choice = "Automatique=0|SSD1306=1|SH1106=2|SH1107=3|SH1107 carré=4@20606|SH1107 tourné=5@20724"},
};
static const Field LORA[] = {
    {.path = {7}, .kind = Pick, .name = "Région", .choice = "EU 868=3:Europe, celle de la France métropolitaine.|EU 433=2:Europe, 433 MHz.|EU 866=29@20723|EU 874=30@20723|EU 917=31@20723|EU 868 étroit=32@20723|2 m, région 1=27@20723:Radioamateurs, 144 à 146 MHz.|2 m, région 2=28@20723|2 m, région 3=33@20724|2,4 GHz=13|US=1:Amérique du Nord, 915 MHz.|ANZ=6:Australie et Nouvelle-Zélande.|ANZ 433=22@20700|NZ 865=11|BR 902=26@20704|CN=4|IN=10|JP=5|KR=7|KZ 433=23@20701|KZ 863=24@20701|MY 433=16|MY 919=17|NP 865=25@20704|PH 433=19@20506|PH 868=20@20506|PH 915=21@20506|RU=9|SG 923=18|TH=12|TW=8|UA 433=14|UA 868=15|Aucune=0:Sans région, l'appareil n'émet pas.", .risk = RADIO},
    {.path = {1}, .kind = Bool, .name = "Modulation toute prête", .note = "Arrêtée, vous choisissez la bande et l'étalement.", .risk = RADIO},
    {.path = {2}, .kind = Pick, .name = "Modulation", .choice = "LongFast=0:La plus répandue dans le monde.|LongModerate=7:Plus de portée, plus lente. Celle de Gaulix.|LongTurbo=9@20717:Bande de 500 kHz, interdite en Europe.|LongSlow=1:Très lente, abandonnée depuis la version 2.7.|MediumSlow=3|MediumFast=4|ShortSlow=5|ShortFast=6:Rapide, portée réduite.|ShortTurbo=8:Bande de 500 kHz, interdite en Europe.|LiteFast=10@20723|LiteSlow=11@20723|NarrowFast=12@20723|NarrowSlow=13@20723", .when = preset, .risk = RADIO},
    {.path = {3}, .kind = Pick, .name = "Bande passante", .choice = "31 kHz=31|62 kHz=62|125 kHz=125|250 kHz=250|500 kHz=500", .when = manual, .risk = RADIO},
    {.path = {4}, .kind = Pick, .name = "Étalement", .choice = "SF 7=7:Le plus rapide.|SF 8=8|SF 9=9|SF 10=10|SF 11=11|SF 12=12:La plus grande portée, très lent.", .when = manual, .risk = RADIO},
    {.path = {5}, .kind = Pick, .name = "Correction d'erreurs", .choice = "4/5=5|4/6=6|4/7=7|4/8=8", .when = manual},
    {.path = {8}, .kind = Pick, .name = "Relais au plus pour vos messages", .choice = "0=0:Portée directe seulement.|1=1|2=2|3=3:Valeur conseillée.|4=4|5=5|6=6|7=7:À éviter : chaque relais occupe la fréquence."},
    {.path = {10}, .kind = Num, .name = "Puissance d'émission", .choice = "Maximum permis=0|27 dBm=27|22 dBm=22|20 dBm=20|17 dBm=17|14 dBm=14|10 dBm=10|2 dBm=2", .hi = 30, .unit = " dBm"},
    {.path = {13}, .kind = Bool, .name = "Réception renforcée", .note = "Meilleure écoute, un peu plus de consommation."},
    {.path = {105}, .kind = Bool, .name = "Vos messages peuvent aller sur Internet", .note = "Sans cet accord, les passerelles des autres ne les publient pas."},
    {.path = {104}, .kind = Bool, .name = "Ignorer les messages venus d'Internet", .note = "Ceux qui sont passés par un serveur avant d'arriver par radio."},
    {.path = {9}, .kind = Bool, .name = "Émission radio", .risk = "Émission arrêtée : plus rien ne partira par radio.", .bad = 0},
    {.path = {12}, .kind = Bool, .name = "Dépasser la durée d'émission permise", .risk = "En Europe, la loi limite la durée d'émission sur cette bande. La dépasser engage votre responsabilité.", .bad = 1},
    {.path = {14}, .kind = Real, .name = "Fréquence imposée", .choice = "Selon la région=0|869,4625 MHz=869.4625", .hi = 3000, .unit = " MHz", .risk = RADIO},
    {.path = {11}, .kind = Num, .name = "Tranche de fréquence", .choice = "Automatique=0", .hi = 255, .risk = RADIO},
    {.path = {6}, .kind = Real, .name = "Correction de fréquence", .choice = "Aucune=0", .lo = -1, .hi = 1, .unit = " MHz", .risk = RADIO},
    {.path = {106}, .kind = Pick, .name = "Préamplificateur de réception", .choice = "Arrêté=0|En marche=1|Absent=2", .since = 20720},
    {.path = {15}, .kind = Not, .name = "Ventilateur de l'amplificateur"},
};
static const Field BLUE[] = {
    {.path = {1}, .kind = Bool, .name = "Bluetooth", .note = "MeshLink ne s'en sert pas. Coupé, personne ne peut entrer dans l'appareil par là."},
    {.path = {2}, .kind = Pick, .name = "Association d'un téléphone", .choice = "Code affiché=0:Un code différent à chaque fois. Il faut un écran.|Code fixe=1|Sans code=2:Toute personne à proximité peut s'y relier.", .risk = "Bluetooth sans code : toute personne à portée peut lire vos messages, écrire à votre place et changer les réglages.", .bad = 2},
    {.path = {3}, .kind = Num, .name = "Mot de passe", .note = "Six chiffres, à taper sur le téléphone qui se relie.", .lo = 100000, .hi = 999999, .when = fixedPin},
};
static const Field SECURITY[] = {
    {.path = {1}, .kind = Show, .name = "Clé publique", .note = "Les autres s'en servent pour vous écrire en privé."},
    {.path = {2}, .kind = Renew, .name = "Clé privée", .risk = "Clés refaites : les stations qui vous connaissent refuseront vos messages privés jusqu'à ce qu'elles reçoivent la nouvelle clé."},
    {.path = {5}, .kind = Bool, .name = "Réglage par le câble USB", .risk = "MeshLink ne pourra plus régler cet appareil par son câble USB.", .bad = 0},
    {.path = {6}, .kind = Bool, .name = "Journal détaillé pendant la liaison"},
    {.path = {3}, .kind = Key, .name = "Clé d'administration 1", .note = "Clé publique d'un appareil qui a le droit de régler votre station à distance.", .nth = 0},
    {.path = {3}, .kind = Key, .name = "Clé d'administration 2", .nth = 1},
    {.path = {3}, .kind = Key, .name = "Clé d'administration 3", .nth = 2},
    {.path = {4}, .kind = Bool, .name = "Réglable à distance seulement", .risk = "MeshLink ne pourra plus rien régler ici : seul un appareil qui possède une clé d'administration le pourra.", .bad = 1},
    {.path = {8}, .kind = Bool, .name = "Ancien canal d'administration", .note = "Moins sûr que les clés. À garder arrêté."},
};
static const Field MQTT[] = {
    {.path = {1}, .kind = Bool, .name = "Liaison Internet (MQTT)", .risk = "Sans cette liaison, plus aucun message n'arrivera ni ne partira par Internet.", .bad = 0},
    {.path = {2}, .kind = Text, .name = "Serveur", .choice = "Gaulix=mqtt.gaulix.fr|Meshtastic=mqtt.meshtastic.org", .hi = 63},
    {.path = {3}, .kind = Text, .name = "Identifiant", .hi = 63},
    {.path = {4}, .kind = Secret, .name = "Mot de passe", .hi = 31},
    {.path = {8}, .kind = Text, .name = "Sujet racine", .choice = "Europe=msh/EU_868", .hi = 31},
    {.path = {5}, .kind = Bool, .name = "Messages chiffrés"},
    {.path = {7}, .kind = Bool, .name = "Connexion sécurisée (TLS)"},
    {.path = {6}, .kind = Bool, .name = "Format JSON en plus"},
    {.path = {9}, .kind = Bool, .name = "Passer par un téléphone", .note = "Avec l'application Meshtastic officielle seulement : MeshLink ne fait pas ce relais."},
    {.path = {10}, .kind = Bool, .name = "Figurer sur la carte en ligne"},
    {.path = {11, 3}, .kind = Bool, .name = "Accord pour y publier la position", .since = 20608, .when = mapped},
    {.path = {11, 2}, .kind = Pick, .name = "Précision sur la carte", .choice = "5,8 km=12|2,9 km=13|1,5 km=14|700 m=15", .when = mapped},
    {.path = {11, 1}, .kind = Time, .name = "Envoi à la carte", .choice = "1 h=3600|3 h=10800|6 h=21600|12 h=43200|24 h=86400", .lo = 3600, .hi = ANY, .when = mapped},
};
static const Field SERIAL[] = {
    {.path = {1}, .kind = Bool, .name = "Port série"},
    {.path = {7}, .kind = Pick, .name = "Contenu", .choice = "Par défaut=0|Simple=1|Protocole=2|Textes=3|NMEA=4|CalTopo=5|WS85=6|VE.Direct=7@20607|Réglage=8@20704|Journal=9@20718|Textes seuls=10@20718"},
    {.path = {5}, .kind = Pick, .name = "Vitesse", .choice = "Par défaut=0|1200=4|2400=5|4800=6|9600=7|19200=8|38400=9|57600=10|115200=11|230400=12|460800=13|576000=14|921600=15|110=1|300=2|600=3"},
    {.path = {3}, .kind = Num, .name = "Broche de réception", .choice = PIN, .hi = 255},
    {.path = {4}, .kind = Num, .name = "Broche d'émission", .choice = PIN, .hi = 255},
    {.path = {6}, .kind = Num, .name = "Délai d'attente", .choice = "Par défaut=0", .hi = 60000, .unit = " ms"},
    {.path = {2}, .kind = Bool, .name = "Écho"},
    {.path = {8}, .kind = Bool, .name = "Prend la place de la console"},
};
static const Field ALERT[] = {
    {.path = {1}, .kind = Bool, .name = "Alerte externe"},
    {.path = {5}, .kind = Bool, .name = "Message reçu : lampe"},
    {.path = {10}, .kind = Bool, .name = "Message reçu : vibreur"},
    {.path = {11}, .kind = Bool, .name = "Message reçu : buzzer"},
    {.path = {6}, .kind = Bool, .name = "Appel par cloche : lampe"},
    {.path = {12}, .kind = Bool, .name = "Appel par cloche : vibreur"},
    {.path = {13}, .kind = Bool, .name = "Appel par cloche : buzzer"},
    {.path = {14}, .kind = Time, .name = "Répéter l'alerte pendant", .choice = "Non=0|15 s=15|30 s=30|1 min=60|5 min=300|15 min=900", .hi = 65535},
    {.path = {2}, .kind = Num, .name = "Durée d'un signal", .choice = "Par défaut=0|0,5 s=500|1 s=1000|2 s=2000", .hi = 60000, .unit = " ms"},
    {.path = {1}, .kind = Text, .name = "Sonnerie, au format RTTTL", .hi = 230, .other = Ringtone},
    {.path = {4}, .kind = Bool, .name = "Sortie active à l'état haut"},
    {.path = {7}, .kind = Bool, .name = "Buzzer modulé (PWM)"},
    {.path = {15}, .kind = Bool, .name = "Sonnerie par le haut-parleur"},
    {.path = {3}, .kind = Num, .name = "Broche de la lampe", .choice = PIN, .hi = 255},
    {.path = {8}, .kind = Num, .name = "Broche du vibreur", .choice = PIN, .hi = 255},
    {.path = {9}, .kind = Num, .name = "Broche du buzzer", .choice = PIN, .hi = 255},
};
static const Field STORE[] = {
    {.path = {1}, .kind = Bool, .name = "Messages gardés et renvoyés", .note = "Pour retrouver ceux reçus pendant une absence."},
    {.path = {6}, .kind = Bool, .name = "Cet appareil les garde pour les autres"},
    {.path = {2}, .kind = Bool, .name = "Annoncer ce service"},
    {.path = {3}, .kind = Num, .name = "Messages gardés", .choice = "Par défaut=0", .hi = 100000},
    {.path = {4}, .kind = Num, .name = "Messages renvoyés au plus", .choice = "Par défaut=0", .hi = 1000},
    {.path = {5}, .kind = Num, .name = "Ancienneté au plus", .choice = "Par défaut=0|1 h=60|4 h=240|24 h=1440", .hi = 100000, .unit = " min"},
};
static const Field RANGE[] = {
    {.path = {1}, .kind = Bool, .name = "Test de portée"},
    {.path = {2}, .kind = Time, .name = "Émettre un message d'essai toutes les", .choice = "Non=0|15 s=15|30 s=30|1 min=60|5 min=300|15 min=900|1 h=3600", .hi = 86400},
    {.path = {3}, .kind = Bool, .name = "Garder les résultats dans l'appareil"},
    {.path = {4}, .kind = Bool, .name = "Effacer les résultats au démarrage", .since = 20708},
};
static const Field TELEMETRY[] = {
    {.path = {14}, .kind = Bool, .name = "Envoyer l'état de l'appareil", .note = "Batterie, trafic et durée de marche.", .since = 20710},
    {.path = {1}, .kind = Time, .name = "Envoi de l'état de l'appareil", .choice = NEVER, .hi = ANY},
    {.path = {3}, .kind = Bool, .name = "Capteurs de température et d'humidité"},
    {.path = {2}, .kind = Time, .name = "Envoi de ces mesures", .choice = NEVER, .hi = ANY},
    {.path = {4}, .kind = Bool, .name = "Les afficher sur l'appareil"},
    {.path = {5}, .kind = Bool, .name = "Température en Fahrenheit"},
    {.path = {6}, .kind = Bool, .name = "Qualité de l'air"},
    {.path = {7}, .kind = Time, .name = "Envoi de la qualité de l'air", .choice = NEVER, .hi = ANY},
    {.path = {15}, .kind = Bool, .name = "L'afficher sur l'appareil", .since = 20718},
    {.path = {8}, .kind = Bool, .name = "Mesures électriques"},
    {.path = {9}, .kind = Time, .name = "Envoi des mesures électriques", .choice = NEVER, .hi = ANY},
    {.path = {10}, .kind = Bool, .name = "Mesures électriques sur l'appareil"},
    {.path = {11}, .kind = Bool, .name = "Mesures de santé", .since = 20505},
    {.path = {12}, .kind = Time, .name = "Envoi des mesures de santé", .choice = NEVER, .hi = ANY, .since = 20505},
    {.path = {13}, .kind = Bool, .name = "Mesures de santé sur l'appareil", .since = 20506},
};
static const Field CANNED[] = {
    {.path = {1}, .kind = Text, .name = "Messages prédéfinis", .note = "Séparés par une barre droite : Bonjour|Bien reçu|73", .hi = 200, .other = Canned},
    {.path = {9}, .kind = Bool, .name = "Module en marche"},
    {.path = {11}, .kind = Bool, .name = "Joindre un appel par cloche"},
    {.path = {1}, .kind = Bool, .name = "Molette"},
    {.path = {8}, .kind = Bool, .name = "Touches haut, bas et valider"},
    {.path = {2}, .kind = Num, .name = "Broche A", .choice = PIN, .hi = 255},
    {.path = {3}, .kind = Num, .name = "Broche B", .choice = PIN, .hi = 255},
    {.path = {4}, .kind = Num, .name = "Broche de l'appui", .choice = PIN, .hi = 255},
    {.path = {5}, .kind = Pick, .name = "Molette vers la droite", .choice = "Rien=0|Haut=17|Bas=18|Gauche=19|Droite=20|Valider=10|Retour=27|Annuler=24"},
    {.path = {6}, .kind = Pick, .name = "Molette vers la gauche", .choice = "Rien=0|Haut=17|Bas=18|Gauche=19|Droite=20|Valider=10|Retour=27|Annuler=24"},
    {.path = {7}, .kind = Pick, .name = "Appui sur la molette", .choice = "Rien=0|Haut=17|Bas=18|Gauche=19|Droite=20|Valider=10|Retour=27|Annuler=24"},
};
static const Field AUDIO[] = {
    {.path = {1}, .kind = Bool, .name = "Voix numérique (Codec2)"},
    {.path = {3}, .kind = Pick, .name = "Débit", .choice = "Par défaut=0|3200=1|2400=2|1600=3|1400=4|1300=5|1200=6|700=7|700 B=8"},
    {.path = {2}, .kind = Num, .name = "Broche de la touche d'émission", .choice = PIN, .hi = 255},
    {.path = {4}, .kind = Num, .name = "Broche I2S WS", .choice = PIN, .hi = 255},
    {.path = {5}, .kind = Num, .name = "Broche I2S, entrée", .choice = PIN, .hi = 255},
    {.path = {6}, .kind = Num, .name = "Broche I2S, sortie", .choice = PIN, .hi = 255},
    {.path = {7}, .kind = Num, .name = "Broche I2S, horloge", .choice = PIN, .hi = 255},
};
static const Field REMOTE[] = {
    {.path = {1}, .kind = Bool, .name = "Broches commandées à distance"},
    {.path = {2}, .kind = Bool, .name = "Toutes les broches accessibles", .note = "Sinon, seulement celles qui sont déclarées."},
};
static const Field NEIGHBOR[] = {
    {.path = {1}, .kind = Bool, .name = "Annoncer les stations voisines", .note = "Pour tracer la carte des liaisons du réseau."},
    {.path = {2}, .kind = Time, .name = "Envoi toutes les", .choice = "Par défaut=0|4 h=14400|6 h=21600|12 h=43200|24 h=86400", .lo = 14400, .hi = ANY},
    {.path = {3}, .kind = Bool, .name = "Aussi par radio", .note = "Sinon par Internet seulement. Sans effet sur le canal public.", .since = 20513},
};
static const Field AMBIENT[] = {
    {.path = {1}, .kind = Bool, .name = "Lumière"},
    {.path = {2}, .kind = Num, .name = "Courant", .choice = "Par défaut=0|10=10|20=20|31=31", .hi = 31},
    {.path = {3}, .kind = Num, .name = "Rouge", .choice = "0=0|64=64|128=128|255=255", .hi = 255},
    {.path = {4}, .kind = Num, .name = "Vert", .choice = "0=0|64=64|128=128|255=255", .hi = 255},
    {.path = {5}, .kind = Num, .name = "Bleu", .choice = "0=0|64=64|128=128|255=255", .hi = 255},
};
static const Field DETECT[] = {
    {.path = {1}, .kind = Bool, .name = "Capteur de détection", .note = "Un message part quand une broche change d'état."},
    {.path = {5}, .kind = Text, .name = "Nom du capteur", .hi = 19},
    {.path = {6}, .kind = Num, .name = "Broche surveillée", .choice = "Aucune=0", .hi = 255},
    {.path = {7}, .kind = Pick, .name = "Déclenchement", .choice = "État bas=0|État haut=1|Descente=2|Montée=3|Changement, actif bas=4|Changement, actif haut=5", .since = 20520},
    {.path = {8}, .kind = Bool, .name = "Résistance de rappel"},
    {.path = {2}, .kind = Time, .name = "Entre deux alertes, au moins", .choice = BRIEF, .hi = ANY},
    {.path = {3}, .kind = Time, .name = "Rappel de l'état", .choice = "Non=0|15 min=900|1 h=3600|6 h=21600|24 h=86400", .hi = ANY},
    {.path = {4}, .kind = Bool, .name = "Joindre un appel par cloche"},
};
static const Field PAX[] = {
    {.path = {1}, .kind = Bool, .name = "Compteur de passages", .note = "Compte les téléphones proches, sans les identifier."},
    {.path = {2}, .kind = Time, .name = "Envoi du compte", .choice = SEND, .hi = ANY},
    {.path = {3}, .kind = Num, .name = "Seuil Wi-Fi", .choice = "Par défaut=0|-70 dBm=-70|-80 dBm=-80|-90 dBm=-90", .lo = -120, .unit = " dBm"},
    {.path = {4}, .kind = Num, .name = "Seuil Bluetooth", .choice = "Par défaut=0|-70 dBm=-70|-80 dBm=-80|-90 dBm=-90", .lo = -120, .unit = " dBm"},
};
static const Field STATUS[] = {
    {.path = {1}, .kind = Text, .name = "Message d'état", .note = "Transmis régulièrement avec le nom de l'appareil.", .hi = 79},
};
static const Field TRAFFIC[] = {
    {.path = {1}, .kind = Bool, .name = "Gestion du trafic", .note = "Limite ce que l'appareil relaie pour les autres."},
    {.path = {2}, .kind = Bool, .name = "Ignorer les positions répétées"},
    {.path = {3}, .kind = Num, .name = "Précision de cette comparaison", .hi = 32, .unit = " bits"},
    {.path = {4}, .kind = Time, .name = "Entre deux positions d'une station", .choice = BRIEF, .hi = ANY},
    {.path = {5}, .kind = Bool, .name = "Répondre à la place des stations connues"},
    {.path = {6}, .kind = Num, .name = "À partir de ce nombre de relais", .hi = 7},
    {.path = {7}, .kind = Bool, .name = "Freiner les stations bavardes"},
    {.path = {8}, .kind = Time, .name = "Durée d'observation", .choice = BRIEF, .hi = ANY},
    {.path = {9}, .kind = Num, .name = "Messages permis pendant cette durée", .hi = 10000},
    {.path = {10}, .kind = Bool, .name = "Écarter les messages illisibles"},
    {.path = {11}, .kind = Num, .name = "Après ce nombre de messages", .hi = 10000},
    {.path = {12}, .kind = Bool, .name = "Ne plus relayer les mesures au-delà"},
    {.path = {13}, .kind = Bool, .name = "Ne plus relayer les positions au-delà"},
    {.path = {14}, .kind = Bool, .name = "Garder les relais entre routeurs"},
};
static const Field TAK[] = {
    {.path = {1}, .kind = Pick, .name = "Équipe", .choice = "Par défaut=0|Blanc=1|Jaune=2|Orange=3|Magenta=4|Rouge=5|Bordeaux=6|Violet=7|Bleu foncé=8|Bleu=9|Cyan=10|Sarcelle=11|Vert=12|Vert foncé=13|Marron=14"},
    {.path = {2}, .kind = Pick, .name = "Fonction", .choice = "Par défaut=0|Membre=1|Chef=2|QG=3|Tireur=4|Soignant=5|Observateur=6|Opérateur radio=7|Chien=8"},
};
static const Field CHANNEL[] = {
    {.path = {3}, .kind = Bool, .name = "Canal en marche", .when = notFirst},
    {.path = {2, 3}, .kind = Text, .name = "Nom du canal", .note = "Le même chez tous ceux qui l'utilisent.", .hi = 11, .risk = "Nom ou clé du canal : les stations qui gardent les anciens ne vous comprendront plus sur ce canal."},
    {.path = {2, 2}, .kind = Psk, .name = "Clé de chiffrement", .risk = "Nom ou clé du canal : les stations qui gardent les anciens ne vous comprendront plus sur ce canal."},
    {.path = {2, 5}, .kind = Bool, .name = "Envoyer vers Internet (MQTT)"},
    {.path = {2, 6}, .kind = Bool, .name = "Recevoir d'Internet (MQTT)"},
    {.path = {2, 7, 1}, .kind = Pick, .name = "Position transmise sur ce canal", .choice = "Aucune=0|23 km=10|12 km=11|5,8 km=12|2,9 km=13|1,5 km=14|700 m=15|350 m=16|180 m=17|90 m=18|45 m=19|Exacte=32:La position réglée dans l'appareil, sans l'arrondir."},
    {.path = {2, 7, 2}, .kind = Bool, .name = "Canal en sourdine", .note = "Pas de signal pour ses messages."},
};

// ---------------------------------------------------------------- pages
#define F_(x) x, (int)(sizeof(x) / sizeof(x[0]))
static const Section SECTIONS[] = {
    {"Utilisateur", "\uE19F", Owner, 0, F_(OWNER)},
    {"Appareil", "\uE0AD", Config, 1, F_(DEVICE)},
    {"Position", "\uE115", Config, 2, F_(POSITION)},
    {"Alimentation", "\uE058", Config, 3, F_(POWER)},
    {"Écran de l'appareil", "\uE121", Config, 5, F_(DISPLAY)},
    {"LoRa", "\uE409", Config, 6, F_(LORA)},
    {"Canaux", "\uE0F2", Channel, 0, F_(CHANNEL)},
    {"Réseau", "\uE129", Config, 4, F_(NETWORK), 0x4000},
    {"Bluetooth", "\uE060", Config, 7, F_(BLUE), 0x2000},
    {"Sécurité", "\uE15C", Config, 8, F_(SECURITY)},
    {"Internet (MQTT)", "\uE0EB", Module, 1, F_(MQTT), 1},
    {"Télémétrie", "\uE038", Module, 6, F_(TELEMETRY), 0x20},
    {"Voisins", "\uE547", Module, 10, F_(NEIGHBOR), 0x200},
    {"Messages prédéfinis", "\uE57A", Module, 7, F_(CANNED), 0x40},
    {"Alerte externe", "\uE224", Module, 3, F_(ALERT), 4},
    {"Messages gardés", "\uE045", Module, 4, F_(STORE), 8},
    {"Test de portée", "\uE14F", Module, 5, F_(RANGE), 0x10},
    {"Capteur de détection", "\uE53B", Module, 12, F_(DETECT), 0x800},
    {"Port série", "\uE4E8", Module, 2, F_(SERIAL), 2},
    {"Broches à distance", "\uE383", Module, 9, F_(REMOTE), 0x100},
    {"Lumière d'ambiance", "\uE1C2", Module, 11, F_(AMBIENT), 0x400},
    {"Voix", "\uE11C", Module, 8, F_(AUDIO), 0x80},
    {"Compteur de passages", "\uE3BD", Module, 13, F_(PAX), 0x1000},
    {"Message d'état", "\uE303", Module, 14, F_(STATUS)},
    {"Gestion du trafic", "\uE50A", Module, 15, F_(TRAFFIC)},
    {"Équipe TAK", "\uE0B0", Module, 16, F_(TAK)},
};
static const int CHANNELS = 6; // rang de la page Canaux
static const struct { const char *title; int from, to; } GROUPS[] = {{"Appareil", 0, 5}, {"Radio et liaisons", 5, 10}, {"Modules", 10, 26}};

struct Action {
    const char *name, *icon;
    int order, value;
    bool restarts;
    const char *text, *button, *after;
    int since;
    bool grave;
    int then;                     // ensuite : 0 rien n'a change, 1 relire, 2 l'appareil n'est plus joignable
};
static const Action ACTIONS[] = {
    {"Redémarrer", "\uE14D", 97, 2, true, "L'appareil redémarre. MeshLink se relie ensuite tout seul, en moins d'une minute.", "Redémarrer l'appareil", "L'appareil a redémarré.", 0, false, 0},
    {"Éteindre", "\uE144", 98, 2, false, "L'appareil s'arrête. Pour le rallumer, il faudra débrancher puis rebrancher son alimentation.", "Éteindre l'appareil", "L'appareil s'éteint. Pour le rallumer, débranchez puis rebranchez son alimentation.", 0, true, 2},
    {"Oublier les stations entendues", "\uE28F", 100, 1, true, "La liste des stations est vidée, puis se remplit au fil des réceptions. Vos canaux et vos réglages restent.", "Vider la liste des stations", "La liste est vidée. Les stations reviendront au fil des réceptions.", 0, false, 1},
    {"Sauvegarder les réglages", "\uE4EA", 24, 0, false, "Une copie de tous les réglages est gardée dans l'appareil. Elle remplace la copie précédente.", "Sauvegarder", "La copie des réglages est gardée dans l'appareil.", 20600, false, 0},
    {"Restaurer la sauvegarde", "\uE2CD", 25, 0, true, "Tous les réglages reviennent à ceux de la dernière sauvegarde faite dans l'appareil.", "Restaurer", "Les réglages de la sauvegarde sont revenus.", 20600, true, 1},
    {"Réglages d'usine", "\uE29F", 99, 1, false, "Tout est effacé : nom, canaux, compte Internet. La liaison Ethernet est coupée elle aussi : il faudra brancher l'appareil en USB sur un PC et le régler de nouveau avec MeshLink.", "Tout effacer", "L'appareil efface ses réglages et redémarre. Branchez-le en USB sur un PC, puis réglez-le de nouveau avec MeshLink.", 0, true, 2},
};
