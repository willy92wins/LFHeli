# LFHeli

A reusable helicopter flight framework for DayZ, and the helicopters built on it.

The repository has two parts, and they are meant to be used separately:

- **`LFHeliCore` is the framework.** It is a script mod that supplies the flight logic: the per-tick solver, the
  state machine, the network authority, the pilot inputs, the HUD and the FLIR sight. It contains no helicopter
  models and no concrete helicopter classes.
- **`LFHeli_OH1` and `LFHeli_HH60G` are helicopters.** Each one is a separate addon that declares a `config.cpp` and a
  `model.cfg` and extends the framework base class. They show how an airframe plugs into the framework, and they are
  the template for your own.

If you want to build a helicopter for DayZ, take `LFHeliCore` as it is and write your own airframe addon next to it.

## What you get

- A direct kinematic flight model (`LFHeliFlightModel`) that thrusts along the airframe's real up-axis, with a
  first-order, frame-rate-independent response and no arcade assists.
- A flight state machine (`LFHeliState`) with `PARKED`, `SPOOLING`, `GROUND_READY`, `FLIGHT`,
  `EMERGENCY_RECOVERY`, `CRASHED` and `SPIKE`.
- A server-authoritative flight tick; the client of the pilot in seat 0 runs a local prediction of the same step, and
  the server state stays the authority.
- Custom pilot inputs declared in `LFHeliCore/inputs.xml`: collective, cyclic, yaw and a recover action, with keyboard
  and controller bindings.
- A client HUD (`LFHeliHUD`) laid out on a 1920x1080 canvas and scaled to the screen.
- A FLIR sight with three vision modes (normal, NVG, thermal); the thermal view is driven by a post-process requester
  (`PPERequester_LFHeliFLIRThermal`).
- Doors handled as separate `CarDoor` items with open and close actions.
- Per-class flight tuning in a JSON file under the server profile (`$profile:LFHeli/<classname>.json`).

## Status

- Developed on DayZ 1.29.163709 and brought up on DayZ 1.30.164289 (DayZDiag) in November 2026: server and client
  compile, and the project's scripted landing and FLIR checks pass. A human flight pass on 1.30 is still pending.
- The helicopters are working examples, not finished art.
- Enforce Script has no offline compiler. Compilation is only confirmed when the game starts.
- The build scripts and the automated flight bench used during development are not part of this first public drop.

## Repository layout

| Path | What it is |
|---|---|
| `LFHeliCore/` | The framework addon: `config.cpp`, `inputs.xml`, `stringtable.csv`, the scripts under `scripts/`, the FLIR thermal data under `data/` and the HUD and FLIR layouts and textures under `gui/`. |
| `LFHeli_OH1/` | A two-seat helicopter with doors and a FLIR turret: `config.cpp`, `models/model.cfg`, the models and their textures. The models and textures have their own terms, see below. |
| `LFHeli_HH60G/` | A ten-seat helicopter. Only `config.cpp` and `models/model.cfg` are here; its models are not included. |
| `examples/tuning/` | The tuning JSON files used in development for both helicopters, as a starting point for your own. |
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

The framework itself requires only vanilla addons: `DZ_Data`, `DZ_Scripts`, `DZ_Vehicles_Wheeled` and
`DZ_Vehicles_Parts`.

## Making your own helicopter

The two example addons are the working reference. `LFHeli_OH1/config.cpp` and `LFHeli_HH60G/config.cpp` show each
step with real values, and their `models/model.cfg` files show the skeleton and animation side.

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
   one of the files in `examples/tuning/`. See the Tuning section.

## Controls

The default preset in `LFHeliCore/inputs.xml` maps the pilot actions as follows. Each action also has a controller
button in the same preset, except the recover action.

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
| `UALFHeliRecover` | `X` | Recover |

The FLIR session reads its own keys: `ESC` or `Space` exits, `Q` cycles the vision mode, `W`, `A`, `S` and `D` pan
the sight, and `+` and `-` zoom. These are keys of the FLIR session, not part of the flight preset above.

## Tuning

Every airframe class gets its own tuning file at `$profile:LFHeli/<classname>.json` on the server. The core loads it
when the vehicle initialises; if the file does not exist, it is created with the built-in defaults. The JSON keys are
the public field names of `LFHeliTuningData` (`LFHeliCore/scripts/3_game/LFHeli/LFHeliTuning.c`), where every field
is declared with its default.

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

## Third-party content

Not everything here is under the MIT license. The OH-1 models and textures are a rework of a free model whose author
allows non-commercial use only, and the HH-60G models are not included at all. `THIRD-PARTY.md` has the details.

## Design references

Some comments in the code cite other mods and parts of the game as design patterns: DayZ Expansion, RFFS, MH6,
A6_SR2M, Tyson89-Landrover, the vanilla CivilianSedan and `PPERequester_BloodLoss` for the thermal post-process.
These are references cited in the comments to explain a chosen pattern, not copied code.

## License

MIT for the code, the configuration and the original assets: see `LICENSE`. Third-party material keeps its own
terms: see `THIRD-PARTY.md`.
