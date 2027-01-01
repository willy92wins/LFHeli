# LFHeli

A reusable helicopter flight framework for DayZ, and the helicopters built on it.

The repository has two parts, and they are meant to be used separately:

- **`LFHeliCore` is the framework.** It is a script mod that supplies the flight logic: the per-tick solver, the
  state machine, the network authority, the pilot inputs, the HUD and the FLIR sight. It contains no helicopter
  models and no concrete helicopter classes.
- **The other `LFHeli_*` folders are helicopters.** Each one is a separate addon that declares a `config.cpp` and a
  `model.cfg` and extends the framework base class. They show how an airframe plugs into the framework, and they are
  the template for your own.

If you want to build a helicopter for DayZ, take `LFHeliCore` as it is and write your own airframe addon next to it.

## The helicopters

| Addon | Class to spawn | Seats | What it brings |
|---|---|---|---|
| [`LFHeli_OH1`](docs/LFHeli_OH1.md) | `LFHeli_OH1` | 2 | Doors as separate parts and a FLIR sight. |
| [`LFHeli_MH6`](docs/LFHeli_MH6.md) | `LFHeli_MH6`, `LFHeli_MH6_Transport` | 4 | Fourteen rockets that the pilot fires one by one, each of them a part of its own, and a FLIR ball that turns all the way round. The transport carries no rockets. |
| [`LFHeli_HH60G`](docs/LFHeli_HH60G.md) | `LFHeli_HH60G_Armed`, `LFHeli_HH60G_Cargo` | 13 or 10 | Four detachable doors, two door gunners with an M240 each and a sight for the copilot. The cargo version has six barrels in the place of three seats. Code and configuration only, its models are not included. |
| [`LFHeli_V22`](docs/LFHeli_V22.md) | `LFHeli_V22` | 10 | Tilting nacelles, a rear ramp and tie-downs for a quad bike. |
| [`LFHeli_Scrap`](docs/LFHeli_Scrap.md) | `LFHeli_Scrap` | 1 | Open frame with four removable kits: magnet, crop duster, twin miniguns and flamethrower. |
| [`LFHeli_ScrapDuo`](docs/LFHeli_ScrapDuo.md) | `LFHeli_ScrapDuo` | 2 | The Scrap made longer, with a seat ahead of the mast and another behind it, whose occupant handles the kits. A conversion kit turns a parked Scrap into one. |
| [`LFHeli_Gaviota`](docs/LFHeli_Gaviota.md) | `LFHeli_Gaviota` | 1 | Homemade airframe that runs on a power generator of the game. Players can weld one out of a blue barrel. |

Every helicopter needs `LFHeliCore`. None needs another one, except `LFHeli_ScrapDuo`, which uses the textures and the kits
of `LFHeli_Scrap`. Load the core first, on the server and on every client.

## What you get

- A direct kinematic flight model (`LFHeliFlightModel`) that thrusts along the airframe's real up-axis, with a
  first-order, frame-rate-independent response and no arcade assists.
- A flight state machine (`LFHeliState`) with `PARKED`, `SPOOLING`, `GROUND_READY`, `FLIGHT`,
  `EMERGENCY_RECOVERY`, `CRASHED` and `SPIKE`.
- A server-authoritative flight tick; the client of the pilot in seat 0 runs a local prediction of the same step, and
  the server state stays the authority.
- Custom pilot inputs declared in `LFHeliCore/inputs.xml`: collective, cyclic, yaw and an auto-hover, with keyboard
  and controller bindings.
- An auto-hover on one key: the helicopter levels, brakes and holds its place and its height until the pilot moves the
  stick or the lever. The pedals turn it on the spot.
- A client HUD (`LFHeliHUD`) laid out on a 1920x1080 canvas and scaled to the screen.
- A list of the controls for the pilot (`LFHeliControls`), above the action prompts of the game and drawn like them, with
  the keys that each player has bound.
- An action prompt that stays beside the crosshair on every vehicle, those of the game included (`LFHeliPrompt`). The game
  pins it to the centre of the vehicle, which is out of view from most places beside a long one, and left it cut off at the
  edge of the screen.
- A FLIR sight with three vision modes (normal, NVG, thermal); the thermal view is driven by a post-process requester
  (`PPERequester_LFHeliFLIRThermal`) and by the materials that whoever looks through it gives to people, animals and
  vehicles while it lasts (`LFHeliFLIRThermalPaint`).
