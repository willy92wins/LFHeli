# Gaviota B-07 / Nexo 3 candidate

This is the plan written before the first flight, kept as a record. The airframe has flown since then and its model has
changed: [its page](../LFHeli_Gaviota.md) describes the current one.

This independent DayZ addon uses LFHeliCore and has its own PBO prefix,
LFHeli_Gaviota. It does not replace OH-1 or HH-60G. The P3D and three PAA maps
are original Gaviota assets; generator, car battery, and the blue barrel
material are resolved by reference from a local DayZ installation. The
Blender scene, comparison render, and game data are not included.

The source MLOD SHA-256 is
27491aad5ce5a4dbb5d8380ec66309bb658fad2c0ad308f1116f45cc742e3fff.
Offline comparison to Nexo 3 found changes only to materials and UVs on
the selected visual faces; the five technical LODs are unchanged.
The model has been binarized locally with DayZ Tools. In-game verification is pending.

## Assembly and debug spawns

Load the current `@LFHeliCore` first and `@LFHeli_Gaviota` second. Spawn class `LFHeli_Gaviota`.
Fit a serviceable `SparkPlug` in a switched-off, disconnected `PowerGenerator`, attach it to
`LFGaviotaDrive`, then install a charged `CarBattery`. Fuel the airframe at its own filler.
Use one pilot. The generator's internal tank does not supply the helicopter.

In DayZDiag the core schedules `LFHeliAutoCondition` 700 ms after spawn. This addon leaves the inventory
and fluids alone by default. Wait for that callback and record the actual initial state before fitting
parts. For a separate pre-equipped diagnostic run only, set `-lfheliGaviotaAutoEquip=1` on the
server. Keep it off for manual assembly and persistence checks. The option only affects Gaviota.

## Native acceptance

- Build the addon in isolation with the current LFHeliCore, then record the
  actual loaded PBO hashes and DayZDiag version. Do not mount the older core
  from the standalone Gaviota package.
- Inspect the chassis and trays beside a vanilla blue barrel under the same
  lighting. Check the nose and both sides of the tail: N on the nose and
  N / B-07 legible on both tail sides, including at the first LOD transition.
- Compare empty, generator only, battery only, and both installed. Each part
  must appear once, on its own mount, and disappear when removed. Verify that
  a standalone generator and the other LFHeli airframes are unaffected.
- Record basic takeoff, landing and shutdown in DayZ separately. A static
  render or successful build is not evidence that these work.
