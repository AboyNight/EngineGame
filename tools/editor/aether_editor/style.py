"""AETHER ENGINE editor theme - dark professional look."""
import pygame

BG = (24, 26, 31)
BG_PANEL = (30, 33, 40)
BG_DARK = (19, 21, 25)
BG_FIELD = (41, 45, 54)
BG_HOVER = (52, 57, 68)
BG_ACTIVE = (60, 66, 79)
BORDER = (54, 59, 70)
TEXT = (208, 214, 224)
TEXT_DIM = (135, 142, 155)
ACCENT = (86, 156, 214)
ACCENT_DIM = (60, 110, 160)
GOOD = (110, 190, 110)
WARN = (230, 180, 90)
BAD = (224, 100, 100)
AXIS_X = (224, 90, 90)
AXIS_Y = (110, 200, 110)
AXIS_Z = (90, 130, 230)

FONTS = {}


def init():
    pygame.font.init()
    FONTS["normal"] = pygame.font.SysFont("dejavusans,arial", 14)
    FONTS["small"] = pygame.font.SysFont("dejavusans,arial", 12)
    FONTS["big"] = pygame.font.SysFont("dejavusans,arial", 17, bold=True)
    FONTS["mono"] = pygame.font.SysFont("dejavusansmono,consolas,monospace", 14)
    FONTS["mono_small"] = pygame.font.SysFont("dejavusansmono,consolas,monospace", 12)


def text(s, font="normal", color=TEXT):
    return FONTS[font].render(s, True, color)


def text_size(s, font="normal"):
    return FONTS[font].size(s)


def panel(surf, rect, bg=BG_PANEL, border=BORDER):
    pygame.draw.rect(surf, bg, rect)
    pygame.draw.rect(surf, border, rect, 1)


def button(surf, rect, label, hovered=False, active=False, enabled=True, danger=False):
    bg = BG_FIELD
    if active:
        bg = ACCENT_DIM
    elif hovered and enabled:
        bg = BG_HOVER
    if danger and hovered and enabled:
        bg = (150, 60, 60)
    pygame.draw.rect(surf, bg, rect, border_radius=3)
    pygame.draw.rect(surf, BORDER, rect, 1, border_radius=3)
    col = TEXT if enabled else TEXT_DIM
    if active:
        col = (240, 244, 250)
    t = text(label, "small", col)
    surf.blit(t, (rect.centerx - t.get_width() // 2, rect.centery - t.get_height() // 2))


def hline(surf, y, x0, x1, color=BORDER):
    pygame.draw.line(surf, color, (x0, y), (x1, y))
