"""World Outliner, Inspector and Content Browser panels."""
import json
import os
import shutil
import pygame

from . import style, ui

QUICK_CREATE = [
    ("Empty Object", []),
    ("Cube (mesh)", ["MeshRenderer"]),
    ("Sphere", ["MeshRenderer"]),
    ("Point Light", ["Light"]),
    ("Sun", ["Sun"]),
    ("Sky", ["Sky"]),
    ("Clouds", ["Clouds"]),
    ("Fog", ["Fog"]),
    ("Terrain", ["Terrain"]),
    ("Water", ["Water"]),
    ("Camera", ["Camera"]),
    ("Character", ["MeshRenderer", "CharacterController"]),
    ("Physics Object", ["MeshRenderer", "RigidBody"]),
    ("Scripted Object", ["MeshRenderer", "Script"]),
    ("Blueprint Object", ["MeshRenderer", "Blueprint"]),
    ("Wind", ["Wind"]),
]


class Outliner:
    def __init__(self, session):
        self.s = session
        self.scroll = 0
        self.search = ""
        self.focus = None
        self.open_menu = False
        self.renaming = None
        self.rename_buf = ""

    def draw(self, st, surf, rect):
        style.panel(surf, rect)
        surf.blit(style.text("World Outliner", "small", style.TEXT_DIM), (rect.x + 10, rect.y + 6))
        # search
        self.search, self.focus = ui.text_field(
            st, surf, "outl.search",
            pygame.Rect(rect.x + 8, rect.y + 24, rect.width - 16, 22),
            self.search, self.focus, "Rechercher...")
        # toolbar
        y = rect.y + 52
        bw = (rect.width - 24) // 3
        if ui.button(st, surf, "outl.add", pygame.Rect(rect.x + 8, y, bw, 22), "+ Ajouter"):
            self.open_menu = not self.open_menu
        if ui.button(st, surf, "outl.dup", pygame.Rect(rect.x + 12 + bw, y, bw, 22), "Dupliquer",
                     enabled=self.s.selected is not None):
            self.s.duplicate(self.s.selected)
        if ui.button(st, surf, "outl.del", pygame.Rect(rect.x + 16 + 2 * bw, y, bw, 22), "Suppr.",
                     enabled=self.s.selected is not None, danger=True):
            self.s.delete(self.s.selected)
        # quick-create menu
        if self.open_menu:
            items = pygame.Rect(rect.x + 8, y + 24, 170, len(QUICK_CREATE) * 20)
            pygame.draw.rect(surf, style.BG_PANEL, items)
            pygame.draw.rect(surf, style.ACCENT, items, 1)
            for i, (label, comps) in enumerate(QUICK_CREATE):
                r = pygame.Rect(items.x, items.y + i * 20, items.width, 20)
                hov = r.collidepoint(st.mouse)
                if hov:
                    pygame.draw.rect(surf, style.BG_HOVER, r)
                surf.blit(style.text(label, "small"), (r.x + 6, r.y + 3))
                if hov and st.clicked:
                    self.s.quick_create(label, comps)
                    self.open_menu = False
            if st.clicked and not items.collidepoint(st.mouse) and \
                    not pygame.Rect(rect.x + 8, y, bw, 22).collidepoint(st.mouse):
                self.open_menu = False
        # tree
        y += 32
        clip = pygame.Rect(rect.x, y, rect.width, rect.bottom - y - 22)
        surf.set_clip(clip)
        folders = {}
        for e in self.s.entities_sorted():
            if self.search.lower() not in e["name"].lower():
                continue
            folders.setdefault(e.get("folder", ""), []).append(e)
        row_h = 20
        cy = clip.y - self.scroll
        order = sorted(folders.keys())
        for folder in order:
            fr = pygame.Rect(rect.x + 4, cy, rect.width - 8, row_h)
            surf.blit(style.text("D " + (folder or "(racine)"), "small", style.ACCENT),
                      (fr.x + 4, fr.y + 3))
            cy += row_h
            for e in folders[folder]:
                r = pygame.Rect(rect.x + 12, cy, rect.width - 24, row_h)
                sel = self.s.selected == e["id"]
                if sel:
                    pygame.draw.rect(surf, style.ACCENT_DIM, r, border_radius=3)
                elif r.collidepoint(st.mouse):
                    pygame.draw.rect(surf, style.BG_HOVER, r, border_radius=3)
                icon = "O" if e["visible"] else "x"
                surf.blit(style.text(icon, "small", style.GOOD if e["visible"] else style.TEXT_DIM),
                          (r.x + 2, r.y + 3))
                lock = "L" if e["locked"] else " "
                surf.blit(style.text(lock, "small", style.WARN if e["locked"] else style.TEXT_DIM),
                          (r.x + 14, r.y + 3))
                name = self.rename_buf if self.renaming == e["id"] else e["name"]
                col = style.TEXT if e["visible"] else style.TEXT_DIM
                t = style.text(name, "small", col)
                surf.blit(t, (r.x + 26, r.y + 3))
                if self.renaming == e["id"]:
                    pygame.draw.rect(surf, style.ACCENT, (r.x + 24, cy, r.width - 26, row_h), 1)
                if r.collidepoint(st.mouse) and st.clicked:
                    self.s.select(e["id"])
                    if self.renaming is not None and self.renaming != e["id"]:
                        self.renaming = None
                cy += row_h
        surf.set_clip(None)
        # bottom info
        surf.blit(style.text(f"{len(self.s.entities)} objets  -  clic: selection  -  F2: renommer",
                             "small", style.TEXT_DIM), (rect.x + 8, rect.bottom - 18))
        self.rows_rect = clip

    def handle_key(self, st, ev):
        if ev.key == pygame.K_F2 and self.s.selected is not None:
            self.renaming = self.s.selected
            self.rename_buf = self.s.entity(self.s.selected)["name"]
            return True
        if self.renaming is not None:
            if ev.key == pygame.K_RETURN:
                self.s.rename(self.renaming, self.rename_buf)
                self.renaming = None
                return True
            if ev.key == pygame.K_ESCAPE:
                self.renaming = None
                return True
        if ev.unicode and self.renaming is not None:
            self.rename_buf += ev.unicode
            return True
        if ev.key == pygame.K_BACKSPACE and self.renaming is not None:
            self.rename_buf = self.rename_buf[:-1]
            return True
        return False


