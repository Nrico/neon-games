#!/usr/bin/env python3
"""Build neon-games.gif from recorded gameplay. Usage: make_gif.py RECORDINGS_DIR OUT.gif
Needs Google Chrome, numpy and Pillow. rec_*.cpp make the recordings."""
import io, pathlib, re, subprocess, sys, tempfile
from concurrent.futures import ThreadPoolExecutor
import numpy as np
from PIL import Image, GifImagePlugin
HERE = pathlib.Path(__file__).resolve().parent
REC, OUT = pathlib.Path(sys.argv[1]), pathlib.Path(sys.argv[2])
CHROME = "/Applications/Google Chrome.app/Contents/MacOS/Google Chrome"
SX, SY, Z, WIPE, END = 522, 382, 3, 5, 72
# collection, position in its list, recording, first frame, length (20 frames = 1 second)
CLIPS = [(0, 0, "run", 388, 22), (0, 3, "orbit", 458, 18), (0, 5, "breaker", 296, 22),
         (1, 1, "dirt", 226, 22), (1, 0, "drive", 255, 18), (1, 4, "jet", 296, 18),
         (2, 1, "battle", 668, 20), (2, 0, "lander", 474, 20), (2, 2, "buggy", 292, 20)]
GRID = [[("run", 400), ("hop", 190), ("stack", 300), ("orbit", 440), ("drop", 95), ("breaker", 268), ("pinball", 645)],
        [("drive", 250), ("dirt", 225), ("boat", 540), ("fan", 240), ("jet", 280), ("fish", 330)],
        [("lander", 435), ("battle", 660), ("buggy", 285), ("hopper", 118)]]

def plate(query):
    font = re.findall(r"0x[0-9A-Fa-f]{2}", (HERE / "../games/space/src/font5x7.h").read_text())[32 * 5:96 * 5]
    page = HERE / f".plate-{abs(hash(query))}.html"
    page.write_text((HERE / "plates.html").read_text().replace("// The still", f"const GLYPHS=[{','.join(font)}];\n// The still", 1))
    try:
        with tempfile.TemporaryDirectory() as t:
            subprocess.run([CHROME, "--headless", "--disable-gpu", "--hide-scrollbars", "--no-first-run", "--allow-file-access-from-files", "--default-background-color=00000000",
                            f"--user-data-dir={t}", "--window-size=1080,1080", "--force-device-scale-factor=1", f"--screenshot={t}/o.png", page.as_uri() + query], check=True, capture_output=True)
            return np.array(Image.open(f"{t}/o.png").convert("RGBA"))
    finally:
        page.unlink()

