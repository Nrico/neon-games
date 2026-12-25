#!/usr/bin/env python3
"""Redraw the README pictures. Needs Google Chrome and Pillow."""
import pathlib, subprocess, tempfile
from concurrent.futures import ThreadPoolExecutor
from PIL import Image, ImageDraw
HERE = pathlib.Path(__file__).resolve().parent
CHROME = "/Applications/Google Chrome.app/Contents/MacOS/Google Chrome"
SCREENS = HERE / "../installer/src/screens"

def snap(url, out, w, h, scale=2):
    with tempfile.TemporaryDirectory() as t:
        subprocess.run([CHROME, "--headless", "--disable-gpu", "--hide-scrollbars", "--no-first-run", "--allow-file-access-from-files",
                        f"--user-data-dir={t}", f"--window-size={w},{h}", f"--force-device-scale-factor={scale}",
                        "--virtual-time-budget=2000", f"--screenshot={out}", url], check=True, capture_output=True)

jobs = [((HERE / "src/art.html").as_uri() + f"?p={n}", HERE / f"{n}.png", w, h) for n, w, h in
        [("board", 1200, 760), ("step1", 900, 560), ("step2", 900, 560), ("step3", 900, 560), ("step4", 900, 560)]]
jobs.append(((HERE / "../docs/index.html").resolve().as_uri(), HERE / "installer.png", 1132, 849))
with ThreadPoolExecutor(3) as pool:
    list(pool.map(lambda j: snap(*j), jobs))

for name, bg, games in [("arcade", "#3a12a0", "run hop stack orbit drop breaker pinball"), ("miami", "#ff6f5e", "drive dirt boat fan jet fish"), ("space", "#08213f", "lander battle buggy hopper")]:
    g = games.split(); z, gap = 256, 24
    im = Image.new("RGB", (gap + len(g) * (z + gap), z + 2 * gap), bg)
    for i, k in enumerate(g):
        im.paste(Image.open(SCREENS / f"{k}.png").convert("RGB").resize((z, z), Image.NEAREST), (gap + i * (z + gap), gap))
    im.quantize(256, dither=0).save(HERE / f"{name}.png", optimize=True)
