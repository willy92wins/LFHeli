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

## Building one

Players can also weld a Gaviota out of a blue barrel. It takes a `Blowtorch`, the materials below and two jobs of 20 seconds.

1. Leave a `Barrel_Blue` on the ground, empty and without a lock.
2. Fit a canister in the torch with at least the gas of a full small one.
3. Look at the barrel with the torch in the hands and hold the left mouse button. The barrel turns into `LFGaviota_Frame`,
   the bare airframe, with its nose towards whoever welds.
4. Fit the materials, from the hands or by dragging them in the inventory screen:

   | Slot | Item | Amount |
   |---|---|---|
   | `LFGaviotaPlates` | `MetalPlate` | 5 |
   | `LFGaviotaPipe1`, `LFGaviotaPipe2` | `Pipe` | 2 |
   | `LFGaviotaDrive` | `PowerGenerator` | 1 |
   | `LFGaviotaWire1`, `LFGaviotaWire2` | `MetalWire` | 2 |
   | `LFGaviotaKit` | `ElectronicRepairKit` | 1 |

5. Go over the airframe with the torch again, with the same gas. It turns into `LFHeli_Gaviota`.

Each job spends 330 units of gas, what a full small canister holds. A medium one lasts for one job and a large one for two. A
job that is cut short gives the gas back.

The prompt says what is wrong: not enough gas, something in the barrel, ground steeper than 15 degrees, no free room for the
helicopter and its rotor, or the materials that are missing. Loose items around it do not matter. On a damaged barrel the
torch offers the repair first, and the mouse wheel changes to the airframe.

The helicopter keeps the generator, with its spark plug and its fuel, and the other materials are used up. It comes without
battery and without fuel, as in [Parts](#parts). Until then every material can be taken off again. The airframe has the damage
of the barrel and cannot be carried, and its generator cannot be switched on, refuelled or plugged to an appliance.

The Central Economy entries are in [`docs/LFHeli_Gaviota/CE`](LFHeli_Gaviota/CE), with a nominal of zero. On a server whose
economy does not list them, what players build this way lasts 45 days instead of vanishing within the hour. A lifetime set in
`types.xml` is left alone. A helicopter placed by an administrator does need its entry.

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

`LFGaviota_Frame.p3d` is the airframe that players weld, taken from the same model and binarized with the same `model.cfg`.
Its levels of detail have 10,874, 8,604, 2,490, 1,632 and 332 triangles. The six models in `proxies/` only mark where
its materials hang.

The plan of its first tests is in [`validation/gaviota-b07-candidate.md`](validation/gaviota-b07-candidate.md).
