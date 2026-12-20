#!/usr/bin/env python3
"""Stage the verified Metal Gear Solid HD Collection executables for local ReXGlue code generation."""

import argparse
import hashlib
import json
from pathlib import Path
import sys
import tempfile


PROJECT = Path(__file__).resolve().parent
sys.path.insert(0, str(PROJECT / "tools"))
from verify_disc import DiscImage, verify


def write_if_changed(path: Path, data: bytes) -> None:
    if path.is_file() and path.read_bytes() == data:
        return
    with tempfile.TemporaryDirectory(dir=path.parent) as scratch:
        staged = Path(scratch) / path.name
        staged.write_bytes(data)
        staged.replace(path)


def stage_sources(work_dir: Path) -> None:
    for manifest in sorted(PROJECT.glob("*_manifest.toml")):
        write_if_changed(work_dir / manifest.name, manifest.read_bytes())
    template = Path("templates/codegen/register_cpp.inja")
    (work_dir / template.parent).mkdir(parents=True, exist_ok=True)
    write_if_changed(work_dir / template, (PROJECT / template).read_bytes())
    (work_dir / "src").mkdir(exist_ok=True)
    write_if_changed(work_dir / "CMakeLists.txt", (PROJECT / "mac-app/CMakeLists.txt").read_bytes())
    for source in [*(PROJECT / "mac-app").glob("*.cpp"), *(PROJECT / "mac-app").glob("*.h"),
                   *PROJECT.glob("*.cpp"), *PROJECT.glob("*.h")]:
        write_if_changed(work_dir / "src" / source.name, source.read_bytes())


def main() -> int:
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("source", type=Path, help="a folder with both discs' ISO files")
    parser.add_argument("--work-dir", type=Path, default=PROJECT / "local")
    args = parser.parse_args()

    try:
        images = sorted(
            path for path in args.source.iterdir()
            if path.is_file() and path.suffix.lower() == ".iso" and not path.name.startswith(".")
        )
        manifest = json.loads((PROJECT / "disc-manifest.json").read_text(encoding="utf-8"))
        executables = {}
        for source in images:
            disc = verify(source, manifest)
            with source.open("rb") as stream:
                image = DiscImage(stream, source.stat().st_size)
                for name, expected in manifest["discs"][str(disc)]["executables"].items():
                    entry = image.find_file(name)
                    staged = name if disc == 1 else f"disc{disc}/{name}"
                    executables[staged] = image.read(entry.offset, entry.length)
                    if hashlib.sha256(executables[staged]).hexdigest() != expected:
                        raise ValueError(f"{name} changed after disc verification")
        wanted = sum(len(disc["executables"]) for disc in manifest["discs"].values())
        if len(executables) != wanted:
            raise ValueError(f"expected {len(manifest['discs'])} disc images in {args.source}")

        work_dir = args.work_dir.resolve()
        work_dir.mkdir(mode=0o700, parents=True, exist_ok=True)
        (work_dir / "input").mkdir(exist_ok=True)
        for name, executable in executables.items():
            (work_dir / "input" / name).parent.mkdir(parents=True, exist_ok=True)
            write_if_changed(work_dir / "input" / name, executable)
        stage_sources(work_dir)
    except (OSError, ValueError) as exc:
        parser.exit(1, f"FAIL Metal Gear Solid HD Collection: {exc}\n")

    print(f"Staged verified executables and ReXGlue inputs in {work_dir}")
    return 0


if __name__ == "__main__":
    raise SystemExit(main())
