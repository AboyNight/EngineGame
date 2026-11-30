"""Cristal interactif : detecte le joueur, spawn une etincelle, sauvegarde."""


class Script:
    def begin_play(self):
        self.collected = False

    def update(self, delta):
        player = self.engine.find("Player")
        if player is None:
            return
        d = self.engine.distance(player.id)
        if d < 3.5 and not self.collected:
            self.collected = True
            self.engine.log("Cristal collecte ! Sauvegarde de la partie...")
            self.engine.spawn("Spark", self.engine.transform.position, "builtin:sphere")
            self.engine.transform.scale = (0.1, 0.1, 0.1)
            self.engine.save_game("slot_01")
        elif d >= 3.5 and self.collected:
            self.collected = False
            self.engine.transform.scale = (0.8, 0.8, 0.8)
