"""Generate the AETHER DEMO project into demo/AETHER_DEMO.

Run from the repo root:  python3 tools/make_demo.py
"""
import json
import math
import os
import sys

ROOT = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
DEMO = os.path.join(ROOT, "demo", "AETHER_DEMO")

# --- exact replication of the engine terrain noise (engine/core/Math.h) -------


def hash11(n):
    x = math.sin(n) * 43758.5453123
    return x - math.floor(x)


def hash21(x, y):
    return hash11(x * 127.1 + y * 311.7)


def lerpf(a, b, t):
    return a + (b - a) * t


def value_noise(x, y):
    xi, yi = math.floor(x), math.floor(y)
    xf, yf = x - xi, y - yi
    u = xf * xf * (3 - 2 * xf)
    v = yf * yf * (3 - 2 * yf)
    a, b = hash21(xi, yi), hash21(xi + 1, yi)
    c, d = hash21(xi, yi + 1), hash21(xi + 1, yi + 1)
    return lerpf(lerpf(a, b, u), lerpf(c, d, u), v)


def fbm(x, y, octaves=5):
    amp, freq, s, norm = 0.5, 1.0, 0.0, 0.0
    for _ in range(octaves):
        s += amp * value_noise(x * freq, y * freq)
        norm += amp
        freq *= 2.0
        amp *= 0.5
    return s / norm


SIZE, RES, MAXH, SEED, NSCALE = 300.0, 64, 10.0, 7, 1.6


def terrain_h(wx, wz):
    u = min(max((wx + SIZE / 2) / SIZE, 0.0), 0.9999)
    w = min(max((wz + SIZE / 2) / SIZE, 0.0), 0.9999)
    return fbm(u * NSCALE + SEED * 13.7, w * NSCALE + SEED * 7.3, 5) * MAXH


def entity(name, folder, pos, comps, rot=(0, 0, 0), scale=(1, 1, 1)):
    return {"name": name, "folder": folder,
            "transform": {"position": list(pos), "rotation": list(rot), "scale": list(scale)},
            "components": comps}


def mesh(m, **kw):
    c = {"__component": "MeshRenderer", "Mesh": m}
    c.update(kw)
    return c


def rigid(body=0, **kw):
    c = {"__component": "RigidBody", "Body Type": body}
    c.update(kw)
    return c


def build_entities():
    ents = [
        entity("Sun", "Environment", (0, 100, 0),
               [{"__component": "Sun", "Time of Day": 16.5, "Shadows": True}]),
        entity("Sky", "Environment", (0, 0, 0), [{"__component": "Sky"}]),
        entity("Clouds", "Environment", (0, 0, 0),
               [{"__component": "Clouds", "Coverage": 0.55}]),
        entity("Fog", "Environment", (0, 0, 0), [{"__component": "Fog", "Density": 0.004}]),
        entity("Wind", "Environment", (0, 0, 0), [{"__component": "Wind", "Strength": 3.0}]),
        entity("Terrain", "Landscape", (0, 0, 0),
               [{"__component": "Terrain", "Size": SIZE, "Resolution": RES,
                 "Max Height": MAXH, "Seed": SEED, "Noise Scale": NSCALE}]),
    ]

    # Lake: lowest terrain point at least 35 m away from the village center.
    lake_x, lake_z, lake_h = 0.0, 0.0, 1e9
    for wx in range(-90, 91, 10):
        for wz in range(-90, 91, 10):
            if abs(wx) < 45 and abs(wz) < 45:
                continue
            h = terrain_h(wx, wz)
            if h < lake_h:
                lake_x, lake_z, lake_h = float(wx), float(wz), h
    ents.append(entity("Lake", "Environment", (lake_x, lake_h - 0.3, lake_z),
                       [{"__component": "Water", "Size": 110.0, "Wave Height": 0.4}]))

    # Village: 3 houses (walls with static collision + cone roofs), on the ground.
    village = [("House1", (-14, -8)), ("House2", (-2, -14)), ("House3", (12, -6))]
    for name, (hx, hz) in village:
        h = terrain_h(hx, hz)
        ents.append(entity(name + " Walls", "Buildings", (hx, h + 1.5, hz),
                           [mesh("builtin:cube"), rigid(0, Mass=500.0)],
                           scale=(6, 3, 5)))
        ents.append(entity(name + " Roof", "Buildings", (hx, h + 3.6, hz),
                           [mesh("builtin:cone")], scale=(4.8, 2.2, 4.0)))
    # Door of House1: rises while E is held (Blueprint).
    d = terrain_h(-14, -8)
    ents.append(entity("Door", "Buildings", (-14, d + 1.5, -5.3),
                       [mesh("builtin:cube"), rigid(0),
                        {"__component": "Blueprint", "Blueprint": "Blueprints/door.abp"}],
                       scale=(2.4, 3.0, 0.4)))

    # Windmill: tower + spinning arms (Blueprint Rotate every frame).
    wt = terrain_h(20, 10)
    ents.append(entity("Windmill Tower", "Buildings", (20, wt + 3.5, 10),
                       [mesh("builtin:cylinder"), rigid(0)], scale=(1.2, 7, 1.2)))
    ents.append(entity("Windmill Arms", "Buildings", (20, wt + 6.8, 10),
                       [mesh("builtin:cube"),
                        {"__component": "Blueprint", "Blueprint": "Blueprints/windmill.abp"}],
                       scale=(5, 0.35, 0.35)))

    # Props: interactive crystal (Python) + physical crate (dynamic rigid body).
    ch = terrain_h(0, 6)
    ents.append(entity("Crystal", "Props", (0, ch + 1.0, 6),
                       [mesh("builtin:sphere"),
                        {"__component": "Light", "Type": 1, "Color": [0.2, 0.8, 1.0],
                         "Intensity": 20.0, "Range": 18.0},
                        rigid(0, **{"Shape": 1, "Is Trigger": True}),
                        {"__component": "Script", "Script": "Scripts/crystal.py"}],
                       scale=(0.8, 0.8, 0.8)))
    crh = terrain_h(4, 14)
    ents.append(entity("Crate", "Props", (4, crh + 2.0, 14),
                       [mesh("builtin:cube"), rigid(1, Mass=2.0, Restitution=0.4)],
                       scale=(0.8, 0.8, 0.8)))

    # Playable character + camera.
    ph = terrain_h(0, 16)
    ents.append(entity("Player", "Characters", (0, ph + 1.0, 16),
                       [{"__component": "CharacterController"},
                        {"__component": "Script", "Script": "Scripts/player.py"}]))
    ents.append(entity("MainCamera", "Cameras", (10, terrain_h(10, 30) + 10, 30),
                       [{"__component": "Camera"}]))
    return ents


