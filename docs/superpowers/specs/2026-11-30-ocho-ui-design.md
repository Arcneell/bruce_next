# Ocho UI — firmware Bruce allégé et redessiné pour Cardputer ADV

Date : 2026-11-30 · Branche : `ocho-ui`
Maquettes de référence (fragments HTML, à ouvrir dans un navigateur) : `docs/superpowers/specs/2026-11-30-ocho-ui-mockups/`

## 1. Intention

L'utilisateur possède un **M5Stack Cardputer ADV** et **deux caps qu'il échange selon l'usage** :

- **Cap LoRa officiel M5Stack** : LoRa SX1262 et GPS ;
- **Cap « RF » de l'utilisateur** : un **CC1101** (CS = GPIO13, GDO0 = GPIO5) et un **NRF24** (CS = GPIO6, CE = GPIO4), sur le même cap.

Il veut une version de ce firmware Bruce qui :

1. ne contienne **que ce qu'il peut utiliser** avec ce matériel ;
2. remplace l'interface actuelle, qu'il trouve « infecte » (navigation **lente, moche et complexe**, outils enfouis sous plusieurs niveaux de menus identiques), par une interface **moderne, fluide et colorée**, **entièrement en français** ;
3. ait une âme : un **compagnon façon tamagotchi**, dans l'esprit du dauphin du Flipper Zero ou de Porkchop, mais **original, stylé, avec une ambiance hacking, et pas mignon**.

Le projet réussit si **chaque famille d'outils est atteignable en une ou deux touches** et si l'interface est fluide, sans scintillement ni redessin brutal.

## 2. Objectifs / non-objectifs / anti-objectifs

**Objectifs**
- **Fork indépendant** : on n'intégrera plus les mises à jour de Bruce. On peut réécrire, déplacer ou supprimer librement le code existant.
- Cible unique : l'environnement PlatformIO `m5stack-cardputer`, réglé pour l'ADV (écran ST7789 de 240×135, clavier, pas de PSRAM). Les autres cartes sont retirées.
- **Détection du cap branché** au démarrage (et, si possible, sur demande) : l'interface s'adapte (§6.1).
- Écran d'accueil occupé par **Ocho** (§4), qui sert à la fois de compagnon et d'indicateur d'état des radios.
- Menu des outils **« tentacules d'Ocho »** (§5.1) et sous-menus en **tuiles d'actions** (§5.2).
- **Tout moderniser** : les composants d'interface communs **et** chaque écran d'action des outils conservés.
- **Tout traduire en français** : menus, écrans d'action, messages, erreurs, dialogues, réglages, répliques d'Ocho.
- Un raccourci clavier par outil, utilisable depuis l'accueil et depuis le menu des outils.
- Ocho évolue selon l'usage réel du Cardputer (XP, humeur, états animés).

**Non-objectifs**
- Le support des autres cartes.
- La compatibilité avec l'interface, les thèmes et les mises à jour de Bruce.
- Ajouter de nouvelles fonctions radio. On garde les fonctions existantes, on les réorganise et on les restyle.
- Utiliser plusieurs caps en même temps (un seul est physiquement branché à la fois).

