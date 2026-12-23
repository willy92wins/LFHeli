# OH-1

A light helicopter with two seats, one behind the other. Load it after the core on the server and on every client:
`-mod=@LFHeliCore;@LFHeli_OH1`. The class is `LFHeli_OH1`.

## Parts

A new airframe needs a `CarBattery`, a `SparkPlug` and fuel to start. It also takes two `HeadlightH7`. The tank holds 90 L,
about one hour of flight.

It needs a `CarRadiator` with coolant too: below half of the coolant, the engine damages itself while it runs. Players
cannot refill it, because the model has no radiator to aim at, so fill it when you spawn the airframe. `OnDebugSpawn()`
mounts those parts and fills the fuel, the coolant and the oil.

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

## Flight profile

Copy [`examples/tuning/LFHeli_OH1.json`](../examples/tuning/LFHeli_OH1.json) to `$profile:LFHeli/` with the server stopped.
When the roll keys are released the helicopter keeps its bank and goes on turning. The opposite key or `X` levels it.

## Model and terms

The models and textures are a rework of a free helicopter model. Its author shares it for informational and educational
use, not for commercial use, and asks that the original notes travel with it. They are in
`LFHeli_OH1/third_party/HeliSpy/`, and [`THIRD-PARTY.md`](../THIRD-PARTY.md) sums up the terms.

The `.p3d` files are editable MLOD models. The six levels of detail of the whole helicopter have 201,347, 52,912, 24,936,
16,377, 4,879 and 1,240 triangles. Pack the folder with the prefix `LFHeli`, not with the name of the folder: the models
carry that path inside.
