# AETHER ENGINE v0.1

Moteur de jeu 3D modulaire en C++17, avec éditeur intégré, scripting Python et
Blueprints visuels **réellement exécutés** à l'exécution. Rendu 3D logiciel
temps réel (type rasterizer maison), physique 3D, terrain génératif, ciel/soleil/
nuages/brouillard/eau, sauvegardes disque, packaging de jeu autonome.

> **Honnêteté d'abord** : v0.1 est un vrai moteur **fonctionnel mais modeste**.
> Le rendu est un rasterizer CPU (pas de GPU/Vulkan encore), les scènes tiennent
> dans quelques dizaines d'entités, et beaucoup de systèmes listés comme « AAA »
> n'existent qu'en version simplifiée. Voir `docs/ROADMAP.md` pour l'état exact
> de chaque système (réel / simplifié / absent).

## Ce qui marche vraiment aujourd'hui (vérifié par tests automatisés)

- **Éditeur** (Python/pygame) : World Outliner, Viewport 3D connecté à un
  processus moteur persistant, Inspector généré automatiquement depuis les
  composants, Content Browser reflétant le disque, undo/redo, play/pause/stop
  sans perdre les modifications, éditeurs Script / Blueprint / Matériau,
  Project Manager avec 6 templates réels.
- **Moteur** : scènes JSON (`.ascene`), entités + composants sérialisés,
  rendu lit/unlit/wireframe/matériaux/éclairage, ombres (shadow map), terrain
  génératif avec auto-paint (sable/herbe/roche/neige), soleil avec cycle
  jour/nuit, ciel atmosphérique, nuages, brouillard, eau, vent.
- **Physique** : rigid bodies statiques/dynamiques/cinématiques, gravité,
  friction, restitution, triggers, character controller jouable (marche,
  course, saut, 1re/3e personne).
- **Python** : scripts attachés aux objets, exécutés par le moteur (CPython
  embarqué), API `self.engine` (find, spawn, distance, raycast, save_game…),
  erreurs reportées sans casser le jeu.
- **Blueprints** : graphe JSON `.abp`, VM exécutée chaque tick (events,
  branch, loops, move/rotate/spawn/destroy, save/load), debug des nodes
  exécutés visible dans l'éditeur.
- **Sauvegardes** : `save_game("slot_01")` / `load_game` écrivent et relisent
  réellement des fichiers sur disque.
- **Build & export** : `aether_cli package` produit un dossier autonome avec
  binaire runtime + assets + `run_game.sh` / `run_game.bat` + player pygame,
  indépendant de l'éditeur.

## Démarrage rapide

### Windows (3 scripts à la racine)

| Script | Rôle |
|---|---|
| `install.bat` | installe tout ce qu'il faut (Git, CMake, VS Build Tools C++, Python + pygame) puis compile le moteur |
| `run_editor.bat` | lance l'éditeur 3D (compile d'abord si nécessaire) |
| `make_exe.bat` | exporte AETHER_DEMO en jeu autonome dans `export\AETHER_DEMO_GAME` (lanceur `run_game.bat` + moteur `bin\aether_viewport.exe`) et propose de le lancer |

Double-cliquez `install.bat` une fois, puis `run_editor.bat` pour créer.

### Linux / macOS

```bash
# Dépendances : cmake >= 3.16, C++17, Python 3 dev, pygame (éditeur)
cmake -B build -DCMAKE_BUILD_TYPE=Release
cmake --build build -j

# Lancer l'éditeur (ouvre un Project Manager)
python3 tools/editor/aether_editor/__main__.py

# Ou directement en ligne de commande :
./build/aether_cli render --scene demo/AETHER_DEMO/Scenes/main.ascene --out frame.png
./build/aether_cli simulate --scene demo/AETHER_DEMO/Scenes/main.ascene --seconds 5
./build/aether_cli validate demo/AETHER_DEMO
./build/aether_cli package demo/AETHER_DEMO /tmp/mon_jeu

# Tests
./build/aether_tests
SDL_VIDEODRIVER=dummy python3 tools/editor/smoke_test.py
```

## Le projet de démonstration : AETHER_DEMO

`demo/AETHER_DEMO` est une scène complète jouable : terrain 300 m, soleil
16 h 30, ciel, nuages, brouillard, vent, lac, village de 3 maisons avec
collision, porte ouvrable (Blueprint `E`), moulin aux bras animés (Blueprint),
cristal interactif (Python : détection du joueur, spawn d'étincelle,
sauvegarde disque), caisse physique dynamique, personnage jouable + caméra.

Ouvrez-le dans l'éditeur (Project Manager → parcourir → `demo/AETHER_DEMO`),
appuyez sur **Play**, déplacez-vous (ZQSD/WASD + flèches), sautez (Espace),
courez (Maj), ouvrez la porte (E maintenu), touchez le cristal. Modifiez
n'importe quoi dans l'éditeur, relancez : tout est relu depuis le disque.

## Layout du dépôt

```
engine/        Bibliothèque noyau (scene, assets, render, physics, script,
               blueprint, gameplay, core)
apps/          aether_cli (render/simulate/validate/package),
               aether_viewport (process moteur pilotable en JSON lines),
               aether_player (runtime standalone natif)
tools/editor/  Éditeur Python/pygame + smoke test
tools/make_demo.py  Régénère demo/AETHER_DEMO
tests/         44 tests C++ (core, scene, assets, render, physics, script,
               blueprint, runtime)
demo/          AETHER_DEMO
docs/          ARCHITECTURE, ROADMAP, SCRIPTING_API, LICENSES
third_party/   nlohmann/json (MIT), stb (PD/MIT)
```

## Statut & limites connues (v0.1)

- Rendu **CPU logiciel** : quelques dizaines de milliers de triangles par frame
  confortablement ; pas d'API graphique GPU encore (Vulkan prévu, voir ROADMAP).
- L'éditeur affiche le rendu du moteur réel, mais l'interaction gizmos 3D est
  basique (translation ; snapping sommet/surface non implémenté).
- Blueprints : sous-ensemble de nodes (voir SCRIPTING_API), pas encore
  d'Animation Blueprint ni d'UI Blueprint.
- Véhicules, IA (behavior trees), Sequencer, UI Designer, World Partition,
  Material Graph node-based : **absents** en v0.1 — l'architecture est prête
  (composants, assets, VM) mais ne prétendez pas le contraire.
- Fuite résiduelle d'allocations CPython à l'arrêt du runtime (non bloquante,
  détectée par ASan) ; le runtime tourne dans un seul process, l'éditeur et le
  jeu sont des process séparés.