- Fire control for the airframes that carry weapons: one shot for every click, one per second while the button is held,
  and the shots left on the HUD. What a shot is belongs to the airframe.
- Flight traits that each airframe turns on in its own config: a bank that stays where the pilot leaves it, a drag for
  cruise speed, a tank measured in hours of flight and a collective that answers at once on the machine of the pilot.
- A pilot side that flies the same step as the server and spreads the corrections out instead of jumping
  (`LFHeliOwnerSync`).
- Parked helicopters that stay where they were left when the server restarts.
- Doors handled as separate `CarDoor` items with open and close actions.
- Per-class flight tuning in a JSON file under the server profile (`$profile:LFHeli/<classname>.json`).

## Status

- Developed on DayZ 1.29 and now run on DayZ 1.30.164484 (DayZDiag, dedicated server and one client). The framework and
  the seven helicopters load together there and compile without script errors.
- Checked in the game: the OH-1 and the V-22 lose no engine health without coolant (eight minutes with the engine
  running, the V-22 on the ground only). Whoever leaves any of the four seats of the MH-6 lands on the ground and walks
  away. The V-22 appears with its engine whole on flat ground and on a slope of 0.3 degrees. On a server without flight
  profiles, every airframe writes its own and leaves alone any that is already there, except the two earlier classes of the
  HH-60G.
- The nine current classes start and stop at the first order. An order that the network loses is given again: 48 out of 48
  reached the server in the armed HH-60G, half of them with the game of the pilot at 19 frames per second.
- From 120 km/h, the auto-hover stops the MH-6 and the V-22 in about six seconds and a hundred metres. The Scrap held still
  for two minutes without losing a centimetre of height.
- When the server restarts, parked helicopters stay in place within two millimetres. Hulls that an earlier core had sunk
  into the ground go back to their height at the next start.
- Known defects. On a slope of about two degrees, the V-22 can appear with 17 % less engine
  health and the HH-60G with 11 % less chassis health. It happens when they are created level instead of laid on the
  ground. At take-off the picture of the pilot jumps once, 5 to 14 cm, when the first correction of the server arrives.
- The MH-6, the V-22 and the Scrap have been flown by hand. On autopilot, the OH-1, the V-22, both versions of the HH-60G,
  the two-seat Scrap and the Gaviota took off, flew a full circuit and landed without damage.
- With the pilot side of `LFHeliOwnerSync.c`, the two-seat Scrap flew for 55 seconds and the Gaviota for 720 steps without
  one correction of the server. Without it, the two-seat Scrap had more than three per second.
- A Gaviota welded out of a barrel took off, hovered and landed without damage. A half-finished airframe kept its place, its
  materials and its lifetime when the server restarted, and was finished afterwards.
- The action prompt was whole in 110 looks at the seven helicopters, the airframe of the Gaviota, a truck and a car, at
  1920x1080. Other resolutions have only been calculated.
- In the thermal view of the OH-1, the MH-6 and the HH-60G, people are solid by day and at night, and they get their own face
  back when the view changes or the sight closes.
- The knees and the feet of the door gunners of the HH-60G stay inside the hull over the whole travel of the gun.
- With a rifle in the hands and Survivor Animations loaded, the others see the left hand of everybody aboard where it rests
  with empty hands, and the rifle held with both hands after getting out.
- A quad pushed out of the hold of a parked V-22 no longer moves the aircraft. Nobody has driven one out by hand since then.
- With the ramp of the V-22 closed, none of 108 infected and none of 8 AI players of DayZ Expansion got into the hold.
  Before, 7 of 126 infected did, and from 2 to 6 of every 8 AI players. The aircraft was parked, not flown in by a person.
- All of this was measured with one player and the server on the same computer. Two real players in the two-seat Scrap have
  not been tested.
- The helicopters are working examples, not finished art.
- Enforce Script has no offline compiler. Compilation is only confirmed when the game starts.
- The build scripts and the automated flight bench used during development are not part of this repository.

## Repository layout

