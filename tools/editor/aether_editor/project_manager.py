"""AETHER Project Manager - create/open/duplicate/delete projects."""
import json
import os
import shutil
import pygame

from . import style, ui
from .project_templates import TEMPLATES

DEFAULT_ROOT = os.path.join(os.path.expanduser("~"), "AetherProjects")


def projects_root():
    return os.environ.get("AETHER_PROJECTS", DEFAULT_ROOT)


def list_projects():
    root = projects_root()
    out = []
    if os.path.isdir(root):
        for name in sorted(os.listdir(root)):
            pdir = os.path.join(root, name)
            meta = os.path.join(pdir, "aetherproject.json")
            if os.path.isfile(meta):
                try:
                    with open(meta) as f:
                        m = json.load(f)
                    out.append({"name": name, "template": m.get("template", "?"),
                                "path": pdir, "mtime": os.path.getmtime(meta)})
                except (ValueError, OSError):
                    pass
    out.sort(key=lambda e: -e["mtime"])
    return out


def create_project(name, template):
    root = projects_root()
    os.makedirs(root, exist_ok=True)
    pdir = os.path.join(root, name)
    if os.path.exists(pdir):
        return False, "already exists"
    for d in ("Scenes", "Scripts", "Blueprints", "Models", "Materials", "Textures",
              "Audio", "Saves", "Logs"):
        os.makedirs(os.path.join(pdir, d), exist_ok=True)
    TEMPLATES[template](pdir)
    with open(os.path.join(pdir, "aetherproject.json"), "w") as f:
        json.dump({"name": name, "template": template, "engine": "AETHER 0.1"}, f)
    return True, pdir


def delete_project(name):
    pdir = os.path.join(projects_root(), name)
    if os.path.isdir(pdir):
        shutil.rmtree(pdir, ignore_errors=True)
        return True
    return False


def duplicate_project(name):
    src = os.path.join(projects_root(), name)
    dst = src + "_copy"
    i = 1
    while os.path.exists(dst):
        dst = f"{src}_copy{i}"
        i += 1
    if os.path.isdir(src):
        shutil.copytree(src, dst)
        with open(os.path.join(dst, "aetherproject.json")) as f:
            m = json.load(f)
        m["name"] = os.path.basename(dst)
        with open(os.path.join(dst, "aetherproject.json"), "w") as f:
            json.dump(m, f)
        return True, os.path.basename(dst)
    return False, "not found"


