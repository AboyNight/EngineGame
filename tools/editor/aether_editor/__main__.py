"""AETHER ENGINE editor entry point.

Usage:
  python -m aether_editor                 -> Project Manager
  python -m aether_editor --project DIR   -> editor on that project
  python -m aether_editor --project DIR --play   (reserved for packaged games)
"""
import os
import sys

os.environ.setdefault("SDL_VIDEO_CENTERED", "1")

import pygame

from . import style
from .project_manager import ProjectManager, list_projects
from .editor import EditorApp


def main():
    project = None
    args = sys.argv[1:]
    for i, a in enumerate(args):
        if a == "--project" and i + 1 < len(args):
            project = args[i + 1]
    pygame.init()
    style.init()
    pygame.display.set_mode((900, 560))
    while True:
        if project is None:
            pm = ProjectManager()
            project = pm.run()
            if project is None:
                pygame.quit()
                return
        app = EditorApp(project)
        app.run()
        if getattr(app, "restart_pm", False):
            project = None
            continue
        pygame.quit()
        return


if __name__ == "__main__":
    main()