| Path | What it is |
|---|---|
| `LFHeliCore/` | The framework addon: `config.cpp`, `inputs.xml`, `stringtable.csv`, the scripts under `scripts/`, the FLIR thermal data under `data/` and the HUD and FLIR layouts and textures under `gui/`. |
| `LFHeli_OH1/` | A two-seat helicopter with doors and a FLIR turret: `config.cpp`, a short script, `models/model.cfg`, the models and their textures. The models and textures have their own terms, see below. |
| `LFHeli_MH6/` | A light helicopter with rocket pods and its transport version: scripts, three models, textures, sounds, particle effects and the get-out clips. |
| `LFHeli_HH60G/` | A helicopter with door guns, in two versions of 13 and 10 seats: scripts, animation clips, `config.cpp` and `models/model.cfg`. Its models and textures are not included. |
| `LFHeli_V22/` | A tiltrotor with a cargo hold: script, model and textures. |
| `LFHeli_Scrap/` | A one-seat open helicopter and its four kits: scripts, five models, textures and user interface. |
| `LFHeli_ScrapDuo/` | The two-seat Scrap and its conversion kit: scripts, two models and animation clips. Its textures are those of `LFHeli_Scrap/`. |
| `LFHeli_Gaviota/` | A one-seat homemade helicopter and the airframe that players weld it from: scripts, models and textures. |
| `docs/` | One page per helicopter, optional Central Economy entries and validation notes. |
| `examples/tuning/` | The flight profile of each class, as used in development. |
| `THIRD-PARTY.md` | What in this repository comes from other authors, and under which terms. |

## How it fits together

An airframe addon makes the framework a required addon and extends the framework base class in two places:

- In config, `LFHeli_Placeholder` (`LFHeliCore/config.cpp`). It inherits `OffroadHatchback` for the body, wheels,
  `SimulationModule`, crew and damage system, while the script behaviour is bound to `LFHeli_Base` through the config
  parent chain. Your airframe class extends `LFHeli_Placeholder`.
- In script, `LFHeli_Base` (`LFHeliCore/scripts/4_world/LFHeli/LFHeli_Base.c`) extends `CarScript` and holds the
  flight tick.

The framework reads a small set of `lfheli*` parameters from the airframe's `config.cpp` once, during initialisation:

| Parameter | Type | Purpose | Example |
|---|---|---|---|
| `lfheliRotorBlurSwap` | int (bool) | Enables the cosmetic static/blur rotor swap. | `1` (`LFHeli_HH60G`) |
| `lfheliAglOriginShiftM` | float | Model-origin offset used in the above-ground-level calculation. | `1.295445` (`LFHeli_OH1`) |
| `lfheliHasFlir` | int (bool) | Declares that the airframe carries the FLIR sight. | `1` (`LFHeli_OH1`) |
| `lfheliCrewSeatCount` | int | Number of crew seats the core must map for get-in. | `10` (`LFHeli_HH60G`) |
| `lfheliRollHold` | int (bool) | The bank stays where the pilot leaves it instead of going back to level. | `1` (`LFHeli_MH6`) |
| `lfheliCruiseDrag` | float, 1/m | Square-law drag above 10 m/s. It sets the top speed; without it the hover assist holds every airframe at 75 to 100 km/h. | `0.0033` (`LFHeli_MH6`) |
| `lfheliFuelHours` | float | Hours of flight in a full tank. Without it only the fuel use of the engine counts. | `1` (`LFHeli_V22`) |
| `lfheliPredictCollective` | int (bool) | The machine of the pilot computes the collective too, instead of waiting for the server. | `1` (`LFHeli_OH1`) |
| `lfheliOwnerExact` | int (bool) | Turns `LFHeliOwnerSync` on or off. By default it follows `lfheliPredictCollective`. | `1` (`LFHeli_Scrap`) |
| `lfheliPipperNoseMS`, `lfheliPipperTailMS` | float[3] | Two points of the model that give the line of sight. Without both the HUD draws no pipper. | `LFHeli_OH1`, `LFHeli_MH6` |

An airframe with weapons overrides two methods of `LFHeli_Base`: `LFHeliShoot()`, called on the client of the pilot for
each shot, and `LFHeliHudAmmo()`, the shots left on each side. `LFHeli_MH6` is the example.

The framework itself requires only vanilla addons: `DZ_Data`, `DZ_Scripts`, `DZ_Vehicles_Wheeled` and
`DZ_Vehicles_Parts`.

## Making your own helicopter

`LFHeli_OH1` and `LFHeli_HH60G` are the reference for the steps below. Their `config.cpp` files show each step with real
values, and their `models/model.cfg` files show the skeleton and animation side. `LFHeli_Gaviota` is the smallest
complete airframe, with its model.