class Inspector:
    def __init__(self, session):
        self.s = session
        self.scroll = 0
        self.focus = None
        self.buffers = {}
        self.open_rid = None
        self.tip = ""

    def draw(self, st, surf, rect):
        style.panel(surf, rect)
        surf.blit(style.text("Inspector", "small", style.TEXT_DIM), (rect.x + 10, rect.y + 6))
        e = self.s.entity(self.s.selected) if self.s.selected else None
        clip = pygame.Rect(rect.x, rect.y + 24, rect.width, rect.height - 40)
        surf.set_clip(clip)
        cy = clip.y - self.scroll
        self.tip = ""
        if e is None:
            surf.blit(style.text("Selectionnez un objet", "small", style.TEXT_DIM),
                      (rect.x + 12, cy + 6))
        else:
            cy = self._draw_entity(st, surf, rect, e, cy)
        surf.set_clip(None)
        # scrollbar hint + tooltip
        pygame.draw.rect(surf, style.BG_DARK, (rect.x, rect.bottom - 18, rect.width, 18))
        surf.blit(style.text(self.tip or "Survolez un champ pour l'aide", "small", style.TEXT_DIM),
                  (rect.x + 8, rect.bottom - 16))

    def _row(self, st, surf, rect, cy, label_text, tooltip=""):
        r = pygame.Rect(rect.x + 8, cy, rect.width - 16, 18)
        surf.blit(style.text(label_text, "small", style.TEXT_DIM), (r.x + 2, r.y + 1))
        if tooltip and r.collidepoint(st.mouse):
            self.tip = tooltip
        return cy + 18

    def _num_field(self, st, surf, rid, r, value, fmt="{:.3f}"):
        key = rid
        if key not in self.buffers:
            self.buffers[key] = fmt.format(value)
        newv, self.focus = ui.text_field(st, surf, rid, r, self.buffers[key], self.focus, mono=True)
        self.buffers[key] = newv
        try:
            return float(newv)
        except ValueError:
            return value

    def _vec3_row(self, st, surf, rid, cy, rect, vec, on_change, fmt="{:.2f}"):
        w = (rect.width - 16 - 40) // 3
        x = rect.x + 8 + 40
        cols = ("X", "Y", "Z")
        colors = (style.AXIS_X, style.AXIS_Y, style.AXIS_Z)
        vals = [vec[0], vec[1], vec[2]]
        for i in range(3):
            lab = pygame.Rect(x, cy + 1, 10, 16)
            surf.blit(style.text(cols[i], "small", colors[i]), (x, cy + 3))
            r = pygame.Rect(x + 11, cy, w - 13, 16)
            vals[i] = self._num_field(st, surf, f"{rid}.{i}", r, vals[i], fmt)
            x += w
        if vals != list(vec):
            on_change(vals)
        return cy + 20

    def _draw_entity(self, st, surf, rect, e, cy):
        r = pygame.Rect(rect.x + 8, cy, rect.width - 16, 20)
        surf.blit(style.text(e["name"], "big"), (r.x, cy + 2))
        cy += 24
        # name / folder
        cy = self._row(st, surf, rect, cy, "Nom")
        nb = pygame.Rect(rect.x + 60, cy - 18, rect.width - 76, 18)
        name, self.focus = ui.text_field(st, surf, "insp.name", nb, self.buffers.get("name", e["name"]),
                                         self.focus, on_enter=lambda v: self.s.rename(e["id"], v))
        self.buffers["name"] = name
        if name != self.buffers.get("name", "") and st.released and self.focus != "insp.name":
            self.buffers["name"] = name
        if st.released and self.focus != "insp.name" and name != e["name"]:
            self.s.rename(e["id"], name)
        cy = self._row(st, surf, rect, cy, "Dossier")
        fb = pygame.Rect(rect.x + 60, cy - 18, rect.width - 76, 18)
        fold, self.focus = ui.text_field(st, surf, "insp.folder", fb,
                                         self.buffers.get("folder", e.get("folder", "")), self.focus)
        self.buffers["folder"] = fold
        if st.released and self.focus != "insp.folder" and fold != e.get("folder", ""):
            self.s.set_field(e["id"], "folder", fold)
        cy += 4
        # visible / locked
        vr = pygame.Rect(rect.x + 8, cy, 90, 18)
        if ui.toggle(st, surf, "insp.vis", vr, "Visible" if e["visible"] else "Cache", e["visible"]):
            self.s.set_field(e["id"], "visible", not e["visible"])
        lr = pygame.Rect(rect.x + 104, cy, 80, 18)
        if ui.toggle(st, surf, "insp.lock", lr, "Bloque" if e["locked"] else "Libre", e["locked"]):
            self.s.set_field(e["id"], "locked", not e["locked"])
        cy += 26
        # transform
        surf.blit(style.text("Transform", "small", style.ACCENT), (rect.x + 10, cy))
        cy += 18
        t = e["transform"]
        cy = self._row(st, surf, rect, cy, "Position")
        cy = self._vec3_row(st, surf, "insp.pos", cy, rect, t["position"],
                            lambda v: self.s.set_transform(e["id"], position=v))
        cy = self._row(st, surf, rect, cy, "Rotation (deg)")
        cy = self._vec3_row(st, surf, "insp.rot", cy, rect, t["rotation"],
                            lambda v: self.s.set_transform(e["id"], rotation=v), "{:.1f}")
        cy = self._row(st, surf, rect, cy, "Scale")
        cy = self._vec3_row(st, surf, "insp.scale", cy, rect, t["scale"],
                            lambda v: self.s.set_transform(e["id"], scale=v))
        cy += 6
        # components (auto-generated from reflection metadata)
        for c in e.get("components", []):
            cname = c["__component"]
            meta = {m["name"]: m for m in c.get("__meta", [])}
            surf.blit(style.text(cname, "small", style.ACCENT), (rect.x + 10, cy))
            cy += 18
            for key, val in c.items():
                if key.startswith("__"):
                    continue
                m = meta.get(key, {"kind": "string", "group": "", "name": key})
                kind = m.get("kind", "string")
                cy = self._row(st, surf, rect, cy, key, m.get("tooltip", ""))
                fy = cy - 18
                fr = pygame.Rect(rect.x + 60, fy, rect.width - 70, 18)
                rid = f"insp.{cname}.{key}"
                if kind == "bool":
                    if ui.checkbox(st, surf, rid, pygame.Rect(fr.x, fy + 1, 16, 16), val):
                        self.s.set_component_prop(e["id"], cname, key, not val)
                elif kind == "enum":
                    opts = m.get("options", [])
                    idx = val if isinstance(val, int) and val < len(opts) else 0
                    new_idx, self.open_rid = ui.dropdown(st, surf, rid, fr, opts, idx, self.open_rid)
                    if new_idx != idx:
                        self.s.set_component_prop(e["id"], cname, key, new_idx)
                elif kind == "color":
                    newv = ui.color_field(st, surf, rid, pygame.Rect(fr.x, fy - 2, rect.width - 70, 22), val)
                    if any(abs(a - b) > 0.004 for a, b in zip(newv, val)):
                        self.s.set_component_prop(e["id"], cname, key, [round(v, 4) for v in newv])
                elif kind == "vec3":
                    cy2 = cy
                    cy = self._vec3_row(st, surf, rid, fy, rect, val,
                                        lambda v: self.s.set_component_prop(e["id"], cname, key, [round(x, 4) for x in v]))
                elif kind in ("float", "int"):
                    txt = f"{val:g}" if isinstance(val, (int, float)) else str(val)
                    if rid not in self.buffers:
                        self.buffers[rid] = txt
                    newv, self.focus = ui.text_field(st, surf, rid, fr, self.buffers[rid], self.focus, mono=True)
                    self.buffers[rid] = newv
                    if st.released and self.focus != rid:
                        try:
                            parsed = float(newv)
                            if kind == "int":
                                parsed = int(parsed)
                            if parsed != val:
                                self.s.set_component_prop(e["id"], cname, key, parsed)
                        except ValueError:
                            pass
                else:  # string / asset
                    if rid not in self.buffers:
                        self.buffers[rid] = str(val)
                    newv, self.focus = ui.text_field(st, surf, rid, fr, self.buffers[rid], self.focus)
                    self.buffers[rid] = newv
                    if st.released and self.focus != rid and newv != val:
                        self.s.set_component_prop(e["id"], cname, key, newv)
                    if m.get("asset") == "Script" and ui.button(
                            st, surf, rid + ".edit", pygame.Rect(fr.right - 50, fy - 20, 50, 16),
                            "Editer"):
                        self.s.open_script(val)
                    if m.get("asset") == "Blueprint" and ui.button(
                            st, surf, rid + ".editbp", pygame.Rect(fr.right - 50, fy - 20, 50, 16),
                            "Editer"):
                        self.s.open_blueprint(val)
                cy += 2
            # remove component
            if ui.button(st, surf, f"insp.{cname}.rm", pygame.Rect(rect.x + 10, cy, 90, 18),
                         "Retirer composant", danger=True):
                self.s.remove_component(e["id"], cname)
                cy += 22
            cy += 10
        # add component dropdown
        if ui.button(st, surf, "insp.addcomp", pygame.Rect(rect.x + 8, cy, rect.width - 16, 22),
                     "+ Ajouter un composant"):
            self.open_rid = "addcomp" if self.open_rid != "addcomp" else None
        if self.open_rid == "addcomp":
            from .panels import QUICK_CREATE
            allc = ["MeshRenderer", "Light", "Sun", "Sky", "Clouds", "Fog", "Terrain", "Water",
                    "Camera", "RigidBody", "CharacterController", "Script", "Blueprint", "Wind"]
            have = {c["__component"] for c in e.get("components", [])}
            opts = [c for c in allc if c not in have]
            items = pygame.Rect(rect.x + 8, cy + 24, rect.width - 16, len(opts) * 20)
            pygame.draw.rect(surf, style.BG_PANEL, items)
            pygame.draw.rect(surf, style.ACCENT, items, 1)
            for i, cname in enumerate(opts):
                r = pygame.Rect(items.x, items.y + i * 20, items.width, 20)
                hov = r.collidepoint(st.mouse)
                if hov:
                    pygame.draw.rect(surf, style.BG_HOVER, r)
                surf.blit(style.text(cname, "small"), (r.x + 6, r.y + 3))
                if hov and st.clicked:
                    self.s.add_component(e["id"], cname)
                    self.open_rid = None
        return cy + 30

    def handle_scroll(self, dy):
        self.scroll = max(0, self.scroll - dy * 40)


