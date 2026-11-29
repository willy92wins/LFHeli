# Third-party material

The MIT license in `LICENSE` covers the code, the configuration files and the assets made for this project. The
material below comes from other authors and keeps their terms.

## OH-1 model and textures (`LFHeli_OH1/models/`)

The `.p3d` models and the textures under `LFHeli_OH1/models/` are a retopology and rework of a free helicopter model
published by its original author. That author's notes are included unchanged in `LFHeli_OH1/third_party/HeliSpy/`
(`ReadMe_TSS.pdf` and the author's catalogue), as the notes ask of anyone who shares the model.

The terms in that ReadMe apply to these files and to anything you derive from them:

- The model is free "for informational and educational purposes only".
- Commercial use is not allowed (the ReadMe names paid projects and reselling).
- If you pass the model on, include the author's ReadMe and catalogue.

In practice: you can fly the OH-1, study it and modify it, but do not use these models or textures in anything that
is sold or monetised. The MIT license does not apply to them.

## HH-60G (`LFHeli_HH60G/`)

Only `config.cpp` and `models/model.cfg` are published. They were written for this project and are under the MIT
license. The HH-60G models and textures used during development are not included: they were converted from a
third-party add-on whose own notes credit commercial games as the source of the meshes, so they are not ours to
relicense or redistribute here. To use this airframe, supply your own model with the selections, memory points and
proxies that `config.cpp` and `model.cfg` expect.

## DayZ game data

- `LFHeli_OH1/proxies/civiliansedan_driver.p3d` is the crew proxy of the vanilla CivilianSedan.
- The glass material `LFHeli_OH1/models/data/oh1_glass.rvmat` was cloned from the vanilla CivilianSedan glass
  material, and the body materials follow the vanilla vehicle material pattern.

These derive from DayZ game data by Bohemia Interactive and are only meant to be used with DayZ.

## Design references

Some code comments cite other mods and parts of the game as the source of a design pattern (DayZ Expansion, RFFS, MH6,
A6_SR2M, Tyson89-Landrover, the vanilla CivilianSedan and `PPERequester_BloodLoss`). They are references to how
something is done elsewhere, with file and line numbers, written while studying those mods. No file of this
repository is a copy of a file from them.
