#!/usr/bin/env python3
"""Orion GB music composer. Writes music_data.h (used by music.c).

Tracks: 0 overworld, 1 Terran, 2 Cogwright, 3 Sskar, 4 Ursari, 5 Panthari, 6 Corvari, 7 council, 8 fanfare, 9 dirge.
A song is 4 channel streams of bars; a bar is a list of (note, ticks). Identical bars are
stored once (phrase table) and played through an order list, so repetition costs ~1 byte.
Pitch index: C2 = 1 ... B7 = 72, 0 = rest.  Bass (wave channel) notes are stored an octave up,
because the wave channel sounds an octave below a pulse channel at the same register value.
Noise channel notes are drum ids: 1 kick, 2 snare, 3 closed hat, 4 open hat, 5 low rumble."""
import os, re
HERE = os.path.dirname(os.path.abspath(__file__))
SEMI = {'C': 0, 'D': 2, 'E': 4, 'F': 5, 'G': 7, 'A': 9, 'B': 11}

def raw(name):
    m = re.match(r'^([A-G])([#b]?)(\d)$', name)
    s = SEMI[m.group(1)] + (1 if m.group(2) == '#' else -1 if m.group(2) == 'b' else 0)
    return (int(m.group(3)) - 2) * 12 + s + 1

def N(name):
    v = raw(name)
    assert 1 <= v <= 72, name
    return v

def mel(*pairs, bar=16):
    out = [(0 if (n == '-' or n == 0) else N(n), d) for n, d in pairs]
    assert sum(d for _, d in out) == bar, (pairs, sum(d for _, d in out))
    return out

def bassnote(name):            # wave channel: one octave up in the table
    v = raw(name) + 12
    assert 1 <= v <= 72, name
    return v

def seq(items, bar=16):
    assert sum(d for _, d in items) == bar, (items, sum(d for _, d in items))
    return items

# ---------------------------------------------------------------- shared builders
def arp8(chord, order=(0, 2, 3, 2, 1, 2, 3, 2), step=2, gate=0, bar=16):
    """8th-note arpeggio over chord tones [low..high]; optional 1-tick gate rest."""
    items = []
    for i in order:
        if gate:
            items += [(N(chord[i]), step - gate), (0, gate)]
        else:
            items.append((N(chord[i]), step))
    return seq(items, bar)

def drums(pattern, bar=16):
    """pattern: dict tick -> drum id; gaps become rests."""
    items = []
    ticks = sorted(pattern)
    pos = 0
    for t in ticks:
        if t > pos: items.append((0, t - pos)); pos = t
        nxt = next((u for u in ticks if u > t), bar)
        items.append((pattern[t], nxt - t)); pos = nxt
    if pos < bar: items.append((0, bar - pos))
    if ticks and ticks[0] > 0 and items[0][0] != 0: pass
    return seq(items, bar)