PLAYER_PY = '''"""Script du joueur AETHER DEMO.

L'API complete est documentee dans docs/SCRIPTING_API.md.
Le deplacement est gere nativement par le composant CharacterController.
"""


class Script:
    def begin_play(self):
        self.engine.log("Bienvenue dans AETHER DEMO !")
        self.engine.log("ZQSD/WASD : bouger - Espace : sauter - Maj : courir - E : porte")

    def update(self, delta):
        pass
'''

CRYSTAL_PY = '''"""Cristal interactif : detecte le joueur, spawn une etincelle, sauvegarde."""


class Script:
    def begin_play(self):
        self.collected = False

    def update(self, delta):
        player = self.engine.find("Player")
        if player is None:
            return
        d = self.engine.distance(player.id)
        if d < 3.5 and not self.collected:
            self.collected = True
            self.engine.log("Cristal collecte ! Sauvegarde de la partie...")
            self.engine.spawn("Spark", self.engine.transform.position, "builtin:sphere")
            self.engine.transform.scale = (0.1, 0.1, 0.1)
            self.engine.save_game("slot_01")
        elif d >= 3.5 and self.collected:
            self.collected = False
            self.engine.transform.scale = (0.8, 0.8, 0.8)
'''

DOOR_ABP = json.dumps({
    "format": "aether-blueprint",
    "variables": {},
    "nodes": [
        {"id": 1, "type": "EventBeginPlay", "x": 60, "y": 40},
        {"id": 2, "type": "Print", "params": {"text": "Maintenez E pour ouvrir la porte"},
         "x": 320, "y": 40},
        {"id": 3, "type": "EventUpdate", "x": 60, "y": 180},
        {"id": 4, "type": "Branch", "x": 320, "y": 180},
        {"id": 5, "type": "KeyDown", "params": {"key": "e"}, "x": 320, "y": 300},
        {"id": 6, "type": "Move", "params": {"dx": "0", "dy": "1", "dz": "0", "speed": "2.5"},
         "x": 580, "y": 180},
    ],
    "links": [
        {"from": [1, "exec"], "to": [2, "exec"]},
        {"from": [3, "exec"], "to": [4, "exec"]},
        {"from": [5, "value"], "to": [4, "condition"]},
        {"from": [4, "true"], "to": [6, "exec"]},
    ],
}, indent=1)

WINDMILL_ABP = json.dumps({
    "format": "aether-blueprint",
    "variables": {},
    "nodes": [
        {"id": 1, "type": "EventUpdate", "x": 60, "y": 60},
        {"id": 2, "type": "Rotate", "params": {"degPerSec": "90", "axis": "2"}, "x": 320, "y": 60},
    ],
    "links": [{"from": [1, "exec"], "to": [2, "exec"]}],
}, indent=1)

README = """# AETHER DEMO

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
"""


def main():
    for d in ("Scenes", "Scripts", "Blueprints", "Saves", "Models", "Materials",
              "Textures", "Audio", "Logs"):
        os.makedirs(os.path.join(DEMO, d), exist_ok=True)
    scene = json.dumps({"format": "aether-scene", "version": 1, "name": "AETHER DEMO",
                        "entities": build_entities()}, indent=1)
    with open(os.path.join(DEMO, "Scenes", "main.ascene"), "w") as f:
        f.write(scene)
    with open(os.path.join(DEMO, "Scripts", "player.py"), "w") as f:
        f.write(PLAYER_PY)
    with open(os.path.join(DEMO, "Scripts", "crystal.py"), "w") as f:
        f.write(CRYSTAL_PY)
    with open(os.path.join(DEMO, "Blueprints", "door.abp"), "w") as f:
        f.write(DOOR_ABP)
    with open(os.path.join(DEMO, "Blueprints", "windmill.abp"), "w") as f:
        f.write(WINDMILL_ABP)
    with open(os.path.join(DEMO, "aetherproject.json"), "w") as f:
        json.dump({"name": "AETHER_DEMO", "template": "Demo", "engine": "AETHER 0.1"}, f)
    with open(os.path.join(DEMO, "README.md"), "w") as f:
        f.write(README)
    ents = build_entities()
    lake = [e for e in ents if e["name"] == "Lake"][0]["transform"]["position"]
    print("OK demo/AETHER_DEMO:", len(ents), "entites, lake at (%.0f, %.0f)" % (lake[0], lake[2]))
    for e in ents:
        print(" -", e["name"], [round(v, 2) for v in e["transform"]["position"]])


if __name__ == "__main__":
    sys.exit(main())
