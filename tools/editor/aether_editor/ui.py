"""Small immediate-mode widget toolkit for the AETHER editor."""
import pygame

from . import style


class UIState:
    """Per-frame interaction state shared by widgets."""

    def __init__(self):
        self.hot = None
        self.active = None
        self.mouse = (0, 0)
        self.clicked = False
        self.released = False
        self.text_input = None
        self.consume_click = False

    def take_click(self):
        if self.consume_click:
            return False
        self.consume_click = True
        return True


def inside(rect, pos):
    return rect.collidepoint(pos)


def button(st, surf, rid, rect, label, enabled=True, danger=False, active=False):
    hov = enabled and inside(rect, st.mouse) and st.hot is None
    if hov and st.clicked and st.active is None:
        st.active = rid
    pressed = st.active == rid
    style.button(surf, rect, label, hovered=hov, active=active or pressed,
                 enabled=enabled, danger=danger)
    result = False
    if pressed and st.released and inside(rect, st.mouse):
        result = True
        st.active = None
    elif st.released and st.active == rid:
        st.active = None
    return result


def toggle(st, surf, rid, rect, label, value):
    return button(st, surf, rid, rect, label, active=value)


def checkbox(st, surf, rid, rect, value):
    hov = inside(rect, st.mouse) and st.hot is None
    bg = style.BG_HOVER if hov else style.BG_FIELD
    pygame.draw.rect(surf, bg, rect, border_radius=3)
    pygame.draw.rect(surf, style.BORDER, rect, 1, border_radius=3)
    if value:
        pygame.draw.rect(surf, style.ACCENT, rect.inflate(-6, -6), border_radius=2)
    clicked = False
    if hov and st.clicked and st.active is None:
        st.active = rid
    if st.active == rid and st.released and inside(rect, st.mouse):
        clicked = True
        st.active = None
    return clicked