# ---------------------------------------------------------------- 0: OVERWORLD (D minor, dreamy)
def overworld():
    chords = {'Dm': ['D3', 'F3', 'A3', 'D4'], 'Bb': ['Bb2', 'D3', 'F3', 'Bb3'], 'F': ['F3', 'A3', 'C4', 'F4'],
              'C': ['C3', 'E3', 'G3', 'C4'], 'Gm': ['G2', 'Bb2', 'D3', 'G3'], 'A': ['A2', 'C#3', 'E3', 'A3']}
    roots = {'Dm': 'D2', 'Bb': 'Bb1', 'F': 'F2', 'C': 'C2', 'Gm': 'G1', 'A': 'A1'}
    fifths = {'Dm': 'A2', 'Bb': 'F2', 'F': 'C3', 'C': 'G2', 'Gm': 'D2', 'A': 'E2'}
    prog = ['Dm', 'Bb', 'F', 'C', 'Dm', 'Gm', 'Bb', 'A', 'Dm', 'Bb', 'F', 'C', 'Dm', 'Gm', 'A', 'Dm']
    lead = [
        mel(('A4', 6), ('D5', 2), ('C5', 4), ('A4', 4)), mel(('D5', 6), ('C5', 2), ('Bb4', 4), ('F4', 4)),
        mel(('A4', 4), ('C5', 4), ('F5', 8)), mel(('E5', 6), ('D5', 2), ('C5', 8)),
        mel(('D5', 4), ('F5', 4), ('E5', 4), ('D5', 4)), mel(('G4', 8), ('Bb4', 4), ('D5', 4)),
        mel(('D5', 8), ('C5', 4), ('Bb4', 4)), mel(('C#5', 6), ('E5', 2), ('A4', 8)),
        mel(('F5', 8), ('E5', 4), ('D5', 4)), mel(('D5', 4), ('F5', 4), ('E5', 4), ('D5', 4)),
        mel(('C5', 8), ('A4', 8)), mel(('G4', 4), ('C5', 4), ('E5', 8)),
        mel(('D5', 6), ('E5', 2), ('F5', 4), ('A5', 4)), mel(('G5', 8), ('F5', 4), ('D5', 4)),
        mel(('E5', 8), ('C#5', 4), ('E5', 4)), mel(('D5', 16)),
    ]
    ch1 = lead
    ch2 = [arp8(chords[c], gate=0) for c in prog]
    ch3 = [seq([(bassnote(roots[c]), 10), (0, 2), (bassnote(fifths[c]), 4)]) for c in prog]
    d = [drums({0: 1, 4: 3, 8: 1, 12: 3}) for _ in prog]
    return dict(speed=10, ch=[ch1, ch2, ch3, d], duty1=2, env1=0x97, duty2=0, env2=0x53, wave='sine', vol3=0x20, bar=16)

# ---------------------------------------------------------------- 1: TERRAN (C major, heroic march)
def terran():
    chords = {'C': ['C3', 'E3', 'G3', 'C4'], 'G': ['G2', 'B2', 'D3', 'G3'], 'Am': ['A2', 'C3', 'E3', 'A3'],
              'F': ['F2', 'A2', 'C3', 'F3']}
    roots = {'C': 'C2', 'G': 'G1', 'Am': 'A1', 'F': 'F1'}
    fifths = {'C': 'G2', 'G': 'D2', 'Am': 'E2', 'F': 'C2'}
    prog = ['C', 'G', 'Am', 'F', 'C', 'G', 'F', 'G', 'Am', 'F', 'C', 'G', 'Am', 'F', 'G', 'C']
    lead = [
        mel(('G4', 4), ('C5', 4), ('E5', 4), ('G5', 4)), mel(('B4', 4), ('D5', 4), ('G5', 8)),
        mel(('E5', 6), ('D5', 2), ('C5', 4), ('A4', 4)), mel(('A4', 4), ('C5', 4), ('F5', 8)),
        mel(('E5', 4), ('G5', 4), ('C6', 8)), mel(('B5', 4), ('A5', 4), ('G5', 8)),
        mel(('A5', 4), ('G5', 4), ('F5', 4), ('E5', 4)), mel(('D5', 12), ('B4', 4)),
        mel(('A4', 4), ('C5', 4), ('E5', 4), ('A5', 4)), mel(('C6', 4), ('A5', 4), ('F5', 8)),
        mel(('G5', 4), ('E5', 4), ('C5', 4), ('E5', 4)), mel(('D5', 4), ('G5', 4), ('B5', 8)),
        mel(('C6', 8), ('B5', 4), ('A5', 4)), mel(('A5', 4), ('G5', 4), ('F5', 8)),
        mel(('G5', 4), ('F5', 4), ('D5', 4), ('B4', 4)), mel(('C5', 12), (0, 4)),
    ]
    ch2 = [arp8(chords[c], order=(0, 2, 3, 2, 0, 2, 3, 2), gate=1) for c in prog]
    ch3 = [seq([(bassnote(roots[c]), 4), (bassnote(fifths[c]), 4), (bassnote(roots[c]), 4), (bassnote(fifths[c]), 4)]) for c in prog]
    d = [drums({0: 1, 2: 3, 4: 2, 6: 3, 8: 1, 10: 3, 12: 2, 14: 3}) for _ in prog]
    return dict(speed=7, ch=[lead, ch2, ch3, d], duty1=2, env1=0xA5, duty2=1, env2=0x62, wave='tri', vol3=0x20, bar=16)

