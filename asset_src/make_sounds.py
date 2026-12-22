#!/usr/bin/env python3
"""Synthesizes every sound in the gaem. Usage: make_sounds.py <out_dir>  (needs numpy and ffmpeg)"""
import subprocess, sys, os
import numpy as np
SR = 44100
rng = np.random.default_rng(25)
out = sys.argv[1]

def T(d): return np.arange(int(d * SR)) / SR
def hz(m): return 440 * 2 ** ((m - 69) / 12)
def env(t, a, k): return np.minimum(t / a, 1) * np.exp(-t * k)
def lowpass(x, fc):
    f = np.fft.rfft(x); fr = np.fft.rfftfreq(len(x), 1 / SR)
    return np.fft.irfft(f / (1 + (fr / fc) ** 4), len(x))
def highpass(x, fc):
    f = np.fft.rfft(x); fr = np.fft.rfftfreq(len(x), 1 / SR)
    return np.fft.irfft(f * (fr / fc) ** 4 / (1 + (fr / fc) ** 4), len(x))
def noise(d): return rng.uniform(-1, 1, int(d * SR))
def sweep(f): return 2 * np.pi * np.cumsum(f) / SR
def save(name, x, peak=0.8):
    x = x / np.max(np.abs(x)) * peak
    pcm = (x * 32767).astype("<i2").tobytes()
    subprocess.run(["ffmpeg", "-loglevel", "error", "-y", "-f", "s16le", "-ar", str(SR), "-ac", "1", "-i", "-",
                    "-c:a", "libvorbis", "-q:a", "4", os.path.join(out, name + ".ogg")], input=pcm, check=True)
def mix(buf, x, at, g=1.0, wrap=False):
    i = int(round(at * SR))
    idx = np.arange(i, i + len(x))
    if wrap: np.add.at(buf, idx % len(buf), x * g)
    else:
        n = max(0, min(len(x), len(buf) - i)); buf[i:i + n] += x[:n] * g

def flute(m, d):
    t = T(d + 0.08); f = hz(m)
    vib = 1 + 0.006 * np.sin(2 * np.pi * 5.5 * t) * np.minimum(t * 4, 1)
    ph = sweep(f * vib)
    x = np.sin(ph) + 0.35 * np.sin(2 * ph) + 0.18 * np.sin(3 * ph) + 0.03 * noise(d + 0.08)[:len(t)]
    return x * np.minimum(t / 0.015, 1) * np.clip((d + 0.06 - t) / 0.07, 0, 1) * (0.7 + 0.3 * np.exp(-t * 6))
def pluck(m, d, k=5):
    t = T(d); f = hz(m)
    return sum(np.sin(2 * np.pi * f * n * t) * np.exp(-t * k * n) / n for n in range(1, 7)) * np.minimum(t / 0.003, 1)
def bell(m, d, k=4):
    t = T(d); f = hz(m)
    return sum(a * np.sin(2 * np.pi * f * r * t) * np.exp(-t * k * r ** .5) for r, a in ((1, 1), (2.76, .5), (5.4, .25), (8.93, .12)))
def drum():
    t = T(0.25); return np.sin(sweep(55 + 110 * np.exp(-t * 35))) * np.exp(-t * 14)
def shaker(): 
    t = T(0.07); return highpass(noise(0.07), 5000)[:len(t)] * np.exp(-t * 60)

# Original tune, one line of the lyrics per 4 beats
TUNE = [
 [(0,.5,67),(.5,.5,67),(1,1,69),(2,1.5,67)],
 [(0,.5,64),(.5,.5,67),(1,.5,72),(1.5,.5,71),(2,.5,69),(2.5,1,67)],
 [(0,.5,65),(.5,.5,65),(1,.5,69),(1.5,.5,69),(2,.5,67),(2.5,.5,64),(3,.8,67)],
 [(0,.5,62),(.5,.5,62),(1,.5,65),(1.5,.5,65),(2,.5,64),(2.5,.5,62),(3,.8,60)],
 [(0,.5,67),(.5,.5,67),(1,1,72),(2,1.5,76)],
 [(0,.5,74),(.5,.5,74),(1,1,71),(2,1.5,72)]]