**Anti-objectifs** (ce qui ferait échouer le projet même s'il fonctionne techniquement)
- **Un pet mignon** : pas de joues roses, pas de grands yeux ronds, pas d'emojis dans ses répliques.
- **Un pet qui meurt** ou qui punit l'utilisateur. Au pire, il boude.
- **Des couleurs ternes ou un look terminal monochrome vert.** L'utilisateur a explicitement rejeté la palette néon terminal et veut la palette colorée de la v2 (§3).
- Une navigation encore lente, avec des redessins complets de l'écran à chaque touche.
- La perte d'une fonction radio que l'utilisateur peut utiliser avec son matériel.
- Des textes à moitié en anglais, ou des accents français qui s'affichent mal.

## 3. Direction visuelle

Elle a été validée par l'utilisateur sur maquettes (`pet-v2.html` pour les couleurs, `ocho-v1.html` pour Ocho).

- **Fonds** : dégradés radiaux sombres. On peut garder une teinte par contexte, par exemple violet nuit `#2a1f4a → #0c0a1a` ou bleu nuit `#123a4a → #0a1220`.
- **Couleur par famille d'outil**, réutilisée partout (icône, tuiles, étiquette dans la barre de statut, prise du tentacule) :

| Outil | Lettre | Couleur | Cap requis |
|---|---|---|---|
| Sub-GHz (CC1101) | S | `#58e08f` vert | Cap RF |
| NRF24 | N | `#7aa8ff` bleu | Cap RF |
| LoRa | L | `#cfa3ff` violet | Cap LoRa |
| GPS | G | `#7dffcf` menthe | Cap LoRa |
| WiFi | W | `#ffb86b` orange | — |
| BLE | B | `#5ef2ff` cyan | — |
| IR | I | `#ff5ca8` rose | — |
| BadUSB / HID | U | `#ff6b6b` rouge | — |
| Réglages | — | `#8a93a6` gris | — |

- **Accents de l'interface** : rose `#ff5ca8`, jaune `#ffd34d`, cyan `#5ef2ff`, violet `#b26bff`. Jauges en dégradé, bulles de dialogue arrondies avec un dégradé plein.
- **Barre de statut** (haut) : le cap détecté, les étiquettes colorées des radios (par exemple `433.92`, `LoRa`), puis l'heure et la batterie.
- **Barre d'aide** (bas) : touches dessinées comme des capsules colorées, par exemple `OK Outils`, `S L N Raccourcis`, `Fn Stats`.
- L'ambiance hacking passe par **Ocho et son ton** (§4), pas par la palette.

## 4. Ocho — le compagnon

### 4.1 Identité (validée : variante « Ombre » de `ocho-v1.html`)
- Une pieuvre **presque noire** (corps `#120e20` à `#0a0814`), **lisérée de violet** `#b26bff` sur les bords haut et droit, avec un contour sombre ailleurs.
- **Deux yeux plissés jaune vif** (`#ffd34d`), en diagonale vers le centre pour un air menaçant, avec un pixel blanc de reflet. Il cligne de temps en temps.
- **Six tentacules-câbles**, chacun terminé par une **prise colorée** associée à une radio. Ordre de gauche à droite : Sub-GHz, NRF24, LoRa, WiFi, BLE, IR (couleurs du §3). Chaque prise a trois rendus :
  - **absent** (cap non branché) : prise éteinte et grisée, câble terne ;
  - **disponible** : prise allumée à sa couleur, sans impulsion ;
  - **en cours** : une **impulsion de données** remonte le câble vers la prise.
- Sprite de **32×32**, affiché en **3×** sur l'accueil (96×96 px sur l'écran de 135 px de haut). Les maquettes sont à l'échelle 2× de l'écran : 176 px de maquette valent ≈ 88 px réels. Le mockup génère les tentacules de façon procédurale (sinus) ; cette approche est recommandée sur l'appareil.
- **Nom** : Ocho. **Ton** : froid, laconique, un peu menaçant, en français (« Je vous vois. Tous les 12. »).

### 4.2 Écran d'accueil
La mise en page suit `pet-v2.html` / `ocho-v1.html` : Ocho à gauche ; à droite, la bulle de réplique, puis `OCHO · niv. N · <état>` et deux jauges (humeur, XP) ; barre de statut en haut, barre d'aide en bas.

Touches : `OK` ouvre le menu des outils ; les **lettres** du §3 lancent l'outil directement ; `Fn` ouvre l'**écran de stats** (niveau, XP, humeur, nombre de captures par radio).

Ocho commente le changement de cap détecté au démarrage, par exemple « Cap LoRa en place. Je capte loin. ».

