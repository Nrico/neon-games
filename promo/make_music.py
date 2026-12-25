#!/usr/bin/env python3
"""Write the video's soundtrack: an original 25-second synth tune at 100 beats a minute.
Two beats per game, 17 games, then eight beats of ending. Usage: make_music.py OUT.wav"""
import sys, wave
import numpy as np
R, BEAT = 48000, .6
N = int(R * BEAT * 42); L, Rt = np.zeros(N), np.zeros(N)
rng = np.random.default_rng(17)
hz = lambda m: 440 * 2 ** ((m - 69) / 12)

def put(beat, s, vol, pan=0.):
    i = int(beat * BEAT * R); s = s[:max(0, N - i)] * vol
    L[i:i + len(s)] += s * min(1, 1 - pan); Rt[i:i + len(s)] += s * min(1, 1 + pan)
def tone(m, beats, harm, decay, attack=.004, wob=0):
    """Band-limited tone: harm lists (harmonic, level); high harmonics die away faster."""
    t = np.arange(int(beats * BEAT * R)) / R; s = 0
    for h, a in harm:
        if hz(m) * h < 14000: s = s + a * np.sin(2 * np.pi * hz(m) * h * t + wob * np.sin(2 * np.pi * 5 * t)) * np.exp(-t * decay * (1 + .22 * h))
    return s * np.minimum(1, t / attack) * np.minimum(1, (t[-1] - t) / .008)
SAW = [(h, 1 / h) for h in range(1, 15)]; SQR = [(h, 1 / h) for h in range(1, 14, 2)]; BELL = [(1, 1), (2, .4), (3, .25), (5.02, .12)]
def kick():
    t = np.arange(int(.28 * R)) / R; return np.sin(2 * np.pi * (48 * t + 5.2 * (1 - np.exp(-t * 32)))) * np.exp(-t * 13)
def noise(sec, decay, bright):
    n = rng.standard_normal(int(sec * R)); n = np.diff(n, prepend=0) if bright else n
    return n * np.exp(-np.arange(len(n)) / R * decay) * .5
def snare():
    s = noise(.2, 22, False); t = np.arange(len(s)) / R; return s + .6 * np.sin(2 * np.pi * 190 * t) * np.exp(-t * 28)

AM, F, C, G = (45, [57, 60, 64]), (41, [53, 57, 60]), (48, [55, 60, 64]), (43, [55, 59, 62])
chords = [AM, F, C, G] * 4 + [G]                        # one chord per game
sections = [0, 7, 13]                                    # Arcade, Miami, Space start here
for k, (root, ch) in enumerate(chords):
    b = k * 2; sec = sum(k >= s for s in sections) - 1
    for e in range(4): put(b + e / 2, tone(root - 12 + (12 if e % 2 else 0), .46, SAW, 5), .30)
    for m in ch: put(b, tone(m, 2, SAW[:6], .9, .03), .045, (m % 3 - 1) * .5)
    notes = [ch[0] + 12, ch[1] + 12, ch[2] + 12, ch[0] + 24]
    order = [[0, 1, 2, 3, 2, 1, 2, 3], [3, 2, 0, 2, 3, 1, 2, 0], [0, 2, 1, 3, 0, 2, 1, 3]][sec]
    for i, o in enumerate(order):
        put(b + i / 4, tone(notes[o], .3, SQR if sec == 0 else BELL if sec == 2 else SAW[:8], 9), .13, .45 if i % 2 else -.45)
        put(b + i / 4 + .75, tone(notes[o], .3, SQR[:3], 9), .035, -.6 if i % 2 else .6)     # echo
    for q in range(2): put(b + q, kick(), .62)
    put(b + 1, snare(), .27)
    for i in range(4): put(b + i / 2 + .25, noise(.05, 90, True), .10, .2)
    if k in sections: put(b, noise(1.4, 3.2, True), .16)
for i in range(4): put(33 + i / 4, snare(), .12 + .06 * i)   # fill into the ending
for b, (root, ch), n in [(34, F, 2), (36, G, 2), (38, AM, 4)]:
    put(b, noise(1.4, 3.2, True), .16 if b in (34, 38) else .06); put(b, kick(), .62); put(b, tone(root - 12, n, SAW, 1.3), .32)
    for j, m in enumerate(ch + [ch[0] + 12]): put(b, tone(m, n, SAW[:7], .8, .02), .07, (j - 1.5) * .3)
    if n == 2:
        put(b + 1, kick(), .5); put(b + 1, snare(), .24)
for i, m in enumerate([72, 76, 79, 81, 79, 83, 86, 83, 88]): put(34 + i / 2, tone(m - (12 if i == 8 else 0), .5 if i < 8 else 3.6, BELL, 3 if i < 8 else 1), .2)
x = np.stack([L, Rt], 1); x = np.tanh(x * 1.15); x[-int(.5 * R):] *= np.linspace(1, 0, int(.5 * R))[:, None] ** 1.5
x *= .8 / np.abs(x).max()
with wave.open(sys.argv[1], "wb") as w: w.setnchannels(2); w.setsampwidth(2); w.setframerate(R); w.writeframes((x * 32767).astype("<i2").tobytes())
