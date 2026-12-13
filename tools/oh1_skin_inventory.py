"""Read-only face, texture and material inventory for the OH-1 source addon."""
import argparse
from collections import Counter
import hashlib
import io
import json
from pathlib import Path, PurePosixPath


def sha256(data):
    return hashlib.sha256(data).hexdigest()


def local_reference(reference, prefix):
    """Return a path relative to the addon only for that package's references."""
    reference = reference.replace(chr(92), "/").lstrip("/").casefold()
    if not reference.startswith(prefix + "/"):
        return None
    relative = reference[len(prefix) + 1:]
    if set(relative.split("/")) & {"", ".", ".."}:
        raise ValueError(f"Invalid local package reference: {reference!r}")
    return relative


def inventory(addon, read_model):
    prefix = (addon / "$PBOPREFIX$").read_text(encoding="utf-8-sig").strip().casefold()
    if prefix != "lfheli":
        raise ValueError("Expected the OH-1 addon with package prefix LFHeli")
    existing = {}
    for path in sorted(addon.rglob("*")):
        if path.is_file():
            key = path.relative_to(addon).as_posix().casefold()
            if key in existing:
                raise ValueError(f"Duplicate case-insensitive addon path: {key}")
            existing[key] = path

    models = {}
    hashes = {}
    missing = set()
    for path in sorted((addon / "models").glob("*.p3d")):
        raw = path.read_bytes()
        if not raw.startswith(b"MLOD"):
            raise ValueError(f"Not an MLOD source model: {path.name}")
        lods = []
        for lod in read_model(io.BytesIO(raw)).lods:
            pairs = Counter(
                (f.texture.replace(chr(92), "/"), f.material.replace(chr(92), "/"))
                for f in lod.faces
            )
            for pair in pairs:
                for reference in pair:
                    name = local_reference(reference, prefix)
                    if name is None:
                        continue
                    if name not in existing:
                        missing.add(name)
                    elif name not in hashes and PurePosixPath(name).suffix in {".paa", ".rvmat"}:
                        hashes[name] = sha256(existing[name].read_bytes())
            lods.append(dict(resolution=lod.resolution, faces=len(lod.faces), pairs=[
                dict(texture=t, material=m, faces=n) for (t, m), n in sorted(pairs.items())
            ]))
        models[path.name] = dict(sha256=sha256(raw), lods=lods)
    if not models:
        raise ValueError("No OH-1 source models found")
    return dict(models=models, referenced_asset_sha256=dict(sorted(hashes.items())),
                missing_local_references=sorted(missing))


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("addon", type=Path, help="Path to LFHeli_OH1")
    args = parser.parse_args()
    import py3d
    data = inventory(args.addon, py3d.P3D)
    print(json.dumps(data, indent=2, allow_nan=False))
    return bool(data["missing_local_references"])


if __name__ == "__main__":
    raise SystemExit(main())
