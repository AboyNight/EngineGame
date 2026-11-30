"""Script (Python), Blueprint and Material editors as floating windows."""
import json
import os
import pygame

from . import style, ui

PY_KEYWORDS = ("def class return if elif else for while import from as pass None True False "
               "self and or not in is try except finally with lambda yield global print").split()


class ScriptEditor:
    def __init__(self, session, rel_path):
        self.s = session
        self.path = rel_path
        self.lines = []
        self.scroll = 0
        self.focus = None
        self.msg = ""
        self.msg_col = style.TEXT_DIM
        self.load()

    def load(self):
        p = os.path.join(self.s.project_root, self.path)
        try:
            with open(p) as f:
                self.lines = f.read().split("\n")
        except OSError:
            self.lines = [""]

    def save(self):
        p = os.path.join(self.s.project_root, self.path)
        try:
            with open(p, "w") as f:
                f.write("\n".join(self.lines))
            self.msg = "Sauvegarde OK (recharge au prochain Play)"
            self.msg_col = style.GOOD
            self.s.refresh_assets()
        except OSError as exc:
            self.msg = "Echec sauvegarde: " + str(exc)
            self.msg_col = style.BAD

    def check(self):
        import py_compile
        p = os.path.join(self.s.project_root, self.path)
        try:
            py_compile.compile(p, doraise=True)
            self.msg = "Syntaxe OK"
            self.msg_col = style.GOOD
        except py_compile.PyCompileError as exc:
            self.msg = "Erreur: " + str(exc).split("\n")[-2][:100]
            self.msg_col = style.BAD

    def draw(self, st, surf, rect, focused):
        style.panel(surf, rect)
        head = pygame.Rect(rect.x, rect.y, rect.width, 26)
        pygame.draw.rect(surf, style.BG_DARK, head)
        surf.blit(style.text("Python - " + self.path, "small", style.ACCENT), (rect.x + 8, rect.y + 6))
        x = rect.right - 240
        if ui.button(st, surf, "se.check", pygame.Rect(x, rect.y + 3, 70, 20), "Verifier"):
            self.check()
        if ui.button(st, surf, "se.save", pygame.Rect(x + 76, rect.y + 3, 70, 20), "Sauver"):
            self.save()
        if ui.button(st, surf, "se.close", pygame.Rect(x + 152, rect.y + 3, 70, 20), "Fermer"):
            return False
        # editor area with line numbers
        clip = pygame.Rect(rect.x + 2, rect.y + 28, rect.width - 4, rect.height - 50)
        surf.set_clip(clip)
        lh = 16
        y = clip.y - self.scroll
        for i, line in enumerate(self.lines):
            if y > clip.bottom or y + lh < clip.y:
                y += lh
                continue
            num = style.text(f"{i + 1:4}", "mono_small", style.TEXT_DIM)
            surf.blit(num, (clip.x + 2, y))
            self._draw_code(surf, line, clip.x + 44, y, clip.right)
            y += lh
        surf.set_clip(None)
        pygame.draw.rect(surf, style.BG_DARK, (rect.x, rect.bottom - 20, rect.width, 20))
        surf.blit(style.text(self.msg or "Ctrl+S: sauver  -  entree: nouvelle ligne  -  le script se recharge au Play",
                             "small", self.msg_col), (rect.x + 8, rect.bottom - 18))

    def _draw_code(self, surf, line, x, y, max_x):
        colors = []
        for kw in PY_KEYWORDS:
            if kw in line:
                pass
        # simple tokenizer: comments, strings, keywords, numbers
        i = 0
        seg = ""
        seg_col = style.TEXT
        def flush():
            nonlocal seg
            if seg:
                t = style.text(seg, "mono", seg_col)
                if x + t.get_width() < max_x:
                    surf.blit(t, (x, y))
                del_x = t.get_width()
            else:
                del_x = 0
            seg = ""
            return del_x
        cur_col = style.TEXT
        while i < len(line):
            ch = line[i]
            if line[i:].startswith("#"):
                x += flush()
                t = style.text(line[i:], "mono", style.TEXT_DIM)
                if x + t.get_width() < max_x:
                    surf.blit(t, (x, y))
                return
            if ch in "\"'":
                x += flush()
                j = i + 1
                while j < len(line) and line[j] != ch:
                    j += 1
                t = style.text(line[i:j + 1], "mono", (180, 200, 140))
                if x + t.get_width() < max_x:
                    surf.blit(t, (x, y))
                x += t.get_width()
                i = j + 1
                continue
            if ch.isalpha() or ch == "_":
                x += flush()
                j = i
                while j < len(line) and (line[j].isalnum() or line[j] == "_"):
                    j += 1
                word = line[i:j]
                col = style.ACCENT if word in PY_KEYWORDS else style.TEXT
                t = style.text(word, "mono", col)
                if x + t.get_width() < max_x:
                    surf.blit(t, (x, y))
                x += t.get_width()
                i = j
                continue
            if ch.isdigit():
                x += flush()
                j = i
                while j < len(line) and (line[j].isdigit() or line[j] == "."):
                    j += 1
                t = style.text(line[i:j], "mono", (200, 160, 120))
                if x + t.get_width() < max_x:
                    surf.blit(t, (x, y))
                x += t.get_width()
                i = j
                continue
            seg += ch
            i += 1
        flush()

    def handle_key(self, ev):
        if ev.key == pygame.K_BACKSPACE:
            if self.lines:
                self.lines[-1] = self.lines[-1][:-1]
            return True
        if ev.key == pygame.K_RETURN:
            self.lines.append("")
            self.scroll = max(0, len(self.lines) * 16 - 1000)
            return True
        return False

    def handle_text(self, txt):
        if not self.lines:
            self.lines = [""]
        self.lines[-1] += txt
        return True


