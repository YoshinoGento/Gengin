"""Stage the normal game for scene QA, then install verified files without touching Settings."""
import argparse
import hashlib
import json
import os
from pathlib import Path
import shutil
import tempfile

root = Path(__file__).resolve().parents[2]
normal = root / "generated/play/farm_main_tour"
manifest = normal.with_name(normal.name + "_manifest.json")
candidate = root / "generated/codex_checks/normal_landscape"
release = root / "generated/outputs/Release"
exe = "SuiroNogyo.exe"
guide = "自由造園の遊び方.txt"


def digest(path):
    with path.open("rb") as f:
        return hashlib.file_digest(f, "sha256").hexdigest().upper()


def safe_path(folder, name):
    path = (folder / name).resolve()
    rel = path.relative_to(folder.resolve())
    if not rel.parts or rel.parts[0].lower() == "settings":
        raise ValueError(name)
    return path


def write_manifest(path, hashes):
    rows = [{"Path": k, "SHA256": v} for k, v in sorted(hashes.items())]
    tmp = path.with_suffix(".tmp")
    tmp.write_text(json.dumps(rows, ensure_ascii=False, indent=2), encoding="utf-8")
    tmp.replace(path)


def stage(old):
    assets = root / "project/Resources"
    names = set(old) | {guide, "Resources/title/before_play.png", "Resources/shader/ScenicWaterSurface.hlsli", "Resources/farm/field/audio/step_water.wav"}
    for file in [*(assets / "shader").glob("Landscape*.hlsl*"), *(assets / "farm/design").iterdir()]:
        if file.is_file():
            names.add(file.relative_to(root / "project").as_posix())
    hashes = {}
    for name in sorted(names):
        src = safe_path(normal, name)
        if name == exe:
            src = release / "CG2_00_01.exe"
        elif name == guide:
            src = root / "docs/design/FarmDesignMode" / guide
        elif name.startswith("Resources/"):
            src = safe_path(root / "project", name)
        elif src.suffix in {".cso", ".dll"}:
            src = release / src.name
        dst = safe_path(candidate, name)
        dst.parent.mkdir(parents=True, exist_ok=True)
        shutil.copyfile(src, dst)
        hashes[name] = digest(dst)
        if hashes[name] != digest(src):
            raise IOError(name)
    write_manifest(candidate / "candidate.json", hashes)
    print(f"Staged {len(hashes)} normal files in {candidate}")


def install(old):
    rows = json.loads((candidate / "candidate.json").read_text(encoding="utf-8"))
    hashes = {row["Path"]: row["SHA256"] for row in rows}
    if not old.keys() <= hashes.keys() or hashes[exe] != digest(release / "CG2_00_01.exe"):
        raise ValueError("incomplete or stale normal build")
    changed = []
    for name, new in hashes.items():
        src, dst = safe_path(candidate, name), safe_path(normal, name)
        if digest(src) != new:
            raise IOError(f"candidate changed: {name}")
        current = digest(dst) if dst.exists() else None
        if current != new:
            if current != old.get(name):
                raise IOError(f"refusing to replace locally modified file: {name}")
            changed.append(name)
    if changed:
        # Replace the EXE first: Windows denies this if the normal game is running.
        changed.sort(key=lambda name: name != exe)
        with (normal / exe).open("r+b"):
            pass
    with tempfile.TemporaryDirectory(dir=candidate.parent) as temp:
        backup = Path(temp)
        installed = []
        try:
            for name in changed:
                dst = safe_path(normal, name)
                prev = safe_path(backup, name)
                if dst.exists():
                    prev.parent.mkdir(parents=True, exist_ok=True)
                    shutil.copyfile(dst, prev)
                dst.parent.mkdir(parents=True, exist_ok=True)
                with tempfile.NamedTemporaryFile(dir=dst.parent, delete=False) as tmp:
                    path = Path(tmp.name)
                try:
                    shutil.copyfile(safe_path(candidate, name), path)
                    os.replace(path, dst)
                finally:
                    path.unlink(missing_ok=True)
                installed.append((prev, dst))
                if digest(dst) != hashes[name]:
                    raise IOError(name)
            write_manifest(manifest, hashes)
        except BaseException:
            for prev, dst in reversed(installed):
                if prev.exists():
                    os.replace(prev, dst)
                else:
                    dst.unlink()
            raise
    print(f"Installed {len(changed)} changed files; verified {len(hashes)}. Settings excluded.")


if __name__ == "__main__":
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--install", action="store_true")
    args = parser.parse_args()
    old = {r["Path"]: r["SHA256"] for r in json.loads(manifest.read_text(encoding="utf-8-sig"))}
    (install if args.install else stage)(old)
