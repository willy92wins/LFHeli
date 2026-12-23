# LFHeli_HH60G

A ten-seat airframe wired to `LFHeliCore`: four detachable doors, a static/blur rotor swap and two door-gun stations.

This folder holds the code and the wiring: `config.cpp`, `models/model.cfg`, the scripts, the key bindings and the user
interface. The models, textures and materials are not included (see `THIRD-PARTY.md` at the repository root). To use this
airframe you need your own files at the paths the config names, starting with `\LFHeli_HH60G\models\PaveHawk.p3d`, with
the bones, axis selections and crew proxies that `models/model.cfg` and the `Crew` block of `config.cpp` declare.

How it is used is in [`docs/LFHeli_HH60G.md`](../docs/LFHeli_HH60G.md). It is also a useful reference for an airframe
with more than two seats: see `lfheliCrewSeatCount` and the `Crew` block in `config.cpp`.
