# HH-60G Pave Hawk

A helicopter with four detachable doors, two door gunners and a sight for the copilot, in two versions. **This repository
has its code, its configuration and its animation clips, but not its models, textures or materials**: they come from a
third party and cannot be shared here (see [`THIRD-PARTY.md`](../THIRD-PARTY.md)). To use it, put your own files at the
paths that `config.cpp` names, with the bones, axes and proxies that `models/model.cfg` declares.

| Class | Seats | Back of the cabin |
|---|---|---|
| `LFHeli_HH60G_Armed` | 13 | Three seats against the wall. Main model `models/PaveHawk.p3d` |
| `LFHeli_HH60G_Cargo` | 10 | Room for six barrels of the game. Main model `models/PaveHawk_C.p3d` |
| `LFHeli_HH60G`, `LFHeli_HH60G_V18` | 10 | Earlier versions, kept for the servers that already use them |

The first two share the flight, the guns, the sight, the damage and a cargo of 300 slots, 10 by 30. The rest of this page
is about them.

## Parts

A new airframe needs a `CarBattery`, a `SparkPlug` and fuel to start. It also takes two `HeadlightH7`. The tank holds
150 L, about one hour of flight. It needs no radiator and no coolant.

The doors are `LFHH_Door_1` (pilot), `LFHH_Door_2` (copilot), `LFHH_Door_3` (left sliding door) and `LFHH_Door_4` (right
sliding door). From outside, the action opens or closes the door you look at. To take one off, land on dry ground, stop the
engine, open the door and drag it out of the inventory of the helicopter.

The Central Economy entries are in [`docs/LFHeli_HH60G/CE`](LFHeli_HH60G/CE), with a nominal of zero. Add them even if you
only place the helicopter by hand: a class without an entry expires after 30 to 60 minutes instead of 45 days.

## Seats

| Seat | Who | Way in and out |
|---|---|---|
| 0 and 1 | Pilot and copilot | Their own door |
| 2 and 3 | Left and right gunner | The sliding door of their side |
| 4 to 9 | Passengers who face out, the even seats on the left | The sliding door of their side |
| 10 to 12 | The three at the back, only in `LFHeli_HH60G_Armed` | Either sliding door |

You take the seat you look at. A closed door blocks the way. A missing one does not.

## Door guns

There is one M240 on each side, ready as soon as the gunner sits down. The gunner looks along it in first person and it
points where the gunner looks. The strip at the bottom left shows the rounds left.

| Action | Default key |
|---|---|
| Aim | Mouse |
| Fire | Hold the left mouse button |

- Each gun has its own ammunition box, `LFHH_FeedBox`, under "Door guns" in the inventory of the helicopter. It takes
  20 stacks of loose `Ammo_308Win` or `Ammo_308WinTracer` rounds, 400 in all, and nothing else.
- The boxes belong to the airframe. They appear one second after it and nobody can take them out.
- The guns turn 57 degrees to each side, 60 down and 28 up.
- They fire about nine rounds per second. A burst ends after 15 rounds: wait 2.4 s and press again.
- They can hurt players, infected and other vehicles, up to 240 m. The helicopter itself and its crew are protected.
- Players within 600 m of the gun see where each round lands.
- An open menu, or another window in front of the game, puts the gun back to safe.
- The hands stay on the grips also with a rifle in hand and the Survivor Animations mod loaded.
- With the gun up and turned all the way to the tail, an elbow of the gunner shows through the hull, below the window.

The server decides every shot. A server with safe zones or rules of its own can add them in `LFHH_Allows()`, in
`LFHeli_HH60G_Armed.c`.

## Sight of the copilot

With the engine running, the copilot holds the action key to open the sight under the nose. It turns all the way round,
30 degrees up and 90 down. The keys are those of the [OH-1](LFHeli_OH1.md#flir). The ball of the model is a fixed part and
does not turn with the sight.

## Barrels

`LFHeli_HH60G_Cargo` carries six barrels of the game, with or without holes, each on its own spot at the back. Look at a
spot through an open sliding door to put a barrel there or to take it out. The rules of the game apply: a barrel goes in
empty, can be filled on board and has to be empty again to come out.

## Damage

The game sizes the damage of the contacts for a car. This airframe weighs 6,020 kg, so its script lowers it. If the tail
rotor is destroyed, the pedals keep 35 % of their authority.

## Flight profile

The first time, the server writes `$profile:LFHeli/LFHeli_HH60G_Armed.json` or `$profile:LFHeli/LFHeli_HH60G_Cargo.json`
with the values of [`examples/tuning/`](../examples/tuning). An existing file is never touched. The two earlier classes do
not write one and start with the defaults of the core.

When the roll keys are released the helicopter keeps its bank and goes on turning. The opposite key levels it. `X`, the
auto-hover, levels it too, and then brakes and holds it in place.
