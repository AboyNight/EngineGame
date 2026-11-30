"""AETHER main editor window - 4 zones + toolbar + play mode + build."""
import json
import os
import subprocess
import time
import pygame

from . import style, ui
from .panels import Outliner, Inspector, ContentBrowser
from .viewport_panel import ViewportPanel
from .editors import ScriptEditor, BlueprintEditor, MaterialEditor
from .project_manager import projects_root
from .vpclient import ViewportClient, find_engine_bin


class Session:
    """Shared editor state: project, viewport process, selection, undo."""

    def __init__(self, project_root, scene_path="Scenes/main.ascene"):
        self.project_root = project_root
        self.scene_path = scene_path
        self.client = ViewportClient(project_root)
        self.entities = {}
        self.order = []
        self.selected = None
        self.playing = False
        self.paused = False
        self.stats = {}
        self.cam = {"pos": [0, 8, 25], "yaw": 0.0, "pitch": -12.0, "fov": 60.0}
        self.snap = False
        self.status = "Pret."
        self.undo_stack = []
        self.redo_stack = []
        self.new_asset_dialog = None
        self.open_script_cb = None
        self.open_blueprint_cb = None

    def load_scene(self, rel=None):
        if rel:
            self.scene_path = rel
        rep = self.client.call("load", scene=self.scene_path, timeout=30.0)
        if rep.get("ok"):
            self.refresh_entities()
            self.status = "Scene chargee: " + self.scene_path
            return True
        self.status = "Erreur de chargement: " + str(rep.get("error"))
        return False

    def save_scene(self):
        rep = self.client.call("save", scene=self.scene_path)
        self.status = "Scene sauvegardee: " + self.scene_path if rep.get("ok") else \
            "Erreur de sauvegarde: " + str(rep.get("error"))
        return rep.get("ok", False)

    def refresh_entities(self):
        rep = self.client.call("entities")
        arr = rep.get("entities", [])
        self.entities = {e["id"]: e for e in arr}
        self.order = [e["id"] for e in arr]
        if self.selected is not None and self.selected not in self.entities:
            self.selected = None

    def entities_sorted(self):
        return [self.entities[i] for i in self.order if i in self.entities]

    def entity(self, eid):
        return self.entities.get(eid)

    def select(self, eid):
        if eid and self.entity(eid) and self.entity(eid).get("locked"):
            self.status = "Objet bloque (deverrouillez-le pour l'editer)"
        self.selected = eid

    def send_camera(self):
        self.client.call("camera", pos=self.cam["pos"], yaw=self.cam["yaw"],
                         pitch=self.cam["pitch"], fov=self.cam["fov"])

    # ----- edits (with undo) -----
    def _snapshot(self, eid):
        e = self.entity(eid)
        return json.loads(json.dumps(e)) if e else None

    def _push_undo(self, eid, before):
        after = self._snapshot(eid)
        if before and after:
            self.undo_stack.append((eid, before, after))
            self.redo_stack.clear()

    def _apply_entity(self, eid, snapshot):
        rep = self.client.call("set_entity", id=eid, json=json.dumps(snapshot))
        self.refresh_entities()

    def undo(self):
        if not self.undo_stack:
            self.status = "Rien a annuler"
            return
        eid, before, after = self.undo_stack.pop()
        self.redo_stack.append((eid, before, after))
        self._apply_entity(eid, before)
        self.status = "Annule"

    def redo(self):
        if not self.redo_stack:
            self.status = "Rien a retablir"
            return
        eid, before, after = self.redo_stack.pop()
        self.undo_stack.append((eid, before, after))
        self._apply_entity(eid, after)
        self.status = "Retabli"

    def set_field(self, eid, key, value):
        before = self._snapshot(eid)
        e = self.entity(eid)
        if not e:
            return
        e[key] = value
        self._push_undo(eid, before)
        self._apply_entity(eid, e)

    def begin_transform_undo(self, eid=None):
        eid = eid or self.selected
        self._drag_snapshot = self._snapshot(eid)

    def set_transform(self, eid, position=None, rotation=None, scale=None):
        e = self.entity(eid)
        if not e:
            return
        if position is not None:
            e["transform"]["position"] = [float(v) for v in position]
        if rotation is not None:
            e["transform"]["rotation"] = [float(v) for v in rotation]
        if scale is not None:
            e["transform"]["scale"] = [float(v) for v in scale]
        self.client.call("set_entity", id=eid, json=json.dumps(
            {"transform": e["transform"]}))
        self.refresh_entities()

    def commit_transform_undo(self):
        e = self.entity(self.selected) if self.selected else None
        snap = getattr(self, "_drag_snapshot", None)
        if e and snap and snap.get("transform") != e.get("transform"):
            self.undo_stack.append((self.selected, snap, self._snapshot(self.selected)))
            self.redo_stack.clear()
        self._drag_snapshot = None

    def set_component_prop(self, eid, comp, key, value):
        before = self._snapshot(eid)
        e = self.entity(eid)
        if not e:
            return
        for c in e.get("components", []):
            if c["__component"] == comp and key in c:
                c[key] = value
        self._push_undo(eid, before)
        self._apply_entity(eid, e)

    def quick_create(self, label, comps):
        base = label.split(" ")[0]
        name = base
        i = 1
        while any(e["name"] == name for e in self.entities.values()):
            i += 1
            name = f"{base}{i}"
        rep = self.client.call("add_entity", name=name, folder="", components=comps)
        self.refresh_entities()
        if rep.get("ok"):
            self.selected = rep.get("id")
            self.status = "Objet cree: " + name
        else:
            self.status = "Echec creation"

    def delete(self, eid):
        if eid is None:
            return
        e = self.entity(eid)
        self.client.call("delete_entity", id=eid)
        if self.selected == eid:
            self.selected = None
        self.refresh_entities()
        self.status = "Objet supprime: " + (e["name"] if e else "?")

    def duplicate(self, eid):
        if eid is None:
            return
        self.client.call("duplicate_entity", id=eid)
        self.refresh_entities()
        self.status = "Objet duplique"

    def rename(self, eid, name):
        if not name.strip():
            return
        self.set_field(eid, "name", name.strip())
        self.status = "Renomme: " + name.strip()

    def add_component(self, eid, cname):
        e = self.entity(eid)
        if not e:
            return
        # add via full patch with a new empty component entry
        before = self._snapshot(eid)
        e.setdefault("components", []).append({"__component": cname})
        self._push_undo(eid, before)
        self._apply_entity(eid, e)
        self.status = "Composant ajoute: " + cname

    def remove_component(self, eid, cname):
        e = self.entity(eid)
        if not e:
            return
        before = self._snapshot(eid)
        e["components"] = [c for c in e.get("components", []) if c["__component"] != cname]
        self._push_undo(eid, before)
        self._apply_entity(eid, e)

    # ----- play -----
    def start_play(self):
        rep = self.client.call("play", timeout=30.0)
        if rep.get("ok"):
            self.playing = True
            self.paused = False
            self.status = "Play - Echap pour revenir a l'edition"
        else:
            self.status = "Play impossible: " + str(rep.get("error"))

    def stop_play(self):
        self.client.call("stop", timeout=30.0)
        self.playing = False
        self.paused = False
        self.refresh_entities()
        self.status = "Retour a l'edition (scene rechargee)"

    def pause_play(self):
        if self.playing and not self.paused:
            self.client.call("pause")
            self.paused = True
        elif self.playing:
            self.client.call("resume")
            self.paused = False

    def send_game_keys(self, keys):
        keys_map = {
            pygame.K_w: "forward", pygame.K_z: "forward",
            pygame.K_s: "back", pygame.K_a: "left", pygame.K_q: "left",
            pygame.K_d: "right", pygame.K_SPACE: "jump", pygame.K_LSHIFT: "run",
        }
        active = {}
        for k, name in keys_map.items():
            if k < len(keys) and keys[k]:
                active[name] = True
        self.client.call("tick", keys=active)

    # ----- assets / misc -----
    def refresh_assets(self):
        pass

    def run_validate(self):
        exe = find_engine_bin("aether_cli")
        if not exe:
            self.status = "aether_cli introuvable"
            return
        try:
            out = subprocess.run([exe, "validate", self.project_root], capture_output=True,
                                 text=True, timeout=60)
            self.status = "Validation: " + (out.stdout.strip().splitlines() or ["OK"])[-1]
            self.validate_output = out.stdout
        except (OSError, subprocess.TimeoutExpired) as exc:
            self.status = "Validation impossible: " + str(exc)

    def open_script(self, rel):
        if self.open_script_cb:
            self.open_script_cb(rel)

    def open_blueprint(self, rel):
        if self.open_blueprint_cb:
            self.open_blueprint_cb(rel)