def label(surf, rect, s, color=style.TEXT, font="normal", align="left"):
    t = style.text(s, font, color)
    if align == "left":
        pos = (rect.x, rect.centery - t.get_height() // 2)
    elif align == "center":
        pos = (rect.centerx - t.get_width() // 2, rect.centery - t.get_height() // 2)
    else:
        pos = (rect.right - t.get_width(), rect.centery - t.get_height() // 2)
    surf.blit(t, pos)


def text_field(st, surf, rid, rect, value, focused_rid, placeholder="",
               mono=False, on_enter=None):
    """Returns (new_value, focused_now). Text editing via st.text_input events."""
    focused = focused_rid == rid
    hov = inside(rect, st.mouse) and st.hot is None
    bg = style.BG_FIELD
    if hov:
        bg = style.BG_HOVER
    if focused:
        bg = (48, 54, 66)
    pygame.draw.rect(surf, bg, rect, border_radius=3)
    pygame.draw.rect(surf, style.ACCENT if focused else style.BORDER, rect, 1, border_radius=3)
    clicked = hov and st.clicked
    if clicked:
        focused_rid = rid
    if focused:
        for ch in st.text_input:
            value += ch
        for ev in getattr(st, "raw_events", []):
            if ev.type == pygame.KEYDOWN:
                if ev.key == pygame.K_BACKSPACE:
                    value = value[:-1]
                elif ev.key == pygame.K_RETURN and on_enter:
                    on_enter(value)
                elif ev.key == pygame.K_ESCAPE:
                    focused_rid = None
    shown = value if value else placeholder
    col = style.TEXT if value else style.TEXT_DIM
    font = "mono" if mono else "normal"
    t = style.text(shown, font, col)
    if t.get_width() > rect.width - 10:
        surf.blit(t, (rect.right - 5 - t.get_width(), rect.centery - t.get_height() // 2))
    else:
        surf.blit(t, (rect.x + 5, rect.centery - t.get_height() // 2))
    if focused and (pygame.time.get_ticks() // 500) % 2 == 0:
        cx = rect.x + 5 + t.get_width()
        pygame.draw.line(surf, style.TEXT, (cx, rect.y + 3), (cx, rect.bottom - 3))
    return value, focused_rid


def slider(st, surf, rid, rect, value, vmin, vmax):
    hov = inside(rect, st.mouse)
    pygame.draw.rect(surf, style.BG_FIELD, rect, border_radius=2)
    frac = 0.0
    if vmax > vmin:
        frac = max(0.0, min(1.0, (value - vmin) / (vmax - vmin)))
    fill = rect.copy()
    fill.width = max(2, int(rect.width * frac))
    pygame.draw.rect(surf, style.ACCENT if hov else style.ACCENT_DIM, fill, border_radius=2)
    dragging = st.active == rid
    if hov and st.clicked and st.active is None:
        st.active = rid
        dragging = True
    if dragging:
        if st.mouse[0] != rect.x and rect.width > 1:
            frac = max(0.0, min(1.0, (st.mouse[0] - rect.x) / rect.width))
            value = vmin + frac * (vmax - vmin)
        if st.released:
            st.active = None
    return value


def color_field(st, surf, rid, rect, rgb):
    r = rect.copy()
    sw = pygame.Rect(r.x, r.y, 26, r.height)
    pygame.draw.rect(surf, (int(rgb[0] * 255), int(rgb[1] * 255), int(rgb[2] * 255)), sw)
    pygame.draw.rect(surf, style.BORDER, sw, 1)
    vals = [rgb[0], rgb[1], rgb[2]]
    names = "RGB"
    cols = (style.AXIS_X, style.AXIS_Y, style.AXIS_Z)
    x = sw.right + 4
    w = (r.right - x - 4) // 3
    for i in range(3):
        bar = pygame.Rect(x, r.y + 2, w - 4, r.height - 4)
        vals[i] = slider(st, surf, f"{rid}.{names[i]}", bar, vals[i], 0.0, 1.0)
        t = style.text(names[i], "small", cols[i])
        surf.blit(t, (bar.x, bar.y - 1))
        x += w
    return vals


def dropdown(st, surf, rid, rect, options, index, open_rid):
    """Returns (new_index, new_open_rid). One dropdown open at a time."""
    open_now = open_rid == rid
    hov = inside(rect, st.mouse) and st.hot is None
    bg = style.BG_HOVER if hov else style.BG_FIELD
    pygame.draw.rect(surf, bg, rect, border_radius=3)
    pygame.draw.rect(surf, style.BORDER, rect, 1, border_radius=3)
    cur = options[index] if 0 <= index < len(options) else "?"
    t = style.text(cur, "small")
    surf.blit(t, (rect.x + 6, rect.centery - t.get_height() // 2))
    arrow = "v" if open_now else "^"
    ta = style.text(arrow, "small", style.TEXT_DIM)
    surf.blit(ta, (rect.right - 14, rect.centery - ta.get_height() // 2))
    if hov and st.clicked and st.active is None:
        open_rid = rid if not open_now else None
    elif st.clicked and open_now and not inside(rect, st.mouse):
        open_rid = None
    if open_now:
        lh = rect.height
        total = len(options) * lh
        area = pygame.Rect(rect.x, rect.bottom, rect.width, total)
        pygame.draw.rect(surf, style.BG_PANEL, area)
        pygame.draw.rect(surf, style.ACCENT, area, 1)
        for i, opt in enumerate(options):
            opt_rect = pygame.Rect(rect.x, rect.bottom + i * lh, rect.width, lh)
            hov_i = inside(opt_rect, st.mouse)
            if hov_i:
                pygame.draw.rect(surf, style.BG_HOVER, opt_rect)
            ti = style.text(opt, "small", style.TEXT if hov_i else style.TEXT_DIM)
            surf.blit(ti, (opt_rect.x + 6, opt_rect.centery - ti.get_height() // 2))
            if hov_i and st.clicked:
                index = i
                open_rid = None
    return index, open_rid
