"""Compare the normal farm's first pre-editor frame using the two SceneLoadBenchmark builds."""
import os
from pathlib import Path
import shutil
import subprocess
import tempfile

from PIL import Image, ImageChops, ImageStat

root = Path(__file__).resolve().parents[2]
checks = root / "generated/codex_checks"
checks.mkdir(exist_ok=True, parents=True)
captures = []
for config in ("Debug", "Release"):
    binary = root / "generated/outputs" / config
    run = Path(tempfile.mkdtemp(prefix=f"farm_scenery_qa_{config}_", dir=checks))
    assets = root / "project" if config == "Debug" else checks / "normal_landscape"
    shutil.copytree(assets / "Resources", run / "Resources", copy_function=os.link)
    for pattern in ("*.dll", "*.cso"):
        for src in binary.glob(pattern):
            shutil.copyfile(src, run / src.name)
    (run / "scene_load_profile.enabled").touch()
    startup = subprocess.STARTUPINFO()
    startup.dwFlags = subprocess.STARTF_USESHOWWINDOW
    startup.wShowWindow = 0
    subprocess.run([binary / "SceneLoadBenchmark.exe", "--normal-farm-frame"], cwd=run,
                   startupinfo=startup, timeout=120, check=True)
    with Image.open(run / "original.ppm") as frame:
        if frame.size != (1280, 720):
            raise RuntimeError(f"{config} rendered at {frame.size}, expected 1280x720")
        if max(ImageStat.Stat(frame).stddev) < 8:
            raise RuntimeError(f"Blank {config} render")
        frame.save(run / "normal-play.png")
        captures.append(frame.copy())
    print(config, run, flush=True)
diff = ImageChops.difference(*captures)
print("Mean absolute RGB difference (0..255):", ImageStat.Stat(diff).mean)
if diff.getbbox():
    diff.save(checks / "normal-play-difference.png")
    raise SystemExit("First farm frames differ; inspect both captures.")
