# MH-6 Little Bird

`LFHeli_MH6` is a light four-seat helicopter for `LFHeliCore`. Load both addons on the server and on every client, the
core first: `-mod=@LFHeliCore;@LFHeli_MH6`.

| Class | What it is |
|---|---|
| `LFHeli_MH6` | Two pods with seven rockets each |
| `LFHeli_MH6_Transport` | The same airframe without pods. It does not shoot and shows no ammunition |

A new airframe needs a `CarBattery`, a `SparkPlug`, a `HeadlightH7` and fuel. The tank holds 60 L, about one hour of
flight. The optional Central Economy entries are in [`docs/LFHeli_MH6/CE`](LFHeli_MH6/CE), with a nominal of zero.

## Seats

| Seat | Place | Role |
|---|---|---|
| 0 | Front left | Pilot |
| 1 | Front right | Copilot, with the FLIR |
| 2 | Rear left | Passenger |
| 3 | Rear right | Passenger |

People leave the helicopter at the point where they got in: the front seats ahead of the pods and the rear seats behind
them. Each row has its own animation instance (`anims/*.asi`) and each seat its own get-out clip, because the game leaves
the character where the clip ends. Each clip ends about half a metre above the ground, as those of the game do, and a
short fall does the rest. See `LFHeli_MH6_Exits.c`.

## Shooting

- The right mouse button, or `B` on a controller, fires one rocket for every click. Held down, it fires one per second.
- The rockets leave from alternate sides and fly to the point under the pipper. The engine has to be running.
- The impact has the effect of an M67 grenade.
- The HUD shows the rockets left on each side, and each one disappears from its tube.
- They are not reloaded while playing. A server script can put them back.
- A pole or a street lamp far from every player may not stop a rocket on the server: the pilot sees it burst there and
  the damage lands farther on. Buildings stop it at any distance.

## The fourteen rockets

Each rocket of `LFHeli_MH6` is a part of its own with its own hidden selection.

| Pod | Name | Index in `hiddenSelections` | Number in script |
|---|---|---|---|
| Left | `rocket_l_1` to `rocket_l_7` | 17 to 23 | 0 to 6 |
| Right | `rocket_r_1` to `rocket_r_7` | 24 to 30 | 7 to 13 |

In each pod, numbers 1 to 6 go clockwise from the upper left tube, seen from the cabin. Number 7 is the one in the middle.

From a server script. Every player sees the change, also those who join later, and it is saved with the vehicle:

```c
LFHeli_MH6 heli;
heli.MH6SetRocket(0, false);              // takes out rocket_l_1
heli.MH6SetRocket(0, true);               // puts it back
bool loaded = heli.MH6HasRocket(0);

vector position, direction;               // tip of the rocket and where it points, world space
heli.MH6RocketMuzzle(0, position, direction);
```

With the hidden selection, for another texture or material on one rocket. An empty string does not hide it, a transparent
texture does. A rocket hidden this way still counts as loaded:

```c
heli.SetObjectTexture(17, "#(argb,8,8,3)color(0,0,0,0,CA)");
heli.SetObjectTexture(17, "lfheli_mh6\\data\\mh6_rocket_co.paa");
```

## FLIR of the copilot

With the engine running, hold the action key to open the sight. The ball under the nose turns without a stop to the
sides, 45 degrees up and down to the vertical. The mouse or `W`, `A`, `S` and `D` move it, the wheel or `+` and `-` zoom
from 1 to 8, `Q` changes between normal, night and thermal vision, and `Esc` or `Space` closes it.

## Paint

Inherit from `LFHeli_MH6` and change the textures of these selections: 11 `camo_body`, 12 `camo_parts` (rotors, skids and
mounts), 13 `camo_pods`, 14 `camo_interior`, 15 `camo_glass`.

## Flight profile

The first time, the server writes `$profile:LFHeli/LFHeli_MH6.json` and `$profile:LFHeli/LFHeli_MH6_Transport.json` with
the force modes and controls that answer quicker than those of the other airframes. The same values are in
`examples/tuning/`.

| Measured in the game | |
|---|---|
| Top speed, after 16 seconds with the nose down | 157 km/h |
| From hover to 100 km/h | 5.4 seconds |
| Bank of 25 degrees | 0.9 seconds |
| Turn with the pedals | 34 degrees per second |

An existing file is never touched. The top speed comes from `lfheliCruiseDrag`, in the `config.cpp` of the addon, but the
answer of the controls comes from the file. A server that wrote its files with an earlier version keeps the slower controls
until they are replaced with those of `examples/tuning/`, or deleted, with the server stopped.

When the roll keys are released the helicopter keeps its bank and goes on turning. The opposite key levels it. `X`, the
auto-hover, levels it too, and then brakes and holds it in place.

## Model

`LFHeli_MH6.p3d`, `LFHeli_MH6_Transport.p3d` and `LFHeli_MH6_Rocket.p3d` are editable MLOD models that share `model.cfg`.
Keep the prefix `LFHeli_MH6`. The levels of detail of the armed one have 66,294, 31,616, 13,918, 4,289, 1,659 and 1,170
triangles. The fuselage is 7.28 m long and the main rotor measures 8.38 m.
