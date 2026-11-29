# LFHeli_HH60G

A ten-seat airframe wired to `LFHeliCore`: four doors, a static/blur rotor swap and ten crew positions.

This folder holds the wiring only: `config.cpp` and `models/model.cfg`. The models and textures are not included
(see `THIRD-PARTY.md` at the repository root). To use this airframe you need your own `.p3d` files at the paths the
config names, starting with `\LFHeli_HH60G\models\LFHeli_HH60G.p3d`, with the bones, axis selections and crew proxies
that `models/model.cfg` and the `Crew` block of `config.cpp` declare.

It is a useful reference for an airframe with more than two seats: see `lfheliCrewSeatCount` and the `Crew` block in
`config.cpp`.
