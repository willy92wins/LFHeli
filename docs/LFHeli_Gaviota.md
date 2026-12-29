# Gaviota B-07

A homemade helicopter for one person that runs on a power generator of the game. Load it after the core on the server and on
every client: `-mod=@LFHeliCore;@LFHeli_Gaviota`. The class is `LFHeli_Gaviota`.

## Parts

It appears empty. To start it:

1. Fit a `SparkPlug` in a `PowerGenerator` that is switched off and not plugged to anything.
2. Put the generator in the engine slot of the helicopter and fit a charged `CarBattery`.
3. Fill the helicopter at the green can. It holds 18 L. The tank of the generator does not feed the helicopter.

While it is fitted, the generator cannot be switched on, refuelled or plugged to an appliance. No part comes off with the
engine running, and the engine stops if the generator is ruined or loses its spark plug.

It has no doors and no radiator. The cargo is 4 by 3.

In the diagnostic executable, start the server with `-lfheliGaviotaAutoEquip=1` to have it appear with its parts and full of
fuel.

## Flight

The gauges in front of the pilot show the speed, the height, the turns of the rotor and the fuel.

The first time, the server writes `$profile:LFHeli/LFHeli_Gaviota.json` with the values of
[`examples/tuning/LFHeli_Gaviota.json`](../examples/tuning/LFHeli_Gaviota.json). An existing file is never touched. If your
server has one with the defaults of the core, the helicopter shakes on the screen of the pilot: stop the server and delete it.

It rests on its skids. After a landing with the nose up to 30 degrees high it falls back on them without damage.

## Model

`LFHeli_Gaviota.p3d` is an editable MLOD model. Keep the prefix `LFHeli_Gaviota` and binarize it with `model.cfg`. Its five
levels of detail have 56,576, 31,557, 12,176, 10,212 and 616 triangles. The generator, the battery and several materials are
those of the game, named by their path.

The plan of its first tests is in [`validation/gaviota-b07-candidate.md`](validation/gaviota-b07-candidate.md).
