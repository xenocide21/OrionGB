#!/usr/bin/env python3
"""Render an ending cinematic's score (tools/gen_ending.py) to a WAV, with the same software model of the
Game Boy sound chip as render_ost.py.  Usage: render_ending.py victory|defeat OUT.wav"""
import os, sys
import numpy as np
from scipy import signal
sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
import gen_intro as gi
import gen_ending as ge
import render_ost as ro

def render(which, fade=1.2, tail=1.5):
    sc = ge.victory() if which == 'victory' else ge.defeat()
    for k in sc: sc[k] = gi.split(sc[k])
    sr = ro.SR * ro.OS
    fps = ro.FPS
    N = int(round(ge.BARS * gi.BAR / fps * sr))
    wave = [min(15, i) if i < 16 else min(15, 31 - i) for i in range(32)]
    bufs = [np.zeros(N) for _ in range(4)]
    for ch, name in enumerate(('lead', 'harm', 'bass', 'noise')):
        pos = 0
        for n, d in sc[name]:
            a, b = int(round(pos / fps * sr)), min(N, int(round((pos + d) / fps * sr)))
            pos += d
            m = b - a
            if m <= 0 or n == 0: continue
            if ch == 0: bufs[0][a:b] = ro.pulse(m, ro.pitch_x(n), ro.DUTY[2], 0xA6, sr)
            elif ch == 1: bufs[1][a:b] = ro.pulse(m, ro.pitch_x(n), ro.DUTY[1], 0x73, sr)
            elif ch == 2: bufs[2][a:b] = ro.wavech(m, ro.pitch_x(n), wave, 0x20, sr)
            else:
                if n == 6:                                   # whoosh: the noise pitch climbs while it fades
                    seg = np.zeros(m)
                    step = int(8 / fps * sr)
                    for k, s0 in enumerate(range(0, m, step)):
                        s = max(0, 7 - (1 + k * 8) // 8)
                        part = ro.noise(min(step, m - s0), (s << 4) | 3, 0xF3, sr)
                        seg[s0:s0 + len(part)] = part
                    env = ro.envelope(0xF3, m, sr)
                    bufs[3][a:b] = seg / np.maximum(1e-6, np.abs(seg).max()) * 0.5 * env
                else:
                    env, poly = {1: (0xA1, 0x63), 2: (0x92, 0x33), 3: (0x41, 0x10), 4: (0x62, 0x10),
                                 5: (0x73, 0x75), 7: (0xF7, 0x75), 8: (0x56, 0x6C)}[n]
                    bufs[3][a:b] = ro.noise(m, poly, env, sr)
    gains = [0.9, 0.7, 1.0, 0.8]
    loop = ro.mix_stereo(bufs, gains)
    full = np.vstack([loop, np.zeros((int(tail * sr), 2))])
    b, a = signal.butter(1, 20.0 / (sr / 2), 'high')
    full = signal.lfilter(b, a, full, axis=0)
    full = signal.decimate(full, ro.OS, ftype='fir', axis=0)
    nf = int(fade * ro.SR)
    full[-nf:] *= np.linspace(1, 0, nf)[:, None]
    return full / np.abs(full).max() * 0.89

if __name__ == '__main__':
    x = render(sys.argv[1])
    ro.write_wav(sys.argv[2], x)
    print("%.1f s" % (len(x) / ro.SR))