# ---------------------------------------------------------------- 2: COGWRIGHT (A minor, machine ostinato)
def cogwright():
    chords = {'Am': ['A3', 'E4', 'A4', 'C4'], 'F': ['F3', 'C4', 'F4', 'A3'], 'G': ['G3', 'D4', 'G4', 'B3'],
              'Dm': ['D3', 'A3', 'D4', 'F3'], 'E': ['E3', 'B3', 'E4', 'G#3']}
    roots = {'Am': 'A1', 'F': 'F1', 'G': 'G1', 'Dm': 'D2', 'E': 'E2'}
    fifths = {'Am': 'E2', 'F': 'C2', 'G': 'D2', 'Dm': 'A2', 'E': 'B2'}
    prog = ['Am', 'Am', 'F', 'G', 'Am', 'Am', 'Dm', 'E'] * 2
    # chord tones list: [root, fifth, octave, third] -> ostinato uses index pattern
    def ost(c):
        ch = chords[c]
        o = (0, 0, 1, 0, 2, 0, 1, 3)
        items = []
        for i in o: items += [(N(ch[i]), 1), (0, 1)]
        return seq(items)
    lead_pat = [
        mel(('A5', 2), (0, 1), ('C6', 2), (0, 1), ('E6', 2), (0, 1), ('A5', 2), (0, 1), ('G5', 2), (0, 1), ('E5', 2), (0, 1)) if False else
        mel(('A5', 2), (0, 1), ('C6', 2), (0, 1), ('E6', 2), (0, 2), ('C6', 2), (0, 1), ('A5', 2), (0, 1)),
    ]
    A = mel(('A5', 2), (0, 1), ('C6', 2), (0, 1), ('E6', 2), (0, 2), ('C6', 2), (0, 1), ('A5', 2), (0, 1))
    B = mel(('F5', 2), (0, 1), ('A5', 2), (0, 1), ('C6', 2), (0, 2), ('A5', 2), (0, 1), ('F5', 2), (0, 1))
    C = mel(('G5', 2), (0, 1), ('B5', 2), (0, 1), ('D6', 2), (0, 2), ('B5', 2), (0, 1), ('G5', 2), (0, 1))
    D = mel(('D5', 2), (0, 1), ('F5', 2), (0, 1), ('A5', 2), (0, 2), ('F5', 2), (0, 1), ('D5', 2), (0, 1))
    E = mel(('E5', 2), (0, 1), ('G#5', 2), (0, 1), ('B5', 2), (0, 2), ('G#5', 2), (0, 1), ('E5', 2), (0, 1))
    hold = mel(('E6', 8), ('D6', 4), ('C6', 4))
    lead_for = {'Am': A, 'F': B, 'G': C, 'Dm': D, 'E': E}
    lead = []
    for i, c in enumerate(prog):
        lead.append(hold if i in (3, 11) else (lead_for[c] if i % 2 == 0 or i > 7 else [(0, 16)]))
    ch2 = [ost(c) for c in prog]
    ch3 = [seq([(bassnote(roots[c]), 3), (bassnote(roots[c]), 3), (bassnote(fifths[c]), 2), (bassnote(roots[c]), 3), (bassnote(roots[c]), 3), (bassnote(fifths[c]), 2)]) for c in prog]
    d = [drums({0: 1, 2: 3, 4: 2, 6: 3, 8: 1, 10: 1, 12: 2, 14: 3}) for _ in prog]
    return dict(speed=8, ch=[lead, ch2, ch3, d], duty1=0, env1=0xA2, duty2=2, env2=0x71, wave='saw', vol3=0x20, bar=16)

