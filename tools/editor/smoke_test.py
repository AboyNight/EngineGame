"""Headless smoke test for the editor: real project + real viewport process.

Run from the repo root:
  SDL_VIDEODRIVER=dummy python3 tools/editor/smoke_test.py
"""
import os
import sys
import shutil

sys.path.insert(0, os.path.join(os.path.dirname(__file__), "..", ".."))
os.environ.setdefault("SDL_VIDEODRIVER", "dummy")

import pygame  # noqa: E402

from tools.editor.aether_editor import style, ui  # noqa: E402
from tools.editor.aether_editor.project_manager import create_project, projects_root  # noqa: E402
from tools.editor.aether_editor.editor import EditorApp  # noqa: E402

failures = []


def check(name, cond):
    print(("PASS " if cond else "FAIL ") + name)
    if not cond:
        failures.append(name)


def main():
    pygame.init()
    style.init()
    root = "/tmp/aether_editor_smoke"
    shutil.rmtree(root, ignore_errors=True)
    os.environ["AETHER_PROJECTS"] = root
    ok, pdir = create_project("SmokeGame", "Third Person")
    check("create_project", ok)
    app = EditorApp(pdir)
    s = app.s
    check("viewport process up", s.client.ok)
    check("scene loaded", len(s.entities) >= 5)

    st = ui.UIState()
    st.mouse = (700, 400)
    app.draw(st)
    pygame.display.flip()
    check("editor draws a frame", True)
    check("viewport produced pixels", app.viewport.frame_surf is not None)

    s.select(list(s.entities.keys())[0])
    first = s.entity(s.selected)
    check("selection", first is not None)

    # quick create + transform + undo round trip
    s.quick_create("Cube", ["MeshRenderer"])
    cube = next(e for e in s.entities.values() if e["name"].startswith("Cube"))
    s.begin_transform_undo(cube["id"])
    s.set_transform(cube["id"], position=(3, 2, 1))
    e = s.entity(cube["id"])
    check("transform applied", abs(e["transform"]["position"][0] - 3.0) < 1e-4)
    s.commit_transform_undo()
    s.undo()
    e = s.entity(cube["id"])
    check("undo restores position", abs(e["transform"]["position"][0]) < 1e-4)
    s.redo()
    e = s.entity(cube["id"])
    check("redo re-applies position", abs(e["transform"]["position"][0] - 3.0) < 1e-4)

    # component edit + play round
    s.set_component_prop(cube["id"], "MeshRenderer", "Cast Shadows", False)
    e = s.entity(cube["id"])
    mesh = next(c for c in e["components"] if c["__component"] == "MeshRenderer")
    check("component prop edit", mesh["Cast Shadows"] is False)

    before = set(s.entities.keys())
    s.start_play()
    check("play started", s.playing)
    for _ in range(20):
        keys = [False] * 512
        keys[pygame.K_w] = True
        s.send_game_keys(keys)
    s.stop_play()
    check("play stopped and entities preserved", len(s.entities) >= len(before))

    # save + reload
    check("save scene", s.save_scene())
    n_before = len(s.entities)
    s.load_scene()
    check("reload keeps entities", len(s.entities) == n_before)

    # editors open
    app.open_script("Scripts/player.py")
    check("script editor opened", isinstance(app.windows[-1], object) and app.windows)
    se = app.windows[-1]
    se.check()
    check("python syntax check", "OK" in se.msg)
    app.open_blueprint("Blueprints/move.abp")
    bp = app.windows[-1]
    check("blueprint editor nodes", len(bp.data["nodes"]) >= 2)

    # build package
    app.run_build()
    out = os.path.join(os.path.dirname(pdir), "SmokeGame_Build")
    check("package created", os.path.isfile(os.path.join(out, "run_game.sh")))
    check("runtime binary copied", os.path.isfile(os.path.join(out, "bin", "aether_viewport")))
    check("player shell written", os.path.isfile(os.path.join(out, "aether_player.pyw")))

    s.client.close()
    print()
    if failures:
        print("FAILURES:", failures)
        sys.exit(1)
    print("Editor smoke test: ALL PASS")


if __name__ == "__main__":
    main()