class ContentBrowser:
    TYPES = {
        ".ascene": ("Scene", style.GOOD), ".py": ("Script", (230, 200, 120)),
        ".abp": ("Blueprint", (200, 140, 220)), ".amat": ("Material", (140, 200, 230)),
        ".obj": ("Model", style.TEXT_DIM), ".png": ("Texture", (160, 190, 160)),
        ".jpg": ("Texture", (160, 190, 160)), ".wav": ("Audio", (200, 170, 140)),
        ".mp3": ("Audio", (200, 170, 140)), ".prefab": ("Prefab", (170, 170, 200)),
    }

    def __init__(self, session):
        self.s = session
        self.subdir = ""
        self.selected = None
        self.focus = None
        self.search = ""
        self.history = []

    def full_path(self):
        p = os.path.join(self.s.project_root, self.subdir)
        return p

    def entries(self):
        base = self.full_path()
        out = []
        try:
            for name in sorted(os.listdir(base)):
                if name in (".thumbs", ".aether", "Logs", "Saves"):
                    continue
                p = os.path.join(base, name)
                if os.path.isdir(p):
                    out.append({"name": name, "dir": True})
                else:
                    ext = os.path.splitext(name)[1].lower()
                    if self.search.lower() in name.lower():
                        out.append({"name": name, "dir": False, "ext": ext,
                                    "type": self.TYPES.get(ext, ("Fichier", style.TEXT_DIM))[0]})
        except OSError:
            pass
        return out

    def draw(self, st, surf, rect):
        style.panel(surf, rect)
        surf.blit(style.text("Content Browser", "small", style.TEXT_DIM), (rect.x + 10, rect.y + 6))
        x = rect.x + 150
        # nav + actions
        if ui.button(st, surf, "cb.up", pygame.Rect(x, rect.y + 4, 30, 20), "..",
                     enabled=bool(self.subdir)):
            self.subdir = os.path.dirname(self.subdir)
            self.selected = None
        x += 36
        for rid, lab, act in (
            ("cb.nf", "+ Dossier", "newfolder"), ("cb.imp", "Importer", "import"),
            ("cb.nm", "Nouveau...", "new"), ("cb.ren", "Renommer", "rename"),
            ("cb.del", "Supprimer", "delete"), ("cb.val", "Valider", "validate"),
        ):
            w = 66 if lab != "Importer" else 70
            if ui.button(st, surf, rid, pygame.Rect(x, rect.y + 4, w, 20), lab):
                self.action(act)
            x += w + 4
        self.search, self.focus = ui.text_field(
            st, surf, "cb.search", pygame.Rect(rect.right - 160, rect.y + 4, 150, 20),
            self.search, self.focus, "Filtrer...")
        # breadcrumb
        surf.blit(style.text(self.subdir or "/ (racine du projet)", "small", style.ACCENT),
                  (rect.x + 10, rect.y + 6))
        # grid
        clip = pygame.Rect(rect.x + 4, rect.y + 30, rect.width - 8, rect.height - 36)
        surf.set_clip(clip)
        entries = self.entries()
        cell_w, cell_h = 96, 78
        cols = max(1, clip.width // cell_w)
        for i, ent in enumerate(entries):
            cx = clip.x + (i % cols) * cell_w + 4
            cy = clip.y + (i // cols) * cell_h + 4
            r = pygame.Rect(cx, cy, cell_w - 8, cell_h - 8)
            sel = self.selected == ent["name"]
            if sel:
                pygame.draw.rect(surf, style.ACCENT_DIM, r, border_radius=4)
            elif r.collidepoint(st.mouse):
                pygame.draw.rect(surf, style.BG_HOVER, r, border_radius=4)
            pygame.draw.rect(surf, style.BORDER, r, 1, border_radius=4)
            icon_r = pygame.Rect(cx + (cell_w - 8) // 2 - 18, cy + 6, 36, 28)
            if ent.get("dir"):
                pygame.draw.rect(surf, style.ACCENT_DIM, icon_r, border_radius=2)
                t = style.text("DOS", "small", style.TEXT)
            else:
                typ, col = self.TYPES.get(ent["ext"], ("?", style.TEXT_DIM))
                pygame.draw.rect(surf, col, icon_r, 2, border_radius=2)
                t = style.text(typ[:4].upper(), "small", col)
            surf.blit(t, (icon_r.centerx - t.get_width() // 2, icon_r.centery - t.get_height() // 2))
            name = ent["name"]
            if len(name) > 13:
                name = name[:11] + ".."
            tt = style.text(name, "small", style.TEXT if not ent.get("dir") else style.ACCENT)
            surf.blit(tt, (r.centerx - tt.get_width() // 2, cy + 40))
            if r.collidepoint(st.mouse):
                if st.clicked:
                    self.selected = ent["name"]
                if st.released and st.mouse == getattr(self, "_last_press", None):
                    self.open_entry(ent)
                if st.clicked:
                    self._last_press = st.mouse
        surf.set_clip(None)

    def action(self, act):
        s = self.s
        if act == "newfolder":
            base = self.full_path()
            i = 1
            while os.path.exists(os.path.join(base, f"NewFolder{i}")):
                i += 1
            os.makedirs(os.path.join(base, f"NewFolder{i}"), exist_ok=True)
        elif act == "import":
            self.s.status = "Import: copiez le fichier dans " + self.full_path() + " (v0.1: import par copie de fichier)"
        elif act == "new":
            self.s.new_asset_dialog = self.subdir
        elif act == "rename":
            if self.selected:
                base = self.full_path()
                src = os.path.join(base, self.selected)
                stem, ext = os.path.splitext(self.selected)
                dst = os.path.join(base, stem + "_renamed" + ext)
                if os.path.exists(dst):
                    self.s.status = "Renommage: la destination existe deja"
                else:
                    os.rename(src, dst)
                    self.selected = os.path.basename(dst)
                    self.s.refresh_assets()
        elif act == "delete":
            if self.selected:
                p = os.path.join(self.full_path(), self.selected)
                try:
                    if os.path.isdir(p):
                        shutil.rmtree(p)
                    else:
                        os.remove(p)
                    self.selected = None
                    self.s.refresh_assets()
                except OSError as exc:
                    self.s.status = "Suppression impossible: " + str(exc)
        elif act == "validate":
            self.s.run_validate()

    def open_entry(self, ent):
        if ent.get("dir"):
            self.subdir = os.path.join(self.subdir, ent["name"]) if self.subdir else ent["name"]
            self.selected = None
            return
        rel = os.path.join(self.subdir, ent["name"]) if self.subdir else ent["name"]
        if ent["ext"] == ".ascene":
            self.s.load_scene(rel)
        elif ent["ext"] == ".py":
            self.s.open_script(rel)
        elif ent["ext"] == ".abp":
            self.s.open_blueprint(rel)
        elif ent["ext"] == ".amat":
            self.s.open_material(rel)
