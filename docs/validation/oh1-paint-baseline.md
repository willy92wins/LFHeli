# OH-1 paint: source baseline and in-game comparison

This is a read-only baseline for investigating incomplete, distorted or
mirrored paint. It does not change texture assignments, UVs or game behaviour.

Run from the repository root with Python and the `py3d-dayz==1.10.1` parser:

```text
python tools/oh1_skin_inventory.py LFHeli_OH1
```

The report groups actual faces by texture/material per LOD and hashes the
referenced local assets. A filename found in a model binary is not proof
that a face uses it. The tool reports absent face-level local references;
it does not validate engine lighting, UV layout, shader-stage links,
package loading or external assets.

## Baseline at `803b1d6`

At the nearest LOD, the main airframe has 9,826 faces with
`oh1_fuselage_co.paa` and 2,388 with
`oh1_hs_fuselage_basecolor_co.paa` using `oh1_fuselage.rvmat`. Door 1
(2,050 faces) and door 2 (1,982 faces) use
`rd_oh1_hs_fuselage_basecolor_co.paa` with that material instead. The
rotors' actual faces use the non-`rd` basecolor. These three *used*
color files are byte-identical (SHA-256
`16b0fd978aad75527f29a4b584b96aedeec205219de9e3e759e40a3d45604b78`).
Replacing one of these paths with another cannot change its image bytes.
The similarly named `rd_oh1_fuselage_co.paa` is a different file;
do not substitute it solely because of its name.

The material references the `rd` normal and specular maps. The normal
matches its non-`rd` counterpart exactly; the specular maps differ.
That is an observation to consider if a defect changes with angle or
lighting, not evidence that the specular map is at fault.

## After the paint fix of December 2026

The mirrored markings are corrected and the baseline above is kept as history. The hull, both doors and both rotors now
take their colour from `oh1_fuselage_co.paa` with `oh1_fuselage.rvmat`, and the glass has its own texture,
`oh1_glass_ca.paa`. The basecolor files named above are no longer used by any face, so they are not in the addon any more.
The models also have two lighter levels of detail for the distance (`oh1_far1`, `oh1_far2`). The inventory tool reports no
missing local reference.

## Reproduce the reported paint defect

1. Record PBO hash, airframe classname, and DayZ version. Use one airframe
   in an isolated run; compare left and right with the same lighting.
2. Capture the doors closed and open, near the affected surface and
   again after an LOD change. If a patch is visible only with directional
   light, capture the same patch under diffuse light as well.
3. Identify the affected face/material and the precise missing, distorted
   or mirrored marking. Compare against the previous model before editing
   a texture or UV. A clean render or a successful package build alone
   does not verify the fix in DayZ.
