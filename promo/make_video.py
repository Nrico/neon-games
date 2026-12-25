#!/usr/bin/env python3
"""Build neon-games.mp4: all 17 games at 60 frames a second, cut to the music.
Usage: make_video.py RECORDINGS_DIR MUSIC.wav OUT.mp4   (recordings made with: rec DIR 1)
Needs Google Chrome, ffmpeg, numpy and Pillow."""
import pathlib, subprocess, sys
from concurrent.futures import ThreadPoolExecutor
import numpy as np
from plates import plate
REC = pathlib.Path(sys.argv[1])
SX, SY, Z, CLIP, WIPE, END = 522, 382, 3, 72, 20, 288
# recordings in the order of each collection's list, with the second each clip starts at
SHOW = [[("run", 18.9), ("hop", 9.3), ("stack", 23.5), ("orbit", 23), ("drop", 4.1), ("breaker", 14.85), ("pinball", 33.2)],
        [("drive", 11.9), ("dirt", 11.2), ("boat", 29.5), ("fan", 4.7), ("jet", 14.4), ("fish", 19.15)],
        [("lander", 23.5), ("battle", 33.2), ("buggy", 14.5), ("hopper", 12.95)]]
GRID = [[("run", 20), ("hop", 8), ("stack", 15), ("orbit", 22), ("drop", 4.5), ("breaker", 13.4), ("pinball", 32.2)],
        [("drive", 12.5), ("dirt", 11.2), ("boat", 28.5), ("fan", 12), ("jet", 14), ("fish", 18.5)],
        [("lander", 21.7), ("battle", 33), ("buggy", 14.2), ("hopper", 5.9)]]
V = {n: np.memmap(REC / f"{n}.raw", "<u2", "r").reshape(-1, 128, 128) for r in SHOW for n, _ in r}
def frame(n, sec, i):
    a = np.asarray(V[n][round(sec * 60) + i]); return np.stack([(a >> 11) * 255 // 31, ((a >> 5) & 63) * 255 // 63, (a & 31) * 255 // 31], -1).astype("u1")
ease = lambda i: 1 - (1 - (i + 1) / WIPE) ** 3
shots = [(c, k, *g) for c, r in enumerate(SHOW) for k, g in enumerate(r)]
qs = ["?p=board", "?p=end"] + [f"?p={c}&on={k}" for c, k, *_ in shots]
with ThreadPoolExecutor(4) as pool: P = dict(zip(qs, pool.map(plate, qs)))
B = P["?p=board"].astype(float); al = B[..., 3:] / 255
scenes = [np.rint(P[q][..., :3] * (1 - al) + B[..., :3] * al).astype("u1") for q in qs[2:]]; end = P["?p=end"][..., :3]

ff = subprocess.Popen(["ffmpeg", "-v", "error", "-y", "-f", "rawvideo", "-pix_fmt", "rgb24", "-s", "1080x1080", "-r", "60", "-i", "-", "-i", sys.argv[2],
    "-vf", "scale=out_color_matrix=bt709:out_range=tv,format=yuv420p", "-c:v", "libx264", "-preset", "medium", "-crf", "15", "-maxrate", "20M", "-bufsize", "30M", "-profile:v", "high", "-g", "120",
    "-colorspace", "bt709", "-color_primaries", "bt709", "-color_trc", "bt709", "-c:a", "aac", "-b:a", "192k", "-movflags", "+faststart", sys.argv[3]], stdin=subprocess.PIPE)
for s, (c, k, n, sec) in enumerate(shots):
    for i in range(CLIP):
        f = scenes[s].copy()
        if s and k == 0 and i < WIPE: x = round(1080 * (1 - ease(i))); f[:, :x] = scenes[s - 1][:, :x]   # new color slides in behind the board
        f[SY:SY + 384, SX:SX + 384] = frame(n, sec, i).repeat(Z, 0).repeat(Z, 1); ff.stdin.write(f.tobytes())
last = f
for i in range(END):
    f = end.copy()
    for r, row in enumerate(GRID):
        x0 = (1080 - len(row) * 128 - (len(row) - 1) * 16) // 2
        for j, (n, sec) in enumerate(row): f[224 + r * 176:352 + r * 176, x0 + j * 144:x0 + j * 144 + 128] = frame(n, sec, i)
    if i < WIPE: y = round(1080 * (1 - ease(i))); f[:y] = last[:y]
    ff.stdin.write(f.tobytes())
ff.stdin.close(); sys.exit(ff.wait())