### 4.3 Progression (style Flipper Zero, validée)
- **XP** gagnée par les vraies actions. Une capture vaut plus qu'un scan. Exemples : capture Sub-GHz, message LoRa reçu, scan NRF24, handshake WiFi, signal IR envoyé, point GPS enregistré. Le barème exact revient au builder.
- **Niveaux** qui montent avec l'XP.
- **Humeur** : baisse lentement après plusieurs jours sans utilisation, remonte dès qu'on utilise le Cardputer. **Plancher : boudeur.** Il ne meurt jamais.
- **Bonus de variété** : utiliser des radios différentes fait monter l'humeur davantage, y compris en alternant les deux caps.
- L'état persiste entre les redémarrages (XP, niveau, humeur, horodatage de la dernière activité, compteurs par radio).

### 4.4 États et animations (validés)

| État | Déclencheur | Animation |
|---|---|---|
| Repos | par défaut | flottement, ondulation lente des tentacules, clignement |
| En chasse | une action radio est en cours (visible sur le mini-Ocho des écrans d'action) | yeux plus plissés, câble de la radio allumé et impulsions de données |
| Satisfait | juste après une capture | flash bref, yeux qui brillent, réplique dans la bulle |
| Ennuyé puis boudeur | plusieurs jours sans utilisation | se recroqueville, liseré qui pâlit, répliques sèches |
| Endormi | la nuit (si l'heure est connue) ou batterie faible | yeux fermés, respiration lente |
| En charge | USB branché | énergie qui remonte dans un tentacule |
| Montée de niveau | passage de niveau | animation spéciale, un peu glitch |

## 5. Navigation

### 5.1 Menu des outils : « tentacules d'Ocho » (validé, `tools-menu.html` option C)
- Ocho en bas, au centre. Les outils sont disposés **en arc** au-dessus de lui, sous forme d'icônes rondes aux couleurs du §3. Environ 7 sont visibles, celui du centre est sélectionné.
- Les tentacules partent d'Ocho vers chaque icône. **Le tentacule de l'outil choisi s'allume** à sa couleur et l'icône est mise en avant (plus grande, avec un halo).
- `←` `→` font **tourner l'arc** avec une animation fluide. Le nom et la description courte de l'outil s'affichent au centre.
- `OK` ouvre l'outil, `Esc` revient à l'accueil, une lettre ouvre l'outil directement.
- Entrées : Sub-GHz, NRF24, LoRa, GPS, WiFi, BLE, IR, BadUSB, Réglages.
- Un outil dont le cap est absent reste dans l'arc mais **grisé**. Si on l'ouvre, un message clair s'affiche, par exemple « Branche le Cap RF pour utiliser Sub-GHz ».

### 5.2 Sous-menus : tuiles d'actions (validé, `submenu.html` option B)
- Une grille de tuiles (3 colonnes) à la couleur de l'outil. La tuile choisie est pleine, avec un halo et un léger zoom ; les autres sont translucides.
- En-tête : icône et nom de l'outil, puis le contexte (par exemple `› 433,92 MHz`), l'heure et la batterie.
- Flèches dans les 4 directions, `OK` lance l'action, `Esc` revient.
- S'il y a plus de 6 actions, la grille défile par rangée avec une animation.
- **Réorganisation** : les arbres de menus existants (par exemple les quelque 25 entrées WiFi) sont regroupés en **2 niveaux maximum**, des tuiles de catégories puis des tuiles d'actions. Les actions les plus courantes passent en premier.

### 5.3 Listes longues et dynamiques
Les réseaux WiFi, appareils BLE, fichiers `.sub`/`.ir`, etc. ne tiennent pas en tuiles. On utilise une **liste moderne** dans le même style (lignes aérées, pastille de sélection à la couleur de l'outil qui glisse, défilement animé). Le style « liste à pastille » de `submenu.html` (option A) sert de référence visuelle pour ce cas.

### 5.4 Écrans d'action
Chaque écran d'action des outils conservés est redessiné. L'esprit de référence est `submenu.html`, carte « capture en cours » : la donnée clé en gros (fréquence, canal…), les infos secondaires en petit, un graphique en direct quand ça a du sens, un mini-Ocho en mode chasse dans un coin avec le tentacule de la radio allumé, et une barre d'aide en bas.

### 5.5 Composants communs à moderniser
Tout ce qui passe aujourd'hui par `src/core/display.*` et les helpers associés (environ 280 appels de `loopOptions`, plus `displayMessage`, `displayError/Warning/Info/Success`, les bandeaux, les saisies au clavier (`mykeyboard`), `scrollableTextArea`, les barres de progression, etc.) prend le nouveau style : boîtes de dialogue arrondies, couleurs sémantiques (succès vert, erreur rose/rouge, avertissement jaune, info cyan), animations d'entrée courtes. Comme c'est un fork, on peut réécrire ces helpers et leurs appels directement.

## 6. Périmètre fonctionnel

### 6.1 Matériel et détection des caps
- **Cap LoRa officiel** : SX1262 (CS = GPIO5, RST = GPIO3, DIO = GPIO4, d'après la configuration actuelle) et GPS (RX = GPIO15, TX = GPIO13, 115200 bauds).
- **Cap RF de l'utilisateur** : CC1101 (CS = GPIO13, GDO0 = GPIO5) et NRF24 (CS = GPIO6, CE = GPIO4). Les deux puces sont sur le même cap et peuvent fonctionner tour à tour. Bus SPI supposé identique à celui des caps (SCK = 40, MISO = 39, MOSI = 14) : **à vérifier** lors du premier test matériel.
- Les deux caps réutilisent les mêmes GPIO dans des rôles différents (13 = CS du CC1101 ou TX du GPS ; 5 = GDO0 du CC1101 ou CS du LoRa ; 4 = CE du NRF24 ou DIO du LoRa). Le firmware **ne configure les broches qu'après avoir détecté le cap branché**, et seulement pour celui-ci.
- **Détection** : on sonde les puces au démarrage, par exemple le registre de version du CC1101, un registre du NRF24, l'état du SX1262 et la présence de trames NMEA. Résultat possible : Cap RF, Cap LoRa ou aucun cap. Une action « Redétecter le cap » existe dans Réglages. La méthode exacte revient au builder, à condition qu'un mauvais sondage ne puisse pas endommager une puce.
- La configuration actuelle de `boards/m5stack-cardputer/` (M5 Cap CC1101 avec ST25R3916, NFC, etc.) est remplacée par celle-ci.

### 6.2 Fonctions gardées / retirées (tri validé)
**On garde** : Sub-GHz (CC1101, y compris le brouilleur), NRF24, LoRa, GPS, WiFi (y compris le module pwnagotchi existant, en tant qu'outil WiFi), BLE, IR, BadUSB / HID (sorti de « Others » pour devenir un outil de premier niveau), Réglages.

**On enlève** :
- Ethernet, radio FM, l'interpréteur de scripts JS (`bjs_interpreter`, menu Scripts), l'appli Horloge (l'heure reste dans la barre de statut) et le menu Fichiers ;
- **tout le NFC/RFID** : l'utilisateur n'a pas de lecteur NFC (pas de ST25R3916, pas de PN532 ni de RC522) ;
- les pilotes de matériel absent, toutes les autres cartes, le reste de « Others » (QR codes, Megalodon, micro, iButton), Connect (ESP-NOW) et Wire Tools *(voir §9)*.

**On conserve en interne** : le **sélecteur de fichiers**, nécessaire pour charger ou sauver les `.sub`, `.ir`, etc. depuis la carte SD. Il prend le style « liste longue » du §5.3. **WebUI** et **Stockage de masse USB** sont conservés dans Réglages pour transférer des fichiers sans retirer la carte SD.

## 7. Contraintes

- **Matériel** : ESP32-S3 **sans PSRAM**, flash de 8 Mo (`custom_8Mb.csv`), écran de 240×135 piloté par TFT_eSPI en SPI. La mémoire interne doit rester compatible avec WiFi et BLE actifs. Un sprite plein écran en 16 bits fait environ 64 Ko : à évaluer, sinon passer par des sprites partiels ou des zones sales.
- **Fluidité** : pas de scintillement. On redessine par zones et on double-bufferise les zones animées. Animations courtes (≈150–200 ms pour les transitions). Les animations d'Ocho ne doivent pas ralentir les tâches radio ; on peut les mettre en pause ou réduire leur rythme pendant une opération critique.
- **Français et accents** : les polices GLCD intégrées de TFT_eSPI ne gèrent pas les caractères accentués. Il faut une ou plusieurs **polices qui couvrent le Latin-1** (é, è, à, ç, ù, œ, «, »…) aux tailles utilisées : police lissée `.vlw` en flash ou police bitmap maison, au choix du builder. Les textes doivent tenir à 240 px de large, car le français est plus long que l'anglais : prévoir l'abréviation ou le défilement.
- **Clavier** : uniquement la navigation clavier du Cardputer (flèches, OK, Esc, Fn, lettres). Pas de tactile.
- **Les outils restent bloquants** : on ne transforme pas les modules radio en tâches de fond.

## 8. Ce qui est laissé au builder

- L'architecture du code de la nouvelle interface (module UI dédié, réécriture de `display.cpp`, `main_menu.cpp`, `theme.*`, etc.).
- La technique de rendu (sprites, zones sales, procédural ou images précalculées pour Ocho).
- L'organisation des textes français : table de chaînes centralisée ou traduction directe dans le code.
- Le barème d'XP, la courbe de niveaux, la vitesse de baisse de l'humeur et les répliques d'Ocho (en respectant le ton du §4.1).
- L'emplacement de la persistance d'Ocho (LittleFS ou config existante).
- Les icônes de chaque outil et de chaque action (pixel art cohérent avec le style).
- Le regroupement précis des actions en catégories pour chaque outil (§5.2).
- La méthode de détection des caps (§6.1).
- Le découpage en étapes livrables. Ordre suggéré : tri et nettoyage du fork → détection des caps et broches → fondations UI, polices et composants communs → accueil et Ocho → menu tentacules et tuiles → écrans d'action et traduction, outil par outil → progression d'Ocho.

## 9. Choix faits par le rédacteur (à vérifier par l'utilisateur)

- Retrait du NFC/RFID : l'utilisateur a précisé que son second cap porte le CC1101 et le NRF24 ; ce n'est pas le Cap CC1101 de M5Stack avec puce NFC.
- Retrait du reste de « Others » (QR codes, Megalodon, micro, iButton), de Connect (ESP-NOW) et de Wire Tools : l'utilisateur a validé une liste « à garder » qui ne les contenait pas.
- Le module pwnagotchi existant reste un outil sous WiFi. Ocho ne le remplace pas.
- Lettres de raccourci : U pour BadUSB, les autres sont les initiales.
- L'écran de capture de `submenu.html` sert de référence pour les écrans d'action ; l'utilisateur ne l'a pas commenté.
- **Sens des prises d'Ocho sur l'accueil** : absent / disponible / en cours (§4.1). L'état « En chasse » s'affiche sur le mini-Ocho des écrans d'action, puisque les outils sont bloquants.
- **Profondeur des menus** : 2 niveaux maximum dans chaque outil, en réorganisant les arbres existants (§5.2).
- **Source de temps d'Ocho** : on prend l'heure NTP si un WiFi enregistré est disponible, sinon l'heure GPS (Cap LoRa), sinon l'heure réglée à la main. « Endormi la nuit » ne s'active que si l'heure est connue. La baisse d'humeur se base sur la dernière date connue, et à défaut sur le temps allumé cumulé.
- **WebUI et Stockage de masse USB** sont gardés dans Réglages.
- Le bus SPI du Cap RF est supposé être SCK = 40, MISO = 39, MOSI = 14.