class ProjectManager:
    def __init__(self):
        self.w, self.h = 900, 560
        self.screen = pygame.display.set_mode((self.w, self.h))
        pygame.display.set_caption("AETHER ENGINE - Project Manager")
        self.st = ui.UIState()
        self.name_buf = ""
        self.focus = None
        self.selected = None
        self.template_idx = 0
        self.open_rid = None
        self.msg = ""
        self.msg_bad = False
        self.done = None  # project dir to open

    def run(self):
        clock = pygame.time.Clock()
        while True:
            events = pygame.event.get()
            self.st.mouse = pygame.mouse.get_pos()
            self.st.clicked = False
            self.st.released = False
            self.st.text_input = ""
            self.st.raw_events = []
            for ev in events:
                if ev.type == pygame.QUIT:
                    return None
                if ev.type == pygame.MOUSEBUTTONDOWN and ev.button == 1:
                    self.st.clicked = True
                if ev.type == pygame.MOUSEBUTTONUP and ev.button == 1:
                    self.st.released = True
                if ev.type == pygame.TEXTINPUT:
                    self.st.text_input = ev.text
                if ev.type == pygame.KEYDOWN:
                    self.st.raw_events.append(ev)
            self.draw()
            pygame.display.flip()
            clock.tick(30)
            if self.done is not None:
                return self.done

    def draw(self):
        st, surf = self.st, self.screen
        surf.fill(style.BG)
        t = style.text("AETHER ENGINE", "big", style.ACCENT)
        surf.blit(t, (24, 18))
        st2 = style.text("Project Manager - creez ou ouvrez un projet", "small", style.TEXT_DIM)
        surf.blit(st2, (26, 44))

        # left: project list
        lst = pygame.Rect(24, 70, 420, 380)
        style.panel(surf, lst)
        label = style.text("Projets recents", "small", style.TEXT_DIM)
        surf.blit(label, (lst.x + 10, lst.y + 8))
        y = lst.y + 32
        for p in list_projects():
            r = pygame.Rect(lst.x + 8, y, lst.width - 16, 44)
            hov = r.collidepoint(st.mouse)
            sel = self.selected == p["name"]
            if sel:
                pygame.draw.rect(surf, style.ACCENT_DIM, r, border_radius=4)
            elif hov:
                pygame.draw.rect(surf, style.BG_HOVER, r, border_radius=4)
            pygame.draw.rect(surf, style.BORDER, r, 1, border_radius=4)
            tt = style.text(p["name"], "normal", style.TEXT)
            surf.blit(tt, (r.x + 12, r.y + 6))
            stt = style.text(f"{p['template']}  -  {p['path']}", "small", style.TEXT_DIM)
            surf.blit(stt, (r.x + 12, r.y + 24))
            if hov and st.clicked:
                self.selected = p["name"]
                self.msg = ""
            y += 50
        if y == lst.y + 32:
            e = style.text("Aucun projet. Creez-en un a droite.", "small", style.TEXT_DIM)
            surf.blit(e, (lst.x + 14, y + 8))

        # list action buttons
        bx = lst.x + 8
        by = lst.bottom + 12
        if ui.button(st, surf, "open", pygame.Rect(bx, by, 100, 30), "Ouvrir",
                     enabled=self.selected is not None):
            self.done = os.path.join(projects_root(), self.selected)
        if ui.button(st, surf, "dup", pygame.Rect(bx + 108, by, 100, 30), "Dupliquer",
                     enabled=self.selected is not None):
            ok, res = duplicate_project(self.selected)
            self.msg = res if not ok else ""
            self.msg_bad = not ok
        if ui.button(st, surf, "del", pygame.Rect(bx + 216, by, 100, 30), "Supprimer",
                     enabled=self.selected is not None, danger=True):
            delete_project(self.selected)
            self.selected = None

        # right: create
        crt = pygame.Rect(470, 70, 406, 422)
        style.panel(surf, crt)
        surf.blit(style.text("Nouveau projet", "small", style.TEXT_DIM), (crt.x + 10, crt.y + 8))
        surf.blit(style.text("Nom", "small"), (crt.x + 12, crt.y + 40))
        self.name_buf, self.focus = ui.text_field(
            st, surf, "pname", pygame.Rect(crt.x + 12, crt.y + 60, crt.width - 24, 28),
            self.name_buf, self.focus)
        surf.blit(style.text("Template", "small"), (crt.x + 12, crt.y + 100))
        names = list(TEMPLATES.keys())
        self.template_idx, self.open_rid = ui.dropdown(
            st, surf, "tmpl", pygame.Rect(crt.x + 12, crt.y + 120, crt.width - 24, 28),
            names, self.template_idx, self.open_rid)
        desc = {
            "Empty 3D": "Environnement naturel + camera libre.",
            "Third Person": "Personnage jouable (3e personne) + script + blueprint.",
            "First Person": "Personnage jouable (1re personne) + script.",
            "Open World": "Grande carte, monolithes, soleil couchant.",
            "Racing": "Piste avec cones, lac, sol dynamique.",
            "Platformer": "Plateformes et objectif, blueprint de deplacement.",
        }
        surf.blit(style.text(desc[names[self.template_idx]], "small", style.TEXT_DIM),
                  (crt.x + 12, crt.y + 158))
        if ui.button(st, surf, "create", pygame.Rect(crt.x + 12, crt.bottom - 46, 150, 32),
                     "Creer le projet"):
            if not self.name_buf.strip():
                self.msg = "Entrez un nom de projet."
                self.msg_bad = True
            else:
                ok, res = create_project(self.name_buf.strip(), names[self.template_idx])
                if ok:
                    self.done = res
                else:
                    self.msg = res
                    self.msg_bad = True

        # message + status bar
        if self.msg:
            col = style.BAD if self.msg_bad else style.GOOD
            surf.blit(style.text(self.msg, "small", col), (26, self.h - 28))
        if not find_engine_hint():
            surf.blit(style.text(
                "Moteur non compile: lancez cmake -S . -B build && cmake --build build",
                "small", style.WARN), (300, self.h - 28))


def find_engine_hint():
    from .vpclient import find_engine_bin
    return find_engine_bin("aether_viewport") is not None
