# V-22 Osprey

A tiltrotor with two flight seats, eight troop seats and a cargo hold. Load it after the core on the server and on every
client: `-mod=@LFHeliCore;@LFHeli_V22`. The class is `LFHeli_V22`.

A new airframe needs a `CarBattery`, a `SparkPlug` and fuel to start. It also takes two `HeadlightH7`. The tank holds 240 L,
about one hour of flight.

It needs no radiator and no coolant. The model has no radiator to aim at, so its script turns off the rule of the cars that
damages an engine without coolant. For a test, `OnDebugSpawn()` mounts the parts and fills the tank.

The script also lowers the damage of the contacts, which the game sizes for a car: this airframe weighs 15,100 kg and used
to break its engine just by appearing on a slope. On about two degrees it can still appear with the engine at 83 %.

## Flying

It flies with the controls of the core. The nacelles are a picture of the flight and do not change how it handles: they
start to tilt above 40 km/h and 6 m of height, are fully tilted at 150 km/h, and come back up near the ground.

The first time, the server writes `$profile:LFHeli/LFHeli_V22.json` with the values of
[`examples/tuning/LFHeli_V22.json`](../examples/tuning/LFHeli_V22.json). An existing file is never touched.

## Ramp and seats

- The ramp opens from the side of the rear entrance, with the engine off, the aircraft at rest and every seat empty. The
  pilot and the copilot can also work it from their seats.
- The troop seats need the ramp open to get in from the ground and to get out. Whoever stands in the hold can take any free
  seat with the ramp closed.
- The pilot and the copilot get in from the ground beside their window or from the aisle, also with the ramp closed.
- People can stand in the hold while it flies.
- With the ramp closed, infected and AI players stay outside. With the ramp open they can walk up. If they do it just after
  the aircraft arrives, the game puts most of them out again a few seconds later.
- When a script or an admin tool teleports somebody who stands in the running aircraft, the game of that player keeps the
  character tied to the deck and it falls under the terrain. The addon notices and lets go of it in about a second. Stop the
  engine before moving people out of it.

## Carrying a quad

The hold takes one LFQuad, which is another mod and is optional.

1. Drive it up the ramp to the marks on the floor and get off.
2. On foot, look at the quad or at the floor marks and use **Asegurar quad** (secure). Four orange straps hold it, and its
   engine stops if it was still running.
3. Close the ramp and fly. The engine of the V-22 does not start with a loose quad in the hold.
4. After landing, stop the engine, open the ramp, leave every seat empty and use **Soltar quad** (release).

The quad has to be whole, aligned with the marks, empty and with its four wheels. **Unload it before a server restart or
before storing the V-22 in a virtual garage**: the link between both vehicles is not saved.

With the ramp open and the engine off, the aircraft holds its place while the quad goes in and out. It has to come to rest
first. On rough ground it may never do so, and then the quad cannot be secured or released: land somewhere flatter.

## Model

`LFHeli_V22.p3d` is an editable MLOD model. Keep the prefix `LFHeli_V22` and binarize it with `model.cfg`. The nearest
level of detail has about 65,000 triangles and the farthest about 550.

Five low upright sheets, `hold_fill1` to `hold_fill5`, run along the hold in the Geometry level only. The game draws
walkable ground for infected and AI players around a parked vehicle, and it did so on the floor of the closed hold too:
whoever was under the belly, or stuck against the side, was set down inside. The sheets leave no room for that ground.
Nothing bumps into them, because `V22FillContact()` turns their contact off on the server and on every client.

Keep the sheets if you edit the model, between 0.60 and 0.75 m high. With lower ones some ground is left. Higher ones stop
people from getting on and off a quad in the hold, because the game looks for free room there and also counts parts without
contact.
