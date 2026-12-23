# HH-60G Pave Hawk

Ten seats, four detachable doors and two door gunners. **This repository has its code, its configuration and its user
interface, but not its models, textures or materials**: they come from a third party and cannot be shared here (see
[`THIRD-PARTY.md`](../THIRD-PARTY.md)). To use it, put your own files at the paths that `config.cpp` names, with the
bones, axes and proxies that `models/model.cfg` declares.

| Class | What it is |
|---|---|
| `LFHeli_HH60G_Armed` | The current one, with both guns. Main model `models/PaveHawk.p3d` |
| `LFHeli_HH60G`, `LFHeli_HH60G_V18` | Earlier versions, kept for the servers that already use them |

## Parts

A new airframe needs a `CarBattery`, a `SparkPlug`, two `HeadlightH7` and fuel. The tank holds 150 L, about one hour of
flight. The doors are `LFHH_Door_1` (pilot), `LFHH_Door_2` (copilot), `LFHH_Door_3` (left sliding door) and `LFHH_Door_4`
(right sliding door). To take one off, land, stop the engine and open it. The optional Central Economy entries are in
[`docs/LFHeli_HH60G/CE`](LFHeli_HH60G/CE), with a nominal of zero.

## Door guns

Seats 2 and 3 are the gunners, one M240 on each side. Each gunner only controls the gun of that side.

| Action | Default key |
|---|---|
| Arm, or back to safe | `K` |
| Aim | Look outside through your side |
| Fire | Hold `O` |

- Both guns take loose `Ammo_308Win` rounds from the cargo of the helicopter.
- They cover 36 degrees to each side, 30 down and 12 up.
- A burst ends after 15 shots. Wait 2.4 s and press again.
- They can hurt players, infected and other vehicles. The helicopter itself and its crew are protected.
- Leaving the arc stops the fire: let go of the key and press again. Changing seat or opening a menu puts the gun back to
  safe.

The server decides every shot. If the tail rotor is destroyed, the pedals keep 35 % of their authority.

## Flight profile

Copy [`examples/tuning/LFHeli_HH60G_Armed.json`](../examples/tuning/LFHeli_HH60G_Armed.json) to `$profile:LFHeli/` with
the server stopped.
