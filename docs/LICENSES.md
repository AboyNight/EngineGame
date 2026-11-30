# Licences

## Code du moteur, de l'éditeur et de la démo

AETHER ENGINE (dossiers `engine/`, `apps/`, `tools/`, `tests/`, `demo/`) :
écrit pour ce projet, sans code copié de moteurs tiers. Choix de licence
recommandé : MIT (à placer par le propriétaire du dépôt).

## Bibliothèques tierces vendues (third_party/)

| Bibliothèque | Fichiers | Licence |
|---|---|---|
| nlohmann/json | `third_party/nlohmann/json.hpp` | MIT (copyright Niels Lohmann) |
| stb | `third_party/stb_image.h`, `stb_image_write.h` | Domaine public / MIT (Sean Barrett) |

Deux bibliothèques, deux licences permissives : utilisables dans des jeux
commerciaux fermés sans obligation de diffusion du code source.

## Dépendances système (non vendues)

| Dépendance | Usage | Licence |
|---|---|---|
| CPython (libpython) | scripting embarqué | PSF License (permissive) |
| SDL2 | fenêtrage/événements (éditeur, player) | zlib License (permissive) |
| pygame | éditeur + player packagé | LGPL (lien dynamique, compatible usage commercial) |

À vérifier avant un premier passage GPU : Vulkan Headers/Loader (Apache-2.0),
et tout futur module (ex. physique Jolt : MIT) — tous deux compatibles avec
un moteur propriétaire.
