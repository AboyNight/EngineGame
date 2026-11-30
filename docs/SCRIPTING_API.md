# API de scripting AETHER (Python)

Chaque objet peut porter un composant **Script** pointant vers un fichier
`Scripts/*.py`. Le moteur (CPython embarqué) instancie la classe `Script` de
ce fichier au début du jeu et appelle ses méthodes à chaque tick.

## Squelette

```python
class Script:
    def begin_play(self):
        pass          # appelé une fois au démarrage du jeu

    def update(self, delta):
        pass          # appelé chaque frame (delta en secondes)
```

## `self.engine` — façade principale

| Membre | Description |
|---|---|
| `self.engine.entity` | `EntityRef` de l'objet porteur (`.id`, `.name`, `.position`, `.destroy()`) |
| `self.engine.transform` | `.position`, `.rotation` (degrés), `.scale` — lisibles et assignables |
| `self.engine.input.is_pressed(key)` | état clavier ("forward", "back", "left", "right", "jump", "run") |
| `self.engine.log(msg)` | écrit dans les logs du moteur |
| `self.engine.time()` | temps de jeu en secondes |
| `self.engine.find(name)` | `EntityRef` du premier objet nommé `name`, sinon `None` |
| `self.engine.spawn(name, position, mesh)` | crée un objet (ex. `"builtin:sphere"`) |
| `self.engine.distance(other)` | distance à un autre objet (`EntityRef` **ou** id) |
| `self.engine.translate(delta)` | déplacement relatif |
| `self.engine.move_forward(dist)` / `.strafe(dist)` | déplacement orienté par le yaw |
| `self.engine.raycast(origin, direction, max_dist)` | `{"entity", "point", "normal", "distance"}` ou `None` |
| `self.engine.save_game(slot)` / `load_game(slot)` | écrit/relit `Saves/<slot>.asave` (réel) |
| `self.engine.list_saves()` | slots présents sur disque |
| `self.engine.vars` | variables publiques du composant (dict) |

Les touches acceptées par `input.is_pressed` : `forward`, `back`, `left`,
`right`, `jump`, `run` (l'éditeur mappe ZQSD/WASD + flèches dessus).

## Blueprints (`.abp`)

JSON : `{"format": "aether-blueprint", "variables": {}, "nodes": [...], "links": [...]}`.

Nodes **exec** : `EventBeginPlay`, `EventUpdate`, `EventKey(key)` (front
montant), `Branch(condition)` (pins `true`/`false`), `Sequence`, `Delay`,
`ForLoop`, `Print(text)`, `SetVariable(name,value)`, `Move(dx,dy,dz,speed)`,
`Rotate(degPerSec,axis 0/1/2)`, `SetPosition(x,y,z)`, `SetScale(scale)`,
`ToggleVisibility`, `Spawn(name,mesh,x,y,z)`, `Destroy(entity)`,
`SaveGame(slot)`, `LoadGame(slot)`.

Nodes **valeur** : `Number(value)`, `Variable(name)`, `KeyDown(key)`, `Time`,
`Random(min,max)`, `PositionX/Y/Z`, `Math(op,a,b)` (+ - * /),
`Compare(op,a,b)` (== != < > <= >=).

Liens : `{"from": [nodeId, pin], "to": [nodeId, pin]}` — pins exec
(`exec`, `true`, `false`, `body`, `done`, `then_0/1/2`) et pins data
(`value`, `condition`, `dx`...). Un lien data vers un paramètre prime sur la
valeur littérale.

Exemple (porte qui s'ouvre tant que E est maintenue) :

```
EventUpdate ─exec→ Branch ─true→ Move(dx=0, dy=1, dz=0, speed=2.5)
                    ↑condition
             KeyDown(key="e")
```

Debug : pendant le Play, l'éditeur affiche les nodes exécutés du tick
(`stats.bpExecuted`) et la VM remonte `ctx.error` sur un node inconnu ou un
cycle de données trop profond.
