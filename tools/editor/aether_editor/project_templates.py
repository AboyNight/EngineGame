"""Real project templates - each writes actual scene/script/blueprint files."""


def _scene(name, entities):
    import json
    return json.dumps({"format": "aether-scene", "version": 1, "name": name,
                       "entities": entities}, indent=1)


def _env(sun_hour=10.5, terrain=True, water=False):
    ents = [
        {"name": "Sun", "folder": "Environment",
         "components": [{"__component": "Sun", "Time of Day": sun_hour}]},
        {"name": "Sky", "folder": "Environment", "components": [{"__component": "Sky"}]},
        {"name": "Clouds", "folder": "Environment",
         "components": [{"__component": "Clouds", "Coverage": 0.45}]},
        {"name": "Fog", "folder": "Environment",
         "components": [{"__component": "Fog", "Density": 0.004}]},
    ]
    if terrain:
        ents.append({"name": "Terrain", "folder": "Landscape",
                     "components": [{"__component": "Terrain", "Size": 300.0, "Resolution": 64}]})
    if water:
        ents.append({"name": "Lake", "folder": "Environment",
                     "transform": {"position": [0, -1, 0]},
                     "components": [{"__component": "Water", "Size": 220.0}]})
    return ents


BASIC_SCRIPT = '''class Script:
    def begin_play(self):
        self.engine.log("script started on " + self.engine.entity.name)

    def update(self, delta):
        pass
'''

ROTATE_SCRIPT = '''class Script:
    def update(self, delta):
        self.engine.transform.rotate(0, 40 * delta, 0)
'''

INTERACT_SCRIPT = '''class Script:
    def begin_play(self):
        self.found = False

    def update(self, delta):
        # Finds the player and logs when he gets close.
        player = self.engine.find("Player")
        if player is None:
            return
        d = self.engine.distance(player.id)
        if d < 4.0 and not self.found:
            self.found = True
            self.engine.log("Object found!")
            self.engine.transform.scale = (1.2, 1.2, 1.2)
        elif d >= 4.0:
            self.found = False
'''

MOVE_BP = '''{
 "format": "aether-blueprint",
 "variables": {"speed": 6.0},
 "nodes": [
  {"id": 1, "type": "EventUpdate", "x": 60, "y": 60},
  {"id": 2, "type": "Move", "params": {"dx": "0", "dy": "0", "dz": "-1", "speed": "6"}, "x": 320, "y": 60}
 ],
 "links": [{"from": [1, "exec"], "to": [2, "exec"]}]
}
'''


def _character(name="Player", pos=(0, 1, 5), script=None, bp=None):
    comps = [{"__component": "CharacterController"}]
    if script:
        comps.append({"__component": "Script", "Script": script})
    if bp:
        comps.append({"__component": "Blueprint", "Blueprint": bp})
    return {"name": name, "folder": "Characters",
            "transform": {"position": list(pos)}, "components": comps}


def _camera(pos=(0, 6, 14)):
    return {"name": "MainCamera", "folder": "Cameras",
            "transform": {"position": list(pos)},
            "components": [{"__component": "Camera"}]}


def _template_empty(root):
    import os
    os.makedirs(root + "/Scenes", exist_ok=True)
    with open(root + "/Scenes/main.ascene", "w") as f:
        f.write(_scene("Empty", _env() + [_camera()]))


def _template_third_person(root):
    import os
    os.makedirs(root + "/Scenes", exist_ok=True)
    os.makedirs(root + "/Scripts", exist_ok=True)
    os.makedirs(root + "/Blueprints", exist_ok=True)
    with open(root + "/Scripts/player.py", "w") as f:
        f.write(BASIC_SCRIPT)
    with open(root + "/Blueprints/move.abp", "w") as f:
        f.write(MOVE_BP)
    ents = _env() + [
        _character(pos=(0, 1, 5), script="Scripts/player.py", bp="Blueprints/move.abp"),
        {"name": "Crate", "folder": "Props", "transform": {"position": [4, 1, 0]},
         "components": [{"__component": "MeshRenderer"},
                        {"__component": "RigidBody", "Body Type": 1}]},
        _camera((0, 6, 14)),
    ]
    with open(root + "/Scenes/main.ascene", "w") as f:
        f.write(_scene("Third Person", ents))


