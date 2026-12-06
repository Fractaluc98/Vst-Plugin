#!/usr/bin/env python3
# Erzeugt src/core/FractalucBassPresets.h aus Lucas' eigenen MIDI-Bausteinen.
# Aufruf: python3 tools/make_fractaluc_presets.py "<Ordner midibausteine für presets>"
# Ordner = Skala (Harmonic Minor, Hungarian minor, Natural Minor, Phrygian, Phrygian Dominant, Hitech),
# Unterordner "Grooves" = Broken/Offbeat/Triplets. Grundton C (Hitech: B). Ergebnis: Skalen-Stufen relativ zum Grundton.
import os, re, sys, glob, math
sys.path.insert(0, os.path.dirname(__file__))
from midi_read import read

ROOT = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))

def load_scales():
    src = open(os.path.join(ROOT, 'src/core/Scales.h'), encoding='utf-8').read()
    return {m.group(1): [int(x) for x in m.group(2).split(',')]
            for m in re.finditer(r'\{\s*"([^"]+)",\s*\{([^}]*)\}\s*\}', src)}
SCALES = load_scales()

FOLDERS = [  # Ordner, Skalenname im Plugin, Anzeigename, Grundton
    ('Natural Minor',     'Moll (Aeolisch)', 'Moll',            0),
    ('Harmonic Minor',    'Harmonisch Moll', 'Harmonisch Moll', 0),
    ('Phrygian',          'Phrygisch',       'Phrygisch',       0),
    ('Phrygian Dominant', 'Phrygisch-Dur',   'Phrygisch-Dur',   0),
    ('Hungarian minor',   'Ungarisch Moll',  'Ungarisch Moll',  0),
    ('Hitech',            None,              'Hitech',          11),
]
ALT = ['Phrygisch', 'Phrygisch-Dur', 'Moll (Aeolisch)', 'Harmonisch Moll', 'Ungarisch Moll',
       'Neapolitanisch Moll', 'Doppelt Harmonisch', 'Dorisch', 'Lokrisch']

# leicht veränderte Namen
RENAME = {
 'Beautiful Darkness':'Beautiful Dark','Cydonia':'Cydonian','Dark Trance':'Darker Trance','Dungeon Keeper':'Dungeon Guard',
 'Harmonia':'Harmonium','MK Ultra':'MK Ultraviolet','Nosferatu':'Nosfera','Occultech':'Occultek','Perpetual':'Perpetuum',
 'Pretty Metal':'Pretty Steel','Serpentine':'Serpentina','Triplets':'Triolen-Klinge','Yngwie':'Neoclassic Shred','ZA Style':'ZA Stomp',
 'Castlevania':'Castle Vein','Creatures Of The Night':'Night Creatures','Cthulu':'Cthulhu Rising','Forest Creatures':'Forest Beings',
 'Frankenstein':'Franken Monster','Gypsy Acid':'Gypsy Acid Run','Gypsy Riff':'Gypsy Rift','Hexed':'Hexer','Kolbasz':'Kolbász Stomp',
 'Mushroom Funk':'Shroom Funk','Nasty Mushroom':'Nasty Shroom','Naughty or Nice':'Naughty n Nice','Runner':'Night Runner',
 'Sinister':'Sinistra','Spectre':'Spectral','Twilight':'Twilighter','Vlad The Impaler':'Vlads Spike',
 'Angelic':'Angelica','Arc Angel':'Archangel','Astral Trip':'Astral Journey','Celestial':'Celestia','Doubles':'Double Step',
 'Emotive':'Emotion','Euphoria':'Euphoric','Extacy':'Ecstatic','Icarus':'Icarus Flight','Mega Cheese':'Mega Cheddar',
 'Minor Stepper':'Minor Steps','Trance Odysee':'Trance Odyssey','Uplifter':'Uplift',
 '50 Shades Of Phrygian':'Shades Of Phrygia','Ancient Algorythm':'Ancient Algorithm','Babaganoosh':'Baba Ghanoush',
 'Camel Tone':'Camel Walk','Chariot Of The Gods':'Chariot Of Gods','Deep Ride':'Deeper Ride','Epic':'Epical','Final Boss':'Endboss',
 'GoAway':'Go Away','Panic':'Panic Room','Phrygian Slip':'Phrygia Slip','Psylosequence':'Psilo Sequence','Shamanantrix':'Shamanatrix',
 'Staircase Down':'Stairs Down','Temple Of Now':'Temple Of The Now','Twiddler':'Twiddle',
 'Anjuna Sunrise':'Anjuna Dawn','Ascending triples':'Rising Triples','Dune':'Dunes','Forbidden Desert':'Forbidden Sands',
 'Goa Stuff':'Goa Things','Good Morning':'Morning Goa','Hasashin':'Hashashin','Mortal Kombat':'Mortal Fight','Mysterion':'Mysterium',
 'Nomadic Lands':'Nomad Lands','Oasis':'Oase','Rolling':'Desert Roller','Shadows':'Shadowland','Shiva Power':'Shiva Force',
 'Tension Roller':'Tension Rider','Hitech':'Hi-Tech',
 'Broken':'Broken Groove','Offbeat':'Offbeat Groove',
}
GROOVE_RENAME = {'Triplets': 'Triolen Groove'
}
GROOVE_ORDER = {'Offbeat': 0, 'Broken': 1, 'Triplets': 2}

