"""Rehearse the same equipment under the same light, without loading a hero.

gear_review.py Before --capture       both figures, each family at every tier
gear_review.py Before --measure       field camera, launcher Smooth, no PNG readback
gear_review.py After --orbit          numbered views of the upper body
"""
import argparse
import json
from copy import deepcopy

from check_strikes import WARDROBE, wardrobe
import frame_check
import host

# Include all six weapons and the starter, then repeat each ordinary armor
# family through all five grades. The three named pieces only exist at God.
FAMILIES = ('Legendary', 'Common', 'Magic', 'Rare')
GRADES = ('Common', 'Magic', 'Rare', 'Epic', 'Legendary')
VIEWS = {'crest': 54, 'cuirass': 68, 'grip': 9, 'blade': -3, 'back': -72}


def outfits():
    src = json.loads((frame_check.ROOT / 'Review/Remaster/ReforgeWardrobe.json').read_text())['FitBare']
    for figure in ('male', 'female'):
        fits = wardrobe(src, figure)
        for key in ('Legendary', 'Bare', 'Common', 'Magic', 'Lancer', 'Rare', 'Epic', 'God'):
            yield figure + key, fits['Fit' + key]
        for family in FAMILIES:
            for tier in GRADES:
                if family == tier or (family == 'Legendary' and tier == 'Epic'):
                    continue
                shot = deepcopy(fits['Fit' + family])
                for row in shot['equipment']:
                    row[3] = tier
                yield figure + WARDROBE[family][1].split()[0] + tier, shot


def shots(label, mode):
    for name, shot in outfits():
        main = name.removeprefix('female').removeprefix('male') in WARDROBE
        key = f'{label}_{name}'
        if mode == 'measure':
            if main:
                yield key, shot
        elif mode == 'orbit':
            if name.endswith('Legendary') and main:
                for i in range(180):
                    yield f'{key}_{i:03}', dict(shot, fitting='orbit', portraitDegrees=54 + i * 2)
        else:
            for view, angle in VIEWS.items():
                yield key + '_' + view, dict(shot, fitting=view, portraitDegrees=angle)


if __name__ == '__main__':
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument('label')
    choice = parser.add_mutually_exclusive_group(required=True)
    for option in ('measure', 'capture', 'orbit'):
        choice.add_argument('--' + option, action='store_const', const=option, dest='mode')
    parser.add_argument('--only', action='append', help='outfit, e.g. maleLegendary. Repeat to compare')
    args = parser.parse_args()
    if not args.label.isidentifier():
        parser.error('Use a short identifier as the label')
    scenes = {k: v for k, v in shots(args.label, args.mode)
              if not args.only or k[len(args.label) + 1:].split('_')[0] in args.only}
    if not scenes:
        parser.error('No matching outfits')
    settings = (frame_check.ROOT / 'Config/Smooth.txt').read_text().strip().split(',')
    if args.mode == 'measure':
        settings += ['t.MaxFPS 0', 'r.VSync 0']
    frame_check.run(args.label, scenes, host.free_port(), settings, args.mode != 'measure')
    print(f'{len(scenes)} views')