1. Create a new top-level folder with its own `config.cpp`. In `CfgPatches`, list your airframe class in `units[]`
   and set `requiredAddons[] = {"LFHeliCore"}`. See `CfgPatches` in both example `config.cpp` files.
2. Declare your vehicle class as `class YourHeli : LFHeli_Placeholder`. Set `scope = 2`, `displayName`, `model`, and
   the `lfheli*` parameters the airframe needs. See class `LFHeli_OH1` in `LFHeli_OH1/config.cpp` and class
   `LFHeli_HH60G` in `LFHeli_HH60G/config.cpp`.
3. Declare the seats in a nested `class Crew : Crew` block. Each seat sets `actionSel` (`seat_driver`,
   `seat_coDriver`, `seat_cargo1` ...), `proxyPos`, `getInPos` and `getInDir`, and the driver seat also sets
   `isDriver = 1`. The names must match the proxies and memory points in your model. See the `Crew` blocks in both
   example `config.cpp` files.
4. Declare an `AnimationSources` block. Give each animated element a `source = "user"` entry and an `animPeriod`. The
   framework drives these sources at runtime with `SetAnimationPhase`. The expected sources are `main_rotor_spin`,
   `tail_rotor_spin`, `door_1_open` and following door numbers, and `flir_pitch` when the airframe has a FLIR. The
   HH-60G also declares `rotor_static_hide` and `rotor_blur_hide` for its rotor swap. See `AnimationSources` in both
   example `config.cpp` files.
5. In your `model.cfg`, declare a skeleton whose bones match the selections in the `.p3d`. The OH-1 skeleton uses
   `rotor_static`, `rotor_blur`, `tail_rotor_static`, `tail_rotor_blur`, `door_1`, `door_2`, `flir` and the crew
   bones; the HH-60G uses `main_rotor`, `main_rotor_blur`, `tail_rotor`, `tail_rotor_blur`, up to `door_4`, and its
   crew bones. A crew proxy must hang from a bone of the same name or get-in never appears. See
   `LFHeli_OH1/models/model.cfg` and `LFHeli_HH60G/models/model.cfg`.
6. In `CfgModels`, expose each skeleton and declare one animation per source. Rotor and door animations are
   `type = "rotation"` around an axis selection (`main_rotor_axis`, `tail_rotor_axis`, `door_1_axis`, ...). The FLIR
   tilt rotates selection `flir` around `flir_pitch_axis`. Door travel and hinge sign are yours to author; the
   examples use `rad -95` for a door. See the `Animations` blocks in both `model.cfg` files.
7. Mounted parts, if any, are declared as slots in `CfgSlots` and as proxies in `CfgNonAIVehicles`, then listed in
   the airframe's `attachments[]` array. See `CfgSlots`, `CfgNonAIVehicles` and the `attachments[]` array of class
   `LFHeli_OH1` in `LFHeli_OH1/config.cpp`.
8. The flight tuning file is `$profile:LFHeli/<classname>.json`, where `<classname>` is your class name. Start from
   one of the files in `examples/tuning/`. See the Tuning section. To ship your values with the airframe, write the file
   from its script when it is missing, as `OH1WriteFirstProfile()` does in `LFHeli_OH1/scripts/4_World/LFHeli_OH1.c`.
9. If the model has no radiator, give your class a script that returns `false` from `IsVitalRadiator()`, as
   `LFHeli_OH1/scripts/4_World/LFHeli_OH1.c` does. Otherwise the game damages the engine every second while the coolant is
   below half, and nobody can refill it.
10. If the airframe weighs much more than a car, lower the damage of its contacts with `GetContactDamageCoef()`, as
    `LFHeli_V22/scripts/4_World/LFHeli_V22.c` does. With the value of the cars, the V-22 broke its engine just by appearing
    on a slope.