def split_name(stem):
    m = re.match(r'^(.*?)\s*(\d+)$', stem)
    return (m.group(1), int(m.group(2))) if m else (stem, 0)

def degree_of(semis, steps):
    n = len(steps); best = None
    for d in range(-3 * n, 4 * n):
        s = 12 * math.floor(d / n) + steps[d % n]
        dist = abs(s - semis)
        if best is None or dist < best[0]: best = (dist, d)
    return best[1], best[0] == 0

def misses(notes, root, steps):
    return sum(1 for n in notes if (n[1] - root) % 12 not in steps)

def quantise(notes, length):
    # gröbstes Raster, auf dem alle Noten liegen und keine zwei verschiedenen Töne auf einen Step fallen
    for grid, rate in ((0.25, 3), (1/3, 2)):
        ok = True; cells = {}
        for s, p, l, v in notes:
            k = s / grid
            if abs(k - round(k)) > 0.12: ok = False; break
            cells.setdefault(int(round(k)), []).append((s, p, l, v))
        if ok and all(len(c) == 1 for c in cells.values()):
            return grid, rate, {k: (c[0], 1) for k, c in cells.items()}
    # Raster, auf dem die meisten Noten liegen; mehrere gleiche Töne in einem Step = schneller Roll (Ratchet)
    def aligned(g): return sum(1 for n in notes if abs(n[0] / g - round(n[0] / g)) <= 0.12)
    for grid, rate in sorted(((0.25, 3), (1/3, 2)), key=lambda gr: -aligned(gr[0])):
        cells = {}
        for s, p, l, v in notes:
            cells.setdefault(int(math.floor(s / grid + 0.12)), []).append((s, p, l, v))
        if all(len({x[1] for x in c}) == 1 for c in cells.values()):
            return grid, rate, {k: (c[0], min(4, len(c))) for k, c in cells.items()}
    grid, rate, cells = 0.125, 5, {}
    for s, p, l, v in notes:
        cells.setdefault(int(round(s / grid)), []).append((s, p, l, v))
    return grid, rate, {k: (c[0], min(4, len(c))) for k, c in cells.items()}

def convert(path, scale_name, root_pc):
    notes, _, _ = read(path)
    notes = [n for n in notes if n[2] > 0]
    root_note = 36 + (root_pc - 12 if root_pc > 6 else root_pc)
    if root_pc not in {n[1] % 12 for n in notes}:                 # z. B. Ein-Ton-Roller
        common = max({n[1] % 12 for n in notes}, key=lambda pc: sum(1 for n in notes if n[1] % 12 == pc))
        root_note = min(n[1] for n in notes if n[1] % 12 == common)
    if scale_name is None or misses(notes, root_note, SCALES[scale_name]) > 0:
        pref = scale_name
        cands = sorted(ALT, key=lambda s: (misses(notes, root_note, SCALES[s]), 0 if s == pref else 1, ALT.index(s)))
        if pref is None or misses(notes, root_note, SCALES[cands[0]]) < misses(notes, root_note, SCALES[pref]):
            scale_name = cands[0]
    steps = SCALES[scale_name]
    last = max(n[0] for n in notes)
    length = max(4.0, math.ceil((last + 0.01) / 4.0) * 4.0)
    grid, rate, cells = quantise(notes, length)
    nsteps = int(round(length / grid))
    out = []; off = 0
    for k in range(nsteps):
        if k in cells:
            (s, p, l, v), rat = cells[k]
            d, exact = degree_of(p - root_note, steps)
            off += 0 if exact else 1
            gate = max(0.1, min(16.0, l / grid))
            if rat > 1: gate = 1.0
            vel = round(0.9 * v / 127.0, 3)
            out.append(f"1 {d} {vel} {round(gate, 3)} 0 0 {rat} 0 {vel} {vel} {vel} {vel}")
        else:
            out.append("0 0 0.8 0.5 0 0 1 0 0.8 0.8 0.8 0.8")
    pcs = {(n[1] - root_note) % 12 for n in notes}
    rng = max(n[1] for n in notes) - min(n[1] for n in notes)
    return {'pattern': f"v3 {nsteps} " + ' '.join(out), 'rate': rate, 'scale': scale_name,
            'complexity': len(pcs) + rng / 12.0, 'off': off, 'n': len(notes)}

