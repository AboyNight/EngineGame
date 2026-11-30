# Architecture AETHER ENGINE

## Vue d'ensemble

```
+---------------------+     JSON lines (stdin/stdout)     +------------------+
|   Éditeur (Python)  | <-------------------------------> |  aether_viewport |
|  pygame, 4 zones    |   load/save/entities/set_entity   |  (C++, moteur)   |
|  Outliner/Inspector |   add/delete/duplicate/pick/play  |  scène + rendu + |
|  Content/Editors    |   tick/frame/stats                |  physique + VM   |
+---------------------+                                   +------------------+
        |                                                         |
        | projets = dossiers sur disque                    librairie `aether`
        | Scenes/*.ascene                                  (scene, assets, render,
        | Scripts/*.py                                      physics, script,
        | Blueprints/*.abp                                  blueprint, gameplay)
        +----------------------------------------------------------+
                                            |
                                   aether_cli : render / simulate /
                                   validate / package
```

Deux principes structurants :

1. **Un seul moteur, deux clients.** L'éditeur et le jeu embarqué utilisent la
   même librairie `aether` via le même process runtime (`aether_viewport`).
   Ce que le viewport affiche est exactement ce que le jeu rend.
2. **Composants sérialisés par réflexion.** Chaque composant décrit ses
   propriétés via `visit(PropVisitor&)` (engine/scene/Components.h). L'Inspector
   de l'éditeur, la sérialisation JSON, la sauvegarde et les presets utilisent
   ce même contrat : ajouter une propriété = elle apparaît partout.

## Modules

- `engine/core` : maths (Vec3/Mat4/Quat, bruit fbm déterministe), log, temps.
- `engine/scene` : `Scene` (entités, composants, sérialisation `.ascene`), 13
  types de composants (MeshRenderer, Light, Sun, Sky, Clouds, Fog, Terrain,
  Water, Camera, RigidBody, CharacterController, Script, Blueprint, Wind).
- `engine/assets` : AssetDatabase (scan disque, métadonnées), MeshLibrary
  (primitives builtin:cube/sphere/plane/cone/cylinder + OBJ), matériaux.
- `engine/render` : `SoftwareRenderer` (rasterizer CPU : sky, nuages, fog,
  shadow map, eau, gizmos, modes de rendu, profils qualité Low→Ultra).
- `engine/physics` : `PhysicsWorld` (broadphase/narrowphase AABB, intégration,
  collisions analytiques terrain, character controller, triggers, events).
- `engine/script` : `ScriptRuntime` (CPython embarqué, module pont
  `aether_host`, API `self.engine`, hot reload par re-attach, erreurs isolées).
- `engine/blueprint` : `Blueprint` (JSON .abp) + `BlueprintVM` (exec + data
  pins, timers, edges clavier, debug des nodes exécutés).
- `engine/gameplay` : `GameRuntime` (orchestration tick scripts → blueprints →
  input → physique → rendu), `SaveSystem` (slots .asave sur disque).

## Protocole éditeur ↔ moteur

L'éditeur lance `aether_viewport <projectRoot>` et parle en JSON lines :
`load`, `save`, `entities`, `set_entity`, `add_entity`, `delete_entity`,
`duplicate_entity`, `pick`, `pickbuf`, `camera`, `view`, `frame` (header JSON +
RGB brut), `play/pause/stop`, `tick`, `look`, `stats`, `screenshot`, `quit`.
Le client Python (`tools/editor/aether_editor/vpclient.py`) est synchrone et
surveille la mort du process. En Play, `stop` restaure un snapshot mémoire de
la scène pris au début du play (les modifications non sauvegardées sont
préservées) — repli sur relecture disque sinon.

## Décisions clés

- **Python embarqué (CPython), pas un interpréteur maison** : compatibilité
  écosystème, API stable via un pont minimal (`aether_host`) ; les scripts
  tournent dans le process moteur, les erreurs sont capturées par script.
- **Blueprints = JSON versionné + VM déterministe** : facilement diffable,
  debuggable (liste des nodes exécutés par tick), extensible (ajouter un node =
  une branche dans la VM + une entrée de palette éditeur).
- **Rendu logiciel en v0.1** : zéro dépendance GPU → tourne partout, testable
  en CI headless, base de comparaison pixel-exacte. La couche `RenderSettings`
  (modes, profils qualité) est déjà la surface d'API qu'utilisera le backend
  Vulkan prévu.
- **nlohmann/json et stb en third_party** (vendored, licences dans
  docs/LICENSES.md) : zéro gestionnaire de paquets, builds reproductibles.
