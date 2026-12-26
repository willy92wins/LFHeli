# LFHeli_HH60G

An airframe wired to `LFHeliCore` in two versions, one with 13 seats and one with 10 seats and six barrels. Both have four
detachable doors, two door-gun stations and the FLIR sight of the core for the copilot.

This folder holds the code and the wiring: `config.cpp`, `models/model.cfg`, the scripts, the key binding, the texts and
the animation clips. The models, textures and materials are not included (see `THIRD-PARTY.md` at the repository root). To
use this airframe you need your own files at the paths the config names, starting with
`\LFHeli_HH60G\models\PaveHawk.p3d` and `\LFHeli_HH60G\models\PaveHawk_C.p3d`, with the bones, axis selections and crew
proxies that `models/model.cfg` and the `Crew` blocks of `config.cpp` declare.

How it is used is in [`docs/LFHeli_HH60G.md`](../docs/LFHeli_HH60G.md). As a reference for your own airframe:

| How to | Where |
|---|---|
| Declare more than two seats, or fewer in a class that inherits them | `lfheliCrewSeatCount` and the `Crew` blocks in `config.cpp` |
| Take the seat or open the door that the player looks at | `CanReachSeatFromDoors()` in `LFHeli_HH60G_Armed.c`, and `LFHH_Doors.c` |
| Fire a mounted gun with the server in charge | `LFHH_Mount.c`, `LFHH_Station.c`, `LFHH_Client.c` and `LFHH_Trigger.c` |
| Pose whoever is seated and change the way out | `LFHH_Gunner.c` and `anims/` |
| Move the eye and the stops of the FLIR | `LFHH_Sight.c` |
| Carry barrels, each on its own spot | `LFHeli_HH60G_Cargo.c`, and `CfgSlots` in `config.cpp` |
| Ship a flight profile with the airframe | `LFHH_WriteFirstProfile()` in `LFHeli_HH60G_Armed.c` |

`LFHH_Drill.c` is for the diagnostic executable only. Key codes 166 and 167 sweep a gun over its travel and 168 holds the
trigger, to test the guns without a hand on the mouse.