def main(folder):
    entries = []
    for fi, (sub, scale, label, root_pc) in enumerate(FOLDERS):
        base = os.path.join(folder, sub)
        if not os.path.isdir(base): continue
        riffs = sorted(glob.glob(os.path.join(base, '*.mid')))
        grooves = sorted(glob.glob(os.path.join(base, 'Grooves', '*.mid')))
        for kind, files in (('Riffs', riffs), ('Grooves', grooves)):
            items = []
            for f in files:
                stem = os.path.splitext(os.path.basename(f))[0]
                nm, num = split_name(stem)
                r = convert(f, scale, root_pc)
                new = (GROOVE_RENAME.get(nm) if kind == 'Grooves' and nm in GROOVE_RENAME else RENAME.get(nm, nm)) + (f" {num}" if num and not (kind == 'Riffs' and nm == 'Triplets') else "")
                style = 0
                if kind == 'Grooves': style = {'Offbeat': 1, 'Broken': 2, 'Triplets': 3}.get(nm, 0)
                elif r['rate'] == 2: style = 3
                items.append(dict(r, name=new, base=nm, num=num, style=style, src=f))
            if not items: continue
            if kind == 'Riffs':
                groups = {}
                for it in items: groups.setdefault(it['base'], []).append(it)
                order = sorted(groups.values(), key=lambda g: (min(x['complexity'] for x in g), g[0]['base']))
                items = [x for g in order for x in sorted(g, key=lambda x: x['num'])]
            else:
                items.sort(key=lambda x: (GROOVE_ORDER.get(x['base'], 9), x['num']))
            cat = f"{label} - {kind}" if label != 'Hitech' else 'Hitech'
            for it in items: entries.append(dict(it, cat=cat))
    lines = ['#pragma once',
             '// Automatisch erzeugt von tools/make_fractaluc_presets.py – Fractalucs eigene Bassline-Bausteine.',
             '// Töne als Skalen-Stufen relativ zum Grundton; beim Laden wird die passende Skala eingestellt.',
             '#include "BassPresets.h"',
             'namespace psy {',
             'inline const std::vector<BassPreset>& fractalucBassPresets()',
             '{',
             '    static const std::vector<BassPreset> p {']
    for e in entries:
        tone = 3 if e['style'] == 0 else -1
        lines.append(f'        {{ "{e["cat"]}", "{e["name"]}", {e["style"]}, {tone}, {"true" if e["rate"] == 2 else "false"}, "{e["pattern"]}", "{e["scale"]}", {e["rate"]} }},')
    lines += ['    };', '    return p;', '}', '', '// Alle Bassline-Presets: zuerst Fractalucs eigene, dann die vom Generator',
              'inline const std::vector<BassPreset>& bassPresets()', '{',
              '    static const std::vector<BassPreset> all = []',
              '    {', '        auto v = fractalucBassPresets();', '        const auto& g = generatedBassPresets();',
              '        v.insert (v.end(), g.begin(), g.end());', '        return v;', '    }();', '    return all;', '}',
              '} // namespace psy', '']
    open(os.path.join(ROOT, 'src/core/FractalucBassPresets.h'), 'w', encoding='utf-8').write('\n'.join(lines))
    for e in entries:
        flag = f"  ({e['off']} Töne angepasst)" if e['off'] else ''
        print(f"{e['cat']:28s} {e['name']:26s} {e['scale']:20s} rate={e['rate']}{flag}")
    print(len(entries), 'Presets')

if __name__ == '__main__':
    main(sys.argv[1])
