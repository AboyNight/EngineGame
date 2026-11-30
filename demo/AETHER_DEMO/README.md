# AETHER DEMO

Projet de demonstration pour AETHER ENGINE.

## Contenu reel de la scene `Scenes/main.ascene`

- Environnement : Sun (16 h 30), Sky, Clouds, Fog, Wind, Lake (composant Water).
- Terrain 300 m generatif (auto-paint sable/herbe/roche/neige) + colliders.
- Village : 3 maisons (collision statique), une porte ouvrable (Blueprint),
  un moulin dont les bras tournent (Blueprint).
- Props : Cristal interactif (Python, spawn + sauvegarde), caisse physique dynamique.
- Player : CharacterController natif + script Python `Scripts/player.py`.

## Lancer

- Depuis l'editeur : Play (deplacement ZQSD/WASD + fleches, Espace, Maj, E = porte).
- Sans editeur : `python3 demo_player.py` apres un `aether_cli package`.

## Modifications -> effet reel

Editez `Scenes/main.ascene` dans l'editeur (terrain, lumières, positions),
les scripts et les Blueprints, relancez : tout est relu depuis le disque.
