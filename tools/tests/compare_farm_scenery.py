"""Render the same normal farm with and without saved scenery, using only disposable Settings."""
import json
import os
from pathlib import Path
import shutil
import subprocess
import tempfile

from PIL import Image, ImageChops

root = Path(__file__).resolve().parents[2]
stage = root / "generated/codex_checks/normal_landscape"
run = Path(tempfile.mkdtemp(prefix="farm_scenery_qa_", dir=stage.parent))
for entry in json.loads((stage / "candidate.json").read_text(encoding="utf-8")):
    name = entry["Path"]
    if Path(name).parts[0].lower() == "settings":
        raise ValueError(name)
    dest = run / name
    dest.parent.mkdir(parents=True, exist_ok=True)
    os.link(stage / name, dest)
(run / "scene_load_profile.enabled").touch()
exe = run / "SceneLoadBenchmark.exe"
shutil.copyfile(root / "generated/outputs/Release" / exe.name, exe)
startup = subprocess.STARTUPINFO()
startup.dwFlags = subprocess.STARTF_USESHOWWINDOW
startup.wShowWindow = 0
for version in ("original", "linked"):
    subprocess.run([exe, "--farm-scenery-" + version], cwd=run, check=True, timeout=150, startupinfo=startup)
    with Image.open(run / (version + ".ppm")) as im:
        im.save(run / (version + ".png"))
with Image.open(run / "original.png") as before, Image.open(run / "linked.png") as after:
    if before.size != (1280, 720) or before.size != after.size:
        raise RuntimeError("Unexpected reference viewport")
    diff = ImageChops.difference(before, after)
    if not diff.getbbox():
        raise RuntimeError("Saved scenery made no visible difference")
    # This interior is inside the 5x4 working plot throughout the fixed startup view.
    if diff.crop((600, 321, 901, 416)).getbbox():
        raise RuntimeError("The imported terrain changed pixels inside the working plot")
print(run)