class EditorApp:
    def __init__(self, project_root, scene="Scenes/main.ascene"):
        self.s = Session(project_root, scene)
        self.w, self.h = 1500, 900
        self.screen = pygame.display.set_mode((self.w, self.h), pygame.RESIZABLE)
        pygame.display.set_caption("AETHER ENGINE - " + os.path.basename(project_root))
        self.outliner = Outliner(self.s)
        self.inspector = Inspector(self.s)
        self.content = ContentBrowser(self.s)
        self.viewport = ViewportPanel(self.s)
        self.s.open_script_cb = self.open_script
        self.s.open_blueprint_cb = self.open_blueprint
        self.windows = []  # floating editors
        self.win_focus = None
        self.build_log = None
        self.autosave_t = time.time()
        # split positions
        self.left_w = 280
        self.right_w = 340
        self.bottom_h = 230
        self.toolbar_h = 30
        self.menu_h = 24
        self.s.load_scene()
        self.s.send_camera()

    # ------- layout -------
    def rects(self):
        top = self.menu_h + self.toolbar_h
        mid_h = self.h - top - self.bottom_h
        viewport = pygame.Rect(self.left_w, top, self.w - self.left_w - self.right_w, mid_h)
        left = pygame.Rect(0, top, self.left_w, mid_h)
        right = pygame.Rect(self.w - self.right_w, top, self.right_w, mid_h)
        bottom = pygame.Rect(0, self.h - self.bottom_h, self.w, self.bottom_h)
        return left, viewport, right, bottom

    def run(self):
        clock = pygame.time.Clock()
        while True:
            dt_ms = clock.tick(30)
            events = pygame.event.get()
            st = ui.UIState()
            st.mouse = pygame.mouse.get_pos()
            st.clicked = False
            st.released = False
            st.text_input = ""
            st.raw_events = []
            quit_app = False
            for ev in events:
                if ev.type == pygame.QUIT:
                    quit_app = True
                elif ev.type == pygame.VIDEORESIZE:
                    self.w, self.h = ev.w, ev.h
                    self.screen = pygame.display.set_mode((self.w, self.h), pygame.RESIZABLE)
                elif ev.type == pygame.MOUSEBUTTONDOWN and ev.button == 1:
                    st.clicked = True
                    st.raw_events.append(ev)
                elif ev.type == pygame.MOUSEBUTTONUP and ev.button == 1:
                    st.released = True
                    st.raw_events.append(ev)
                elif ev.type in (pygame.MOUSEBUTTONDOWN, pygame.MOUSEBUTTONUP,
                                 pygame.MOUSEMOTION, pygame.MOUSEWHEEL):
                    st.raw_events.append(ev)
                    if ev.type == pygame.MOUSEWHEEL and self.rects()[2].collidepoint(st.mouse):
                        self.inspector.handle_scroll(1 if ev.y > 0 else -1)
                elif ev.type == pygame.TEXTINPUT:
                    st.text_input = ev.text
                elif ev.type == pygame.KEYDOWN:
                    st.raw_events.append(ev)
                    if self._shortcut(ev):
                        continue
                    if ev.key == pygame.K_ESCAPE:
                        if self.s.playing:
                            self.s.stop_play()
                        elif self.windows:
                            self.windows.pop()
                            self.win_focus = None
                    elif ev.key == pygame.K_f and self.s.selected and not self.s.playing:
                        self.viewport.focus_selection()
                    elif ev.key == pygame.K_F2:
                        self.outliner.handle_key(st, ev)
                    elif (not self.s.playing and ev.key in (pygame.K_g, pygame.K_r, pygame.K_s)
                          and not self.inspector.focus and not self.outliner.focus):
                        self.viewport.tool = {pygame.K_g: "move", pygame.K_r: "rotate",
                                              pygame.K_s: "scale"}[ev.key]
            if quit_app:
                self._quit()
                return
            self.s.send_camera()
            keys = pygame.key.get_pressed()
            if not self.s.playing:
                self.viewport.fly(keys, 1.0 / 30.0)
            else:
                if not self.s.paused:
                    self.s.send_game_keys(keys)
                self.s.client.call("stats")
                try:
                    while True:
                        msg = self.s.client.replies.get_nowait()
                        if "triangles" in msg:
                            fps = 1000.0 / max(0.001, msg.get("renderMs", 1))
                            self.s.stats = dict(msg)
                            self.s.stats["fps"] = fps
                except Exception:
                    pass
            self.draw(st)
            for mev in st.raw_events:
                if mev.type not in (pygame.MOUSEBUTTONDOWN, pygame.MOUSEBUTTONUP,
                                    pygame.MOUSEMOTION, pygame.MOUSEWHEEL):
                    continue
                if mev.type == pygame.MOUSEBUTTONDOWN and mev.button == 1 and st.consume_click:
                    continue
                self.viewport.handle_mouse(st, mev)
            pygame.display.flip()
            # autosave every 3 minutes during editing
            if not self.s.playing and time.time() - self.autosave_t > 180:
                self.autosave_t = time.time()
                self._autosave()

    def _shortcut(self, ev):
        mods = pygame.key.get_mods()
        ctrl = mods & (pygame.KMOD_LCTRL | pygame.KMOD_RCTRL)
        if ctrl and ev.key == pygame.K_s:
            if self.win_focus is not None:
                win = self.windows[-1]
                win.save()
            else:
                self.s.save_scene()
            return True
        if ctrl and ev.key == pygame.K_z and not self.s.playing:
            self.s.undo()
            return True
        if ctrl and ev.key == pygame.K_y and not self.s.playing:
            self.s.redo()
            return True
        if ctrl and ev.key == pygame.K_d and self.s.selected is not None:
            self.s.duplicate(self.s.selected)
            return True
        if ctrl and ev.key == pygame.K_p:
            if self.s.playing:
                self.s.stop_play()
            else:
                self.s.start_play()
            return True
        return False

    def _autosave(self):
        try:
            dst = os.path.join(self.s.project_root, ".aether", "autosave.ascene")
            os.makedirs(os.path.dirname(dst), exist_ok=True)
            src = os.path.join(self.s.project_root, self.s.scene_path)
            if os.path.isfile(src):
                import shutil
                shutil.copy2(src, dst)
                self.s.status = "Sauvegarde automatique OK"
        except OSError:
            pass

    def _quit(self):
        self.s.client.close()

    # ------- drawing -------
    def draw(self, st):
        surf = self.screen
        surf.fill(style.BG)
        self._draw_menu(st, surf)
        self._draw_toolbar(st, surf)
        left, vp, right, bottom = self.rects()
        self.outliner.draw(st, surf, left)
        self.viewport.draw(st, surf, vp)
        self.inspector.draw(st, surf, right)
        self.content.draw(st, surf, bottom)
        self._draw_splitters(st, surf)
        # status bar
        pygame.draw.rect(surf, style.BG_DARK, (0, self.h - 20, self.w, 20))
        surf.blit(style.text(self.s.status, "small", style.TEXT_DIM), (8, self.h - 17))
        # floating editors
        for i, win in enumerate(self.windows):
            r = pygame.Rect(120 + 30 * i, 60 + 30 * i, 640, 460)
            alive = win.draw(st, surf, r, self.win_focus == i)
            if alive is False:
                self.windows = self.windows[:i]
                self.win_focus = None
                break

    def _draw_menu(self, st, surf):
        pygame.draw.rect(surf, style.BG_DARK, (0, 0, self.w, self.menu_h))
        t = style.text("AETHER", "small", style.ACCENT)
        surf.blit(t, (8, 5))
        x = 70
        for name in ("Fichier", "Edition", "Creation", "Build", "Aide"):
            r = pygame.Rect(x, 2, 70, self.menu_h - 4)
            hov = r.collidepoint(st.mouse)
            if hov:
                pygame.draw.rect(surf, style.BG_HOVER, r, border_radius=3)
            surf.blit(style.text(name, "small"), (x + 8, 5))
            if hov and st.clicked:
                self.open_menu = name
                self.menu_pos = (x, self.menu_h)
            x += 74
        if getattr(self, "open_menu", None):
            self._draw_menu_popup(st, surf)

    def _draw_menu_popup(self, st, surf):
        name = self.open_menu
        x, y = self.menu_pos
        items = {
            "Fichier": [("Sauver la scene (Ctrl+S)", "save"), ("Recharger la scene", "reload"),
                        ("Ouvrir le dossier projet", "folder"), ("Retour au Project Manager", "pm")],
            "Edition": [("Annuler (Ctrl+Z)", "undo"), ("Retablir (Ctrl+Y)", "redo")],
            "Creation": [(l, "qc:" + ",".join(c)) for l, c in
                         [("Cube", ["MeshRenderer"]), ("Sphere", ["MeshRenderer"]),
                          ("Lumiere", ["Light"]), ("Soleil", ["Sun"]), ("Ciel", ["Sky"]),
                          ("Nuages", ["Clouds"]), ("Brouillard", ["Fog"]),
                          ("Terrain", ["Terrain"]), ("Eau", ["Water"]), ("Camera", ["Camera"]),
                          ("Personnage", ["MeshRenderer", "CharacterController"]),
                          ("Objet physique", ["MeshRenderer", "RigidBody"]),
                          ("Objet scripte", ["MeshRenderer", "Script"]),
                          ("Objet blueprint", ["MeshRenderer", "Blueprint"])]],
            "Build": [("Compiler le jeu (Package)", "build"), ("Valider le projet", "validate")],
            "Aide": [("A propos", "about")],
        }[name]
        w = 260
        items_r = pygame.Rect(x, y, w, len(items) * 22)
        pygame.draw.rect(surf, style.BG_PANEL, items_r)
        pygame.draw.rect(surf, style.BORDER, items_r, 1)
        for i, (label, act) in enumerate(items):
            r = pygame.Rect(x, y + i * 22, w, 22)
            hov = r.collidepoint(st.mouse)
            if hov:
                pygame.draw.rect(surf, style.BG_HOVER, r)
            surf.blit(style.text(label, "small"), (r.x + 8, r.y + 3))
            if hov and st.clicked:
                self.open_menu = None
                self.menu_action(act)
        if st.clicked and not items_r.collidepoint(st.mouse):
            self.open_menu = None

    def menu_action(self, act):
        s = self.s
        if act == "save":
            s.save_scene()
        elif act == "reload":
            s.load_scene()
        elif act == "folder":
            try:
                subprocess.Popen(["xdg-open", s.project_root])
            except OSError:
                s.status = "Dossier projet: " + s.project_root
        elif act == "pm":
            self._quit()
            self.restart_pm = True
        elif act == "undo":
            s.undo()
        elif act == "redo":
            s.redo()
        elif act.startswith("qc:"):
            comps = act[3:].split(",") if act[3:] else []
            label = dict(self._qc_lookup())[act[3:]]
            s.quick_create(label, comps)
        elif act == "build":
            self.run_build()
        elif act == "validate":
            s.run_validate()
            self.build_log = getattr(s, "validate_output", "")
        elif act == "about":
            self.build_log = ("AETHER ENGINE 0.1\nMoteur 3D temps reel (rasteriseur logiciel),\n"
                              "Python integre, Blueprints executables, build de jeux.\n"
                              "Backend GPU (Vulkan): roadmap v0.2+.")

    def _qc_lookup(self):
        return {
            ",": "Cube", "MeshRenderer": "Cube", "MeshRenderer,Light": "Lumiere",
            "Sun": "Soleil", "Sky": "Ciel", "Clouds": "Nuages", "Fog": "Brouillard",
            "Terrain": "Terrain", "Water": "Eau", "Camera": "Camera",
            "MeshRenderer,CharacterController": "Personnage",
            "MeshRenderer,RigidBody": "Objet physique",
            "MeshRenderer,Script": "Objet scripte",
            "MeshRenderer,Blueprint": "Objet blueprint",
        }

    def _draw_toolbar(self, st, surf):
        y = self.menu_h
        pygame.draw.rect(surf, style.BG_PANEL, (0, y, self.w, self.toolbar_h))
        pygame.draw.line(surf, style.BORDER, (0, y + self.toolbar_h), (self.w, y + self.toolbar_h))
        x = 10
        play = not self.s.playing
        if ui.button(st, surf, "tb.play", pygame.Rect(x, y + 4, 80, 22),
                     "Play (Ctrl+P)" if play else "Stop", active=not play,
                     danger=not play):
            if play:
                self.s.start_play()
            else:
                self.s.stop_play()
        x += 88
        if ui.button(st, surf, "tb.pause", pygame.Rect(x, y + 4, 64, 22), "Pause",
                     enabled=self.s.playing):
            self.s.pause_play()
        x += 72
        for i, m in enumerate(self.viewport.mode_names):
            if ui.button(st, surf, f"tb.mode{i}", pygame.Rect(x, y + 4, 76, 22), m,
                         active=self.viewport.mode_idx == i):
                self.viewport.mode_idx = i
            x += 80
        if ui.button(st, surf, "tb.snap", pygame.Rect(x, y + 4, 70, 22),
                     "Snap 0.5", active=self.s.snap):
            self.s.snap = not self.s.snap
        x += 78
        if ui.button(st, surf, "tb.save", pygame.Rect(x, y + 4, 110, 22), "Sauver scene"):
            self.s.save_scene()
        x += 118
        if ui.button(st, surf, "tb.build", pygame.Rect(x, y + 4, 150, 22), "Build & Run le jeu"):
            self.run_build()
        x += 158
        # scene selector (list scenes on disk)
        scenes = self._list_scenes()
        cur = self.s.scene_path
        idx = scenes.index(cur) if cur in scenes else 0
        new_idx, self.win_focus_unused = ui.dropdown(
            st, surf, "tb.scene", pygame.Rect(x, y + 4, 220, 22), scenes, idx,
            getattr(self, "scene_dd", None))
        if new_idx != idx:
            self.s.load_scene(scenes[new_idx])
        self.scene_dd = self.win_focus_unused
        # build log overlay
        if self.build_log:
            r = pygame.Rect(self.w // 2 - 300, 150, 600, 320)
            pygame.draw.rect(surf, style.BG_PANEL, r)
            pygame.draw.rect(surf, style.ACCENT, r, 1)
            lines = self.build_log.split("\n")[:18]
            for i, ln in enumerate(lines):
                surf.blit(style.text(ln[:90], "mono_small", style.TEXT), (r.x + 10, r.y + 10 + i * 16))
            if ui.button(st, surf, "blog.close", pygame.Rect(r.right - 80, r.bottom - 30, 70, 22),
                         "Fermer"):
                self.build_log = None

    def _list_scenes(self):
        root = os.path.join(self.s.project_root, "Scenes")
        out = []
        if os.path.isdir(root):
            for f in sorted(os.listdir(root)):
                if f.endswith(".ascene"):
                    out.append("Scenes/" + f)
        if not out:
            out = [self.s.scene_path]
        return out

    def run_build(self):
        self.s.save_scene()
        exe = find_engine_bin("aether_cli")
        if not exe:
            self.build_log = "aether_cli introuvable - compilez le moteur."
            return
        out_dir = os.path.join(os.path.dirname(self.s.project_root.rstrip("/")),
                               os.path.basename(self.s.project_root.rstrip("/")) + "_Build")
        try:
            r = subprocess.run([exe, "package", self.s.project_root, out_dir],
                               capture_output=True, text=True, timeout=300)
            self.build_log = (r.stdout + r.stderr) or "Package OK"
            self.s.status = "Jeu compile: " + out_dir
        except (OSError, subprocess.TimeoutExpired) as exc:
            self.build_log = "Echec du build: " + str(exc)

    def _draw_splitters(self, st, surf):
        left, vp, right, bottom = self.rects()
        for r in (pygame.Rect(left.right - 2, left.y, 4, left.height),
                  pygame.Rect(right.x - 2, right.y, 4, right.height),
                  pygame.Rect(bottom.x, bottom.y - 2, self.w, 4)):
            pygame.draw.rect(surf, style.BORDER, r)

    # ------- floating editors -------
    def open_script(self, rel):
        if not rel:
            self.s.status = "Aucun script attache"
            return
        if not any(isinstance(w, ScriptEditor) and w.path == rel for w in self.windows):
            self.windows.append(ScriptEditor(self.s, rel))
        self.win_focus = len(self.windows) - 1

    def open_blueprint(self, rel):
        if not rel:
            self.s.status = "Aucun blueprint attache"
            return
        if not any(isinstance(w, BlueprintEditor) and w.path == rel for w in self.windows):
            self.windows.append(BlueprintEditor(self.s, rel))
        self.win_focus = len(self.windows) - 1

    def open_material(self, rel):
        if not any(isinstance(w, MaterialEditor) and w.path == rel for w in self.windows):
            self.windows.append(MaterialEditor(self.s, rel))
        self.win_focus = len(self.windows) - 1
