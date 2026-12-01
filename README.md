# 🐙 bruce_next — Ocho pour Cardputer ADV

Firmware offensif pour le **M5Stack Cardputer ADV**, avec une interface entièrement repensée autour d'**Ocho**, une pieuvre « Ombre » façon tamagotchi qui vit sur l'écran d'accueil et grandit à mesure que vous utilisez l'appareil.

Ce projet est un fork autonome de [Bruce](https://github.com/BruceDevices/firmware), réduit à une seule carte et à deux caps, avec une interface moderne, fluide et en français.

## ✨ Ce qui change par rapport à Bruce

- **Une seule cible** : Cardputer ADV (ESP32-S3, 8 Mo de flash, sans PSRAM). Les autres cartes sont retirées.
- **Interface Ocho** :
  - accueil animé avec bulle et jauges, à environ 30 images par seconde ;
  - menu « tentacules » qui tourne ;
  - sous-menus en tuiles, listes à pastille glissante, dialogues et saisie redessinés ;
  - polices lissées (JetBrains Mono) avec accents, et interface en français.
- **Ocho le tamagotchi** :
  - une humeur et des animations par état ;
  - de l'XP et des niveaux gagnés en utilisant réellement les outils (capture Sub-GHz, envoi IR, scan…), sauvegardés en flash ;
  - il ne meurt jamais.
- **Détection automatique du cap** au démarrage : le firmware règle seul les radios et leurs broches.
- **Allègement** : JS, horloge, explorateur de fichiers, Ethernet, FM, RFID, outils filaires… retirés (flash utilisée : 53,6 % → 47,1 %).

## 🧩 Matériel pris en charge

| Cap | Composants | Broches |
|---|---|---|
| **Cap LoRa** (officiel M5Stack) | SX1262 + GPS | configuration officielle (BUSY = 6) |
| **Cap RF** (maison) | CC1101 Sub-GHz | CS = 13, GDO0 = 5 |
|  | NRF24L01 2,4 GHz | CS = 6, CE = 4 |

On change de cap selon l'usage. Au démarrage, Ocho détecte lequel est branché, et ses prises s'allument en conséquence. Un outil dont le cap est absent affiche un message au lieu de planter. « Redétecter le cap » est disponible dans les Réglages.

## 🛠️ Outils

| Touche | Outil | Cap requis | Contenu |
|:-:|---|---|---|
| `S` | Sub-GHz | RF | scan/copie, ProtoPirate, enregistrement RAW, envoi, spectre, spectrogramme, écoute, bruteforce, brouilleur |
| `N` | NRF24 | RF | informations, spectre, mousejack, brouilleur |
| `L` | LoRa | LoRa | chat, pseudo, fréquence |
| `G` | GPS | LoRa | position, tracker, wardriving WiFi/BLE |
| `W` | WiFi | — | scan, evil portal, handshakes, attaques, scan d'hôtes |
| `B` | BLE | — | scan, spam, sniffer, Bad BLE, clavier et télécommande média, iBeacon |
| `I` | IR | — | TV-B-Gone, codes personnalisés, lecture, brouilleur |
| `U` | BadUSB | — | clavier USB, scripts ducky |
| | Réglages | — | thème, Ocho, radios, système |

## ⌨️ Navigation

| Touche | Action |
|---|---|
| Lettre (`S`, `N`, `L`…) | ouvre directement l'outil depuis l'accueil |
| `OK` (Entrée) | ouvre le menu tentacules |
| `Fn` seule | statistiques d'Ocho (niveau, XP, humeur, activité par radio) |
| Flèches `;` `.` `,` `/` | se déplacer dans les tuiles et les listes |
| `Esc` (`` ` ``) | retour |

## 📦 Installation

### Avec un binaire

Chaque push sur `main` compile le firmware en CI. Récupérez `Bruce-m5stack-cardputer.bin` dans les artefacts de la dernière exécution de l'onglet **Actions**, puis :

```sh
python -m esptool --chip esp32s3 --port COM4 --baud 921600 write-flash 0x0 Bruce-m5stack-cardputer.bin
```

(remplacez `COM4` par votre port, par exemple `/dev/ttyACM0` sous Linux).

### Compiler soi-même

Le plus simple est de passer par Docker, qui embarque PlatformIO :

```sh
git clone --recursive https://github.com/Arcneell/bruce_next
cd bruce_next
docker compose run --rm platformio_build pio run -e m5stack-cardputer
```

Sans Docker, avec PlatformIO installé : `pio run -e m5stack-cardputer`.

### Tests

La logique de l'interface (`lib/OchoCore` : couleurs, texte UTF-8, navigation, modèle d'Ocho, détection de cap…) est en C++17 pur et testée sur PC :

```sh
pio test -e native
```

## 🗂️ Structure

```
lib/OchoCore/     logique pure testable (namespace ocho)
src/ui/           interface : accueil, menu tentacules, tuiles, listes, dialogues, polices
src/ocho/         service Ocho : humeur, XP, sauvegarde /ocho.txt
src/hw/           détection du cap et réglage des broches
src/modules/      outils radio hérités de Bruce
docs/superpowers/ spécification et plans d'implémentation
```

La conception est décrite dans `docs/superpowers/specs/2026-11-30-ocho-ui-design.md`. Les travaux à venir sont listés dans `docs/superpowers/plans/2026-11-30-ocho-shell-followups.md`.

## 🙏 Remerciements

Ce firmware repose sur le travail de [Bruce](https://github.com/BruceDevices/firmware) et de tous ses contributeurs (@bmorcelli, @IncursioHack, @eadmaster, @rennancockles, @7h30th3r0n3, @Tawank, @geo-tp et bien d'autres). Les modules radio, WiFi, BLE et IR proviennent de Bruce, qui s'inspire lui-même d'ESP32Marauder, Evil-M5Project et M5Stick-Nemo.

Les bibliothèques tierces et les attributions sont détaillées dans [THIRD_PARTY.md](./THIRD_PARTY.md). La police JetBrains Mono est distribuée sous licence SIL OFL 1.1.

## ⚖️ Licence et avertissement

Distribué sous licence **GNU AGPL v3**, comme Bruce (voir [LICENSE](./LICENSE)).

Cet outil est destiné uniquement à des tests de sécurité **légaux et autorisés**, et à l'apprentissage. Émettre sur des fréquences radio, brouiller, ou attaquer des réseaux et des appareils sans autorisation est illégal dans la plupart des pays. Vous êtes seul responsable de l'usage que vous en faites.
