# Ocho — Plan 1 : coquille (fondations, Ocho, navigation) — Implementation Plan

> **For agentic workers:** REQUIRED SUB-SKILL: Use superpowers:subagent-driven-development (recommended) or superpowers:executing-plans to implement this plan task-by-task. Steps use checkbox (`- [ ]`) syntax for tracking.

**Goal :** livrer un firmware Cardputer ADV allégé. Au démarrage il détecte le cap branché, ouvre sur Ocho (accueil animé) et permet d'atteindre chaque outil par le menu « tentacules » ou par une lettre. Tous les menus, listes, dialogues et saisies existants prennent le nouveau style, avec des polices françaises.

**Architecture :**
- Toute la logique sans matériel vit dans une bibliothèque C++17 pure, `lib/OchoCore`, testée sur PC (env PlatformIO `native` + Unity). Elle couvre : progression d'Ocho, rendu du sprite en indices de palette, géométrie de navigation, texte UTF-8, séquence de détection des caps et sérialisation.
- La couche appareil (`src/ui`, `src/ocho`, `src/hw`) dessine dans un `Canvas` hors écran (sprite plein écran, ou bandes si la RAM manque) puis pousse l'image : pas de scintillement.
- Les ~280 appels existants de `loopOptions` / `displayX` / `keyboard` gardent leur signature ; seul leur rendu change.

**Tech Stack :** PlatformIO (pioarduino ESP32 Arduino 3.3.x), TFT_eSPI via `lib/DisplayDrivers` (`tft.native()` / `sprite.nativeSprite()` donnent accès à `loadFont`), Unity pour les tests natifs, Docker (`docker/Dockerfile.ci`) pour compiler, Python + Pillow pour générer les polices.

**Spec :** `docs/superpowers/specs/2026-11-30-ocho-ui-design.md` (+ maquettes dans `docs/superpowers/specs/2026-11-30-ocho-ui-mockups/`)

**Hors de ce plan (Plan 2, rédigé après livraison du Plan 1) :**
- la réorganisation de chaque outil en 2 niveaux (§5.2 de la spec) ;
- les écrans d'action redessinés avec le mini-Ocho « En chasse » (§5.4) ;
- la traduction française des textes des modules.

Le Plan 1 traduit tout ce qu'il crée, ainsi que les libellés génériques (« Retour », « Oui », « Non »…).

## Global Constraints

- Cible unique : env `m5stack-cardputer` (ESP32-S3, **pas de PSRAM**, flash 8 Mo, `custom_8Mb.csv`, écran 240×135 en `ROTATION=1`).
- Compilation : `docker compose run --rm platformio_build pio run -e m5stack-cardputer` doit finir par `SUCCESS` à la fin de **chaque** tâche.
- Tests : `docker compose run --rm platformio_build pio test -e native` doit être entièrement vert à la fin de chaque tâche qui touche `lib/OchoCore`.
- Langue : tout texte visible créé ou retouché est en **français**, encodé en UTF-8 dans les sources, accents compris.
- Palette exacte des outils : Sub-GHz `#58e08f` (S), NRF24 `#7aa8ff` (N), LoRa `#cfa3ff` (L), GPS `#7dffcf` (G), WiFi `#ffb86b` (W), BLE `#5ef2ff` (B), IR `#ff5ca8` (I), BadUSB `#ff6b6b` (U), Réglages `#8a93a6`.
- Accents de l'interface : rose `#ff5ca8`, jaune `#ffd34d`, cyan `#5ef2ff`, violet `#b26bff`. Fonds : dégradés `#2a1f4a → #0c0a1a` (violet nuit) et `#123a4a → #0a1220` (bleu nuit).
- Ocho « Ombre » : corps `#120e20`→`#0a0814`, liseré `#b26bff` (haut/droite), contour `#05040a`, yeux `#ffd34d`, reflet `#ffffff`.
- Ocho n'est **jamais mignon** : pas de joues, pas d'emoji, ton froid et laconique. Il **ne meurt jamais** : plancher d'humeur = 10.
- Aucun écran de la coquille ne dessine directement sur `tft` : tout passe par `ui::Frame` (§Task 7), puis on pousse l'image.
- Les outils radio restent **bloquants** : aucune tâche radio en arrière-plan.
- Style : `.clang-format` du dépôt (LLVM, indentation 4, 110 colonnes). Namespaces : `ocho` (lib pure), `ui`, `hw`.
- Chaque tâche se termine par un commit sur la branche `ocho-ui`, terminé par la ligne `Co-Authored-By: Claude Opus 5.5 <noreply@anthropic.com>`.

## Review Focus

