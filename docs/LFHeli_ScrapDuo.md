# LF Scrap Heli Duo

The [LF Scrap Heli](LFHeli_Scrap.md) made longer, with one seat ahead of the mast and another behind it. It takes its textures,
its four kits and most of its code from `LFHeli_Scrap`, so the three addons go together on the server and on every client:
`-mod=@LFHeliCore;@LFHeli_Scrap;@LFHeli_ScrapDuo`. The class is `LFHeli_ScrapDuo`.

| | `LFHeli_Scrap` | `LFHeli_ScrapDuo` |
|---|---|---|
| Seats | 1 | 2 |
| Length without the rotor | 5.50 m | 6.60 m |
| Main rotor | 5.58 m, two blades | 6.45 m, four blades |
| Weight | 385 kg | 477 kg |
| Tank | 18 L | 36 L, about one hour of flight |
| Cargo | 4 by 3 | 4 by 6 |
| Bank and turn, degrees per second | 38 and 22 | 34 and 19 |

It appears empty. Fit a `CarBattery` and a `SparkPlug` and add fuel, at the front tank or at the cap of the rear one.

## Seats and kits

| Seat | Place | Role |
|---|---|---|
| 0 | Ahead of the mast | Pilot |
| 1 | Behind the mast | Handles the kits |

The kits, their keys and their limits are those of [the Scrap](LFHeli_Scrap.md#using-the-equipment-on-a-dedicated-server).
Whoever sits behind handles them and the pilot only flies. With that seat empty, or its occupant unconscious, the pilot does.
Without a pilot they do not work.

With the flamethrower fitted, its bottles cover the cushion of the rear seat. Look at the backrest to get in.

## The conversion kit

`LFScrap_DuoKit` turns a parked `LFHeli_Scrap` into this helicopter. It weighs 32 kg and is carried with both hands, like the
power generator.

1. Park the Scrap, stop the engine and get everybody out.
2. Take everything out of it, the battery and the spark plug too.
3. Leave the kit on the ground, less than 4.5 m from the helicopter and with room around it for the longer airframe.
4. Look at the helicopter and hold the action key for 20 seconds.

The prompt says what is missing. The change happens on the server in one step. The new helicopter keeps the place, the damage
of every zone, the litres of every tank, the longer of the two lifetimes and what other mods save in the vehicle, such as its
owner or a lock. If something fails, the Scrap and the kit stay as they were and the log of the server says so with
`[LF-SCRAPDUO]`. The helicopter has to be empty, so no item changes owner and none can be lost or copied.

- Only the class `LFHeli_Scrap` can be converted, not a class that inherits from it.
- **A Scrap that another mod has claimed or locked has not been tested.** If that mod keeps its data outside the vehicle, the
  new one may come out without an owner. Try it on a copy of the world before you hand out kits.
- How players get the kit is up to the server.

The Central Economy entries are in [`docs/LFHeli_ScrapDuo/CE`](LFHeli_ScrapDuo/CE), with a nominal of zero. Add them even if
you only place the helicopter by hand: a class without an entry expires after 30 to 60 minutes instead of 45 days.

## Flight profile

The first time, the server writes `$profile:LFHeli/LFHeli_ScrapDuo.json` with the values of
[`examples/tuning/LFHeli_ScrapDuo.json`](../examples/tuning/LFHeli_ScrapDuo.json): the flight of the Scrap, a little slower to
answer. An existing file is never touched.

The damage of the contacts goes down with the weight, so both helicopters break at the same speed.

## Model

`LFHeli_ScrapDuo.p3d` and `LFScrap_DuoKit.p3d` are editable MLOD models that share `model.cfg`. Keep the prefix
`LFHeli_ScrapDuo`. The five levels of detail of the helicopter have 35,266, 22,786, 14,020, 6,444 and 2,632 triangles, without
the kits.

To binarize them, put the materials and textures of `LFHeli_Scrap` at the paths that the models name. Binarize leaves a
material that it cannot find empty and does not say so.

The seats use the poses of the vanilla CivilianSedan. `anims/scrapduo_crew.asi` changes three of them: the pose of the second
seat, whose feet would be inside the mast, and both ways out.
