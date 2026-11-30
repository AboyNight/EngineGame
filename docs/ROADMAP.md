# Roadmap AETHER ENGINE — état honnête par système

Légende : **Réel** (implémenté et testé) · **Simplifié** (existe, limité,
documenté comme tel) · **Absent** (architecture prévue seulement).

## Moteur

| Système | État | Détail |
|---|---|---|
| Scènes / entités / composants | Réel | JSON `.ascene`, 14 composants, réflexion partagée avec l'Inspector |
| Undo/redo transformations | Réel | snapshot/restore + redo, testé |
| Auto-save / crash recovery | Simplifié | logs + validation ; pas encore de dumps périodiques |
| Profiler | Simplifié | stats rendu (triangles, draw calls, ms) ; pas de profiler CPU détaillé |

## Rendu

| Système | État | Détail |
|---|---|---|
| Rasterizer CPU (lit/unlit/wire/matériaux/lighting) | Réel | testé, modes + profils Low→Ultra |
| Ombres dynamiques | Réel | shadow map directionnelle, seuil qualité |
| Terrain génératif + auto-paint | Réel | fbm déterministe, 4 couches pente/altitude |
| Ciel atmosphérique + soleil + cycle jour/nuit | Réel | direction/couleur pilotés par l'heure |
| Nuages | Simplifié | layer rendu + assombrissement de la scène, pas volumétriques |
| Brouillard | Simplifié | analytique (densité, hauteur, anisotropie) ; volumétrique absent |
| Eau | Simplifié | vagues, transparence, réflexion, foam ; pas de flottabilité physique |
| Vulkan / GPU | Absent | prochaine étape majeure (l'API RenderSettings est prête) |
| GI type Lumen, virtualisation type Nanite | Absent | objet roadmap long terme |
| Post-processing (bloom, DoF, motion blur...) | Absent | seul le tone mapping/exposure simple existe |
| LOD auto / culling occlusion / streaming mesh | Absent | frustum culling basique présent |

## Gameplay

| Système | État | Détail |
|---|---|---|
| Character controller (marche/course/saut/1re-3e pers.) | Réel | testé, presets FPS/TPS |
| Physique rigide + triggers + events | Réel | statique/dynamique/cinématique, testé |
| Python gameplay + hot reload | Réel | CPython embarqué, erreurs isolées par script |
| Blueprints exécutables + debug | Réel | VM par tick, nodes listés dans SCRIPTING_API |
| Sauvegardes disque | Réel | slots `.asave`, testé |
| Packaging autonome (Linux/Windows) | Réel | dossier exporté + player pygame + scripts .sh/.bat |
| Véhicules | Absent | |
| IA (behavior trees, navmesh, perception) | Absent | |
| Animation squelettale, Sequencer | Absent | (pas de squelette en v0.1) |
| UI de jeu (HUD, widgets) | Absent | |
| World Partition / streaming | Absent | |
| Audio | Absent | |

## Éditeur

| Système | État | Détail |
|---|---|---|
| Outliner, Inspector auto-généré, Content Browser | Réel | synchronisés avec le process moteur |
| Play/pause/stop sans perte | Réel | snapshot mémoire au début du play |
| Éditeurs Script/Blueprint/Matériau | Réel | Material = presets de paramètres, pas de graph node-based |
| Project Manager + 6 templates | Réel | chaque template écrit de vrais fichiers |
| Gizmos 3D | Simplifié | translation ; rotation/scale via Inspector ; pas de snapping sommets |
| Import OBJ avec miniatures | Simplifié | OBJ supporté ; miniatures non générées |
| Sculpte terrain (raise/lower/paint...) | Absent | le terrain est paramétrique (seed/résolution) |

## Prochaines étapes proposées (dans l'ordre)

1. Backend GPU (Vulkan) en gardant le rasterizer CPU comme fallback/tests.
2. Post-processing + matériaux complets (PBR).
3. Gizmos complets + sculpture de terrain + import GLTF.
4. Audio 2D/3D + UI de jeu minimale.
5. Animation squelettale + state machine.
6. IA behavior trees + navigation.
