#!/usr/bin/env python3
"""Decode a small allowlist of purchased Heroes III UI resources, locally only."""

import argparse
import hashlib
import json
from pathlib import Path

from h3_resources import Lod, pcx

ROOT = Path(__file__).resolve().parents[1]
GOG = (ROOT / "gog").resolve()
PCX = {
    "gamselbk": (800, 600), "gamselb0": (800, 600), "gamselb1": (800, 600),
    "loadbar": (800, 600), "gselpop1": (370, 585), "loadgame": (300, 48),
}
REFERENCES = ("loadbar.pcx", "loadprog.def", "gamselbk.pcx", "gselpop1.pcx",
              "artifact.def", "dialgbox.def", "genrltxt.txt")


def prepare(base):
    base = base.resolve(strict=True)
    if not base.is_relative_to(GOG):
        raise ValueError("Use the extracted Complete directory under HeroesIII/gog.")
    exe = (base / "Heroes3.exe").resolve(strict=True)
    archive = (base / "Data/H3bitmap.lod").resolve(strict=True)
    if not exe.is_relative_to(base) or not archive.is_relative_to(base):
        raise ValueError("Executable or archive is outside the selected game directory.")
    if exe.stat().st_size > 16 * 1024 * 1024 or archive.stat().st_size > 256 * 1024 * 1024:
        raise ValueError("Unexpected file size.")
    binary = exe.read_bytes()
    if binary[:2] != b"MZ":
        raise ValueError("Expected the Windows Heroes3.exe.")
    bitmap = Lod(archive)
    assets = {}
    for stem, expected in PCX.items():
        raw = bitmap.read(stem + ".pcx")
        width, height, image = pcx(raw)
        if (width, height) != expected:
            raise ValueError(f"Unexpected image dimensions for {stem}.")
        assets[stem] = (raw, image, width, height)
    out = GOG / ".reference-ui" / "complete"
    out.mkdir(parents=True, mode=0o700, exist_ok=True)
    if out.resolve() != out:
        raise ValueError("Local reference output may not be a symlink.")
    inventory = {
        "executableSha256": hashlib.sha256(binary).hexdigest(),
        "matchedExecutableStrings": [name for name in REFERENCES if name.encode() in binary.lower()],
        "baseArchiveSha256": hashlib.sha256(bitmap.data).hexdigest(),
        "decoded": {},
    }
    for stem, (raw, image, width, height) in assets.items():
        path = out / (stem + ".png")
        if path.is_symlink():
            raise ValueError(f"Output asset is a symlink: {stem}")
        path.write_bytes(image)
        inventory["decoded"][stem] = {
            "dimensions": [width, height],
            "originalSha256": hashlib.sha256(raw).hexdigest(),
            "pngSha256": hashlib.sha256(image).hexdigest(),
        }
    manifest = out / "provenance.json"
    if manifest.is_symlink():
        raise ValueError("Output manifest is a symlink.")
    manifest.write_text(json.dumps(inventory, indent=2) + "\n", encoding="utf-8")
    return out


if __name__ == "__main__":
    cli = argparse.ArgumentParser(description=__doc__)
    cli.add_argument("extracted_game", type=Path)
    try:
        print(prepare(cli.parse_args().extracted_game))
    except (ValueError, OSError, KeyError) as exc:
        cli.exit(1, f"Could not prepare local original UI: {exc}\n")
