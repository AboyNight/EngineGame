"""3D Viewport panel - renders through the aether_viewport process."""
import math
import pygame

from . import style, ui

GIZMO_X = 0xF0000001
GIZMO_Y = 0xF0000002
GIZMO_Z = 0xF0000003


def look_at(eye, target, up=(0, 1, 0)):
    fx, fy, fz = (target[0] - eye[0], target[1] - eye[1], target[2] - eye[2])
    ln = math.sqrt(fx * fx + fy * fy + fz * fz) or 1.0
    fx, fy, fz = fx / ln, fy / ln, fz / ln
    rx, ry, rz = fy * up[2] - fz * up[1], fz * up[0] - fx * up[2], fx * up[1] - fy * up[0]
    ln = math.sqrt(rx * rx + ry * ry + rz * rz) or 1.0
    rx, ry, rz = rx / ln, ry / ln, rz / ln
    ux, uy, uz = ry * fz - rz * fy, rz * fx - rx * fz, rx * fy - ry * fx
    return [[rx, ry, rz, -(rx * eye[0] + ry * eye[1] + rz * eye[2])],
            [ux, uy, uz, -(ux * eye[0] + uy * eye[1] + uz * eye[2])],
            [-fx, -fy, -fz, fx * eye[0] + fy * eye[1] + fz * eye[2]]]


def perspective(fovy_deg, aspect, zn, zf):
    f = 1.0 / math.tan(math.radians(fovy_deg) * 0.5)
    return [[f / aspect, 0, 0, 0], [0, f, 0, 0],
            [0, 0, zf / (zn - zf), zf * zn / (zn - zf)], [0, 0, -1, 0]]


def mat_mul(a, b):
    return [[sum(a[i][k] * b[k][j] for k in range(4)) for j in range(4)] for i in range(4)]


def project_point(m, p):
    x, y, z = p
    cx = m[0][0] * x + m[0][1] * y + m[0][2] * z + m[0][3]
    cy = m[1][0] * x + m[1][1] * y + m[1][2] * z + m[1][3]
    cw = m[3][0] * x + m[3][1] * y + m[3][2] * z + m[3][3]
    if cw <= 1e-6:
        return None
    return (cx / cw, cy / cw)


