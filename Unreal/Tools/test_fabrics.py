"""Test the fabric contract without an editor, Blender or a player profile."""
import math
from pathlib import Path
import unittest

TOOLS = Path(__file__).resolve().parent
SOURCE = TOOLS.parent / 'Source/Quest'
FABRICS = ('WashedLinen', 'MilledWool', 'CutVelvet', 'Canvas', 'Satin', 'Cord', 'Braid')


class FabricTests(unittest.TestCase):
    def test_new_fabrics_leave_the_original_pairs_in_place(self):
        from bestiary import FINISH
        # These selectors are stored in previously exported vertex colours.
        original = (
            'Steel', 'Gold', 'Leather', 'Linen', 'Wood', 'Stone', 'Fur', 'Mail', 'Skin',
            'WornSteel', 'Iron', 'Bronze', 'Rawhide', 'Wool', 'Velvet', 'Bark',
            'Brick', 'Rock', 'Ice', 'Crystal', 'Bone', 'Horn', 'Rune', 'Soil',
            'Grass', 'Leaf', 'Needles', 'Snow', 'Water', 'Scales', 'Chitin', 'Feather',
        )
        self.assertEqual([(entry[0], name) for name, entry in FINISH.items()],
                         list(enumerate(original + FABRICS)))
        self.assertEqual(FINISH['Linen'], (3, 14, .82, 0))
        self.assertEqual(FINISH['Wool'], (13, 19, .87, 0))
        self.assertEqual(FINISH['Velvet'], (14, 21, .76, 0))

    def test_finish_defaults_cover_the_catalogue_without_relaxing_garments(self):
        from fabrics import Finish, FINISH, require_fabric
        for name, (layer, width, roughness, metal) in FINISH.items():
            surface = Finish(name)
            self.assertEqual((surface.selector, surface.width, surface.roughness, surface.metal),
                             (layer, width, roughness, metal))
        for name in ('Painted', 'steel', 'Steel ', None):
            with self.assertRaises(ValueError):
                Finish(name)
        with self.assertRaises(ValueError):
            require_fabric(Finish('Steel'), 'shirt')

    def test_declarations_cannot_fall_through_to_paint(self):
        from fabrics import Fabric, require_fabric
        for name in ('', None, 'Painted', 'Linen', 'Metal', 'Steel', 'Canvas '):
            with self.subTest(name=name), self.assertRaises(ValueError):
                Fabric(name)
        for missing in (None, 'Satin', 0):
            with self.assertRaisesRegex(ValueError, 'sail'):
                require_fabric(missing, 'sail')
        for variant in (dict(scale=0), dict(scale=-1), dict(scale=math.inf), dict(wear=-.01),
                        dict(wear=1.01), dict(wear=math.nan), dict(axis='q')):
            with self.subTest(variant=variant), self.assertRaises(ValueError):
                Fabric('Canvas', **variant)

    def test_local_variations_leave_the_shared_finish_alone(self):
        from fabrics import Fabric, FINISH
        for name in FABRICS:
            layer, cm, roughness, metal = FINISH[name]
            self.assertEqual(metal, 0)
            plain = Fabric(name)
            self.assertEqual((plain.layer, plain.width, plain.roughness), (layer, cm, roughness))
            for index, axis in enumerate('zyx'):
                other = Fabric(name, axis=axis, scale=.75, wear=1)
                self.assertEqual(other.selector, layer + index * 64)
                self.assertAlmostEqual(other.width, cm * .75)
                self.assertLess(other.roughness, plain.roughness)
            self.assertEqual(plain, Fabric(name))

    def test_a_missing_or_invalid_profile_fails_at_import(self):
        from fabrics import catalogue
        text = (SOURCE / 'Grain.h').read_text()
        for change in ('', 'case Grain::Satin: return {0, .5f, 0, .32f};',
                       'case Grain::Satin: return {12, .5f, 1, .32f};'):
            broken = '\n'.join(change if 'case Grain::Satin:' in line else line for line in text.splitlines())
            with self.assertRaisesRegex(ValueError, 'Satin'):
                catalogue(broken)

    def test_a_new_dye_zone_needs_a_finish_even_when_hidden(self):
        from company.weaves import cut, name_of, uniform
        from fabrics import Fabric
        self.assertEqual(name_of('sleeveNear'), 'sleeve')
        self.assertEqual(name_of('gown3 hem'), 'gown hem')
        self.assertEqual(name_of('tail3'), 'tail')
        for missing in ({}, {'apron': None}, {'apron': 'Painted'}):
            with self.assertRaisesRegex(ValueError, 'apron'):
                uniform(missing, ('apron', 'plume'), ('plume',))
        with self.assertRaises(ValueError):
            cut(None, 'shawl')
        uniform(cut(Fabric('Canvas'), 'apron'), ('apron', 'plume'), ('plume',))

    def test_blind_textile_page_keeps_the_original_shuffle_and_key(self):
        from contextlib import redirect_stdout
        from io import StringIO
        from tempfile import TemporaryDirectory
        from unittest.mock import patch
        import material_study as board
        pages = [Path(f'page{i}.png') for i in range(4)]
        with TemporaryDirectory() as temp, redirect_stdout(StringIO()), \
                patch.object(board.shutil, 'which', return_value='ffmpeg'), patch.object(board.subprocess, 'run') as run:
            base, extended = Path(temp) / 'base', Path(temp) / 'more'
            board.study(pages, base, seed=19)
            board.study(pages, extended, seed=19, fabrics=Path('cloth.png'))
            self.assertEqual((base / 'answers.txt').read_bytes(), (extended / 'answers.txt').read_bytes())
            self.assertEqual(run.call_args_list[0].args[0][:-1], run.call_args_list[1].args[0][:-1])
            key = (extended / 'fabrics/answers.txt').read_text()
            self.assertCountEqual(key.split(), board.FABRIC_PAGE)
            self.assertEqual(Path(run.call_args.args[0][-1]), extended / 'fabrics/study.png')
            with self.assertRaises(FileExistsError):
                board.study(pages, extended, seed=20)

    def test_shader_range_matches_only_the_textile_profiles(self):
        import re
        from fabrics import FINISH, TEXTILES
        graph = (TOOLS / 'finish_graph.py').read_text()
        # cloth() keeps every role within reach of the middle one.
        middle, reach = map(float, re.search(r'g\.abs\(role - (\d+\.)\), (\d\.\d), yes, no', graph).groups())
        self.assertEqual({FINISH[k][0] for k in TEXTILES},
                         {FINISH[k][0] for k in FINISH if abs(FINISH[k][0] - middle) < reach})
        self.assertIn('g.floor(code / 64.)', graph)
        self.assertEqual(graph.count(f"g.abs(role - {FINISH['Satin'][0]}.), .5"), 2)
