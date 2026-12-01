#!/usr/bin/env python3
"""Render the Orion GB soundtrack to audio. Re-creates the Game Boy sound chip (two pulse channels,
the wave channel and the noise channel) from the same song data the game plays (tools/gen_music.py).
Usage: render_ost.py OUT_DIR   -> writes track WAV files (44.1 kHz, 16-bit stereo)."""
import os, sys, wave
import numpy as np
from scipy import signal
sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
import gen_music as gm

SR = 44100
OS = 4                        # render 4x oversampled, then decimate (keeps square waves from aliasing)
FPS = 59.7275                 # Game Boy frame rate: the game's player ticks once per `speed` frames
DUTY = [0.125, 0.25, 0.5, 0.75]

def pitch_x(n):               # same table the ROM uses: pulse register value for pitch index n (C2 = 1)
    f = 65.406 * 2 ** ((n - 1) / 12.0)
    return int(round(2048 - 131072.0 / f))

def envelope(env, n, sr):
    vol, up, per = env >> 4, (env >> 3) & 1, env & 7
    t = np.arange(n) / sr
    if per == 0: return np.full(n, vol / 15.0)
    step = np.floor(t * 64.0 / per)
    v = np.clip(vol + (step if up else -step), 0, 15)
    return v / 15.0

def pulse(n, x, duty, env, sr):
    f = 131072.0 / (2048 - x)
    ph = (np.arange(n) * f / sr) % 1.0
    w = np.where(ph < duty, 1.0, -1.0) * 0.5
    return w * envelope(env, n, sr)

def wavech(n, x, samples, shift, sr):
    f = 65536.0 / (2048 - x)
    idx = ((np.arange(n) * f / sr * 32) % 32).astype(int)
    s = np.array(samples, float)
    s = (s - s.mean()) / 15.0
    return s[idx] * {0x20: 1.0, 0x40: 0.5, 0x60: 0.25}.get(shift, 1.0)

def noise(n, poly, env, sr):
    r, s, wd = poly & 7, poly >> 4, (poly >> 3) & 1
    f = 524288.0 / (r if r else 0.5) / (2 ** (s + 1))
    nl = int(n * f / sr) + 2
    lf, out, x = 0x7FFF, np.empty(nl), 0x7FFF
    for i in range(nl):
        b = (x ^ (x >> 1)) & 1
        x = (x >> 1) | (b << 14)
        if wd: x = (x & ~(1 << 6)) | (b << 6)
        out[i] = 1.0 if (x & 1) == 0 else -1.0
    idx = (np.arange(n) * f / sr).astype(int)
    return out[idx] * 0.5 * envelope(env, n, sr)

DRUM_ENV = [0x00, 0xA1, 0x92, 0x41, 0x62, 0x73]
DRUM_POLY = [0x00, 0x63, 0x33, 0x10, 0x10, 0x75]

def render_loop(t, sr):
    tick = t['speed'] / FPS
    streams = []
    for ch in range(4):
        ev = [e for bar in t['ch'][ch] for e in bar]
        total = sum(d for _, d in ev)
        streams.append((ev, total))
    ticks = max(tot for _, tot in streams)
    N = int(round(ticks * tick * sr))
    out = np.zeros(N)
    wv = gm.pack_wave(t['wave'])
    wsamp = []
    for b in wv: wsamp += [b >> 4, b & 15]
    gains = [0.9, 0.7, 1.0, 0.8]
    for ch, (ev, _) in enumerate(streams):
        buf = np.zeros(N)
        pos = 0
        for n, d in ev:
            a, b = int(round(pos * tick * sr)), int(round((pos + d) * tick * sr))
            b = min(b, N); m = b - a
            pos += d
            if m <= 0 or n == 0: continue
            if ch == 0: buf[a:b] = pulse(m, pitch_x(n), DUTY[t['duty1']], t['env1'], sr)
            elif ch == 1: buf[a:b] = pulse(m, pitch_x(n), DUTY[t['duty2']], t['env2'], sr)
            elif ch == 2: buf[a:b] = wavech(m, pitch_x(n), wsamp, t['vol3'], sr)
            elif n <= 5: buf[a:b] = noise(m, DRUM_POLY[n], DRUM_ENV[n], sr)
        out += buf * gains[ch]
        streams[ch] = (ev, buf)
    return out, [s[1] for s in streams], gains

def mix_stereo(bufs, gains):
    pan = [0.40, 0.60, 0.50, 0.50]       # a touch of width: lead left of centre, harmony right
    L = sum(b * g * (1 - p) * 2 for b, g, p in zip(bufs, gains, pan))
    R = sum(b * g * p * 2 for b, g, p in zip(bufs, gains, pan))
    return np.stack([L, R], 1)

def render_track(t, min_sec=100, fade=5.0, once=False):
    sr = SR * OS
    _, bufs, gains = render_loop(t, sr)
    loop = mix_stereo(bufs, gains)
    dur = len(loop) / sr
    reps = 1 if once else max(2, int(np.ceil(min_sec / dur)))
    full = np.tile(loop, (reps, 1))
    if once:                                   # jingles: play once, then a short silent tail
        full = np.vstack([full, np.zeros((int(1.5 * sr), 2))])
    # DC blocker (what the console's output stage does), then decimate to 44.1 kHz
    b, a = signal.butter(1, 20.0 / (sr / 2), 'high')
    full = signal.lfilter(b, a, full, axis=0)
    full = signal.decimate(full, OS, ftype='fir', axis=0)
    nf = int(fade * SR)
    full[-nf:] *= np.linspace(1, 0, nf)[:, None]
    peak = np.abs(full).max()
    return (full / peak * 0.89), reps, dur

def write_wav(path, x):
    pcm = (np.clip(x, -1, 1) * 32767).astype('<i2')
    with wave.open(path, 'wb') as w:
        w.setnchannels(2); w.setsampwidth(2); w.setframerate(SR); w.writeframes(pcm.tobytes())

NAMES = ["Orion Overture", "Terran March", "Cogwright Clockwork", "Sskar Creeping Dark", "Ursari Hearth March", "Panthari Prowl", "Corvari Wheeling Flight", "The Council Convenes", "Victory Fanfare", "Elegy for a Fallen Empire"]

if __name__ == '__main__':
    out = sys.argv[1]; os.makedirs(out, exist_ok=True)
    for i, t in enumerate(gm.all_tracks()):
        x, reps, dur = render_track(t, fade=1.0 if i >= 8 else 5.0, once=(i >= 8))
        p = os.path.join(out, "%02d.wav" % (i + 1))
        write_wav(p, x)
        print("%02d %-22s loop %.1fs x%d = %.0fs" % (i + 1, NAMES[i], dur, reps, len(x) / SR))