BP_NODE_TYPES = [
    ("EventBeginPlay", "exec"), ("EventUpdate", "exec"), ("EventKey", "exec"),
    ("Branch", "exec"), ("Sequence", "exec"), ("Delay", "exec"), ("ForLoop", "exec"),
    ("Print", "exec"), ("SetVariable", "exec"), ("Move", "exec"), ("Rotate", "exec"),
    ("SetPosition", "exec"), ("SetScale", "exec"), ("ToggleVisibility", "exec"),
    ("Spawn", "exec"), ("Destroy", "exec"), ("SaveGame", "exec"), ("LoadGame", "exec"),
    ("Number", "value"), ("Variable", "value"), ("KeyDown", "value"), ("Time", "value"),
    ("Random", "value"), ("PositionX", "value"), ("PositionY", "value"), ("PositionZ", "value"),
    ("Math", "value"), ("Compare", "value"),
]

BP_PIN_PARAMS = {
    "Delay": ["seconds"], "ForLoop": ["first", "last"], "Print": ["text"],
    "SetVariable": ["name", "value"], "Move": ["dx", "dy", "dz", "speed"],
    "Rotate": ["degPerSec", "axis"], "SetPosition": ["x", "y", "z"], "SetScale": ["scale"],
    "Spawn": ["name", "mesh", "x", "y", "z"], "Destroy": ["target"],
    "SaveGame": ["slot"], "LoadGame": ["slot"], "EventKey": ["key"],
    "Number": ["value"], "Variable": ["name"], "KeyDown": ["key"], "Random": ["min", "max"],
    "Math": ["op", "a", "b"], "Compare": ["op", "a", "b"], "Branch": ["condition"],
}


