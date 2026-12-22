# Gaviota B-07 / Nexo 3 candidate

This independent DayZ addon uses LFHeliCore and has its own PBO prefix,
LFHeli_Gaviota. It does not replace OH-1 or HH-60G. The P3D and three PAA maps
are original Gaviota assets; generator, car battery, and the blue barrel
material are resolved by reference from a local DayZ installation. The
Blender scene, comparison render, and game data are not included.

The source MLOD SHA-256 is
27491aad5ce5a4dbb5d8380ec66309bb658fad2c0ad308f1116f45cc742e3fff.
Offline comparison to Nexo 3 found changes only to materials and UVs on
the selected visual faces; the five technical LODs are unchanged.
This candidate has not been binarized or tested in DayZ.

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
