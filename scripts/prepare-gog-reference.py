#!/usr/bin/env python3
"""Prepare an owned GOG SoD map for local side-by-side VCMI comparison."""

import argparse
import hashlib
import json
from pathlib import Path
from runpy import run_path
import subprocess
import tempfile

from h3m_terrain import read_terrain


ROOT = Path(__file__).resolve().parents[1]
GOG = (ROOT / "gog").resolve()
PARSER = ROOT / "build/h3mtxt/src/h3mtxt/h3mtxt"


def prepare(source):
    source = source.resolve(strict=True)
    if not source.is_relative_to(GOG) or source.suffix.lower() != ".h3m":
        raise ValueError("Choose an extracted .h3m under HeroesIII/gog.")
    terrain = read_terrain(source)
    digest = hashlib.sha256(source.read_bytes()).hexdigest()
    out = GOG / ".reference-scenarios"
    out.mkdir(mode=0o700, exist_ok=True)
    with tempfile.TemporaryDirectory(prefix=".decode-", dir=out) as work:
        decoded_path = Path(work) / "map.json"
        subprocess.run([PARSER, source, decoded_path], stdout=subprocess.DEVNULL, check=True)
        decode = run_path(str(ROOT / "scripts/import-community-scenarios.py"))["decode_json"]
        decoded = decode(decoded_path, "cp1252")
        size = terrain["size"]
        if decoded["basic_info"]["map_size"] != size or len(terrain["tiles"]) != size * size * terrain["levels"]:
            raise ValueError("Map and independently verified terrain dimensions disagree.")
        additional = decoded["additional_info"]
        scenario = {
            "schema": 1,
            "id": f"gog-reference-{digest[:16]}",
            "title": terrain["name"].decode("cp1252", errors="replace"),
            "variant": source.name,
            "sourceSha256": digest,
            "width": size,
            "height": size,
            "levels": terrain["levels"],
            "tiles": terrain["tiles"],
            "players": decoded["players"],
            "additionalInfo": additional,
            "templates": decoded["objects_templates"],
            "objects": decoded["objects"],
            "timedEvents": decoded["timed_events"],
            "description": decoded["basic_info"]["description"],
            "spellNames": list(additional["disabled_spells"])[:70],
        }
        staged = Path(work) / "scenario.json"
        staged.write_text(json.dumps(scenario, ensure_ascii=False, separators=(",", ":")) + "\n", encoding="utf-8")
        output = out / (scenario["id"] + ".json")
        staged.replace(output)
    return output


if __name__ == "__main__":
    cli = argparse.ArgumentParser(description=__doc__)
    cli.add_argument("map", type=Path)
    try:
        print(prepare(cli.parse_args().map))
    except (ValueError, OSError, KeyError, subprocess.CalledProcessError) as exc:
        cli.exit(1, f"Could not prepare the GOG reference map: {exc}\n")