class BlueprintEditor:
    def __init__(self, session, rel_path):
        self.s = session
        self.path = rel_path
        self.data = {"format": "aether-blueprint", "variables": {}, "nodes": [], "links": []}
        self.load()
        self.drag_node = None
        self.link_from = None
        self.selected = None
        self.open_rid = None
        self.focus = None
        self.buffers = {}
        self.msg = ""

    def load(self):
        p = os.path.join(self.s.project_root, self.path)
        try:
            with open(p) as f:
                self.data = json.load(f)
            self.data.setdefault("nodes", [])
            self.data.setdefault("links", [])
            self.data.setdefault("variables", {})
        except (OSError, ValueError) as exc:
            self.msg = "Chargement: " + str(exc)

    def save(self):
        p = os.path.join(self.s.project_root, self.path)
        with open(p, "w") as f:
            json.dump(self.data, f, indent=1)
        self.msg = "Sauvegarde OK (recharge au prochain Play)"
        self.s.refresh_assets()

    def draw(self, st, surf, rect, focused):
        style.panel(surf, rect)
        pygame.draw.rect(surf, style.BG_DARK, (rect.x, rect.y, rect.width, 26))
        surf.blit(style.text("Blueprint - " + self.path, "small", (200, 140, 220)),
                  (rect.x + 8, rect.y + 6))
        x = rect.right - 380
        if ui.button(st, surf, "bp.add", pygame.Rect(x, rect.y + 3, 100, 20), "+ Noeud"):
            self.open_rid = "nodes" if self.open_rid != "nodes" else None
        if ui.button(st, surf, "bp.del", pygame.Rect(x + 106, rect.y + 3, 80, 20), "Supprimer",
                     enabled=self.selected is not None, danger=True):
            self.data["nodes"] = [n for n in self.data["nodes"] if n["id"] != self.selected]
            self.data["links"] = [l for l in self.data["links"]
                                  if l["from"][0] != self.selected and l["to"][0] != self.selected]
            self.selected = None
        if ui.button(st, surf, "bp.save", pygame.Rect(x + 192, rect.y + 3, 90, 20), "Sauver"):
            self.save()
        if ui.button(st, surf, "bp.close", pygame.Rect(x + 288, rect.y + 3, 80, 20), "Fermer"):
            return False
        if self.open_rid == "nodes":
            items = pygame.Rect(rect.x + 60, rect.y + 30, 220, len(BP_NODE_TYPES) * 18)
            pygame.draw.rect(surf, style.BG_PANEL, items)
            pygame.draw.rect(surf, style.ACCENT, items, 1)
            for i, (nt, kind) in enumerate(BP_NODE_TYPES):
                r = pygame.Rect(items.x, items.y + i * 18, items.width, 18)
                if r.collidepoint(st.mouse):
                    pygame.draw.rect(surf, style.BG_HOVER, r)
                surf.blit(style.text(nt + (" [exec]" if kind == "exec" else " [valeur]"),
                                     "small"), (r.x + 4, r.y + 2))
                if r.collidepoint(st.mouse) and st.clicked:
                    self.add_node(nt)
                    self.open_rid = None
        # canvas
        canvas = pygame.Rect(rect.x + 2, rect.y + 28, rect.width - 4, rect.height - 52)
        pygame.draw.rect(surf, (25, 27, 33), canvas)
        for gx in range(canvas.x, canvas.right, 24):
            pygame.draw.line(surf, (30, 33, 40), (gx, canvas.y), (gx, canvas.bottom))
        for gy in range(canvas.y, canvas.bottom, 24):
            pygame.draw.line(surf, (30, 33, 40), (canvas.x, gy), (canvas.right, gy))
        # links
        for l in self.data["links"]:
            a = self.node_center(l["from"][0], l["from"][1], canvas)
            b = self.node_center(l["to"][0], l["to"][1], canvas)
            if a and b:
                col = style.ACCENT if l["from"][1] == "exec" else (200, 160, 220)
                pygame.draw.line(surf, col, a, b, 2)
                pygame.draw.circle(surf, col, (int(b[0]), int(b[1])), 3)
        # pending link
        if self.link_from:
            a = self.node_center(self.link_from[0], self.link_from[1], canvas)
            if a:
                pygame.draw.line(surf, style.GOOD, a, st.mouse, 2)
        # nodes
        executed = set(self.s.stats.get("bpExecuted", []))
        for n in self.data["nodes"]:
            r = self.node_rect(n, canvas)
            sel = self.selected == n["id"]
            exe = n["id"] in executed
            bg = style.BG_PANEL if not exe else (40, 60, 46)
            if sel:
                bg = style.ACCENT_DIM
            pygame.draw.rect(surf, bg, r, border_radius=4)
            pygame.draw.rect(surf, style.GOOD if exe else style.BORDER, r, 2 if sel else 1,
                             border_radius=4)
            surf.blit(style.text(n["type"], "small", style.ACCENT), (r.x + 6, r.y + 3))
            for key in BP_PIN_PARAMS.get(n["type"], []):
                if key not in n.get("params", {}):
                    n.setdefault("params", {})[key] = ""
                py = r.y + 20 + list(BP_PIN_PARAMS[n["type"]]).index(key) * 18
                lab = pygame.Rect(r.x + 4, py, 50, 14)
                surf.blit(style.text(key, "small", style.TEXT_DIM), (lab.x, lab.y))
                fr = pygame.Rect(r.x + 52, py, r.width - 56, 14)
                rid = f"bp.{n['id']}.{key}"
                if rid not in self.buffers:
                    self.buffers[rid] = str(n["params"][key])
                newv, self.focus = ui.text_field(st, surf, rid, fr, self.buffers[rid],
                                                 self.focus, mono=True)
                self.buffers[rid] = newv
                n["params"][key] = newv
            # pins
            pygame.draw.circle(surf, style.ACCENT, (r.x, r.y + 8), 4)
            pygame.draw.circle(surf, (200, 160, 220), (r.right, r.y + 8), 4)
            if r.collidepoint(st.mouse) and st.clicked and self.focus is None:
                self.selected = n["id"]
                self.drag_node = (n["id"], st.mouse[0] - n.get("x", 0), st.mouse[1] - n.get("y", 0))
            # pin clicks: left pin = exec-in, right pin = value/exec-out
            if pygame.Rect(r.x - 8, r.y + 2, 12, 12).collidepoint(st.mouse) and st.clicked:
                self.link_from = [n["id"], "exec"]
            elif pygame.Rect(r.right - 4, r.y + 2, 12, 12).collidepoint(st.mouse) and st.clicked:
                out_pin = "exec" if n["type"].startswith(("Event", "Branch", "Sequence", "Delay",
                                                          "ForLoop", "Print", "Set", "Move",
                                                          "Rotate", "Spawn", "Destroy", "Save",
                                                          "Load", "Toggle")) else "value"
                self.link_from = [n["id"], out_pin]
            elif self.link_from and st.clicked and pygame.Rect(r.x, r.y, r.width, r.height).collidepoint(st.mouse):
                self.data["links"].append({"from": self.link_from, "to": [n["id"], "exec" if self.link_from[1] == "exec" else "speed"]})
                self.link_from = None
        if self.drag_node and st.mouse and pygame.mouse.get_pressed()[0]:
            n = next((x for x in self.data["nodes"] if x["id"] == self.drag_node[0]), None)
            if n:
                n["x"] = st.mouse[0] - self.drag_node[1] - canvas.x
                n["y"] = st.mouse[1] - self.drag_node[2] - canvas.y
        elif self.drag_node and not pygame.mouse.get_pressed()[0]:
            self.drag_node = None
        if st.clicked and not any(True for _ in ()) and self.focus is None:
            # click on empty canvas cancels pending link
            if self.link_from and canvas.collidepoint(st.mouse):
                hit = any(self.node_rect(n, canvas).collidepoint(st.mouse) for n in self.data["nodes"])
                if not hit:
                    self.link_from = None
        # status
        pygame.draw.rect(surf, style.BG_DARK, (rect.x, rect.bottom - 22, rect.width, 22))
        surf.blit(style.text(self.msg or "Clic: selectionner/deplacer - pin gauche->droit: lier - Noeud: ajouter",
                             "small", style.TEXT_DIM), (rect.x + 8, rect.bottom - 19))

    def node_rect(self, n, canvas):
        w = 150
        h = 20 + len(BP_PIN_PARAMS.get(n["type"], [])) * 18
        return pygame.Rect(canvas.x + n.get("x", 40), canvas.y + n.get("y", 40), w, h)

    def node_center(self, nid, pin, canvas):
        n = next((x for x in self.data["nodes"] if x["id"] == nid), None)
        if not n:
            return None
        r = self.node_rect(n, canvas)
        if pin == "exec":
            return (r.x, r.y + 8)
        return (r.right, r.y + 8)

    def add_node(self, nt):
        nid = max([n["id"] for n in self.data["nodes"]] + [0]) + 1
        self.data["nodes"].append({"id": nid, "type": nt, "x": 60, "y": 60, "params": {}})

    def handle_key(self, ev):
        if ev.key == pygame.K_DELETE and self.selected is not None:
            self.data["nodes"] = [n for n in self.data["nodes"] if n["id"] != self.selected]
            self.data["links"] = [l for l in self.data["links"]
                                  if l["from"][0] != self.selected and l["to"][0] != self.selected]
            self.selected = None
            return True
        return False


