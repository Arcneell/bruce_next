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

## Reporté au Plan 2

- **Esc dans les outils** : depuis un sous-sous-menu ou après une action, Esc ramène parfois à l'accueil au lieu des tuiles de l'outil. À corriger avec la réorganisation des outils en 2 niveaux (spec §5.2).
- Réorganisation des menus de chaque outil (2 niveaux), écrans d'action redessinés avec mini-Ocho « En chasse » (§5.4), traduction française complète des modules.
- **Heure GPS** comme source d'heure fiable pour Ocho (spec §9 ; gestion fuseau horaire et heure d'été nécessaire).
- **Sonde CC1101** : la lecture brute du registre VERSION est peu fiable sur le module de l'utilisateur. La détection repose sur l'horloge GDO0, et la bibliothèque SmartRC fonctionne (`cc1101 Connection OK`). La sonde SX1262 pulse encore GPIO3 (RST) quand GDO0 ne bat pas, et le rôle de GPIO3 sur le Cap RF n'est pas documenté.
- **Clavier AZERTY** : « é » saisi comme « Ã » (octet 0xC3), défaut antérieur à prioriser.
- « Set Minute » affiché en 60 tuiles (devrait être une liste avec saut de page). Éditeurs de broches CC1101/NRF24/LoRa/GPS écrasés par la détection (à masquer). Menu W5500 et app de démarrage « Clock » orphelins. Les apps de démarrage contournent le contrôle de cap.
- Barre de statut : puces grisées qui disparaissent faute de place. Batterie et puces rafraîchies toutes les 10 s seulement. Chevauchement d'une colonne entre les prises 0/1 et 4/5 du sprite.
- Gardes de lot XP non réentrantes. Commandes série et UI peuvent se croiser sur les compteurs de lot. Pas de délai anti-farm sur les rescans WiFi.
- Répliques d'Ocho : mélange vouvoiement / tutoiement à harmoniser.