1. **Texte français tronqué au milieu d'un caractère accentué.** `é` fait 2 octets en UTF-8 : couper au milieu affiche un glyphe cassé. On attend une troncature propre avec `…`. Test : Task 2 `test_ellipsize_never_splits_multibyte`.
2. **Horloge qui saute** : date par défaut 2026-06-20 puis NTP, retour en arrière, ou epoch 0. L'humeur ne doit ni s'effondrer, ni dépasser ses bornes, ni compter des milliers de jours. Test : Task 8 `test_mood_clock_jump_backwards_and_huge_gap`.
3. **`ocho::award()` appelé depuis le callback WiFi promiscuous** (contexte de tâche WiFi) : aucun accès flash ni allocation, pas de perte d'événement. Test : Task 8 `test_event_counters_drain_and_accumulate`, plus la règle « award = compteur atomique » de la Task 10.
4. **Sonde des caps avec le mauvais cap branché.** Ne jamais piloter GPIO 5/6/4 en sortie avant d'avoir prouvé l'absence du Cap RF. Si un CC1101 muet laisse GPIO5 osciller, on doit renvoyer `Unknown` et ne rien piloter. Tests : Task 4 `test_never_drives_lora_pins_when_gdo0_toggles`, `test_probe_order`.
5. **Fichier `/ocho.txt` corrompu ou vieux** (coupure pendant l'écriture, valeurs absurdes) : Ocho doit redémarrer avec des valeurs par défaut sûres, sans planter. Test : Task 8 `test_deserialize_rejects_garbage_and_clamps`.

---

## Carte des fichiers

| Chemin | Rôle |
|---|---|
| `lib/OchoCore/library.json` | Lib pure, sans Arduino |
| `lib/OchoCore/src/ocho_color.h/.cpp` | RGB565, interpolation, easing |
| `lib/OchoCore/src/ocho_text.h/.cpp` | UTF-8 : décodage, troncature avec « … », retour à la ligne |
| `lib/OchoCore/src/ocho_nav.h/.cpp` | TileNav, ListScroll, ArcLayout, bandes de Frame |
| `lib/OchoCore/src/ocho_cap.h/.cpp` | Séquenceur de détection des caps |
| `lib/OchoCore/src/ocho_model.h/.cpp` | État d'Ocho, XP, niveaux, humeur, choix d'animation, (dé)sérialisation, compteurs d'événements |
| `lib/OchoCore/src/ocho_sprite.h/.cpp` | Rendu procédural 32×32 en indices de palette |
| `test/test_color/`, `test_text/`, `test_nav/`, `test_cap/`, `test_model/`, `test_sprite/` | Tests Unity (`test_main.cpp`) |
| `src/hw/cap_detect.h/.cpp` | Sondes matérielles + application des broches |
| `src/ocho/ocho_service.h/.cpp` | Ocho global : persistance LittleFS, `award()`, `tick()`, état des prises, confiance horloge |
| `src/ui/theme.h` | Couleurs, `ToolId`, table des outils |
| `src/ui/canvas.h/.cpp` | `Canvas` (sprite + origine), `Frame` (plein écran ou bandes) |
| `src/ui/fonts.h/.cpp` + `src/ui/fonts/*.h` | Polices VLW générées, `ui::Font` |
| `src/ui/icons.h` | Icônes 16×16 1-bit des outils |
| `src/ui/widgets.h/.cpp` | Fond, barre de statut, barre d'aide, jauge, bulle, capsule de touche |
| `src/ui/ocho_view.h/.cpp` | Dessin du buffer sprite mis à l'échelle |
| `src/ui/home.cpp`, `stats.cpp`, `ring.cpp`, `tile_menu.cpp`, `pill_list.cpp`, `dialogs.cpp`, `text_input.cpp`, `shell.h/.cpp` | Écrans |
| `tools/fonts/gen_vlw.py`, `tools/fonts/JetBrainsMono-*.ttf`, `tools/fonts/OFL.txt` | Génération des polices |

---

### Task 0 : Chaîne de build et socle de tests natifs

**Files:**
- Modify: `platformio.ini` (ajout de `[env:native]`)
- Modify: `docker/Dockerfile.ci` (ajout de `pillow`)
- Create: `lib/OchoCore/library.json`, `lib/OchoCore/src/ocho_core.h`
- Test: `test/test_smoke/test_main.cpp`

**Interfaces:**
- Produces : env `native` utilisable par toutes les tâches ; en-tête parapluie `ocho_core.h`.

- [ ] **Step 1 : Compiler l'arbre actuel (référence).** Les sous-modules sont déjà initialisés par `git submodule update --init --recursive`. Run : `docker compose build platformio_build && docker compose run --rm platformio_build pio run -e m5stack-cardputer`. Expected : `SUCCESS`. Noter dans le message de commit les lignes `RAM:` et `Flash:` affichées.
- [ ] **Step 2 : Écrire le test de fumée** `test/test_smoke/test_main.cpp` : `#include <ocho_core.h>`, un test `test_version` avec `TEST_ASSERT_EQUAL_INT(1, ocho::kCoreVersion);`, et un `main()` Unity standard (`UNITY_BEGIN(); RUN_TEST(...); return UNITY_END();`).
- [ ] **Step 3 : Lancer, vérifier l'échec.** Run : `docker compose run --rm platformio_build pio test -e native`. Expected : FAIL (env inconnu ou en-tête absent).
- [ ] **Step 4 : Créer l'env et la lib.**
  - `library.json` : `{"name":"OchoCore","version":"0.1.0","build":{"flags":"-std=gnu++17"},"platforms":"*","frameworks":"*"}`.
  - `ocho_core.h` : `namespace ocho { constexpr int kCoreVersion = 1; }`.
  - Dans `platformio.ini`, `[env:native]` doit neutraliser l'héritage de `[env]` : `platform = native`, `framework =`, `platform_packages =`, `lib_deps =`, `extra_scripts =`, `build_flags = -std=gnu++17`, `build_src_filter = -<*>`, `test_framework = unity`, `test_build_src = no`, `lib_ldf_mode = chain+`, `lib_compat_mode = off`.
  - Ajouter `pillow` à la ligne `pip install` de `docker/Dockerfile.ci`.
- [ ] **Step 5 : Lancer, vérifier le succès.** Run : `docker compose build platformio_build && docker compose run --rm platformio_build pio test -e native`. Expected : `1 Tests 0 Failures`. Puis `pio run -e m5stack-cardputer` toujours en `SUCCESS` (l'env native ne doit pas perturber l'env cible).
- [ ] **Step 6 : Commit.** `git add platformio.ini docker/Dockerfile.ci lib/OchoCore test/test_smoke && git commit -m "build: native test env and OchoCore skeleton"`

---

### Task 1 : Fork — ne garder que le Cardputer et les fonctions utiles

**Files:**
- Delete : tous les dossiers de `boards/` sauf `boards/m5stack-cardputer/`, `boards/_jsonfiles/` (garder uniquement les JSON référencés par l'env Cardputer, au minimum `esp32s3.json`) et `boards/README.md`.
- Delete : `src/core/menu_items/{EthernetMenu,FMMenu,ScriptsMenu,ClockMenu,FileMenu,RFIDMenu,WireToolsMenu,ConnectMenu}.*`, `src/modules/{ethernet,fm,bjs_interpreter,rfid,wire}/`, `src/core/connect/`, et dans `src/modules/others/` : `ibutton.*`, `mic.*`, `qrcode_menu.*`, `timer.*`, `tururururu.*`.
- Delete : `src/core/serial_commands/{interpreter_commands,rfid_commands,wire_commands}.*` et tout fichier qui ne compile plus que pour ces modules.
- Create : `src/core/menu_items/BadUsbMenu.h/.cpp` (remplace `OthersMenu`, ne contient que le sous-menu « BadUSB & HID » actuel)
- Modify : `src/core/main_menu.h/.cpp`, `src/core/menu_items/ConfigMenu.cpp`, `src/main.cpp`, `src/core/startup_app.cpp`, `src/core/settings.cpp`, `src/core/sd_functions.cpp`, `src/core/serial_commands/*`, `src/core/menu_items/WifiMenu.cpp`, `platformio.ini`, `boards/m5stack-cardputer/m5stack-cardputer.ini`
- Test : compilation

**Interfaces:**
- Produces :
  - les objets menus restants `wifiMenu, bleMenu, rfMenu, nrf24Menu, loraMenu, irMenu, gpsMenu, badUsbMenu, configMenu` (type `MenuItemInterface`, méthode `optionsMenu()`), déclarés dans `main_menu.h` ;
  - `ConfigMenu` contient deux entrées « Interface Web » (= `loopOptionsWebUi`) et « Stockage USB » (= `MassStorage()`).

- [ ] **Step 1 : Supprimer les cartes.** Dans `platformio.ini`, `default_envs = m5stack-cardputer`. Supprimer aussi `[env_light]`, `[env_4mb]` et toute section qui n'est plus référencée par l'env Cardputer (vérifier avec `grep -n "extends" boards/m5stack-cardputer/*.ini`). Supprimer les dossiers de cartes.
- [ ] **Step 2 : Compiler.** Expected : `SUCCESS`. Corriger les références manquantes s'il y en a.
- [ ] **Step 3 : Supprimer les fonctions retirées** (liste « Files » ci-dessus). Créer `BadUsbMenu`, avec le nom affiché « BadUSB », dont `optionsMenu()` reprend le contenu de `OthersMenu::badUsbHidMenu()` : BadUSB, Clavier USB, Clicker USB, U2F USB. Retirer de `platformio.ini` les `lib_deps` devenus inutiles : `BER-TLV`, `Arduino_MFRC522v2`, `ESP-ChameleonUltra`, `ESP-Amiibolink`, `ESP-PN532BLE`, `ESP-PN532-UART`, `ESP-PN532Killer`, `Adafruit Si4713`, `mquickjs`, `OneWire`, `ST25R3916-fork`, `NFC-RFAL-fork`, ainsi que `pre:gen_mqjs_headers.py` et `-DGEN_MQJS_HEADERS`. Les retraits liés au NFC sont imposés par le §6.2 de la spec : pas de lecteur NFC.
- [ ] **Step 4 : Corriger la compilation de façon itérative.** Chaque appel vers une fonction retirée (interpréteur JS dans `main.cpp`, `startup_app.cpp`, `settings.cpp`, `sd_functions.cpp`, etc.) est supprimé, pas laissé en `#ifdef`. Il faut garder `modules/others/audio.*`, `audio_player.*`, `clicker.*` et `u2f.*`. Run : build. Expected : `SUCCESS`.
- [ ] **Step 5 : Vérifier qu'il ne reste rien.** Run : `grep -rniE "bjs_interpreter|modules/rfid|modules/ethernet|modules/fm|ClockMenu|FileMenu|ScriptsMenu|PN532|MFRC522|ST25R" src include boards platformio.ini`. Expected : aucune ligne.
- [ ] **Step 6 : Commit.** Le message doit noter la nouvelle taille Flash/RAM. `git commit -am "fork: Cardputer-only, drop unused features"` (utiliser `git add -A` pour inclure les suppressions).

---

### Task 2 : OchoCore — couleurs, easing, texte UTF-8

**Files:**
- Create: `lib/OchoCore/src/ocho_color.h/.cpp`, `lib/OchoCore/src/ocho_text.h/.cpp`
- Test: `test/test_color/test_main.cpp`, `test/test_text/test_main.cpp`

**Interfaces:**
- Produces :
  - `constexpr uint16_t ocho::rgb565(uint32_t rgb888)`
  - `uint16_t ocho::lerp565(uint16_t a, uint16_t b, uint8_t t /*0..255*/)`
  - `float ocho::easeOutCubic(float x /*0..1*/)`
  - `float ocho::tween(float from, float to, uint32_t elapsedMs, uint32_t durationMs)` (bornée, easing cubic)
  - `size_t ocho::utf8Next(const std::string& s, size_t i, uint32_t* cp)` (renvoie l'index suivant)
  - `using WidthFn = std::function<int(const std::string&)>`
  - `std::string ocho::ellipsize(const std::string& s, int maxW, const WidthFn& w)` (ajoute « … » U+2026)
  - `std::vector<std::string> ocho::wrap(const std::string& s, int maxW, int maxLines, const WidthFn& w)` (coupe aux espaces ; la dernière ligne est tronquée par `ellipsize`)

- [ ] **Step 1 : Tests couleur** (`test_color`) :
  - `rgb565(0xff5ca8) == 0xFAF5` ;
  - `lerp565(0x0000, 0xFFFF, 0) == 0x0000`, `lerp565(0x0000, 0xFFFF, 255) == 0xFFFF` ;
  - `lerp565(0xF800, 0x001F, 128)` a des composantes R et B entre 14 et 17 (en 5 bits) ;
  - `easeOutCubic(0) == 0`, `easeOutCubic(1) == 1`, `easeOutCubic(0.5) > 0.5` ;
  - `tween(0, 100, 300, 150) == 100` (bornée) ;
  - `tween(0, 100, 0, 150) == 0`.
- [ ] **Step 2 : Tests texte** (`test_text`), avec une fausse largeur `w = 6 px × nombre de points de code` :
  - `test_utf8_decodes_accents` : « é » → cp 0xE9, l'index avance de 2 ;
  - `test_ellipsize_fits_unchanged` : `ellipsize("Capturer", 60, w) == "Capturer"` ;
  - `test_ellipsize_never_splits_multibyte` : pour chaque `maxW` de 6 à 120, `ellipsize("Récupérer réseaux évités", maxW, w)` est de l'UTF-8 valide (chaque octet de tête suivi du bon nombre d'octets de continuation), se termine par « … » si tronqué, et `w(result) <= maxW` ;
  - `test_wrap_two_lines` : `wrap("Branche le Cap RF pour utiliser Sub-GHz", 120, 2, w)` donne 2 lignes, chacune `<= 120` px, la seconde se termine par « … » ;
  - `test_ellipsize_too_narrow` : si `maxW < w("…")` → `""`.
- [ ] **Step 3 : Run, vérifier l'échec.** `pio test -e native -f test_color -f test_text` → FAIL (symboles absents).
- [ ] **Step 4 : Implémenter** les fonctions listées dans *Produces*. La troncature retire des points de code entiers et non des octets. `ocho_core.h` inclut les nouveaux en-têtes.
- [ ] **Step 5 : Run, vérifier le succès.** Même commande → PASS.
- [ ] **Step 6 : Commit.** `feat(core): color, easing and UTF-8 text helpers`

---

### Task 3 : OchoCore — géométrie de navigation

**Files:**
- Create: `lib/OchoCore/src/ocho_nav.h/.cpp`
- Test: `test/test_nav/test_main.cpp`

**Interfaces:**
- Produces :
  - `enum class ocho::Dir { Up, Down, Left, Right };`
  - `int ocho::tileMove(int idx, Dir d, int count, int cols)` : gauche/droite passe d'une rangée à l'autre de façon circulaire sur `count` ; haut/bas saute de `cols` avec bouclage par colonne ; une dernière rangée courte ramène à son dernier élément.
  - `int ocho::scrollFirstRow(int sel, int firstRow, int visibleRows, int cols)` : première rangée visible minimale qui garde `sel` à l'écran.
  - `int ocho::listFirst(int sel, int first, int visible, int count)` : idem pour une liste.
  - `struct ocho::ArcSlot { float x, y, size; uint8_t alpha; };`
  - `ocho::ArcSlot ocho::arcSlot(float offset)` : `offset` = position relative à la sélection, fractionnaire pendant l'animation. Constantes : centre (120, 172), rayon 118, pas angulaire 0,38 rad, taille 30 à l'offset 0 décroissant linéairement jusqu'à 18 à |offset| ≥ 2, alpha 255 → 70 à |offset| = 3, et 0 au-delà de 3,5.
  - `struct ocho::Band { int y, h; };`
  - `std::vector<ocho::Band> ocho::frameBands(int screenH, int bandH)`.

- [ ] **Step 1 : Tests :**
  - `tileMove(0, Right, 6, 3) == 1` ; `tileMove(5, Right, 6, 3) == 0` ; `tileMove(0, Left, 6, 3) == 5` ;
  - `tileMove(1, Down, 6, 3) == 4` ; `tileMove(4, Down, 6, 3) == 1` ; `tileMove(2, Down, 5, 3) == 4` (dernière rangée courte) ;
  - `scrollFirstRow(7, 0, 2, 3) == 1` ; `scrollFirstRow(0, 1, 2, 3) == 0` ;
  - `listFirst(9, 0, 5, 12) == 5` ;
  - `arcSlot(0)` : x = 120 ± 0,5, size = 30, y minimal parmi les offsets −3..3 ;
  - `arcSlot(-1).x` et `arcSlot(1).x` symétriques par rapport à 120 (± 0,5) ;
  - `arcSlot(4).alpha == 0` ;
  - `frameBands(135, 45)` donne 3 bandes {0,45},{45,45},{90,45} ; `frameBands(135, 40)` couvre exactement 0..135 sans trou ni chevauchement (dernière bande de hauteur 15).
- [ ] **Step 2 : Run → FAIL.** `pio test -e native -f test_nav`
- [ ] **Step 3 : Implémenter** selon les signatures et les constantes ci-dessus.
- [ ] **Step 4 : Run → PASS.**
- [ ] **Step 5 : Commit.** `feat(core): tile/list/arc navigation geometry`

---

### Task 4 : OchoCore — séquenceur de détection des caps

**Files:**
- Create: `lib/OchoCore/src/ocho_cap.h/.cpp`
- Test: `test/test_cap/test_main.cpp`

**Interfaces:**
- Produces :
```cpp
namespace ocho {
enum class CapType : uint8_t { None, RF, LoRa, Unknown };
struct CapProbes {                       // injectées : vraies sondes sur l'appareil, fausses en test
    std::function<void()> setSharedPinsSafe;   // 5,6,3 INPUT_PULLUP ; 4 INPUT_PULLDOWN ; 13 INPUT_PULLUP
    std::function<bool()> cc1101OnCs13;        // pilote seulement GPIO13 en sortie ; lit VERSION
    std::function<bool()> nrf24OnCs6;          // pilote GPIO6 (CS) et GPIO4 (CE bas)
    std::function<bool()> gpio5Toggles;        // échantillonne GPIO5 en entrée ~3 ms
    std::function<bool()> nmeaOnRx15;          // écoute UART RX15 115200 jusqu'à 1500 ms
    std::function<bool()> sx1262OnCs5;         // pilote GPIO5 (NSS) et 3 (RST) ; lit BUSY sur 6
};
struct CapResult { CapType type; bool cc1101, nrf24, gps, sx1262; };
CapResult detectCap(const CapProbes& p);
}
```

Algorithme imposé (sécurité électrique, spec §6.1). Sur le Cap LoRa, GPIO6 = BUSY et GPIO4 = DIO1 sont des sorties ; sur le Cap RF, GPIO5 = GDO0 est une sortie.

```
setSharedPinsSafe()
if cc1101OnCs13():                      // sûr sur les deux caps (13 = RX du GPS côté Cap LoRa)
    nrf = nrf24OnCs6()                  // sûr : Cap LoRa exclu
    return {RF, true, nrf, false, false}
gps = nmeaOnRx15()
if gpio5Toggles(): return {Unknown, false, false, gps, false}   // GDO0 d'un CC1101 vivant mais muet
sx = sx1262OnCs5()
if gps or sx: return {LoRa, false, false, gps, sx}
return {None, ...}
```

- [ ] **Step 1 : Tests.** Ils utilisent des fausses sondes qui ajoutent leur nom dans un `std::vector<std::string> calls` :
  - `test_rf_cap` : cc1101 = vrai, nrf = vrai → `type == RF`, `calls == {"safe","cc1101","nrf24"}` ;
  - `test_lora_cap_gps_only` : cc1101 = faux, nmea = vrai, toggles = faux, sx = faux → `LoRa`, `gps == true` ;
  - `test_lora_cap_sx_only` → `LoRa`, `sx1262 == true` ;
  - `test_none` → `None` ;
  - `test_probe_order` : "safe" est toujours le premier appel, et "nrf24" n'apparaît jamais si "cc1101" a renvoyé faux ;
  - `test_never_drives_lora_pins_when_gdo0_toggles` : cc1101 = faux, toggles = vrai → `Unknown`, et `calls` ne contient ni "sx1262" ni "nrf24".
- [ ] **Step 2 : Run → FAIL.** `-f test_cap`
- [ ] **Step 3 : Implémenter `detectCap`** exactement selon l'algorithme.
- [ ] **Step 4 : Run → PASS.**
- [ ] **Step 5 : Commit.** `feat(core): safe cap detection sequencer`

---

### Task 5 : Appareil — sondes des caps et application des broches

**Files:**
- Create: `src/hw/cap_detect.h/.cpp`
- Modify: `src/main.cpp` (`setup_gpio()` : remplacer l'appel inconditionnel à `initCC1101once`), `boards/m5stack-cardputer/interface.cpp` (supprimer les presets M5 Cap CC1101/NFC et les valeurs par défaut CC1101/NRF24/LoRa du bloc ADV), `boards/m5stack-cardputer/m5stack-cardputer.ini` (supprimer `CAP_CC1101_*` et `CAP_NFC_*` ; ajouter `-DLORA_BUSY=6`), `src/core/menu_items/ConfigMenu.cpp` (entrée « Redétecter le cap »)
- Test : compilation, puis vérification matérielle (Step 6)

**Interfaces:**
- Consumes : `ocho::detectCap`, `ocho::CapProbes`, `ocho::CapResult` (Task 4)
- Produces :
  - `const ocho::CapResult& hw::currentCap()`
  - `ocho::CapResult hw::detectAndApplyCap()`
  - `currentCap()` est consommée par `ui::toolAvailable` (Task 7).

- [ ] **Step 1 : Implémenter les sondes réelles** dans `cap_detect.cpp` :
  - SPI partagé SCK = 40, MISO = 39, MOSI = 14 via `acquireSPIBus` ;
  - CC1101 : lire le registre d'état VERSION (adresse 0xF1). Valide si la valeur vaut 0x14, 0x04 ou 0x07 ;
  - NRF24 : écrire 0x03 puis lire `SETUP_AW` (registre 0x03). Valide si la lecture vaut 0x03 ;
  - SX1262 : impulsion RST sur GPIO3, attendre que BUSY (GPIO6) soit bas (≤ 50 ms), puis `GetStatus` (0xC0). Valide si le mode de puce est STDBY_RC (bits 6:4 = 0x2) ;
  - NMEA : `Serial2.begin(115200, SERIAL_8N1, 15, -1)`, chercher `"$G"` en ≤ 1500 ms, puis `Serial2.end()`.
- [ ] **Step 2 : `detectAndApplyCap()`** remplit `bruceConfigPins` selon le résultat, en écrasant les valeurs chargées du fichier pour ces bus :
  - RF → `CC1101_bus = {40,39,14,13,5,NC}`, `NRF24_bus = {40,39,14,6,4}`, puis `initCC1101once(acquireSPIBus(40,39,14))` ;
  - LoRa → `LoRa_bus = {40,39,14,5,3,4}`, `gps_bus.rx = 15`, `gps_bus.tx = 13` ;
  - None/Unknown → CS de ces bus à `GPIO_NUM_NC`.
  - Journaliser sur Serial : `[cap] RF cc1101=1 nrf24=1`.
- [ ] **Step 3 : Brancher au démarrage.** Dans `setup()`, appeler `hw::detectAndApplyCap()` après `begin_storage()` (pour que les valeurs détectées gagnent sur la config chargée). Dans `ConfigMenu`, ajouter l'entrée « Redétecter le cap », qui relance la détection puis affiche le résultat avec `displayInfo` (texte : « Cap RF détecté », « Cap LoRa détecté » ou « Aucun cap détecté »).
- [ ] **Step 4 : Compiler.** Expected : `SUCCESS`.
- [ ] **Step 5 : Commit.** `feat(hw): runtime cap detection and pin mapping`
- [ ] **Step 6 : Point de contrôle matériel (utilisateur).** Flasher (`pio run -e m5stack-cardputer -t upload`, hors Docker, ou via l'outil de flash habituel), puis vérifier dans le moniteur série :
  - Cap RF branché → `[cap] RF cc1101=1 nrf24=1` ;
  - Cap LoRa → `[cap] LoRa` avec `gps=1` et/ou `sx1262=1` ;
  - sans cap → `None`.
  Si le Cap RF n'utilise pas SCK40/MISO39/MOSI14, ou si BUSY ≠ 6 sur le Cap LoRa, corriger les constantes et noter la correction dans la spec §6.1.

---

### Task 6 : Polices françaises (VLW Latin-1)

**Files:**
- Create: `tools/fonts/gen_vlw.py`, `tools/fonts/JetBrainsMono-Regular.ttf`, `tools/fonts/JetBrainsMono-Bold.ttf`, `tools/fonts/OFL.txt` (téléchargés depuis la release GitHub officielle de JetBrains Mono, licence OFL)
- Create (généré) : `src/ui/fonts/font_s.h` (Regular 10 px), `font_m.h` (Regular 13 px), `font_l.h` (Bold 16 px), `font_xl.h` (Bold 24 px)
- Create: `src/ui/fonts.h/.cpp`

**Interfaces:**
- Produces :
  - `enum class ui::Font { S, M, L, XL };`
  - `void ui::useFont(TFT_eSprite& spr, ui::Font f)` (appelle `spr.loadFont(array)` seulement si la police change, et mémorise la police chargée par sprite)
  - `int ui::textWidth(ui::Font f, const std::string& s)` (pour `ocho::WidthFn`)

- [ ] **Step 1 : Écrire `gen_vlw.py`** : `python tools/fonts/gen_vlw.py <ttf> <px> <out.h> <symbol>`, basé sur Pillow `ImageFont.truetype`.
  - Jeu de caractères : U+0020–U+007E, U+00A0–U+00FF, U+0152, U+0153, U+2019, U+2022, U+2026, U+2190–U+2193.
  - Format VLW, tous les entiers en **int32 big-endian** :
    - en-tête : `count, 11, px, 0, ascent, descent` ;
    - puis, par glyphe trié par code point : `unicode, height, width, xAdvance, dY (haut du glyphe au-dessus de la ligne de base), dX (approche gauche), 0` ;
    - puis les bitmaps alpha 8 bits de chaque glyphe, dans le même ordre, `width*height` octets.
  - Sortie : `const uint8_t <symbol>[] PROGMEM = {...};`
- [ ] **Step 2 : Générer les 4 en-têtes** dans le conteneur : `docker compose run --rm platformio_build bash -c "python tools/fonts/gen_vlw.py tools/fonts/JetBrainsMono-Regular.ttf 10 src/ui/fonts/font_s.h kFontS && …"`. Vérifier que chaque fichier commence par l'en-tête attendu : le 2ᵉ int vaut 11.
- [ ] **Step 3 : Implémenter `fonts.cpp`.**
- [ ] **Step 4 : Compiler.** `SUCCESS`, puis noter la taille Flash ajoutée (≤ 200 Ko attendu).
- [ ] **Step 5 : Commit.** `feat(ui): Latin-1 VLW fonts (JetBrains Mono, OFL)`

---

### Task 7 : Kit d'interface — thème, Canvas/Frame, widgets

**Files:**
- Create: `src/ui/theme.h/.cpp`, `src/ui/canvas.h/.cpp`, `src/ui/icons.h`, `src/ui/widgets.h/.cpp`
- Modify : `src/core/serialcmds.cpp` ou `src/core/serial_commands/` (commande série `ui demo` pour afficher l'écran de démo)

**Interfaces:**
- Consumes : `ocho::lerp565`, `ocho::frameBands`, `ocho::ellipsize`, `ui::useFont`, `ui::textWidth`, `hw::currentCap`
- Produces :
```cpp
namespace ui {
enum class ToolId : uint8_t { SubGhz, Nrf24, Lora, Gps, Wifi, Ble, Ir, BadUsb, Settings, Count };
struct ToolInfo { ToolId id; const char* name; const char* desc; char letter; uint16_t color;
                  ocho::CapType needs; /* None = aucun */ MenuItemInterface* menu; };
const ToolInfo& tool(ToolId);              // table dans l'ordre de l'enum ; desc en français
bool toolAvailable(ToolId);                // via hw::currentCap()
const char* capMissingMessage(ToolId);     // « Branche le Cap RF pour utiliser Sub-GHz »

class Canvas {                             // dessin avec origine décalée (bande)
public:
    Canvas(TFT_eSprite& spr, int originY);
    TFT_eSprite& spr(); int oy() const;    // les widgets dessinent à (x, y - oy())
};
class Frame {                              // un seul objet global, tente 240x135x16 puis bandes 240x45
public:
    static Frame& get();
    void render(const std::function<void(Canvas&)>& scene);   // dessine + push, sans scintillement
    void releaseBuffers();                 // libère avant de lancer un outil
};
void drawBackground(Canvas&, uint16_t inner, uint16_t outer);             // dégradé radial approximé
void drawStatusBar(Canvas&, const char* context /* nullable */);          // cap, puces radios, heure, batterie
struct Hint { const char* key; const char* label; uint16_t color; };
void drawHintBar(Canvas&, const std::vector<Hint>&);
void drawMeter(Canvas&, int x, int y, int w, const char* label, uint8_t pct, uint16_t c0, uint16_t c1);
void drawBubble(Canvas&, int x, int y, int w, const std::string& text, uint16_t c0, uint16_t c1, uint16_t txt);
void drawToolIcon(Canvas&, ToolId, int cx, int cy, int size, bool filled, bool dimmed);
}
```
- Valeurs : barre de statut `y = 0..13`, barre d'aide `y = 121..134`, police S. Sur la barre de statut, une puce de radio est grisée (`#555555` sur `#ffffff14` approximé) si `toolAvailable` est faux.

- [ ] **Step 1 : Implémenter `theme`.** La table contient les 9 outils avec leurs couleurs et lettres (Global Constraints), et les descriptions françaises de `tools-menu.html` (« CC1101 · capturer, rejouer, scanner », etc.). `menu` pointe vers les objets de la Task 1.
- [ ] **Step 2 : Implémenter `Canvas` et `Frame`.** `Frame::get()` tente `createSprite(240,135)` en 16 bits. En cas d'échec, utiliser une bande de 240×45 et rejouer `scene` pour chaque `ocho::frameBands(135,45)`, avec `originY = band.y`, puis `pushSprite(0, band.y)`. Journaliser le mode choisi une fois.
- [ ] **Step 3 : Implémenter les widgets et `icons.h`** (une icône 1-bit 16×16 par outil, dessinée en pixel art simple et cohérent). `drawBubble` utilise `ocho::wrap` sur 2 lignes maximum.
- [ ] **Step 4 : Commande série `ui demo`.** Elle affiche un écran de démo : fond violet nuit, barre de statut, une bulle « Je vous vois. Tous les 12. », deux jauges, une barre d'aide (`OK Outils`, `S L N Raccourcis`, `Fn Stats`) et une rangée des 9 icônes. Elle attend une touche puis rend la main.
- [ ] **Step 5 : Compiler.** `SUCCESS`.
- [ ] **Step 6 : Commit.** `feat(ui): theme, flicker-free Frame and widgets`
- [ ] **Step 7 : Point de contrôle visuel (utilisateur).** Flasher, lancer `ui demo` depuis le moniteur série. Vérifier : accents nets (« é », « … »), couleurs conformes à `pet-v2.html`, aucun scintillement.

---

### Task 8 : OchoCore — modèle d'Ocho

**Files:**
- Create: `lib/OchoCore/src/ocho_model.h/.cpp`
- Test: `test/test_model/test_main.cpp`

**Interfaces:**
- Produces :
```cpp
namespace ocho {
enum class Radio : uint8_t { SubGhz, Nrf24, Lora, Gps, Wifi, Ble, Ir, BadUsb, Count };
enum class Event : uint8_t { SubGhzScan, SubGhzCapture, SubGhzReplay, Nrf24Scan, Nrf24Find, LoraPacket,
                             GpsFix, WifiScan, WifiHandshake, BleScan, IrSend, IrCapture, BadUsbRun, Count };
int xpFor(Event);            // 2,10,3,2,8,5,3,1,15,1,2,8,5 (dans l'ordre de l'enum)
Radio radioOf(Event);
bool isCapture(Event);       // SubGhzCapture, Nrf24Find, WifiHandshake, IrCapture, LoraPacket
enum class Anim : uint8_t { Idle, Hunting, Satisfied, Bored, Sulking, Sleeping, Charging, LevelUp };
struct State {
    uint32_t xp = 0; uint8_t mood = 60; uint8_t moodAtLast = 60;
    uint32_t lastActive = 0; bool lastTrusted = false; uint32_t idleUptimeS = 0;
    uint32_t count[(int)Radio::Count] = {}; uint32_t lastUsed[(int)Radio::Count] = {};
};
uint32_t xpForLevel(int level);          // 25 * n * (n - 1) ; niveau 1 = 0 XP
int levelOf(uint32_t xp);                // borné à 50
// applique un événement ; renvoie true si le niveau monte
bool apply(State&, Event, uint32_t nowEpoch, bool trusted);
// décroissance paresseuse : idleUptimeDeltaS = secondes allumées depuis le dernier tick
void tick(State&, uint32_t nowEpoch, bool trusted, uint32_t idleUptimeDeltaS);
struct AnimInputs { bool levelUpActive, satisfiedActive, charging, nightAndTrusted, batteryLow, anyRadioBusy; };
Anim chooseAnim(const State&, const AnimInputs&);
std::string serialize(const State&);
bool deserialize(const std::string&, State& out);   // false → out = State{} par défaut
// compteurs lock-free pour les producteurs hors tâche UI
void post(Event);                                   // std::atomic<uint32_t>::fetch_add
uint32_t drain(Event);                              // exchange(0)
}
```

Règles numériques (choix du planificateur, conformes au §4.3) :
- **Humeur initiale** : 60. **Bornes** : 10..100.
- **`apply`** : +4 d'humeur, ou +8 si la radio n'a jamais servi ou n'a pas servi depuis > 24 h (seulement si l'heure est fiable). Ensuite `moodAtLast = mood`, `lastActive = now`, `lastTrusted = trusted`, `idleUptimeS = 0`, `count++`, et `lastUsed = now` si l'heure est fiable.
- **`tick`** :
  - si `trusted && lastTrusted` : `idle = now - lastActive`. Si `now < lastActive` ou `idle > 365 j` → pas de baisse, et on recale `lastActive = now`. Sinon `days = idle / 86400`.
  - sinon : `idleUptimeS += delta`, et `days = idleUptimeS / (6*3600)` (6 h allumé ≈ 1 jour).
  - Puis, si `days >= 2` : `mood = max(10, moodAtLast - 10 * (days - 1))`.
- **`chooseAnim`**, par ordre de priorité : LevelUp > Satisfied > Charging > Sleeping (`nightAndTrusted` ou (`batteryLow` et pas `charging`)) > Sulking (mood < 25) > Bored (mood < 45) > Hunting (`anyRadioBusy`) > Idle.
- **Sérialisation** : format texte `v=1;xp=..;mood=..;mal=..;la=..;lt=0|1;iu=..;c0=..;…;c7=..;u0=..;…;u7=..`.

- [ ] **Step 1 : Tests :**
  - `test_levels` : `xpForLevel(1) == 0`, `xpForLevel(2) == 50`, `xpForLevel(3) == 150`, `levelOf(149) == 2`, `levelOf(150) == 3`, `levelOf(10'000'000) == 50` ;
  - `test_apply_awards_xp_and_mood` : `apply(SubGhzCapture)` → xp = 10, mood = 68 (nouvelle radio, +8) ; deuxième `apply` 1 h plus tard → mood = 72 ;
  - `test_level_up_flag` : depuis xp = 45, `apply(SubGhzCapture)` renvoie true ;
  - `test_mood_decays_but_never_below_10` : mood 60, puis `tick` 3 jours plus tard (heure fiable) → 40 ; 30 jours plus tard → 10 ;
  - `test_mood_untrusted_uses_uptime` : `tick(..., trusted=false, 12*3600)` → 50 ;
  - `test_mood_clock_jump_backwards_and_huge_gap` : `now < lastActive` → mood inchangé et `lastActive == now` ; écart de 400 jours → mood inchangé ;
  - `test_anim_priority` : avec `levelUpActive` et `charging` → LevelUp ; mood 20 et `anyRadioBusy` → Sulking ; mood 60 et `anyRadioBusy` → Hunting ; batterie faible non branchée → Sleeping ;
  - `test_roundtrip` : `serialize` puis `deserialize` donne un état égal ;
  - `test_deserialize_rejects_garbage_and_clamps` : `"xp=abc"` → false et état par défaut ; `""` → false ; `"v=1;mood=250;xp=5"` → true, mood bornée à 100, xp = 5 ; clé inconnue ignorée ;
  - `test_event_counters_drain_and_accumulate` : 3 × `post(IrSend)` → `drain(IrSend) == 3`, puis `drain == 0`.
- [ ] **Step 2 : Run → FAIL.** `-f test_model`
- [ ] **Step 3 : Implémenter.**
- [ ] **Step 4 : Run → PASS.**
- [ ] **Step 5 : Commit.** `feat(core): Ocho progression, mood and animation model`

---

### Task 9 : OchoCore — sprite procédural « Ombre »

**Files:**
- Create: `lib/OchoCore/src/ocho_sprite.h/.cpp`
- Test: `test/test_sprite/test_main.cpp`

**Interfaces:**
- Consumes : `ocho::Anim` (Task 8)
- Produces :
```cpp
namespace ocho {
enum Px : uint8_t { T = 0, BODY, SHADE, RIM, RIM_DIM, OUTLINE, EYE, EYE_HI, EYE_SHUT, CABLE, PRONG,
                    PLUG_OFF, PLUG0 /*..PLUG0+5*/, PULSE0 = PLUG0 + 6 /*..+5*/, CHARGE = PULSE0 + 6 };
enum class Plug : uint8_t { Absent, Available, Active };
struct Pose { float t; Anim anim; Plug plugs[6]; uint8_t chargeLevel; /* 0..12 */ };
constexpr int kSprite = 32;
void renderOcho(const Pose&, uint8_t out[kSprite * kSprite]);
}
```
- Ordre des prises de gauche à droite : SubGhz, Nrf24, Lora, Wifi, Ble, Ir (spec §4.1).
- Géométrie de référence : `ocho-v1.html`, variante `shadow` (à reproduire).
  - Tête : ellipse de centre (16, 10,5), rx 8,6, ry 9, coupée à y ≤ 16.
  - 6 tentacules : x0 = 15,5 + (i − 2,5) × 3,4, de y 15 à 26, écartement de 0,32 par ligne, ondulation 1,3 · sin(y·0,55 + t + i·1,1) · (y − 15)/11. Largeur 2 jusqu'à y < 21, puis 1.
  - Prises : 3×2 aux lignes 27–28, broches à la ligne 29.
  - Liseré (RIM) sur les pixels dont le voisin droit ou haut est vide, contour (OUTLINE) sur ceux dont le voisin gauche ou bas est vide.
  - Yeux : pixels (10,10), (11,10), (12,11), (13,11) et leur miroir x' = 31 − x. Reflet EYE_HI en (13,11) et (18,11).
- Par animation :
  - Sleeping : les yeux deviennent EYE_SHUT sur la ligne 11.
  - Hunting : seuls les pixels de la ligne 11 restent EYE.
  - Satisfied : tous les pixels d'œil passent en EYE_HI.
  - Bored : RIM → RIM_DIM.
  - Sulking : RIM_DIM, corps décalé de +2 en y, amplitude d'ondulation × 0,3, écartement × 0,5.
  - LevelUp : quand ⌊t·8⌋ est impair, les lignes 4–8 sont décalées de +1 en x (glitch).
  - Charging : le tentacule 0 se remplit de CHARGE de bas en haut sur `chargeLevel` lignes.
  - Clignement Idle : yeux fermés quand ⌊t·2⌋ mod 14 = 0.
- Prise Active : une impulsion PULSE0+i parcourt le câble à la ligne 15 + ⌊(t·5 + i·4) mod 12⌋. Prise Absent : PLUG_OFF et câble CABLE.

- [ ] **Step 1 : Tests :**
  - `test_deterministic` : même `Pose` → même buffer ;
  - `test_eyes_symmetric_idle` : à t = 0,3 (pas de clignement), tout pixel EYE en (x, y) a un pixel EYE en (31 − x, y) ;
  - `test_sleeping_has_no_open_eyes` : aucun EYE ni EYE_HI, au moins 4 EYE_SHUT ;
  - `test_absent_plug` : plug[2] = Absent → aucun pixel `PLUG0+2` ni `PULSE0+2`, et au moins 4 PLUG_OFF ;
  - `test_active_plug_has_pulse` : plug[0] = Active → au moins 1 pixel PULSE0 ;
  - `test_sulking_dims_rim` : aucun RIM, au moins 1 RIM_DIM ;
  - `test_charge_fills` : `chargeLevel` 6 → au moins 6 pixels CHARGE.
- [ ] **Step 2 : Run → FAIL.** `-f test_sprite`
- [ ] **Step 3 : Implémenter `renderOcho`.**
- [ ] **Step 4 : Run → PASS.**
- [ ] **Step 5 : Commit.** `feat(core): procedural Ocho "Ombre" sprite`

---

### Task 10 : Appareil — service Ocho (persistance, événements, horloge fiable)

**Files:**
- Create: `src/ocho/ocho_service.h/.cpp`
- Modify : `src/core/utils.cpp` (synchro NTP, vers les lignes 61–67 et 106–109), `src/core/settings.cpp` (réglage manuel de l'heure, vers les lignes 1021–1027), `src/modules/gps/gps_tracker.cpp` ou l'endroit où l'heure GPS est appliquée (ajouter l'appel si l'heure GPS n'est pas déjà appliquée : `setTimeTrusted()` après `settimeofday` à partir de TinyGPS `date/time` valides)

**Interfaces:**
- Consumes : `ocho::State`, `apply`, `tick`, `chooseAnim`, `serialize`, `deserialize`, `post`, `drain` (Task 8), `ocho::Plug` (Task 9), `hw::currentCap()` (Task 5)
- Produces :
```cpp
namespace ocho_svc {
void begin();                       // charge /ocho.txt depuis LittleFS
void award(ocho::Event);            // = ocho::post ; sûr depuis tout contexte (aucune E/S)
void update();                      // à appeler depuis l'UI : draine, applique, tick, sauvegarde ≤ 1 fois / 60 s
void flush();                       // sauvegarde immédiate si modifié (avant de lancer un outil)
const ocho::State& state();
int level(); ocho::Anim anim();     // anim courante (avec fenêtres LevelUp 2,5 s / Satisfied 3 s)
void plugs(ocho::Plug out[6]);      // ordre SubGhz,Nrf24,Lora,Wifi,Ble,Ir ; Absent si !toolAvailable ;
                                    // Active : Wifi si wifiConnected, Ble si BLEConnected ; sinon Available
void setTimeTrusted();              // appelé par NTP / GPS / réglage manuel
bool timeTrusted();
std::string bubbleLine();           // réplique française selon l'anim/l'événement récent (voir liste)
}
```
- Répliques : au moins 3 par animation, ton froid, sans emoji. Exemples imposés : « Je vous vois. Tous les 12. » (Idle), « Cap RF en place. Je capte. » / « Cap LoRa en place. Je capte loin. » / « Aucun cap. Je suis aveugle. » (après détection), « Encore. » (Satisfied), « …Tu m'as oublié. » (Sulking), « Niveau {n}. Ça ne suffira pas. » (LevelUp).
- Nuit : de 23 h à 7 h, seulement si l'heure est fiable. Batterie faible : `getBattery() < 10`.

- [ ] **Step 1 : Implémenter le service.**
  - Écriture atomique : `/ocho.tmp` puis `rename` vers `/ocho.txt`.
  - En cas d'échec de lecture ou si `deserialize` renvoie false : état par défaut et journal `[ocho] reset`.
- [ ] **Step 2 : Brancher `setTimeTrusted()`** aux trois sources d'heure. Appeler `ocho_svc::begin()` dans `setup()` après le stockage.
- [ ] **Step 3 : Compiler.** `SUCCESS`.
- [ ] **Step 4 : Commit.** `feat(ocho): persistent Ocho service with safe event intake`

---

### Task 11 : Accueil, stats, démarrage et touche Fn

**Files:**
- Create: `src/ui/ocho_view.h/.cpp`, `src/ui/home.cpp`, `src/ui/stats.cpp`, `src/ui/shell.h/.cpp`
- Modify : `boards/m5stack-cardputer/interface.cpp` (Fn tapée seule → `FnTapPress`), `include/globals.h` (déclarer `extern volatile bool FnTapPress;`), `src/main.cpp` (définir `FnTapPress` ; `loop()` appelle `ui::runShell()` au lieu de `mainMenu.begin()` ; `boot_screen_anim()` remplacé par `ui::bootSplash()`)

**Interfaces:**
- Consumes : `ui::Frame`, widgets, `ocho::renderOcho`, `ocho_svc::*`, `ui::tool()`, `ui::toolAvailable`, `checkLetterShortcutPress()` (existant, `mykeyboard.cpp:343`), `check(SelPress)`, `check(EscPress)`
- Produces :
  - `void ui::drawOcho(Canvas&, const ocho::Pose&, int x, int y, int scale)`
  - `void ui::runShell()` (ne rend jamais la main)
  - `ui::ToolId ui::homeScreen()` (renvoie l'outil choisi par lettre, `Count` si OK = ouvrir le ring)
  - `void ui::statsScreen()`
  - `void ui::bootSplash()`
  - `void ui::launchTool(ToolId)` (contrôle de disponibilité, `ocho_svc::flush()`, `Frame::releaseBuffers()`, `setCurrentTool(id)`, puis `tool(id).menu->optionsMenu()`)
  - `void ui::setCurrentTool(ToolId)` / `ToolId ui::currentTool()` (contexte de l'outil, lu par les menus de la Task 13 ; `Settings` par défaut)

- [ ] **Step 1 : `FnTapPress`.** Dans `handleSpecialKeys` : à l'appui sur Fn, mémoriser `fnAlone = true`. Toute autre touche pressée pendant ce temps met `fnAlone = false`. Au relâchement, si `fnAlone` est vrai, `FnTapPress = true` et `AnyKeyPress = true`. Les combinaisons Fn+touche existantes ne changent pas.
- [ ] **Step 2 : `drawOcho`.** Palette RGB565 tirée des Global Constraints. Couleurs des prises : PLUG0+i = couleur de l'outil i, PULSE = `lerp565(couleur, blanc, 160)`, PLUG_OFF = `#2a2a33`, CABLE = `#1a1430`, PRONG = `#8a93a6`, RIM_DIM = `#5a3f7a`, EYE_SHUT = `#5a4a1f`, CHARGE = `#58e08f`. Mise à l'échelle par `fillRect(scale×scale)`.
- [ ] **Step 3 : Écran d'accueil** (mise en page en pixels réels, sur la base de `ocho-v1.html`) :
  - fond violet nuit, barre de statut ;
  - Ocho ×3 en (4, 16) ;
  - colonne droite à partir de x = 106 :
    - bulle (y = 18, largeur 130, 2 lignes en police S, dégradé `#ffd34d → #ffb86b`, texte `#2a1a00`) ;
    - `OCHO · niv. N · <état>` en (106, 60), police M (« OCHO » en `#ffd34d`) ;
    - jauges « Humeur » (y = 78, `#b26bff → #ff5ca8`) et « XP » (y = 96, `#5ef2ff → #58e08f`), largeur 128 ;
  - barre d'aide : `OK Outils`, `S N L … Raccourcis`, `Fn Stats`.
  - Libellés d'état : Idle « aux aguets », Hunting « en chasse », Satisfied « repu », Bored « s'ennuie », Sulking « boude », Sleeping « dort », Charging « se recharge », LevelUp « évolue ».
  - Animation à environ 20 i/s (`Frame::render` toutes les 50 ms), avec `ocho_svc::update()` dans la boucle.
  - Touches : OK → ring ; lettre d'un outil → `launchTool` ; `FnTapPress` → stats ; inactivité gérée par le powerSave existant.
- [ ] **Step 4 : Écran de stats.** Niveau, XP actuel / prochain niveau, humeur, et compteur par radio (8 lignes en police S, pastille de couleur), avec Esc pour revenir.
- [ ] **Step 5 : `bootSplash`.** ≤ 1,5 s : Ocho apparaît (liseré de RIM_DIM vers RIM), avec « OCHO » en police XL. Toute touche passe l'animation. La réplique de détection du cap est déposée dans la bulle de l'accueil.
- [ ] **Step 6 : `runShell`.** Boucle accueil ↔ ring ↔ outil. Au retour d'un outil, revenir à l'écran d'où il a été lancé (accueil ou ring).
- [ ] **Step 7 : Compiler.** `SUCCESS`.
- [ ] **Step 8 : Commit.** `feat(ui): Ocho home, stats, boot splash and Fn tap`
- [ ] **Step 9 : Point de contrôle (utilisateur).**
  - Ocho s'anime sans scintillement et cligne.
  - Les prises suivent le cap branché.
  - `S` ouvre Sub-GHz si le Cap RF est branché ; sinon, un message en français s'affiche.
  - Fn tapée seule ouvre les stats.
  - Fn+touche fonctionne comme avant.

---

### Task 12 : Menu des outils « tentacules »

**Files:**
- Create: `src/ui/ring.cpp` (déclaré dans `shell.h`)

**Interfaces:**
- Consumes : `ocho::arcSlot`, `ocho::tween`, `ui::drawToolIcon`, `ui::drawOcho`, `ui::tool`, `ui::toolAvailable`
- Produces : `ui::ToolId ui::ringScreen(ToolId initial)` (renvoie `ToolId::Count` sur Esc)

- [ ] **Step 1 : Implémenter**, d'après `tools-menu.html` option C :
  - fond violet nuit, barre de statut ;
  - Ocho ×1 centré en bas (x = 104, y = 104, rogné par l'écran) ;
  - pour chaque offset −3..3 : `arcSlot(offset − animPhase)`, puis une ligne de tentacule (`drawWideLine`, épaisseur 1, ou 2 pour la sélection) depuis (120 + 3·offset, 118) jusqu'au bord de l'icône. Couleur `#b26bff` à alpha ≈ 35 %, ou couleur de l'outil pour la sélection ;
  - icône pleine avec halo (cercle de rayon + 3 à la couleur ×0,4) pour la sélection, translucide sinon ;
  - outil indisponible : icône grisée et nom suivi de « (cap absent) » ;
  - nom de l'outil en police L centré à y = 70, description en police S à y = 86 (tronquée avec `ellipsize`).
  - ← → : rotation animée sur 160 ms avec `tween` et bouclage circulaire sur 9 outils.
  - OK : renvoie l'outil. Esc : renvoie `Count`. Lettre : renvoie directement l'outil.
- [ ] **Step 2 : Brancher** dans `runShell` : OK sur l'accueil → `ringScreen` → `launchTool`.
- [ ] **Step 3 : Compiler.** `SUCCESS`.
- [ ] **Step 4 : Commit.** `feat(ui): tentacle tools ring`
- [ ] **Step 5 : Point de contrôle (utilisateur).** La rotation est fluide, le tentacule sélectionné s'allume et les lettres fonctionnent.

---

### Task 13 : `loopOptions` modernisé — tuiles et listes

**Files:**
- Create: `src/ui/tile_menu.cpp`, `src/ui/pill_list.cpp` (déclarés dans `src/ui/menus.h`)
- Modify : `src/core/display.cpp` (`loopOptions` vers la ligne 545 : déléguer le rendu et la navigation ; supprimer les branches `MENU_TYPE_MAIN`, grille, carrousel et tactile devenues mortes, ainsi que `drawSubmenu` et `drawOptions` si plus aucun appelant)

**Interfaces:**
- Consumes : `ocho::tileMove`, `ocho::scrollFirstRow`, `ocho::listFirst`, `ocho::ellipsize`, `ocho::tween`, widgets, `ui::currentTool()` (contexte posé par `launchTool`)
- Produces :
  - `int ui::runTileMenu(std::vector<Option>& opts, const char* title, int index)`
  - `int ui::runPillList(std::vector<Option>& opts, const char* title, int index, bool letterShortcuts, uint16_t pageJump)`

Les deux fonctions respectent le contrat existant de `loopOptions` : elles renvoient l'index choisi après avoir exécuté `opts[i].operation()`, ou −1 sur Esc. Elles honorent `enabled`, `hover` (si `hover(ptr, true)` dessine, on n'écrase pas) et `hasColor/color`.

- [ ] **Step 1 : `runTileMenu`** (`MENU_TYPE_SUBMENU`), d'après `submenu.html` option B :
  - en-tête : icône et nom de l'outil courant, puis `› title` ;
  - grille de 3 colonnes de tuiles 74×48 (écart 4, zone y = 18..118), 2 rangées visibles, défilement par rangée animé sur 140 ms ;
  - tuile choisie pleine à la couleur de l'outil, avec halo ; les autres à 10 % ;
  - libellé en police S sur 2 lignes maximum (`wrap`) ;
  - les options dont le libellé est « Back » ou « Retour » sont **masquées**, puisque Esc joue ce rôle ;
  - barre d'aide `↑↓←→ choisir`, `OK lancer`, `Esc retour`.
- [ ] **Step 2 : `runPillList`** (`MENU_TYPE_REGULAR` et le reste), d'après `submenu.html` option A :
  - lignes de 18 px, 5 visibles, pastille arrondie qui glisse sur 120 ms, libellé en police M tronqué ;
  - raccourcis par lettre et sauts de page conservés ;
  - libellé long de l'option choisie qui défile horizontalement (remplace `displayScrollingText`).
- [ ] **Step 3 : Faire de `loopOptions` un simple aiguillage** vers ces deux fonctions. Avant de lancer `operation()`, appeler `Frame::get().releaseBuffers()` puis le recréer au retour.
- [ ] **Step 4 : Compiler.** `SUCCESS`. Puis `grep -n "MENU_TYPE_MAIN" -r src` ne doit plus trouver que la définition du `#define` (ou rien du tout).
- [ ] **Step 5 : Commit.** `feat(ui): tile and pill-list menus behind loopOptions`
- [ ] **Step 6 : Point de contrôle (utilisateur).** Parcourir chaque outil : tuiles colorées, Esc qui remonte d'un niveau, listes WiFi et fichiers `.sub` lisibles, rien n'est cassé fonctionnellement.

---

### Task 14 : Dialogues, messages, progression et saisie de texte

**Files:**
- Create: `src/ui/dialogs.cpp`, `src/ui/text_input.cpp` (déclarés dans `src/ui/menus.h`)
- Modify : `src/core/display.cpp` (`displayRedStripe` l.195, `displayMessage` l.250, `displayError/Warning/Info/Success/TextLine` vers la l.347, `progressHandler` l.911), `src/core/mykeyboard.cpp` (`generalKeyboard` l.459 : rendu seulement, la logique des touches est conservée)

**Interfaces:**
- Consumes : widgets, polices, `ocho::wrap`
- Produces :
  - `enum class ui::Tone { Success, Error, Warning, Info, Neutral };`
  - `void ui::toast(Tone, const String& txt, bool waitKey)`
  - `int8_t ui::choice(const char* msg, const char* l, const char* c, const char* r, uint16_t accent)`
  - `void ui::progress(int done, size_t total, const String& msg)`
  - `String ui::textInput(...)`, avec la même signature que `generalKeyboard`

- [ ] **Step 1 : Toasts.** Carte arrondie centrée (200×60, rayon 10) sur un fond assombri. Bordure et icône selon le ton : Success `#58e08f`, Error `#ff5ca8`, Warning `#ffd34d`, Info `#5ef2ff`. Texte en police M sur 3 lignes maximum. Entrée animée (glissement de 8 px, 120 ms). Les `displayX` existants appellent `toast`, avec les mêmes sémantiques `waitKeyPress`.
- [ ] **Step 2 : `choice`.** Mêmes valeurs de retour que `displayMessage`. Boutons en capsules, ← → pour choisir, OK pour valider. Libellés par défaut en français quand l'appelant passe "Yes"/"No"/"Ok"/"Cancel" : « Oui », « Non », « OK », « Annuler ».
- [ ] **Step 3 : `progress`.** Barre en dégradé, couleur de l'outil courant, pourcentage en police S.
- [ ] **Step 4 : Saisie de texte.** Champ arrondi en haut, compteur de caractères, aide « Entrée valider · Esc annuler ». La saisie au clavier physique du Cardputer est conservée. La saisie des caractères accentués n'est **pas** requise, car le clavier n'en produit pas ; leur affichage, lui, doit être correct.
- [ ] **Step 5 : Compiler.** `SUCCESS`.
- [ ] **Step 6 : Commit.** `feat(ui): modern dialogs, progress and text input`

---

### Task 15 : Brancher l'XP d'Ocho dans les modules

**Files:**
- Modify (un appel `ocho_svc::award(ocho::Event::X)` au point exact de réussite) :
  - `src/modules/rf/rf_scan.cpp` : `RFScan::add_capture()` (l.480, si ajouté) → `SubGhzCapture` ; `rf_scan()` (l.1081, en fin de balayage) → `SubGhzScan` ;
  - `src/modules/rf/rf_send.cpp` : `sendRfCommand()` (l.391) → `SubGhzReplay` ;
  - `src/modules/NRF24/nrf_spectrum.cpp` (démarrage du scan) → `Nrf24Scan` ; `nrf_mousejack.cpp` (appareil trouvé) → `Nrf24Find` ;
  - `src/modules/lora/LoRaRF.cpp` (traitement d'un paquet après `loraPacketReceived`) → `LoraPacket` ;
  - `src/modules/gps/` (premier fix valide d'une session) → `GpsFix` ;
  - fin d'un scan WiFi (`src/core/wifi/` ou `src/modules/wifi/ap_info.cpp`) → `WifiScan` ;
  - `src/modules/wifi/sniffer.cpp` (handshake complet enregistré, vers la l.315) → `WifiHandshake` ;
  - fin d'un scan BLE (`src/modules/ble/`) → `BleScan` ;
  - `src/modules/ir/custom_ir.cpp` : `sendIRCommand()` (l.288) et `txIrFile()` (l.74) → `IrSend` ;
  - `src/modules/ir/ir_read.cpp` (code enregistré) → `IrCapture` ;
  - `src/modules/badusb_ble/ducky_typer.cpp` : fin d'exécution d'un script → `BadUsbRun`.
- Test : compilation, puis vérification matérielle

**Interfaces:**
- Consumes : `ocho_svc::award` (Task 10)

- [ ] **Step 1 : Ajouter les appels.** Un appel par point de réussite, jamais dans une boucle qui se répète à chaque trame (par exemple, une seule fois par handshake). `award` ne fait qu'incrémenter un compteur atomique.
- [ ] **Step 2 : Compiler.** `SUCCESS`.
- [ ] **Step 3 : Commit.** `feat(ocho): award XP from real tool actions`
- [ ] **Step 4 : Point de contrôle (utilisateur).**
  - Faire une capture Sub-GHz, puis revenir à l'accueil : Ocho passe en « repu », l'XP a monté et la bulle réagit.
  - Redémarrer : l'XP est conservée.

---

### Task 16 : Vérification finale de la coquille

- [ ] **Step 1 : Tests natifs complets.** `docker compose run --rm platformio_build pio test -e native` → 0 échec.
- [ ] **Step 2 : Build cible.** → `SUCCESS`. Comparer RAM et Flash à la référence de la Task 0 et les noter dans le message de commit.
- [ ] **Step 3 : Contrôles statiques.**
  - `grep -rn "fillScreen" src/ui` → aucun appel direct sur `tft` (seulement sur des sprites).
  - `grep -rnP "[\x{1F300}-\x{1FAFF}]" src` → aucun emoji.
- [ ] **Step 4 : Recette utilisateur sur l'appareil**, avec les deux caps et sans cap. Cocher chaque point du §2 « Objectifs » de la spec qui relève du Plan 1 : accueil Ocho, ring, tuiles, listes, dialogues, raccourcis, détection, progression.
- [ ] **Step 5 : Commit** des ajustements éventuels. `chore: shell verification`