def clip(name):
    a = np.fromfile(REC / f"{name}.raw", "<u2").reshape(-1, 128, 128)
    return np.stack([(a >> 11) * 255 // 31, ((a >> 5) & 63) * 255 // 63, (a & 31) * 255 // 31], -1).astype("u1")

def palette(pixels, n):
    """n colors chosen from an (k,3) array; small bright details count as much as big flat areas."""
    c, k = np.unique(pixels.reshape(-1, 3), axis=0, return_counts=True)
    w = np.maximum(1, np.sqrt(k) / 3).astype(int)
    im = Image.fromarray(np.repeat(c, np.minimum(w, 60), 0)[None])
    q = im.quantize(n, Image.Quantize.MEDIANCUT, kmeans=3, dither=0)
    return np.array(q.getpalette()[:3 * n], "u1").reshape(-1, 3)

def index(rgb, pal, lut):
    """Nearest palette entry for each pixel. lut remembers colors already matched in this scene."""
    v = rgb.astype(np.int32); key = (v[..., 0] << 16) | (v[..., 1] << 8) | v[..., 2]; got = lut[key]
    u = np.unique(key[got < 0])
    if len(u):
        uc = np.stack([u >> 16, (u >> 8) & 255, u & 255], -1)
        lut[u] = np.concatenate([((uc[i:i + 4096, None] - pal[None].astype(np.int32)) ** 2 * [3, 4, 2]).sum(-1).argmin(1) for i in range(0, len(uc), 4096)]); got = lut[key]
    return got.astype("u1")

names = sorted({c[2] for c in CLIPS} | {n for r in GRID for n, _ in r})
with ThreadPoolExecutor(3) as pool:
    qs = ["?p=board", "?p=end"] + [f"?p={c}&on={o}" for c, o, *_ in CLIPS]
    P = dict(zip(qs, pool.map(plate, qs)))
V = {n: clip(n) for n in names}
B = P["?p=board"].astype(float); alpha = B[..., 3:] / 255
def scene(k):
    bg = P[f"?p={CLIPS[k][0]}&on={CLIPS[k][1]}"][..., :3]
    return np.rint(bg * (1 - alpha) + B[..., :3] * alpha).astype("u1")
scenes = [scene(k) for k in range(len(CLIPS))]; end = P["?p=end"][..., :3].copy()

segments = []   # (frames, palette for still parts, palette for gameplay)
stills = [palette(np.concatenate([s.reshape(-1, 3) for s in scenes]), 90)] * len(CLIPS)
for k, (_, _, n, start, length) in enumerate(CLIPS):
    frames = []
    for i in range(length):
        f = scenes[k].copy()
        if k and CLIPS[k][0] != CLIPS[k - 1][0] and i < WIPE:   # the new color slides in behind the board
            x = 1080 - 1080 * (i + 1) // (WIPE + 1); f[:, :x] = scenes[k - 1][:, :x]
        f[SY:SY + 384, SX:SX + 384] = V[n][start + i].repeat(Z, 0).repeat(Z, 1); frames.append(f)
    segments.append((frames, stills[k], palette(V[n][start:start + length:2], 165)))
frames = []; last = segments[-1][0][-1]
for i in range(END):
    f = end.copy()
    for r, row in enumerate(GRID):
        x0 = (1080 - len(row) * 128 - (len(row) - 1) * 16) // 2
        for j, (n, s) in enumerate(row): f[224 + r * 176:352 + r * 176, x0 + j * 144:x0 + j * 144 + 128] = V[n][s + i]
    if i < WIPE: y = 1080 - 1080 * (i + 1) // (WIPE + 1); f[:y] = last[:y]
    frames.append(f)
grid = np.concatenate([V[n][s:s + END:12].reshape(-1, 3) for r in GRID for n, s in r])
segments.append((frames[:WIPE], np.concatenate([stills[0], palette(end, 25)]), palette(grid, 140)))   # both scenes are visible
segments.append((frames[WIPE:], palette(end, 40), palette(grid, 215)))

out = io.BytesIO(); shown = None; count = 0
out.write(b"GIF89a" + (1080).to_bytes(2, "little") * 2 + b"\x70\x00\x00" + b"\x21\xff\x0bNETSCAPE2.0\x03\x01\x00\x00\x00")
for frames, still, play in segments:
    pal = np.concatenate([still, play]); full = np.concatenate([pal, np.zeros((256 - len(pal), 3), "u1")])
    lut = np.full(1 << 24, -1, np.int16)
    for f in frames:
        idx = index(f, pal, lut); rgb = pal[idx]
        if shown is None: box = (0, 0, 1080, 1080)
        else:
            same = (rgb == shown).all(-1); ys, xs = np.where(~same.all(1))[0], np.where(~same.all(0))[0]
            box = (xs[0], ys[0], xs[-1] + 1, ys[-1] + 1) if len(ys) else (0, 0, 1, 1); idx = np.where(same, 255, idx).astype("u1")
        im = Image.fromarray(idx[box[1]:box[3], box[0]:box[2]]).convert("L"); im = Image.frombytes("P", im.size, im.tobytes()); im.putpalette(full.tobytes())
        for chunk in GifImagePlugin.getdata(im, (int(box[0]), int(box[1])), duration=50, disposal=1, transparency=255, include_color_table=True): out.write(chunk)
        shown = rgb; count += 1
out.write(b";"); OUT.write_bytes(out.getvalue())
print(f"{count} frames, {count / 20:.1f} s, {len(out.getvalue()) / 1e6:.2f} MB")