# ---------------------------------------------------------------- 3: SSKAR (E phrygian dominant, creeping)
def sskar():
    chords = {'E': ['E3', 'G#3', 'B3', 'E4'], 'F': ['F3', 'A3', 'C4', 'F4'], 'Dm': ['D3', 'F3', 'A3', 'D4']}
    roots = {'E': 'E1', 'F': 'F1', 'Dm': 'D1'}
    fifths = {'E': 'B1', 'F': 'C2', 'Dm': 'A1'}
    prog = ['E', 'E', 'F', 'E', 'E', 'F', 'Dm', 'E'] * 2
    lead = [
        mel(('E5', 6), ('F5', 2), ('E5', 4), ('B4', 4)), mel(('A5', 4), ('G#5', 4), ('F5', 4), ('E5', 4)),
        mel(('F5', 8), ('E5', 4), ('C5', 4)), mel(('D5', 4), ('E5', 12)),
        mel(('B4', 4), ('E5', 4), ('F5', 4), ('G#5', 4)), mel(('A5', 6), ('G#5', 2), ('E5', 8)),
        mel(('D5', 8), ('F5', 4), ('A5', 4)), mel(('G#5', 4), ('F5', 4), ('E5', 8)),
        mel(('E5', 2), ('F5', 2), ('E5', 4), ('B4', 8)), mel(('C6', 4), ('B5', 4), ('A5', 4), ('G#5', 4)),
        mel(('A5', 8), ('F5', 8)), mel(('E5', 12), ('F5', 4)),
        mel(('G#5', 6), ('B5', 2), ('A5', 4), ('F5', 4)), mel(('E5', 4), ('F5', 4), ('E5', 8)),
        mel(('D5', 6), ('F5', 2), ('A5', 8)), mel(('G#5', 4), ('E5', 12)),
    ]
    def trem(c):
        t = chords[c]
        items = []
        for k in range(8): items += [(N(t[0 if k % 4 else 1]), 1), (0, 1)]
        return seq(items)
    ch2 = [trem(c) for c in prog]
    ch3 = [seq([(bassnote(roots[c]), 12), (bassnote(fifths[c]), 2), (bassnote('F1' if c == 'E' else roots[c]), 2)]) for c in prog]
    d = [drums({0: 5, 4: 4, 6: 4, 8: 1, 10: 4, 12: 4, 14: 4}) for _ in prog]
    return dict(speed=10, ch=[lead, ch2, ch3, d], duty1=0, env1=0x95, duty2=0, env2=0x42, wave='saw', vol3=0x40, bar=16)

