# LF Scrap Heli

LFHeli_Scrap is a single-seat airframe for LFHeliCore. Load both addons on the client and the server. An example mod list is `-mod=@LFHeliCore;@LFHeli_Scrap`. Keep one copy of each PBO in the active set. The other helicopters are optional. With [`LFHeli_ScrapDuo`](LFHeli_ScrapDuo.md) loaded too, a conversion kit turns a parked Scrap into a two-seater.

## Vehicle and kits

Spawn `LFHeli_Scrap` and approach the left side. Aim at the red seat. Fit a car battery and a spark plug, then add fuel. The configured tank holds 18 litres. The airframe has no doors or radiator. A bare spawn stays empty. The Core owns flight controls, fuel consumption and per-class tuning in `$profile:LFHeli/LFHeli_Scrap.json`.

With the engine off, approach from the rear and aim at the round red filler cap above the bumper. Hold the standard refuel action with a petrol can in hand. The cap remains accessible with all four kits in place.

Park and shut down the engine before changing the loadout. All four kits can be carried together. Each item takes one slot. The side pair travels as one item. Each supply stays with the kit when removed.

| Item class | Slot | Visual selection |
| --- | --- | --- |
| CarBattery | CarBattery | battery |
| SparkPlug | SparkPlug | sparkplug |
| LFScrap_Magnet | LFScrap_MagnetSlot | ls_magnet |
| LFScrap_Crop | LFScrap_CropSlot | ls_crop |
| LFScrap_Sides | LFScrap_SidesSlot | ls_sides |
| LFScrap_FT | LFScrap_FTSlot | ls_ft |

## Using the equipment on a dedicated server

With the engine off and the helicopter stationary, hold the supply item and look at the airframe. Use the named equipment action. Gasoline has two destinations. **Fill flamethrower** fills the kit. The standard refuel action at the rear cap fills the engine. Check the action name before confirming.

| Mode | Supply and capacity | Operation |
| --- | --- | --- |
| Recovery magnet | Free space in the 4 × 3 cargo grid | Tap over loose pliers, nails or metal wire. Keep the disk 0.2–3 m above ground and speed at or below 2 m/s. One item or stack per press. |
| Crop Duster | Up to 12,000 ml of clean liquid water | Hold during a pass over an outdoor garden plot. Keep the bar 0.2–7 m above ground and speed at or below 10 m/s. Each spray uses up to 600 ml, even over bare soil. |
| Twin miniguns | 120 loose `Ammo_556x45` rounds | Hold for alternating shots. A burst stops at 12 shots. Allow 2.4 s to cool. The two marks show the axes at 50 m. |
| Flamethrower | 4,000 ml of gasoline | Hold for a short jet with a 6 m limit. Each pulse spends 80 ml. Allow 3 s to cool after 10 pulses. |

The pilot starts in Safe. With the engine running, press **K** to cycle through fitted, intact equipment and back to Safe. Press **O** to use the selected kit in flight. Both actions can be rebound under Scrap Heli. Release before using another mode or starting another burst. The kits also work while the auto-hover holds the helicopter. Opening a menu or losing focus disarms the controls.

Both weapons can damage other players, live infected and other vehicles. The first object blocks the shot, even when protected. A hit on an attached door or wheel affects that part. The jet can hit a vehicle only once per pulse across its body, doors and wheels. The firing helicopter and its crew are protected. Other vehicles include empty vehicles and friendly vehicles.

The server checks the operator, kit, supply and impact. The sight is fixed to the mount. On servers with protected areas or team rules, check the server-side LFHeli_Scrap.LFKAllows hook before enabling combat. It is called for the firing aircraft and each eligible first contact, including the parent of an attached vehicle part.

### Testing and rollback

Use a separate test profile and a copy of the world. Keep the previous pair of PBOs, the profile and a backup of that world's storage together. To roll back, shut down the test server and restore that set together. The equipment uses each item's native quantity. Compatibility with existing saves requires a load and restart test on a copy before deployment.

## Model

The five editable MLOD models live next to `model.cfg`. Keep the prefix `LFHeli_Scrap`. Binarize all five P3Ds with their shared model configuration and ship the material files, PAA maps, config, inputs.xml, stringtable.csv, GUI layout and all three script folders (`3_Game`, `4_World` and `5_Mission`). Include `data/particles/lfk_scrap_jet.ptc` and `data/particles/lfk_scrap_mist.ptc`. `LFK_ParticleList.c` registers these effects at game startup. The emitters reference materials supplied by DayZ. Their visible reach follows the distance the server reports for each pulse. The closest visual level contains 27,514 airframe triangles and 55,988 optional triangles, excluding proxy triangles.

The open wheel and the driver animation use the native `steeringwheel` source. The roll command feeds the steering channel. The airframe has no road wheels. The handlebar has its own textures (`data/wheel*`). The polished metal uses the airframe texture with its own material (`data/chrome.rvmat`). Both, and the trim, stay outside the airframe texture override. The accessory proxies, driver and consumables are present in all five visual levels, View Geometry and Fire Geometry.

## Server flight profile

The first time, the server writes `$profile:LFHeli/LFHeli_Scrap.json` with the values of the
[Scrap flight preset](../examples/tuning/LFHeli_Scrap.json), for Core tuning version 12. An existing
file is never touched. If your server has one from before, with the first two settings below at 0, the
Scrap jerks in flight and bounces on the ground: stop the server, back the file up and delete it. In a
customised version 12 profile, change the three settings and preserve the other keys.

| Field | Preset | Effect |
| --- | ---: | --- |
| `VerticalForceMode` | 1 | Enables force-based flight and pilot prediction when eligible. |
| `AttitudeForceMode` | 1 | Uses torque for attitude. Requires `VerticalForceMode` set to 1. |
| `TouchdownAglM` | 0.06 | Lowers the height threshold for the slow touchdown check on this airframe. |

Restart the server and verify the class and tuning version in its log. The pilot receives
the settings from the server. Keep one copy of Core and the Scrap addon on both sides.
To roll back, stop the server and restore the saved profile.
Retest on uneven ground before adopting these values on a different airframe.

## Flight and camera behaviour

The airframe weighs 385 kg, with its centre of mass low and well ahead of the rear wheels. After a landing with the nose up to 35 degrees high it goes back to its three wheels instead of resting on the tail.

With torque enabled, levelling follows a damped rate near lift-off. Above one metre, the pilot predicts the collective from the recorded control input. The server still owns the continuous collective and flight state. At confirmed rest on the ground, the client can end a neutral replay without changing the controls sent to the server.

During the transition from the exterior Scrap camera to the on-foot view, the camera can reuse the last valid pose while the vehicle command is detached. The player keeps their selected perspective.

## Local validation

Test with stock Core and no file patching. Check a bare spawn before adding parts, mount and remove each kit, test the seat action, then repeat a takeoff and landing on a flat surface and a gentle incline with all six slots filled. Check the rear refuel action with the kits in place. Exit in both camera modes and verify the on-foot view and client script log. Observe the actual inventory and the client view after each operation. The controlled flight fixture is separate from the distributable mod.

This source tree does not publish to Workshop, sign the PBO, or alter a server's economy. Server operators choose spawn rules and signing independently.
