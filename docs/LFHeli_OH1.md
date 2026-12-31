# OH-1

A light helicopter with two seats, one behind the other. Load it after the core on the server and on every client:
`-mod=@LFHeliCore;@LFHeli_OH1`. The class is `LFHeli_OH1`.

## Parts

A new airframe needs a `CarBattery`, a `SparkPlug` and fuel to start. It takes no bulbs: the model has no headlights. The tank holds 90 L,
about one hour of flight.

It needs no radiator and no coolant. The model has no radiator to aim at, so its script turns off the rule of the cars that
damages an engine without coolant. For a test, `OnDebugSpawn()` mounts the parts and fills the tank.

The doors are separate parts: `LFHeli_door_1` for the front seat and `LFHeli_door_2` for the rear one. They open and close
from outside and from the seat.

## Seats

| Seat | Place | Role |
|---|---|---|
| 0 | Front | Pilot |
| 1 | Rear | Copilot, with the FLIR |

## FLIR

With the engine running, the copilot holds the action key to open the sight. It turns 90 degrees to each side and 45 up and
down. The mouse or `W`, `A`, `S` and `D` move it, the wheel or `+` and `-` zoom from 1 to 8, `Q` changes between normal,
night and thermal vision, and `Esc` or `Space` closes it.

In thermal vision, people stand out bright and solid, the skin a little brighter than the clothes. The weapon on the back, the
plate carrier and the dead stay cold. Infected are dimmer. Animals and vehicles with the engine running are white.

## Flight profile

The first time, the server writes `$profile:LFHeli/LFHeli_OH1.json` with the values of
[`examples/tuning/LFHeli_OH1.json`](../examples/tuning/LFHeli_OH1.json). An existing file is never touched.

When the roll keys are released the helicopter keeps its bank and goes on turning. The opposite key levels it. `X`, the
auto-hover, levels it too, and then brakes and holds it in place.

## Model and terms

The models and textures are a rework of a free helicopter model. Its author shares it for informational and educational
use, not for commercial use, and asks that the original notes travel with it. They are in
`LFHeli_OH1/third_party/HeliSpy/`, and [`THIRD-PARTY.md`](../THIRD-PARTY.md) sums up the terms.

The `.p3d` files are editable MLOD models. The six levels of detail of the whole helicopter have 201,347, 52,912, 24,936,
16,377, 4,879 and 1,240 triangles. Pack the folder with the prefix `LFHeli`, not with the name of the folder: the models
and the script module of `config.cpp` carry that path inside.