# ---------------------------------------------------------------- 4: URSARI (A dorian, 3/4 folk march)
def ursari():
    B = 12
    chords = {'Am': ['A2', 'C3', 'E3', 'A3'], 'G': ['G2', 'B2', 'D3', 'G3'], 'F': ['F2', 'A2', 'C3', 'F3'],
              'E': ['E2', 'G#2', 'B2', 'E3'], 'Dm': ['D3', 'F3', 'A3', 'D4']}
    roots = {'Am': 'A1', 'G': 'G1', 'F': 'F1', 'E': 'E2', 'Dm': 'D2'}
    fifths = {'Am': 'E2', 'G': 'D2', 'F': 'C2', 'E': 'B2', 'Dm': 'A2'}
    prog = ['Am', 'Am', 'G', 'Am', 'F', 'G', 'Am', 'E', 'Am', 'Dm', 'G', 'Am', 'F', 'G', 'E', 'Am']
    lead = [
        mel(('A4', 4), ('C5', 4), ('E5', 4), bar=B), mel(('E5', 8), ('D5', 4), bar=B),
        mel(('D5', 4), ('B4', 4), ('G4', 4), bar=B), mel(('A4', 8), ('C5', 4), bar=B),
        mel(('C5', 4), ('F5', 4), ('E5', 4), bar=B), mel(('D5', 4), ('B4', 4), ('D5', 4), bar=B),
        mel(('C5', 4), ('E5', 4), ('A5', 4), bar=B), mel(('G#5', 8), ('E5', 4), bar=B),
        mel(('A5', 4), ('E5', 4), ('C5', 4), bar=B), mel(('D5', 4), ('F5', 4), ('A5', 4), bar=B),
        mel(('G5', 4), ('D5', 4), ('B4', 4), bar=B), mel(('C5', 4), ('E5', 8), bar=B),
        mel(('F5', 4), ('A5', 4), ('C6', 4), bar=B), mel(('B5', 4), ('G5', 4), ('D5', 4), bar=B),
        mel(('E5', 4), ('G#5', 4), ('B5', 4), bar=B), mel(('A5', 12), bar=B),
    ]
    ch2 = [seq([(0, 4), (N(chords[c][1]), 2), (0, 2), (N(chords[c][2]), 2), (0, 2)], B) for c in prog]
    ch3 = [seq([(bassnote(roots[c]), 4), (bassnote(fifths[c]), 4), (bassnote(fifths[c]), 4)], B) for c in prog]
    d = [drums({0: 1, 4: 3, 8: 3}, B) for _ in prog]
    return dict(speed=8, ch=[lead, ch2, ch3, d], duty1=2, env1=0x95, duty2=1, env2=0x52, wave='tri', vol3=0x20, bar=B)


# ---------------------------------------------------------------- Panthari (prowling D minor, syncopated)
def panthari():
    B = 16
    ch = {'Dm': ['D3', 'F3', 'A3', 'D4'], 'Bb': ['Bb2', 'D3', 'F3', 'Bb3'], 'C': ['C3', 'E3', 'G3', 'C4'],
          'A': ['A2', 'C#3', 'E3', 'A3'], 'Gm': ['G2', 'Bb2', 'D3', 'G3']}
    roots = {'Dm': 'D2', 'Bb': 'Bb1', 'C': 'C2', 'A': 'A1', 'Gm': 'G1'}
    fifths = {'Dm': 'A2', 'Bb': 'F2', 'C': 'G2', 'A': 'E2', 'Gm': 'D2'}
    prog = ['Dm', 'Dm', 'Bb', 'C', 'Dm', 'Gm', 'A', 'Dm']
    lead = [
        mel(('D5', 3), (0, 1), ('F5', 3), (0, 1), ('A5', 4), ('G5', 2), ('F5', 2), bar=B),
        mel(('E5', 3), (0, 1), ('D5', 3), (0, 1), ('A4', 4), ('D5', 4), bar=B),
        mel(('D5', 3), (0, 1), ('F5', 3), (0, 1), ('Bb5', 4), ('A5', 2), ('F5', 2), bar=B),
        mel(('E5', 3), (0, 1), ('G5', 3), (0, 1), ('C6', 4), ('B5', 2), ('G5', 2), bar=B),
        mel(('A5', 3), (0, 1), ('F5', 3), (0, 1), ('D5', 4), ('F5', 2), ('A5', 2), bar=B),
        mel(('G5', 3), (0, 1), ('Bb5', 3), (0, 1), ('D6', 4), ('C6', 2), ('Bb5', 2), bar=B),
        mel(('E5', 3), (0, 1), ('A5', 3), (0, 1), ('C#6', 4), ('B5', 2), ('A5', 2), bar=B),
        mel(('D6', 8), ('A5', 4), ('F5', 2), ('D5', 2), bar=B),
    ]
    ch2 = [seq([(0, 4), (N(ch[c][1]), 2), (0, 2), (N(ch[c][2]), 2), (0, 2), (N(ch[c][1]), 2), (0, 2)], B) for c in prog]
    ch3 = [seq([(bassnote(roots[c]), 3), (0, 1), (bassnote(roots[c]), 2), (0, 2), (bassnote(fifths[c]), 3), (0, 1), (bassnote(roots[c]), 4)], B) for c in prog]
    d = [drums({0: 1, 6: 3, 8: 2, 12: 3, 14: 1}, B) for _ in prog]
    return dict(speed=7, ch=[lead, ch2, ch3, d], duty1=1, env1=0x93, duty2=2, env2=0x42, wave='tri', vol3=0x20, bar=B)