def _template_first_person(root):
    import os
    os.makedirs(root + "/Scenes", exist_ok=True)
    os.makedirs(root + "/Scripts", exist_ok=True)
    with open(root + "/Scripts/player.py", "w") as f:
        f.write(BASIC_SCRIPT)
    ents = _env() + [
        _character(pos=(0, 1, 5), script="Scripts/player.py"),
        _camera((0, 2, 5)),
    ]
    # first person: character camera mode 0
    ents[-2]["components"][0]["Camera Mode"] = 0
    with open(root + "/Scenes/main.ascene", "w") as f:
        f.write(_scene("First Person", ents))


def _template_open_world(root):
    import os
    os.makedirs(root + "/Scenes", exist_ok=True)
    os.makedirs(root + "/Scripts", exist_ok=True)
    with open(root + "/Scripts/spinner.py", "w") as f:
        f.write(ROTATE_SCRIPT)
    ents = _env(sun_hour=16) + [_character(pos=(0, 1, 5)), _camera((0, 10, 25))]
    for i in range(12):
        ents.append({"name": f"Monolith{i}", "folder": "Props",
                     "transform": {"position": [40 * ((i % 4) - 1.5), 3, 40 * (i // 4 - 1.5)],
                                   "scale": [2, 6, 2]},
                     "components": [{"__component": "MeshRenderer", "Mesh": "builtin:cylinder"}]})
    with open(root + "/Scenes/main.ascene", "w") as f:
        f.write(_scene("Open World", ents))


def _template_racing(root):
    import os
    os.makedirs(root + "/Scenes", exist_ok=True)
    os.makedirs(root + "/Scripts", exist_ok=True)
    with open(root + "/Scripts/player.py", "w") as f:
        f.write(BASIC_SCRIPT)
    ents = _env(sun_hour=15, terrain=True, water=True) + [
        _character(pos=(0, 1, 0), script="Scripts/player.py"),
        _camera((0, 8, 20)),
    ]
    for i in range(8):
        ents.append({"name": f"Cone{i}", "folder": "Track",
                     "transform": {"position": [-14 + 4 * i, 0.5, -10 + 3 * (i % 3)]},
                     "components": [{"__component": "MeshRenderer", "Mesh": "builtin:cone"}]})
    with open(root + "/Scenes/main.ascene", "w") as f:
        f.write(_scene("Racing", ents))


def _template_platformer(root):
    import os
    os.makedirs(root + "/Scenes", exist_ok=True)
    os.makedirs(root + "/Blueprints", exist_ok=True)
    with open(root + "/Blueprints/move.abp", "w") as f:
        f.write(MOVE_BP)
    ents = _env() + [
        _character(pos=(0, 1, 5), bp="Blueprints/move.abp"),
        _camera((0, 8, 18)),
    ]
    for i in range(7):
        ents.append({"name": f"Platform{i}", "folder": "Level",
                     "transform": {"position": [i * 5, 1 + i * 1.2, -6],
                                   "scale": [3, 0.5, 3]},
                     "components": [{"__component": "MeshRenderer"}]})
    ents.append({"name": "Goal", "folder": "Level",
                 "transform": {"position": [30, 9.4, -6]},
                 "components": [{"__component": "MeshRenderer", "Mesh": "builtin:sphere"}]})
    with open(root + "/Scenes/main.ascene", "w") as f:
        f.write(_scene("Platformer", ents))


TEMPLATES = {
    "Empty 3D": _template_empty,
    "Third Person": _template_third_person,
    "First Person": _template_first_person,
    "Open World": _template_open_world,
    "Racing": _template_racing,
    "Platformer": _template_platformer,
}