class ViewportPanel:
    def __init__(self, session):
        self.s = session
        self.mode_idx = 0
        self.modes = ["lit", "unlit", "wire", "materials", "lighting"]
        self.mode_names = ["Lit", "Unlit", "Filaire", "Materiaux", "Eclairage"]
        self.grid = True
        self.gizmos = True
        self.speed = 12.0
        self.tool = "move"
        self.drag_axis = None
        self.drag_start = None
        self.drag_entity = None
        self.drag_origin_rot = [0.0, 0.0, 0.0]
        self.drag_origin_scale = [1.0, 1.0, 1.0]
        self.frame_surf = None
        self.open_rid = None
        self.fly_keys = set()

    def send_view(self):
        self.s.client.call("view", w=max(2, self._w), h=max(2, self._h), mode=self.modes[self.mode_idx],
                           grid=self.grid, gizmos=self.gizmos and not self.s.playing,
                           selected=self.s.selected or 0)

    def draw(self, st, surf, rect):
        self.rect = rect
        self._w, self._h = max(2, rect.width), max(2, rect.height)
        self.send_view()
        frame = self.s.client.frame(timeout=10.0)
        if frame:
            w, h = min(frame["w"], self._w), min(frame["h"], self._h)
            need = w * h * 3
            rgb = frame["rgb"][:need]
            if len(rgb) == need:
                s2 = pygame.image.frombuffer(rgb, (w, h), "RGB")
                if (w, h) != (self._w, self._h):
                    s2 = pygame.transform.smoothscale(s2, (self._w, self._h))
                self.frame_surf = s2
        if self.frame_surf is not None:
            surf.blit(self.frame_surf, (rect.topleft))
        else:
            pygame.draw.rect(surf, style.BG_DARK, rect)
            surf.blit(style.text(self.s.client.error or "En attente du moteur...",
                                 "small", style.WARN), (rect.x + 12, rect.y + 12))
        pygame.draw.rect(surf, style.BORDER, rect, 1)
        self._overlay(st, surf, rect)

    def _overlay(self, st, surf, rect):
        # top-left: render mode dropdown + toggles
        r = pygame.Rect(rect.x + 8, rect.y + 8, 110, 22)
        self.mode_idx, self.open_rid = ui.dropdown(st, surf, "vp.mode", r, self.mode_names,
                                                   self.mode_idx, self.open_rid)
        gr = pygame.Rect(rect.x + 126, rect.y + 8, 60, 22)
        if ui.toggle(st, surf, "vp.grid", gr, "Grille", self.grid):
            self.grid = not self.grid
        gz = pygame.Rect(rect.x + 192, rect.y + 8, 60, 22)
        if ui.toggle(st, surf, "vp.giz", gz, "Gizmos", self.gizmos):
            self.gizmos = not self.gizmos
        tx = rect.x + 260
        for tid, lab in (("move", "G Deplacer"), ("rotate", "R Rotation"), ("scale", "S Echelle")):
            tr = pygame.Rect(tx, rect.y + 8, 88, 22)
            if ui.toggle(st, surf, "vp.tool." + tid, tr, lab, self.tool == tid):
                self.tool = tid
            tx += 92
        if self.s.playing:
            pr = pygame.Rect(rect.centerx - 60, rect.y + 8, 120, 22)
            pygame.draw.rect(surf, (20, 40, 24), pr, border_radius=3)
            surf.blit(style.text("MODE JEU - Echap", "small", style.GOOD),
                      (pr.centerx - 52, pr.y + 4))
        # bottom-left: camera speed + hint
        sr = pygame.Rect(rect.x + 8, rect.bottom - 26, 140, 16)
        v = ui.slider(st, surf, "vp.speed", sr, self.speed, 2.0, 60.0)
        self.speed = v
        surf.blit(style.text(f"Vitesse {v:.0f}", "small", style.TEXT_DIM), (sr.right + 6, sr.y))
        surf.blit(style.text("Clic droit: regarder  -  ZQSD/WASD: voler  -  C/E: descendre/monter  -  F: focus  -  G/R/S: deplacer/rotation/echelle",
                             "small", style.TEXT_DIM), (rect.centerx - 280, rect.bottom - 18))
        # stats
        stats = self.s.stats or {}
        surf.blit(style.text(
            f"FPS {stats.get('fps', 0):5.1f}  tri {stats.get('triangles', 0)}  draw {stats.get('drawCalls', 0)}  {stats.get('renderMs', 0):.1f} ms",
            "mono_small", style.TEXT_DIM), (rect.right - 260, rect.bottom - 18))

    # ---------------- camera + mouse interaction ----------------
    def _in_overlay(self, x, y):
        if y < self.rect.y + 34 and x < self.rect.x + 560:
            return True
        return y > self.rect.bottom - 30

    def handle_mouse(self, st, ev):
        rect = self.rect
        if not rect.collidepoint(st.mouse):
            return
        if ev.type == pygame.MOUSEWHEEL:
            self.speed = max(2.0, min(60.0, self.speed * (1.15 if ev.y > 0 else 0.87)))
        elif ev.type == pygame.MOUSEBUTTONDOWN and ev.button == 3:
            self._right_drag = True
            pygame.event.set_grab(True)
            pygame.mouse.set_visible(False)
        elif ev.type == pygame.MOUSEBUTTONUP and ev.button == 3:
            self._right_drag = False
            pygame.event.set_grab(False)
            pygame.mouse.set_visible(True)
        elif ev.type == pygame.MOUSEMOTION and getattr(self, "_right_drag", False):
            self.s.client.call("look", dx=ev.rel[0] * 0.004, dy=ev.rel[1] * 0.004)
        elif ev.type == pygame.MOUSEBUTTONDOWN and ev.button == 1 and not self.s.playing:
            x, y = ev.pos[0] - rect.x, ev.pos[1] - rect.y
            if self.open_rid is not None or self._in_overlay(ev.pos[0], ev.pos[1]):
                return
            rep = self.s.client.call("pickbuf", x=int(x), y=int(y))
            picked = rep.get("entity", 0)
            if self.tool == "move":
                if picked == GIZMO_X:
                    self.drag_axis = "x"
                elif picked == GIZMO_Y:
                    self.drag_axis = "y"
                elif picked == GIZMO_Z:
                    self.drag_axis = "z"
                else:
                    if picked:
                        self.s.select(picked)
                    else:
                        self.drag_axis = None
                        self.s.select(None)
                        return
            else:
                if picked and picked < 0xF0000000:
                    self.s.select(picked)
                elif not picked:
                    self.s.select(None)
                    return
            if self.s.selected and (self.drag_axis or self.tool in ("rotate", "scale")):
                self.drag_entity = self.s.selected
                self.drag_start = st.mouse
                self.s.begin_transform_undo(self.drag_entity)
                e = self.s.entity(self.drag_entity)
                self.drag_origin = list(e["transform"]["position"])
                self.drag_origin_rot = list(e["transform"]["rotation"])
                self.drag_origin_scale = list(e["transform"]["scale"])
        elif ev.type == pygame.MOUSEBUTTONUP and ev.button == 1:
            if self.drag_entity:
                self.s.commit_transform_undo()
            self.drag_axis = None
            self.drag_entity = None
        elif ev.type == pygame.MOUSEMOTION and self.drag_entity:
            if self.drag_axis:
                self._drag_move(st.mouse)
            elif self.tool == "rotate":
                self._drag_rotate(st.mouse)
            elif self.tool == "scale":
                self._drag_scale(st.mouse)

    def _drag_rotate(self, mouse):
        e = self.s.entity(self.drag_entity)
        if not e:
            return
        dx = mouse[0] - self.drag_start[0]
        dy = mouse[1] - self.drag_start[1]
        rot = list(self.drag_origin_rot)
        rot[1] = self.drag_origin_rot[1] + dx * 0.5
        rot[0] = self.drag_origin_rot[0] + dy * 0.5
        if self.s.snap:
            rot = [round(v / 15.0) * 15.0 for v in rot]
        self.s.set_transform(self.drag_entity, rotation=rot)

    def _drag_scale(self, mouse):
        e = self.s.entity(self.drag_entity)
        if not e:
            return
        dx = mouse[0] - self.drag_start[0]
        k = max(0.05, 1.0 + dx * 0.01)
        scale = [max(0.05, v * k) for v in self.drag_origin_scale]
        self.s.set_transform(self.drag_entity, scale=scale)

    def _drag_move(self, mouse):
        e = self.s.entity(self.drag_entity)
        if not e:
            return
        axis_idx = {"x": 0, "y": 1, "z": 2}[self.drag_axis]
        pos = e["transform"]["position"]
        cam = self.s.cam
        w, h = self._w, self._h
        vp = mat_mul(perspective(cam["fov"], w / max(1, h), 0.1, 4000.0),
                     look_at(cam["pos"], self._cam_target()))
        axis = [[1, 0, 0], [0, 1, 0], [0, 0, 1]][axis_idx]
        p0 = project_point(vp, pos)
        p1 = project_point(vp, [pos[0] + axis[0], pos[1] + axis[1], pos[2] + axis[2]])
        if not p0 or not p1:
            return
        sx, sy = p1[0] - p0[0], p1[1] - p0[1]
        ln2 = sx * sx + sy * sy
        if ln2 < 1e-9:
            return
        dx_px = (mouse[0] - self.drag_start[0]) / w * 2 - 0
        # project mouse delta onto screen-space axis
        md = (mouse[0] - self.drag_start[0], mouse[1] - self.drag_start[1])
        t = (md[0] * sx + md[1] * sy) / ln2
        dist = math.sqrt((p1[0] - p0[0]) ** 2 + (p1[1] - p0[1]) ** 2)
        cam_dist = max(1.0, math.dist(cam["pos"], pos))
        world_per_screen = 2.0 * cam_dist * math.tan(math.radians(cam["fov"]) * 0.5) / max(1, h)
        newv = self.drag_origin[axis_idx] + t * dist * world_per_screen
        if self.s.snap:
            newv = round(newv * 2) / 2.0
        newpos = list(pos)
        newpos[axis_idx] = newv
        self.s.set_transform(self.drag_entity, position=newpos)

    def _cam_target(self):
        cam = self.s.cam
        pr, yr = math.radians(cam["pitch"]), math.radians(cam["yaw"])
        fwd = [math.cos(pr) * math.sin(yr), math.sin(pr), -math.cos(pr) * math.cos(yr)]
        return [cam["pos"][0] + fwd[0], cam["pos"][1] + fwd[1], cam["pos"][2] + fwd[2]]

    def focus_selection(self):
        e = self.s.entity(self.s.selected)
        if not e:
            return
        pos = e["transform"]["position"]
        self.s.cam["pos"] = [pos[0] + 6, pos[1] + 4, pos[2] + 8]

    def fly(self, keys, dt):
        if self.s.playing:
            return
        cam = self.s.cam
        pr, yr = math.radians(cam["pitch"]), math.radians(cam["yaw"])
        fwd = [math.cos(pr) * math.sin(yr), math.sin(pr), -math.cos(pr) * math.cos(yr)]
        right = [math.cos(yr), 0, math.sin(yr)]
        move = [0.0, 0.0, 0.0]
        spd = self.speed * dt
        if keys[pygame.K_w] or keys[pygame.K_z]:
            move = [move[i] + fwd[i] * spd for i in range(3)]
        if keys[pygame.K_s]:
            move = [move[i] - fwd[i] * spd for i in range(3)]
        if keys[pygame.K_a] or keys[pygame.K_q]:
            move = [move[i] - right[i] * spd for i in range(3)]
        if keys[pygame.K_d]:
            move = [move[i] + right[i] * spd for i in range(3)]
        if keys[pygame.K_e]:
            move[1] += spd
        if keys[pygame.K_c]:
            move[1] -= spd
        if keys[pygame.K_LSHIFT]:
            for i in range(3):
                move[i] *= 2.0
        if any(move):
            self.s.cam["pos"] = [cam["pos"][0] + move[0], cam["pos"][1] + move[1],
                                 cam["pos"][2] + move[2]]
            self.s.send_camera()