# ---------------------------------------------------------------- Corvari (wheeling E major arpeggios, airy)
def corvari():
    B = 16
    hi = {'E': ['E4', 'G#4', 'B4', 'E5'], 'A': ['A4', 'C#5', 'E5', 'A5'], 'B': ['B4', 'D#5', 'F#5', 'B5'],
          'C#m': ['C#5', 'E5', 'G#5', 'C#6']}
    lo = {'E': ['E3', 'G#3', 'B3'], 'A': ['A2', 'C#3', 'E3'], 'B': ['B2', 'D#3', 'F#3'], 'C#m': ['C#3', 'E3', 'G#3']}
    roots = {'E': 'E2', 'A': 'A1', 'B': 'B1', 'C#m': 'C#2'}
    fifths = {'E': 'B2', 'A': 'E2', 'B': 'F#2', 'C#m': 'G#2'}
    prog = ['E', 'A', 'E', 'B', 'C#m', 'A', 'B', 'E']
    up, down = (0, 1, 2, 3, 2, 1, 2, 3), (3, 2, 1, 0, 1, 2, 3, 2)
    lead = [arp8(hi[c], up if i % 2 == 0 else down) for i, c in enumerate(prog)]
    ch2 = [seq([(N(lo[c][1]), 4), (N(lo[c][2]), 4), (N(lo[c][1]), 4), (N(lo[c][2]), 4)], B) for c in prog]
    ch3 = [seq([(bassnote(roots[c]), 6), (0, 2), (bassnote(fifths[c]), 6), (0, 2)], B) for c in prog]
    d = [drums({0: 1, 4: 3, 8: 2, 12: 3, 14: 3}, B) for _ in prog]
    return dict(speed=5, ch=[lead, ch2, ch3, d], duty1=2, env1=0x83, duty2=1, env2=0x32, wave='tri', vol3=0x20, bar=B)

# ---------------------------------------------------------------- 7: COUNCIL (suspense: heartbeat, tritone creep)
def council():
    A = lambda *p: mel(*p)
    lead = [
        A((0, 8), ('G4', 2), ('Ab4', 2), ('G4', 4)), A((0, 8), ('G4', 2), ('Ab4', 2), ('G4', 4)),
        A((0, 8), ('Ab4', 2), ('A4', 2), ('Ab4', 4)), A((0, 8), ('Ab4', 2), ('A4', 2), ('Ab4', 4)),
        A(('C5', 2), (0, 2), ('C5', 2), (0, 2), ('Db5', 2), (0, 2), ('Db5', 2), (0, 2)),
        A(('D5', 2), (0, 2), ('D5', 2), (0, 2), ('Eb5', 2), (0, 2), ('Eb5', 2), (0, 2)),
        A(('F#5', 2), ('G5', 2), ('F#5', 2), ('G5', 2), ('F#5', 2), ('G5', 2), ('F#5', 2), ('G5', 2)),
        A(('G5', 12), (0, 4)),
    ]
    def tr(a, b):
        return seq([(N(a), 1), (0, 1), (N(b), 1), (0, 1)] * 4)
    ch2 = [tr('C4', 'F#4')] * 4 + [tr('C4', 'F#4'), tr('D4', 'Ab4'), tr('D4', 'G#4'), tr('G4', 'G4')]
    def beat(r):
        return seq([(bassnote(r), 3), (0, 1), (bassnote(r), 2), (0, 10)])
    ch3 = [beat('C2')] * 4 + [beat('Ab1'), beat('Ab1'), beat('G1'), beat('G1')]
    hb = drums({0: 1, 3: 1})
    roll = drums({0: 1, 2: 3, 3: 1, 4: 3, 6: 3, 8: 3, 10: 3, 12: 3, 13: 3, 14: 3, 15: 3})
    fin = drums({0: 5, 8: 1, 10: 1, 12: 2, 14: 2})
    d = [hb] * 6 + [roll, fin]
    return dict(speed=9, ch=[lead, ch2, ch3, d], duty1=1, env1=0x84, duty2=0, env2=0x42, wave='sine', vol3=0x20, bar=16)