class MaterialEditor:
    def __init__(self, session, rel_path):
        self.s = session
        self.path = rel_path
        self.data = {}
        self.load()
        self.focus = None
        self.buffers = {}
        self.open_rid = None
        self.msg = ""

    def load(self):
        p = os.path.join(self.s.project_root, self.path)
        try:
            with open(p) as f:
                self.data = json.load(f)
        except (OSError, ValueError) as exc:
            self.msg = str(exc)

    def save(self):
        p = os.path.join(self.s.project_root, self.path)
        with open(p, "w") as f:
            json.dump(self.data, f, indent=1)
        self.msg = "Sauvegarde OK"
        self.s.refresh_assets()

    def draw(self, st, surf, rect, focused):
        style.panel(surf, rect)
        pygame.draw.rect(surf, style.BG_DARK, (rect.x, rect.y, rect.width, 26))
        surf.blit(style.text("Materiau - " + self.path, "small", (140, 200, 230)),
                  (rect.x + 8, rect.y + 6))
        x = rect.right - 160
        if ui.button(st, surf, "me.save", pygame.Rect(x, rect.y + 3, 74, 20), "Sauver"):
            self.save()
        if ui.button(st, surf, "me.close", pygame.Rect(x + 80, rect.y + 3, 74, 20), "Fermer"):
            return False
        cy = rect.y + 40
        fr = pygame.Rect(rect.x + 140, 0, 160, 18)
        for key, kind in (("baseColor", "color"), ("metallic", "float"), ("roughness", "float"),
                          ("emissiveColor", "color"), ("emissiveStrength", "float"),
                          ("opacity", "float"), ("normalScale", "float"), ("uvScale", "float")):
            if key not in self.data:
                continue
            surf.blit(style.text(key, "small"), (rect.x + 12, cy))
            r = fr.copy()
            r.y = cy
            if kind == "color":
                v = self.data[key]
                newv = ui.color_field(st, surf, "mat." + key, pygame.Rect(r.x, r.y - 2, 300, 22), v)
                if any(abs(a - b) > 0.004 for a, b in zip(newv, v)):
                    self.data[key] = [round(c, 4) for c in newv]
            else:
                v = self.data[key]
                if "mat." + key not in self.buffers:
                    self.buffers["mat." + key] = f"{v:g}"
                newv, self.focus = ui.text_field(st, surf, "mat." + key, r, self.buffers["mat." + key],
                                                 self.focus, mono=True)
                self.buffers["mat." + key] = newv
                try:
                    self.data[key] = float(newv)
                except ValueError:
                    pass
            cy += 28
        surf.blit(style.text(self.msg or "Les materiaux s'appliquent via Mesh > Material dans l'Inspector",
                             "small", style.TEXT_DIM), (rect.x + 8, rect.bottom - 22))
        return True
