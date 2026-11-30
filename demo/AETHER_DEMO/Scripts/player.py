"""Script du joueur AETHER DEMO.

L'API complete est documentee dans docs/SCRIPTING_API.md.
Le deplacement est gere nativement par le composant CharacterController.
"""


class Script:
    def begin_play(self):
        self.engine.log("Bienvenue dans AETHER DEMO !")
        self.engine.log("ZQSD/WASD : bouger - Espace : sauter - Maj : courir - E : porte")

    def update(self, delta):
        pass