# ---------------------------------------------------------------- 6: FANFARE (victory, plays once)
def fanfare():
    A = lambda *p: mel(*p)
    lead = [
        A(('G4', 2), ('G4', 2), ('G4', 2), ('C5', 10)),
        A(('E5', 4), ('D5', 4), ('C5', 4), ('D5', 4)),
        A(('E5', 2), ('E5', 2), ('E5', 2), ('G5', 10)),
        A(('F5', 4), ('E5', 4), ('D5', 4), ('E5', 4)),
        A(('G5', 2), ('G5', 2), ('G5', 2), ('C6', 10)),
        A(('A5', 4), ('G5', 4), ('F5', 4), ('E5', 4)),
        A(('F5', 4), ('E5', 4), ('D5', 4), ('G5', 4)),
        A(('C6', 16)),
    ]
    ch2 = [
        A(('E4', 2), ('E4', 2), ('E4', 2), ('E4', 10)),
        A(('C5', 4), ('B4', 4), ('G4', 4), ('B4', 4)),
        A(('C5', 2), ('C5', 2), ('C5', 2), ('E5', 10)),
        A(('D5', 4), ('C5', 4), ('B4', 4), ('C5', 4)),
        A(('E5', 2), ('E5', 2), ('E5', 2), ('G5', 10)),
        A(('F5', 4), ('E5', 4), ('D5', 4), ('C5', 4)),
        A(('B4', 4), ('C5', 4), ('D5', 4), ('B4', 4)),
        A(('G5', 16)),
    ]
    def pump(r):
        return seq([(bassnote(r), 6), (0, 2), (bassnote(r), 6), (0, 2)])
    ch3 = [pump('C2'), pump('C2'), pump('C2'), pump('F2'), pump('C2'), pump('F2'), pump('G2'), seq([(bassnote('C2'), 16)])]
    march = drums({0: 1, 4: 2, 8: 1, 10: 1, 12: 2, 14: 2})
    fin = drums({0: 1, 2: 4})
    d = [march] * 7 + [fin]
    return dict(speed=6, ch=[lead, ch2, ch3, d], duty1=1, env1=0xA3, duty2=2, env2=0x83, wave='tri', vol3=0x20, bar=16)

# ---------------------------------------------------------------- 7: DIRGE (defeat, plays once)
def dirge():
    A = lambda *p: mel(*p)
    lead = [
        A(('E5', 8), ('D5', 4), ('C5', 4)),
        A(('B4', 12), ('A4', 4)),
        A(('C5', 6), ('B4', 2), ('A4', 4), ('G#4', 4)),
        A(('A4', 16)),
    ]
    ch2 = [
        A(('C5', 8), ('B4', 4), ('A4', 4)),
        A(('G4', 12), ('E4', 4)),
        A(('A4', 6), ('G4', 2), ('F4', 4), ('E4', 4)),
        A(('E4', 16)),
    ]
    ch3 = [seq([(bassnote('A1'), 14), (0, 2)]), seq([(bassnote('E1'), 14), (0, 2)]),
           seq([(bassnote('F1'), 14), (0, 2)]), seq([(bassnote('A1'), 16)])]
    toll = drums({0: 5, 8: 1})
    d = [toll, toll, toll, drums({0: 5})]
    return dict(speed=11, ch=[lead, ch2, ch3, d], duty1=2, env1=0x73, duty2=0, env2=0x53, wave='sine', vol3=0x20, bar=16)