11. If the airframe has a closed room where a person can stand, infected and AI players can turn up inside without using the
    door. [The page of the V-22](docs/LFHeli_V22.md#model) says why and how its model prevents it.

## Controls

The default preset in `LFHeliCore/inputs.xml` maps the pilot actions as follows. Each action also has a controller
button in the same preset, except the auto-hover.

| Action | Default key | Meaning |
|---|---|---|
| `UALFHeliCollectiveUp` | `LShift` | Raise collective |
| `UALFHeliCollectiveDown` | `Z` | Lower collective |
| `UALFHeliCyclicForward` | `W` | Cyclic forward |
| `UALFHeliCyclicBackward` | `S` | Cyclic back |
| `UALFHeliCyclicLeft` | `A` | Cyclic left |
| `UALFHeliCyclicRight` | `D` | Cyclic right |
| `UALFHeliYawLeft` | `Q` | Yaw left |
| `UALFHeliYawRight` | `E` | Yaw right |
| `UALFHeliRecover` | `X` | Auto-hover |
| `UALFHeliShoot` | Right mouse button | Fire, in the airframes that carry weapons |

The auto-hover stays on after its key is released. It ends when the pilot moves the cyclic or the collective, once the
helicopter is level, and the pedals turn the helicopter without ending it. The list on the screen lights the key for as long
as it is on. An airframe with its own rules for what works in flight has to count this state too: ask
`IsFlightActiveState()` instead of comparing the state with `FLIGHT`, as `LFKFlying()` does in
`LFHeli_Scrap/scripts/4_World/LFHeli_Scrap.c`.

The FLIR sight opens only on a server, not in a single-player session. It reads its own controls: `ESC` or `Space`
exits, `Q` cycles the vision mode, the mouse or `W`, `A`, `S` and `D` pan the sight, and the wheel or `+` and `-` zoom.
These are keys of the FLIR session, not part of the flight preset above. The door guns of the HH-60G fire with the left
mouse button and the kits of the Scrap use `K` and `O`, as their pages describe.

## Tuning

Every airframe class gets its own tuning file at `$profile:LFHeli/<classname>.json` on the server. The core loads it
when the vehicle initialises; if the file does not exist, it is created with the built-in defaults. The JSON keys are
the public field names of `LFHeliTuningData` (`LFHeliCore/scripts/3_game/LFHeli/LFHeliTuning.c`), where every field
is declared with its default.

Those built-in defaults are the first flight model of the framework, which writes the velocity of the body. The airframes
of this repository are meant to fly with forces (`VerticalForceMode` and `AttitudeForceMode` at `1`). Each of them, except
the two earlier classes of the HH-60G, writes a profile with those modes and its own rates the first time that it appears,
so there is nothing to copy. An existing file is never touched: if your server already has one with the defaults, stop the
server and delete it, or replace it with the one in `examples/tuning/`. With the defaults the server moves the helicopter
and the machine of the pilot only follows it, so it shakes on the screen.

A few example fields with their default value:

| Field | Default | What it controls |
|---|---|---|
| `HoverLiftBase` | `9.80` | Rotor lift at neutral collective; `9.81` is gravity. |
| `CollectiveAuthority` | `4.5` | How much a collective step changes the climb rate. |
| `CyclicRateMaxDegS` | `38.0` | Maximum body rate commanded by full cyclic. |
| `YawRateMaxDegS` | `22.0` | Maximum yaw rate from the pedals. |
| `DtMax` | `0.1` | A tick with a larger delta time is rejected. |
| `FlirPanYawLimitDeg` | `90.0` | Yaw travel limit of the FLIR sight. |

## Building

Each top-level addon folder is packed into one PBO with the DayZ modding tools, and `LFHeliCore` has to load before
any airframe. The PBO prefix of each addon is in its `$PBOPREFIX$` file: note that the prefix of `LFHeli_OH1` is
`LFHeli`, not the folder name, because the model files embed that path. There is no separate compile step; Enforce
Script is compiled by the game when it starts.

The `.p3d` files are editable MLOD models. Binarize them with DayZ Tools with the `model.cfg` of the addon next to them,
and pack the result with the rest of the files.

## Third-party content

Not everything here is under the MIT license. The OH-1 models and textures are a rework of a free model whose author
allows non-commercial use only, the HH-60G models are not included at all, and a few small files derive from the game.
`THIRD-PARTY.md` has the details.

## Design references

Some comments in the code cite other mods and parts of the game as design patterns: DayZ Expansion, RFFS, MH6,
A6_SR2M, Tyson89-Landrover, the vanilla CivilianSedan and `PPERequester_BloodLoss` for the thermal post-process.
These are references cited in the comments to explain a chosen pattern, not copied code.

## License

MIT for the code, the configuration and the original assets: see `LICENSE`. Third-party material keeps its own
terms: see `THIRD-PARTY.md`.
