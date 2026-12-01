# Ocho — Plan 1 : vérifications utilisateur et reports vers le Plan 2

Plan 1 (`2026-11-30-ocho-shell.md`) est terminé sur la branche `ocho-ui` : 60 tests natifs au vert, build OK (RAM 39,6 %, Flash 47,1 % contre 53,6 % au départ).

## À vérifier sur l'appareil (yeux humains)

1. **Accueil Ocho** : allure « Ombre » (pas mignon), clignement, ondulation, prises qui suivent le cap branché, bulle et jauges, fluidité (~30 i/s mesurées).
2. **Écran à 40 MHz** : aucune corruption ni scintillement. Si corruption, repasser `SPI_FREQUENCY` à 27 MHz dans `boards/m5stack-cardputer/m5stack-cardputer.ini`.
3. **Touche Fn seule** → stats ; Fn+touche fonctionne comme avant.
4. **Lettres** S N L G W B I U → outil direct ; outil sans son cap → message français.
5. **OK** → menu tentacules : rotation fluide, tentacule allumé, « (cap absent) » sur les outils indisponibles.
6. **Tuiles et listes** dans chaque outil : lisibilité, accents, Esc.
7. **Dialogues** : messages colorés, confirmation Oui/Non, saisie de texte (Esc physique `` ` `` annule sans fermer le menu parent).
8. **XP** : une capture Sub-GHz ou un envoi IR fait réagir Ocho (« repu ») et l'XP survit à un redémarrage.
9. **Polices** : présence des flèches, « … », « • » (sinon carré).

## Fait au Plan 2 (`2026-12-01-ocho-plan2.md`, branche `ocho-plan2`)

- ✅ **Esc dans les outils** : chaque outil est en 2 niveaux (catégories → actions) ; Esc remonte d'un cran et une action rend la main aux tuiles, plus à l'accueil.
- ✅ **Écrans d'action** : cadre commun `ui::ActionScreen` + mini-Ocho « En chasse », appliqué à l'écran de capture Sub-GHz. Les autres écrans gardent leur mise en page (voir « reste » ci-dessous).
- ✅ **Traduction française** des écrans et messages de tous les modules (Sub-GHz, NRF24, LoRa, GPS, WiFi, BLE, IR, BadUSB, Réglages, sélecteur de fichiers).
- ✅ **Heure GPS** comme source fiable (priorité NTP > GPS > manuel) ; « Endormi » conditionné à une horloge connue.
- ✅ **Clavier AZERTY** : « é » et les accents produisent de l'UTF-8 correct.
- ✅ « Set Minute »/« Heure » en listes ; éditeurs de broches radio masqués ; app de démarrage « Clock » retirée ; apps de démarrage soumises au contrôle de cap.
- ✅ Répliques d'Ocho harmonisées au vouvoiement ; gardes de lot XP réentrantes.

## Reste pour un futur plan

- **Refonte visuelle complète des écrans d'action** : seul l'écran de capture Sub-GHz est passé sur le cadre Ocho. Les autres écrans d'action et les vidages d'infos sont traduits mais gardent leur mise en page héritée (≈ 612 appels `drawMainBorder`/`padprintln`/`tft.print`).
- **BLE Suite** : les chaînes profondes des chaînes d'exploit restent en anglais (centaines de libellés) ; `karma_attack` : écran de stats avancées partiellement en anglais.
- **Barre de statut** : puces grisées qui disparaissent faute de place ; batterie et puces rafraîchies toutes les 10 s ; chevauchement d'une colonne entre les prises 0/1 et 4/5 du sprite (cosmétique, à corriger à l'œil).
- **Bug de démarrage pré-existant (hors Plan 2)** : plantage intermittent (~1 boot sur 4), `Guru Meditation` dans `esp_intr_alloc`/`gpio_isr_register`, causé par `attachInterruptArg(pin 11)` pour le clavier TCA8418 (`boards/m5stack-cardputer/interface.cpp`). L'appareil redémarre seul. Correctif risqué (chemin clavier) : à faire à part.
- **Sonde CC1101** : lecture brute du registre VERSION peu fiable ; détection via l'horloge GDO0 (SmartRC fonctionne). La sonde SX1262 pulse GPIO3 (RST) quand GDO0 ne bat pas.
- Commandes série et UI peuvent encore se croiser sur les compteurs de lot ; pas de délai anti-farm sur les rescans WiFi.
- `satisfiedLineFor(radio)` (réplique par radio) non implémenté — embellissement, pas un défaut.