WAVES = {  # 32 4-bit samples
    'sine': [8 + round(7 * __import__('math').sin(2 * __import__('math').pi * i / 32)) for i in range(32)],
    'tri':  [min(15, i // 1) if i < 16 else min(15, 31 - i) for i in range(32)],
    'saw':  [i // 2 for i in range(32)],
}

def pack_wave(name):
    w = WAVES[name]
    return [(w[i] << 4) | w[i + 1] for i in range(0, 32, 2)]

def emit(tracks):
    out = ["/* GENERATED by tools/gen_music.py - edit the script, not this file. */",
           "#ifndef MUSIC_DATA_H", "#define MUSIC_DATA_H", "#include <stdint.h>", ""]
    total = 0
    names = []
    for ti, t in enumerate(tracks):
        for ci, bars in enumerate(t['ch']):
            uniq, order = [], []
            for b in bars:
                key = tuple(b)
                if key not in uniq: uniq.append(key)
                order.append(uniq.index(key))
            for pi, ph in enumerate(uniq):
                data = []
                for n, d in ph:
                    assert 0 <= n < 255 and 1 <= d < 255
                    data += [n, d]
                data.append(0xFF)
                total += len(data)
                out.append("static const uint8_t t%dc%dp%d[] = { %s };" % (ti, ci, pi, ", ".join(str(x) for x in data)))
            out.append("static const uint8_t *const t%dc%d_phr[] = { %s };" % (ti, ci, ", ".join("t%dc%dp%d" % (ti, ci, p) for p in range(len(uniq)))))
            od = order + [0xFF]
            total += len(od)
            out.append("static const uint8_t t%dc%d_ord[] = { %s };" % (ti, ci, ", ".join(str(x) for x in od)))
        wv = pack_wave(t['wave'])
        out.append("static const uint8_t t%d_wave[16] = { %s };" % (ti, ", ".join("0x%02X" % x for x in wv)))
        out.append("")
    out.append("typedef struct { uint8_t speed, duty1, env1, duty2, env2, vol3; const uint8_t *wave;")
    out.append("    const uint8_t *const *phr[4]; const uint8_t *ord[4]; } Song;")
    out.append("static const Song songs[%d] = {" % len(tracks))
    for ti, t in enumerate(tracks):
        out.append("    { %d, %d, 0x%02X, %d, 0x%02X, 0x%02X, t%d_wave, { %s }, { %s } }," % (
            t['speed'], t['duty1'], t['env1'], t['duty2'], t['env2'], t['vol3'], ti,
            ", ".join("t%dc%d_phr" % (ti, c) for c in range(4)), ", ".join("t%dc%d_ord" % (ti, c) for c in range(4))))
    out.append("};")
    # pitch table: GB frequency register value for C2..B7 (pulse): x = 2048 - 131072/f
    f = [65.406 * 2 ** (i / 12.0) for i in range(72)]
    xs = [int(round(2048 - 131072.0 / v)) for v in f]
    out.append("static const uint16_t pitch_tab[72] = {")
    for i in range(0, 72, 12): out.append("    " + ", ".join(str(x) for x in xs[i:i + 12]) + ",")
    out.append("};")
    out.append("#endif")
    open(os.path.join(HERE, "..", "music_data.h"), "w").write("\n".join(out) + "\n")
    secs = []
    for t in tracks:
        bars = len(t['ch'][0]); secs.append(bars * t['bar'] * t['speed'] / 59.7)
    print("data bytes ~%d, loop lengths (s): %s" % (total, ", ".join("%.0f" % s for s in secs)))

def all_tracks():
    return [overworld(), terran(), cogwright(), sskar(), ursari(), panthari(), corvari(), council(), fanfare(), dirge()]

if __name__ == '__main__':
    emit(all_tracks())