CHORDS = [(48,(64,67,72)),(48,(64,67,72)),(53,(65,69,72)),(43,(62,65,71)),(48,(64,67,72)),(43,(62,67,71))]
def song(bpm):
    b = 60 / bpm; buf = np.zeros(int(round(24 * b * SR)))
    for l, line in enumerate(TUNE):
        root, ch = CHORDS[l]
        for (at, d, m) in line:
            mix(buf, flute(m + 12, d * b * .92), (l * 4 + at) * b, .30, True)
        for q in range(4):
            r, c = (root, ch)
            if l == 5 and q >= 2: r, c = 48, (64, 67, 72)
            mix(buf, pluck(r if q % 2 == 0 else r + 7 - (12 if r > 50 else 0), b * 1.2, 4), (l * 4 + q) * b, .42, True)
            for n in c: mix(buf, pluck(n, b * .6, 9), (l * 4 + q + .5) * b, .10, True)
            mix(buf, drum(), (l * 4 + q) * b, .55 if q % 2 == 0 else .3, True)
            for e in (0, .5): mix(buf, shaker(), (l * 4 + q + e) * b, .10 if e else .18, True)
        mix(buf, bell(ch[0] + 24, 1.0, 5), l * 4 * b, .06, True)
    return buf
for i, bpm in enumerate((104, 116, 126)): save(f"song{i}", song(bpm), .62)

for i, f in enumerate((210, 235, 190)):   # stick on a log with a blanket
    t = T(.22)
    x = np.sin(sweep(f * (1 + .5 * np.exp(-t * 70)))) * np.exp(-t * 26) + .5 * np.sin(2 * np.pi * f * 2.7 * t) * np.exp(-t * 45)
    save(f"whack{i}", x + .5 * lowpass(noise(.22), 1800) * np.exp(-t * 60), .85)
t = T(.12); save("tick", np.sin(2 * np.pi * 1200 * t) * np.exp(-t * 60), .5)
t = T(.5); save("perfect", bell(91, .5, 9), .22)

for i, (d, f0) in enumerate(((.75, 95), (.95, 120), (1.15, 80))):   # the important ones
    t = T(d); wob = lowpass(noise(d), 14); wob /= np.max(np.abs(wob))
    f = f0 * (1 + .35 * wob + .25 * np.sin(t / d * np.pi) + .2 * (t / d) ** 3)
    ph = sweep(f); x = np.tanh(4 * np.sin(ph) + 2.5 * np.sin(2 * ph + 1)) * (.65 + .35 * np.sign(np.sin(ph * .25 + 6 * wob)))
    x = lowpass(x + .25 * noise(d), 900)
    save(f"fart{i}", x * np.minimum(t / .02, 1) * np.clip((d - t) / .12, 0, 1), .85)
d = 1.5; t = T(d); roll = np.zeros(len(t)); k = 0
while k < d - .1: mix(roll, lowpass(noise(.09), 2500) * np.exp(-T(.09) * 40), k, .3 + .7 * k / d); k += .055
save("strain", roll + .35 * np.sin(sweep(110 + 90 * (t / d) ** 2)) * (t / d) * (.6 + .4 * np.sin(2 * np.pi * 17 * t)), .6)
t = T(.18); save("pop", np.sin(sweep(300 + 900 * t / .18)) * np.exp(-t * 14), .6)
t = T(.3); save("rip", highpass(noise(.3), 1500) * (np.abs(lowpass(noise(.3), 60)) ** .5) * np.exp(-t * 5), .5)
buf = np.zeros(int(1.7 * SR))
for at, m, g in ((0, 72, .6), (.11, 76, .6), (.22, 79, .6), (.36, 84, 1), (.36, 79, .5), (.36, 76, .5)): mix(buf, flute(m, .13 if at < .3 else .6), at, g); mix(buf, bell(m + 12, 1.2), at, g * .4)
save("tada", buf, .6)
save("ding", bell(96, 2.2, 1.8) + .3 * bell(96.12, 2.2, 1.8), .5)
buf = np.zeros(int(.35 * SR)); mix(buf, pluck(84, .2, 14), 0); mix(buf, pluck(91, .25, 12), .06); save("plus", buf, .5)
t = T(.9); save("air", lowpass(noise(.9), 700) * np.sin(np.pi * t / .9) ** 1.2, .5)
buf = np.zeros(int(.9 * SR)); mix(buf, bell(84, .5, 7), 0); mix(buf, bell(88, .5, 7), .1); mix(buf, bell(91, .6, 6), .2); save("ping", buf, .5)
t = T(1.0); cr = highpass(noise(1.0), 1800) * (rng.random(len(t)) > .985).astype(float); save("sparks", lowpass(cr, 9000) * np.exp(-t * 3) + .12 * highpass(noise(1.0), 2500) * np.exp(-t * 5), .6)
t = T(.6); f = 900 + 500 * np.sin(t * 38) * np.exp(-t * 2) + 300 * np.sin(np.pi * t / .6)
save("squawk", np.tanh(2 * np.sin(sweep(f))) * (np.sin(2 * np.pi * 5 * t) > -.3) * np.clip((.6 - t) / .1, 0, 1), .4)
