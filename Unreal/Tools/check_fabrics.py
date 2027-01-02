"""Round-trip shared finishes through the recruit and Deep FBX exporters."""
from pathlib import Path
import sys
from tempfile import TemporaryDirectory
import unittest
from unittest.mock import patch

try:
    import bpy
except ModuleNotFoundError:
    import host
    sys.exit(host.blender(__file__))

if not bpy.app.background:
    raise RuntimeError("Use a dedicated background Blender process.")
sys.dont_write_bytecode = True
sys.path.insert(0, str(Path(__file__).resolve().parent))

from io_scene_fbx import parse_fbx
import numpy as np
from bestiary.skin import Textile
from company.saboteur import Saboteur, SOOT
from company.soldier import DYED, Person, Stuff
from company.weaves import uniform
from deepset import mason, props, studio
from deepset.kit import Clay, Model, Paint
from fabrics import Fabric, Finish, FINISH, TEXTILES, check_selectors


def read(path):
    root, _ = parse_fbx.parse(str(path))
    def child(node, name):
        result, = [part for part in node.elems if part.id == name]
        return result
    def values(node, name):
        return np.asarray(child(node, name).props[0])
    mesh = child(child(root, b'Objects'), b'Geometry')
    uv = [values(layer, b'UV').reshape(-1, 2)[values(layer, b'UVIndex')]
          for layer in mesh.elems if layer.id == b'LayerElementUV']
    palette = child(mesh, b'LayerElementColor')
    dye = values(palette, b'Colors').reshape(-1, 4)[values(palette, b'ColorIndex')]
    return (*uv, dye)


POINTS = np.array([(0, 0, 0), (12, 0, 0), (0, 0, 12), (12, 0, 12)], np.float32)


def samples(folder):
    studio.clean()
    person = Person('Apron')
    person.garments = uniform(Saboteur.FABRICS, Saboteur.OWN, Saboteur.DYED_PAINT)
    for name, stuff, shift in (('apron', SOOT, 0), ('coat', SOOT, 14),
                               ('clasp', Stuff(0xb2724a, finish=Finish('Bronze')), 28), ('paint', Stuff(0xb2724a), 42)):
        person.add(POINTS + (shift, 0, 0), [(0, 1, 3, 2)], stuff, 'Root', name=name)
    person.zones['coat'] = DYED
    mesh = person.mesh(fast=True)
    rig = person.rig(mesh, bpy.context.scene.collection)
    person.export(folder, mesh, rig)
    tent = Model('Tent')
    props.panel(tent, POINTS.reshape(2, 2, 3), dye=np.full((2, 2, 3), [.7, .52, .2]), glow=.23, order=.73)
    return read(folder / 'Apron.fbx'), read(studio.export(tent, folder))


class FabricExport(unittest.TestCase):
    def test_company_uses_the_grade_metals_and_both_hides(self):
        from company.soldier import HIDE, GRIP, PLATES, TRIMS, WRAP
        from company.vanguard import MAIL
        from company.saboteur import IRON
        from company.medic import TAN
        from company.scout import JERKIN

        for grade, rim, plate in [('Common', 'Iron', 'Iron'), ('Uncommon', 'Bronze', 'Bronze'),
                                  ('Rare', 'Steel', 'WornSteel'), ('Elite', 'Gold', 'Steel')]:
            for stuff, expected in [(TRIMS[grade], rim), (PLATES[grade], plate), (MAIL, 'Mail'),
                                    (IRON, 'Iron'), (HIDE, 'Leather'), (GRIP, 'Rawhide'),
                                    (TAN, 'Leather'), (JERKIN, 'Leather')]:
                self.assertIsInstance(stuff.finish, Finish, (grade, expected))
                self.assertEqual(stuff.finish.name, expected)
                self.assertEqual(stuff.metal, FINISH[expected][3])
                self.assertAlmostEqual(stuff.rough, stuff.finish.roughness)

        np.testing.assert_array_equal(HIDE.base, WRAP.base)
        np.testing.assert_array_equal(HIDE.odd, WRAP.odd)
        self.assertGreater(WRAP.rough, HIDE.rough)
        studio.clean()
        person = Person('Company')
        for i, stuff in enumerate((HIDE, WRAP, MAIL, TRIMS['Rare'], PLATES['Rare'], TRIMS['Elite'])):
            person.add(POINTS + (i * 16, 0, 0), [(0, 1, 3, 2)], stuff, 'Root', name=f'part{i}')
        with TemporaryDirectory() as work:
            mesh = person.mesh(fast=True)
            person.export(Path(work), mesh, person.rig(mesh, bpy.context.scene.collection))
            surface, light, _, local, _ = read(Path(work) / 'Company.fbx')
        roles = ['Leather', 'Rawhide', 'Mail', 'Steel', 'WornSteel', 'Gold']
        np.testing.assert_array_equal(1 - local[:, 1], np.repeat([FINISH[r][0] for r in roles], 4))
        np.testing.assert_allclose(1 - surface[:, 1], np.repeat([FINISH[r][3] for r in roles], 4), atol=1.e-6)
        self.assertTrue((light[:, 1] > 1.).all())

    def test_field_gear_does_not_borrow_skin_or_armor_from_the_wearer(self):
        from bestiary import vanguard as gear
        from bestiary.skin import Coat, Skin, V

        origin = V((0, 0, 0))
        trim = Coat('Bronze', gear.BRASS)

        def piece():
            mesh = Skin('FieldGear')
            mesh.materials.update({gear.HIDE: 'Leather', gear.SOLE: 'Rawhide', gear.LACE: 'Braid',
                                   gear.BRONZE: 'Bronze', gear.STEEL_EDGE: 'Steel'})
            return mesh

        def check(mesh, expected):
            used = {mesh.roles[face[0]] for face in mesh.faces}
            self.assertTrue(set(expected) <= used, used)
            self.assertNotIn('Skin', used)

        # The short grip uses the same brown as the regent's complexion.
        for kind in ('regent', 'bandit', 'orc', 'troll', 'cult'):
            with self.subTest(weapon=kind):
                skin, _, plate, _, glow, _, weapon, _ = gear.RANKS[kind]
                mesh = piece()
                mesh.materials[skin] = 'Skin'
                armor = Coat('Leather' if kind in ('orc', 'bandit', 'troll') else 'WornSteel', plate)
                gear.weapons(mesh, 'Root', origin, weapon, armor, trim, glow, kind)
                check(mesh, ('Rawhide', 'Wood', 'Iron' if kind == 'troll' else 'Steel'))
                if weapon in ('cleaver', 'sabre', 'focus'):
                    self.assertIn('Crystal', mesh.roles)
                if weapon in ('axe', 'club'):
                    # Only the small return between grip and socket is hide.
                    leather = sum(len(face) - 2 for face in mesh.faces if mesh.roles[face[0]] == 'Leather')
                    self.assertEqual(leather, 46)
                self.assertEqual(mesh.material(skin), 'Skin')

        # The socket lip, steel neck and wraps stay dark at every gem intensity.
        for level in (0., .38, 1.28):
            mesh = piece()
            gear.weapons(mesh, 'Root', origin, 'focus', Coat('WornSteel', gear.SLATE),
                         trim, (*gear.SUN[:3], level), 'cult')
            for role, surface in zip(mesh.roles, mesh.finish):
                if role == 'Crystal':
                    self.assertEqual(surface[2], level)
                else:
                    self.assertLessEqual(surface[2], .02)

        mesh = piece()
        gear.shaft(mesh, 'Root', gear.frame(origin), -81, 101, 5.4, trim, socket=68)
        check(mesh, ('Leather', 'Rawhide', 'Wood', 'Steel', 'WornSteel', 'Bronze'))
        mesh = piece()
        gear.laced_cuff(mesh, 'Root', origin, V((0, 0, 40)), 1, 14, gear.HIDE, trim, plated=False)
        check(mesh, ('Braid', 'Leather', 'Bronze'))

        palette = (0x85503b, Textile('MilledWool', 0x3e2e69), Coat('WornSteel', gear.SLATE),
                   trim, gear.SUN, 'crown', 'cleaver', 'guard')
        mesh = piece()
        gear.sash(mesh, origin, 1., palette)
        check(mesh, ('MilledWool', 'Bronze', 'Leather', 'WornSteel'))
        mesh = piece()
        gear.boot(mesh, 'Root', origin, 1, 1., palette)
        check(mesh, ('Rawhide', 'Leather', 'WornSteel'))

    def test_arcanist_shoulders_reuse_robe_cloth_without_dyeing_the_moons(self):
        from company.arcanist import Arcanist
        from company.weaves import name_of

        sewn = uniform(Arcanist.FABRICS, Arcanist.OWN, Arcanist.DYED_PAINT)
        for prefix in ('', 'great '):
            for side in ('Near', 'Far'):
                part = name_of(prefix + 'shoulder' + side)
                self.assertIn(part, sewn)
                self.assertEqual(sewn[part], sewn['robe'])
                self.assertNotIn(part, Arcanist.OWN)
                self.assertNotIn(name_of(prefix + 'shoulder trim' + side), sewn)
                self.assertNotIn(name_of(prefix + 'crescent' + side), sewn)

    def test_company_rejects_unnamed_metal(self):
        studio.clean()
        person = Person('Missing')
        person.add(POINTS, [(0, 1, 3, 2)], Stuff(0xb08a4a, metal=.7), 'Root', name='buckle')
        with self.assertRaisesRegex(ValueError, 'unnamed metal'):
            person.mesh(fast=True)

    def test_complexions_share_skin_without_repainting_hair_or_eyes(self):
        samples = []
        for dye in (0x7a5038, 0xe2bda2):
            studio.clean()
            person = Person('Portrait')
            # Thinning can leave a polygon between skin and hair. Only the
            # intact patch is skin. Keep the lash and eye specular channels.
            points = np.array([(x, 0., z) for x in range(4) for z in range(2)], np.float32)
            person.complexion = np.array([True] * 4 + [False] * 4)
            person.add(points, [(0, 2, 3, 1), (2, 4, 5, 3), (4, 6, 7, 5)],
                       Stuff(dye, rough=.62), 'Root', name='person')
            person.add(POINTS + (15, 0, 0), [(0, 1, 3, 2)], Stuff(0x667788, rough=.26), 'Root', name='eyes')
            with TemporaryDirectory() as work:
                mesh = person.mesh(fast=True)
                person.export(Path(work), mesh, person.rig(mesh, bpy.context.scene.collection))
                surface, light, _, local, color = read(Path(work) / 'Portrait.fbx')
            np.testing.assert_array_equal(1 - local[:4, 1], FINISH['Skin'][0])
            np.testing.assert_array_equal(light[:4, 1] - 1, FINISH['Skin'][1])
            self.assertTrue((light[4:, 1] < 1).all())
            np.testing.assert_allclose(1 - surface[:, 1], 0.)
            samples.append((surface, color))
        np.testing.assert_array_equal(samples[0][0], samples[1][0])
        self.assertFalse(np.allclose(samples[0][1][:4, :3], samples[1][1][:4, :3]))

    def test_recruit_leaf_keeps_the_hero_gilt_only_inside_its_edge(self):
        studio.clean()
        person = Person('Hairpin')
        # The pin survives the headdress crop. A partial face at the
        # hairline must not inherit gold from two shared corners.
        points = np.array([(x, 0., z) for x in range(4) for z in range(2)], np.float32)
        person.gilt = np.array([False] * 4 + [True] * 4)
        person.add(points, [(0, 2, 3, 1), (2, 4, 5, 3), (4, 6, 7, 5)],
                   Stuff(0xe23b3f, rough=Finish('Gold').roughness), 'Root', name='person')
        with TemporaryDirectory() as work:
            mesh = person.mesh(fast=True)
            person.export(Path(work), mesh, person.rig(mesh, bpy.context.scene.collection))
            surface, light, _, local, color = read(Path(work) / 'Hairpin.fbx')
        np.testing.assert_array_equal(1 - local[8:, 1], FINISH['Gold'][0])
        np.testing.assert_allclose(light[8:, 1] - 1, FINISH['Gold'][1])
        np.testing.assert_allclose(1 - surface[8:, 1], FINISH['Gold'][3])
        np.testing.assert_allclose(1 - surface[:8, 1], 0.)
        self.assertTrue((light[:8, 1] < 1).all())
        np.testing.assert_allclose(color[:, 3], 1.)

    def test_scout_binding_is_metal_only_on_complete_rim_faces(self):
        from company.scout import Scout, GREEN
        from company.soldier import TRIMS

        studio.clean()
        person = Person('Border')
        person.garments = Scout.FABRICS
        person.trim = TRIMS['Elite']
        # Two quads share the row of vertices along a metal binding.
        points = np.array([(x, 0., z) for x in range(3) for z in range(2)], np.float32)
        def inlay(q, n, col, m):
            rim = q[:, 0] >= 1
            return col, dict(metal=rim * person.trim.metal, glow=rim * person.trim.glow,
                             rough=np.where(rim, person.trim.rough, GREEN.rough))
        person.add(points, [(0, 2, 3, 1), (2, 4, 5, 3)], GREEN, 'Root', inlay, 'golden leaves')
        with TemporaryDirectory() as work:
            mesh = person.mesh(fast=True)
            person.export(Path(work), mesh, person.rig(mesh, bpy.context.scene.collection))
            surface, light, _, local, _ = read(Path(work) / 'Border.fbx')
        for i, role in enumerate(('MilledWool', 'Gold')):
            face = slice(i * 4, i * 4 + 4)
            self.assertTrue((light[face, 1] > 1.).all())
            np.testing.assert_array_equal(1 - local[face, 1], FINISH[role][0])
            np.testing.assert_allclose(1 - surface[face, 1], FINISH[role][3], atol=1.e-6)
            np.testing.assert_allclose(light[face, 0], person.trim.glow if i else 0.)

    def test_all_packed_roles_and_directions(self):
        studio.clean()
        person, plates = Person('MercCatalogue'), Model('DeepCatalogue')
        cuts = [Finish(name, axis=axis) for axis in 'zyx' for name in FINISH]
        for i, cut in enumerate(cuts):
            points = POINTS + ((i % 13) * 16, 0, (i // 13) * 16)
            person.add(points, [(0, 1, 3, 2)], Stuff(0x7994ae, finish=cut), 'Root', name=f'plate{i}')
            props.sheet(plates, points.reshape(2, 2, 3), dye=np.full((2, 2, 3), .6), finish=cut)
        with TemporaryDirectory() as work:
            folder = Path(work)
            mesh = person.mesh(fast=True)
            person.export(folder, mesh, person.rig(mesh, bpy.context.scene.collection))
            # Each recruit patch has four corners. The plate has a back as well.
            for path, corners in ((folder / 'MercCatalogue.fbx', 4), (studio.export(plates, folder), 8)):
                surface, light, _, local, _ = read(path)
                np.testing.assert_array_equal(1 - local[:, 1], np.repeat([c.selector for c in cuts], corners))
                np.testing.assert_array_equal(1 - light[:, 1], np.repeat([-c.width for c in cuts], corners))
                np.testing.assert_allclose(1 - surface[:, 1], np.repeat([c.metal for c in cuts], corners), atol=1e-6)

    def test_missing_malformed_and_mixed_face_selectors_fail(self):
        for repeat, selector in ((.3, 0), (-38., -1), (-18., len(FINISH)), (-10., 192),
                                 (-38., .5), (np.nan, 0), (-38., np.inf)):
            with self.subTest(repeat=repeat, selector=selector), self.assertRaises(ValueError):
                check_selectors('Part', np.array([repeat]), np.array([selector]))
        for spec, code in (([-38, -38, .3], [0, 0, -1]), ([-38, -38, -18], [0, 0, 1])):
            with self.assertRaisesRegex(ValueError, 'one face'):
                check_selectors('Plate', np.array(spec), np.array(code), first=np.array([0]))

    def test_equipment_and_machinery_share_steel_without_changing_adjacent_finishes(self):
        def export(folder):
            studio.clean()
            person = Person('Cuirass')
            person.garments = {'lining': Fabric('MilledWool')}
            person.zones['lining'] = DYED
            for i, (part, finish) in enumerate((('plate', Finish('Steel')), ('strap', Finish('Leather', axis='y')),
                                                ('rim', Finish('Gold', axis='x')), ('lining', None), ('enamel', None))):
                person.add(POINTS + (i * 16, 0, 0), [(0, 1, 3, 2)], Stuff(0x7994ae, finish=finish), 'Root', name=part)
            mesh = person.mesh(fast=True)
            person.export(folder, mesh, person.rig(mesh, bpy.context.scene.collection))
            axle = Model('Axle')
            turned = mason.Stuff(0x496076, finish=Finish('Steel', scale=.75, wear=.2), glow=.12)
            mason.lathe(axle, (0, 0, 0), [(7, 0, 0), (7, 16, 1)], turned, np.random.default_rng(7), order=.6)
            return read(folder / 'Cuirass.fbx'), read(studio.export(axle, folder))

        role, width, rough, metal = FINISH['Steel']
        with TemporaryDirectory() as folder:
            before = export(Path(folder))
            with patch.dict(FINISH, Steel=(role, width + 8, rough + .15, metal)):
                after = export(Path(folder))
        for (surface, light, rest, local, dye), (changed, lit, points, uv, color) in zip(before, after):
            steel = (light[:, 1] > 1) & (local[:, 1] == 1)
            self.assertTrue(steel.any())
            np.testing.assert_allclose(1 - surface[steel, 1], metal)
            np.testing.assert_allclose(changed[steel, 0], surface[steel, 0] + .15, atol=1e-6)
            np.testing.assert_allclose(lit[steel, 1] - 1, (light[steel, 1] - 1) * (width + 8) / width)
            np.testing.assert_array_equal(changed[~steel], surface[~steel])
            np.testing.assert_array_equal(lit[~steel], light[~steel])
            np.testing.assert_array_equal(points, rest)
            np.testing.assert_array_equal(uv, local)
            np.testing.assert_array_equal(color, dye)
        (surface, light, _, local, dye), (turned, glow, _, order, _) = before
        np.testing.assert_array_equal(1 - local[:16, 1], np.repeat([0, 64 + 2, 128 + 1, 33], 4))
        np.testing.assert_allclose(1 - surface[:16, 1], np.repeat([metal, 0, FINISH['Gold'][3], 0], 4), atol=1e-6)
        self.assertTrue((light[16:, 1] < 1).all())
        self.assertTrue(np.isclose(dye[:, 3], DYED).any())
        np.testing.assert_allclose(turned[:, 0], rough - .02)
        np.testing.assert_allclose(glow[:, 0], .12)
        np.testing.assert_allclose(glow[:, 1], 1 + .75 * width)
        np.testing.assert_allclose(order[:, 0], .6)
        np.testing.assert_array_equal(order[:, 1], 1)

    def test_deep_rejects_two_repeats_of_one_finish_on_one_face(self):
        studio.clean()
        plate = Model('Plate')
        plate.join([], [(0, 1, 3, 2)], point=POINTS, normal=(0, -1, 0),
                   spec=[-38., -38., -19., -19.], selector=Finish('Steel').selector)
        with TemporaryDirectory() as folder, self.assertRaisesRegex(ValueError, 'one face'):
            studio.export(plate, Path(folder))

    def test_deep_bridge_and_plot_grain_follow_each_piece(self):
        from deepset import works
        studio.clean()
        with TemporaryDirectory() as folder:
            bridge = works.building('Bridge', 3, 'shallows')
            (finish, light, _, order, _) = read(studio.export(bridge, Path(folder)))
            # Order is the construction cue. Each rope run has its own cue.
            def expect(at, profile):
                self.assertTrue(np.any(at), profile)
                self.assertTrue(np.allclose(1 - order[at, 1], profile.selector), profile)
                self.assertTrue(np.allclose(light[at, 1] - 1, profile.width), profile)
                self.assertTrue(np.allclose(1 - finish[at, 1], profile.metal), profile)

            for cue in (.33, .82, .85):
                with self.subTest(rope=cue):
                    expect(np.isclose(order[:, 0], cue), Fabric('Cord', axis='y'))
            expect(np.isclose(order[:, 0], .88), Fabric('Cord'))
            for board in range(11):
                with self.subTest(board=board):
                    expect(np.isclose(order[:, 0], .40 + .035 * board), Finish('Wood', axis='x'))
            expect(np.isclose(order[:, 0], .24), Finish('Wood'))
            expect(np.isclose(order[:, 0], .03), Finish('Stone'))
            # The last post and its brass cap share a cue.
            last = np.isclose(order[:, 0], .30)
            expect(last & (finish[:, 1] < .5), Finish('Bronze'))
            expect(last & (finish[:, 1] > .5), Finish('Wood'))
            expect(np.isclose(order[:, 0], .92), Finish('Iron'))
            self.assertTrue(np.array_equal(light[:, 1] <= 1, light[:, 0] > 0))

            plot = works.plot('Plot', 3)
            finish, light, _, order, _ = read(studio.export(plot, Path(folder)))
            cord = np.isclose(light[:, 1] - 1, Fabric('Cord').width)
            for run, axis in zip(np.split(np.flatnonzero(cord), 4), 'yxyx'):
                with self.subTest(plot=axis):
                    expect(run, Fabric('Cord', axis=axis))
            expect(~cord, Finish('Wood'))

    def test_deep_tube_grain_turns_on_the_rail_and_around_the_drum(self):
        from deepset import works
        studio.clean()
        model = Model('Winch')
        rng = np.random.default_rng(9)
        rail = [(0, -20, 0), (18, -14, 0), (18, 14, 0), (0, 20, 0)]
        winding = [(0, 0, 20), (0, 0, 40), (20, 0, 40), (20, 0, 20), (0, 0, 20)]
        wood, cord = works.YARDS['shallows'].wood, mason.Textile(0xb79a68, fabric=Fabric('Cord'))
        works.tube(model, rail, 2., wood, rng, sides=6, order=.25)
        works.tube(model, winding, 1., cord, rng, sides=5, order=.75)
        self.assertEqual(model.count, 6 * len(rail) + 5 * len(winding))
        with TemporaryDirectory() as folder:
            surface, light, _, local, _ = read(studio.export(model, Path(folder)))
            start = 0
            for role, axes, sides, cue in (('Wood', 'xyx', 6, .25), ('Cord', 'zxzx', 5, .75)):
                for axis in axes:
                    stop = start + sides * 4
                    span = slice(start, stop)
                    profile = Finish(role, axis=axis)
                    np.testing.assert_array_equal(1 - local[span, 1], profile.selector)
                    np.testing.assert_array_equal(local[span, 0], cue)
                    np.testing.assert_allclose(light[span, 1] - 1, profile.width)
                    np.testing.assert_allclose(surface[span, 0], profile.roughness)
                    start = stop
            self.assertEqual(start, len(local))

            # Recorded bends must not excuse an unrelated mixed face.
            model.join([], [(0, 1, 3, 2)], point=POINTS, normal=(0, -1, 0),
                       spec=wood.spec, selector=[wood.selector] * 3 + [wood.along('x').selector])
            with self.assertRaisesRegex(ValueError, 'one face'):
                studio.export(model, Path(folder))

    def test_connected_clay_preserves_dye_and_assigns_each_face_one_finish(self):
        studio.clean()
        clay = Clay((-12, -8, -8), (12, 8, 8), 1.)
        for tag, x in enumerate((-3, 3)):
            clay.add(lambda p: np.linalg.norm(p - (x, 0, 0), axis=-1) - 5,
                     clay.low, clay.low + clay.dims * clay.voxel, tag * 1000, melt=1)
        paint = Paint(0x221818, 0x332f44, 0x686055, finish=Finish('Stone'))
        plain, fitted = Model('Stone'), Model('Inlay')
        plain.clay(clay, {0: paint, 1: paint})
        fitted.clay(clay, {0: paint, 1: Paint(*paint.stops, finish=Finish('Gold'))})
        for key in ('point', 'normal', 'dye', 'order', 'wear', 'glow', 'ember'):
            np.testing.assert_array_equal(plain.field(key), fitted.field(key))
        hall = Model('Hall')
        hall.merge(fitted)
        room, = hall.divide((['Wall'], lambda p: np.zeros(len(p), int)))
        with TemporaryDirectory() as folder:
            surface, light, _, local, _ = read(studio.export(room, Path(folder)))
        roles = 1 - local[:, 1]
        stone, gold = Finish('Stone'), Finish('Gold')
        self.assertEqual(set(roles), {stone.selector, gold.selector})
        first = np.cumsum([0] + [len(face) for face in (*room.tris[0], *room.quads[0])][:-1])
        check_selectors('Inlay', 1 - light[:, 1], roles, first=first)
        np.testing.assert_allclose(surface[roles == gold.selector, 0], gold.roughness)
        for finish in (stone, gold):
            use = roles == finish.selector
            np.testing.assert_allclose(light[use, 1] - 1, finish.width)
            np.testing.assert_allclose(1 - surface[use, 1], finish.metal)

    def test_deep_sheet_and_sculpture_keep_independent_finishes(self):
        studio.clean()
        model = Model('Fitting')
        clay = Clay((-8, -8, -8), (8, 8, 8), 1.)
        clay.add(lambda p: np.linalg.norm(p, axis=-1) - 5, clay.low, clay.low + clay.dims * clay.voxel, 0)
        model.clay(clay, {0: Paint(0x221818, 0x332f44, 0x686055, finish=Finish('Stone'))})
        props.sheet(model, POINTS.reshape(2, 2, 3), dye=np.full((2, 2, 3), .4), finish=Finish('Steel'))
        with TemporaryDirectory() as folder:
            surface, light, _, local, _ = read(studio.export(model, folder))
        stone, steel = local[:, 1] == 1 - FINISH['Stone'][0], local[:, 1] == 1
        self.assertTrue(stone.any() and steel.any() and (stone | steel).all())
        np.testing.assert_allclose(light[:, 1], 1 + np.where(stone, FINISH['Stone'][1], FINISH['Steel'][1]))
        np.testing.assert_allclose(1 - surface[:, 1], np.where(stone, 0., FINISH['Steel'][3]))

    def test_two_exports_share_a_profile_and_keep_their_dyes(self):
        with TemporaryDirectory() as work:
            role, old, rough, _ = FINISH['Canvas']
            before = samples(Path(work))
            with patch.dict(FINISH, Canvas=(role, old + 6, rough - .15, 0)):
                after = samples(Path(work))
        for (surface, light, rest, local, dye), (changed, lit, points, uv, color) in zip(before, after):
            named = (light[:, 1] > 1) & ((1 - local[:, 1]) % 64 == role)
            np.testing.assert_allclose(changed[named, 0], surface[named, 0] - .15, atol=1e-6)
            np.testing.assert_allclose(lit[:, 1] - 1, (light[:, 1] - 1) * np.where(named, (old + 6) / old, 1.))
            np.testing.assert_array_equal(lit[:, 0], light[:, 0])
            np.testing.assert_array_equal(points, rest)
            np.testing.assert_array_equal(uv, local)
            np.testing.assert_array_equal(color, dye)
            np.testing.assert_array_equal(changed[~named], surface[~named])
        (_, light, _, local, dye), (_, tent, _, stage, cloth) = before
        np.testing.assert_allclose(light[:4, 1], 1 + .82 * old)
        np.testing.assert_array_equal(1 - local[:4, 1], role + 128)
        np.testing.assert_allclose(light[4:8, 1], 1 + old)
        np.testing.assert_array_equal(1 - local[8:12, 1], FINISH['Bronze'][0])
        self.assertTrue((light[8:12, 1] > 1).all())
        self.assertTrue((light[12:, 1] < 1).all())
        self.assertTrue(np.isclose(dye[:, 3], DYED).any())
        self.assertTrue(np.isclose(dye[:, 3], 1).any())
        np.testing.assert_array_equal(1 - stage[:, 1], role)
        np.testing.assert_allclose(stage[:, 0], .73)
        np.testing.assert_allclose(tent[:, 0], .23)
        np.testing.assert_allclose(tent[:, 1], 1 + old)
        self.assertFalse(np.allclose(dye[:, :3].mean(0), cloth[:, :3].mean(0)))

    def test_grain_follows_each_cut_without_rescaling_at_the_joint(self):
        import aspen
        import rowan
        from mathutils import Vector
        from figure import ARM_R, ARM_L, REAR, LEAD, TORSO, SHIRT, TROUSERS, cloth_pattern
        for body in (aspen, rowan):
            bones = body.skeleton()
            pattern = cloth_pattern(bones)
            at = {key: Vector(head) for key, head, _, _ in bones}
            self.assertEqual(pattern(at['Chest'], TORSO)[0], at['Chest'])
            for region, start, joint, end, cloth in (
                    (ARM_R, 'SwordArm', 'Forearm', 'Forearm', SHIRT),
                    (ARM_L, 'GuardArm', 'GuardForearm', 'GuardForearm', SHIRT),
                    (REAR, 'RearThigh', 'RearCalf', 'RearFoot', TROUSERS),
                    (LEAD, 'LeadThigh', 'LeadCalf', 'LeadFoot', TROUSERS)):
                with self.subTest(body=body.__name__, region=region):
                    a, width, rough = pattern(at[start], region)
                    b, _, _ = pattern(at[end], region)
                    np.testing.assert_allclose(Vector(a) - Vector(b), (0, 0, (at[start] - at[end]).length), atol=.0001)
                    self.assertAlmostEqual(width, cloth.width)
                    self.assertLess(pattern(at[joint], region)[2], rough)
                    for offset in ((4, 0, -1), (1, -3, 4)):
                        c, other, _ = pattern(at[joint] + Vector(offset), region)
                        self.assertAlmostEqual(Vector(c).length, Vector(offset).length, places=4)
                        self.assertEqual(width, other)

    def test_a_scarf_is_cloth_but_anatomy_paper_and_enamel_keep_their_finishes(self):
        from bestiary import atelier, carapace, knots, omens, rift
        from bestiary.skin import Skin
        from company.arcanist import Arcanist
        from company.scout import Scout
        from company.vanguard import Vanguard

        moth, scroll = Skin('NightMoth'), Skin('ScrollCensor')
        carapace.wasp(moth, moth=True)
        omens.omen(scroll, kind='censor')
        self.assertIn('Velvet', moth.roles)
        self.assertIn('Linen', scroll.roles)
        choir, shuttle = Skin('ChoirBelow'), Skin('ShuttleCore')
        rift.horror(choir, kind='choir')
        atelier.builder(shuttle, kind='engine')
        self.assertIn('Velvet', choir.roles)
        self.assertIn('Steel', shuttle.roles)
        for borrower in (moth, scroll, choir, shuttle):
            with self.subTest(model=borrower.name):
                self.assertTrue(TEXTILES.isdisjoint(borrower.roles))
        for job in (Scout, Arcanist, Vanguard):
            sewn = uniform(job.FABRICS, job.OWN, job.DYED_PAINT)
            self.assertTrue(sewn.keys().isdisjoint(('book pages', 'scroll', 'plume', 'tower field', 'bow grip')))
        scarf = Skin('DuneUnraveler')
        knots.unweave(scarf, kind='dune')
        self.assertTrue({'WashedLinen', 'Braid', 'Cord'}.issubset(scarf.roles))
        self.assertEqual(Scout.FABRICS['scarf'].name, 'WashedLinen')

    def test_anatomy_borrows_dye_without_the_garment(self):
        from bestiary import vanguard
        from bestiary.skin import Skin

        for kind, coat in [('harpy', 'Feather'), ('merfolk', 'Scales'), ('wendigo', 'Fur')]:
            with self.subTest(kind=kind):
                mesh = Skin(kind)
                vanguard.fighter(mesh, kind)
                self.assertIn(coat, set(mesh.roles))
                self.assertIn('MilledWool', set(mesh.roles))
                # The merfolk shield still carries the original wool field.
                wool = sum(len(face) - 2 for face in mesh.faces if mesh.roles[face[0]] == 'Wool')
                self.assertEqual(wool, 34 if kind == 'merfolk' else 0)
                self.assertIn('Skin', set(mesh.roles))
                if kind == 'harpy':
                    self.assertIn('Horn', set(mesh.roles))

        # The auxiliary wing's membrane stays skin even with a wool dye.
        mesh = Skin('imp')
        vanguard.fighter(mesh, 'imp')
        wing = {i for (key, weight), indices in mesh.influences.items()
                if key.startswith(('Flight', 'Wrist', 'Fan')) for i in indices}
        self.assertTrue(wing)
        self.assertNotIn('Wool', {mesh.roles[i] for i in wing})
        self.assertIn('Skin', {mesh.roles[i] for i in wing})

    def test_loom_fittings_do_not_inherit_the_thread(self):
        from bestiary import finales, knots, silk
        from bestiary.skin import Skin

        for build, kind, dress in [(knots.unweave, 'bare', finales.threadbare),
                                   (knots.unweave, 'frayed', finales.frayed),
                                   (silk.spinner, 'eternal', finales.spindle),
                                   (silk.spinner, 'master', finales.endless),
                                   (silk.spinner, 'final', finales.passage)]:
            with self.subTest(kind=kind):
                mesh = Skin(kind)
                finales.make(mesh, lambda m: build(m, kind), dress)
                roles = set(mesh.roles)
                self.assertFalse(roles & {'Linen', 'Wool'}, roles)
                self.assertTrue({'Rune', 'Crystal', 'Gold'} <= roles, roles)
                if kind in ('eternal', 'final', 'frayed'):
                    self.assertIn('Bronze', roles)
                self.assertTrue(roles & {'Braid', 'WashedLinen', 'MilledWool', 'Satin'}, roles)

    def test_crawler_palette_cannot_repaint_its_shell_as_bone(self):
        from bestiary import rift
        from bestiary.skin import Skin

        for kind in ('crystal', 'rim'):
            crawler = Skin(kind)
            rift.horror(crawler, kind)
            self.assertTrue({'Chitin', 'Bone', 'Rune'}.issubset(crawler.roles))
            # Reusing ivory on the whole body used to silently select Bone.
            palette = rift.RIFTS[kind]
            with patch.dict(rift.RIFTS, {kind: (palette[3], *palette[1:])}):
                with self.assertRaisesRegex(ValueError, 'Chitin.*Bone|Bone.*Chitin'):
                    rift.horror(Skin(kind), kind)

    def test_shared_dye_keeps_bone_and_shell_dark_beside_a_rune(self):
        from bestiary.skin import Coat, Skin, V

        def samples(folder, glow):
            studio.clean()
            strip = Skin('Carving')
            # Same tint on the shell, tooth and engraving. A light can fade
            # within its own face, even where two roles share the same point.
            for x, (role, emission) in enumerate((('Chitin', 0.), ('Rune', glow), ('Rune', glow / 2), ('Bone', 0.))):
                for z in (0, 12):
                    strip.vertex(V((x * 12, 0, z)), Coat(role, (0xd6b386, .7, 0., emission)), 'Root')
            strip.faces.extend([(0, 2, 3, 1), (2, 4, 5, 3), (6, 7, 5, 4)])
            strip.export(folder, 0)
            return read(folder / 'Carving.fbx')

        with TemporaryDirectory() as work:
            for glow in (0., .35, 1.2):
                _, light, _, _, dye = samples(Path(work), glow)
                np.testing.assert_allclose(dye[:, 3] * 255, np.repeat([FINISH[role][0] for role in
                                                                      ('Chitin', 'Rune', 'Bone')], 4), atol=1.e-5)
                np.testing.assert_allclose(light[:, 0], [0.] * 4 + [glow, glow / 2, glow / 2, glow] + [0.] * 4)

    def test_a_ribbon_turns_the_weave_without_changing_the_metal_next_to_it(self):
        from bestiary.skin import Skin, V, GOLD
        from bestiary.vanguard_sculpt import mix

        def ribbon(folder, cut):
            studio.clean()
            strip = Skin('Ribbon')
            cloth = mix(Textile(cut, 0x5a83c9), 0x777777, .2)
            for index, point in enumerate(POINTS):
                strip.vertex(V(point), cloth if index == 0 else GOLD, 'Root')
            # Both triangles use the same two seam vertices. The first
            # corner of each face selects its material and its projection.
            strip.faces.extend([(0, 1, 2), (3, 2, 1)])
            strip.export(folder, 0)
            return read(folder / 'Ribbon.fbx')

        with TemporaryDirectory() as work:
            a, b, c, d, dye = ribbon(Path(work), 'Satin')
            textile = b[:, 1] > 1
            textile &= a[:, 1] > .9
            self.assertEqual(textile.sum(), 3)
            for axis in ('x', 'y'):
                cut = Fabric('Satin', scale=.83, wear=.5, axis=axis)
                changed = ribbon(Path(work), cut)
                for before, after in zip((a, b, c, d), changed):
                    np.testing.assert_array_equal(before[~textile], after[~textile])
                surface, light, xy, z, tint = changed
                np.testing.assert_array_equal(tint, dye)
                np.testing.assert_allclose(surface[textile, 0], a[textile, 0] - .05, atol=1e-6)
                np.testing.assert_allclose(light[textile, 1], 1 + cut.width)
                np.testing.assert_allclose(z[textile, 0], (1 - c[:, 1] if axis == 'x' else c[:, 0])[textile])
                np.testing.assert_allclose((1 - xy[:, 1] if axis == 'x' else xy[:, 0])[textile], d[textile, 0])

    def test_a_ribbon_does_not_turn_its_metal_or_crystal_into_a_textile(self):
        from bestiary import shuttlework
        from bestiary.silk import DYES, loom_finishes
        from bestiary.skin import Skin, V

        for dye, _, rim, light in DYES:
            for enamel in (False, True):
                strip = Skin('Selvage')
                strip.substrate = 'Linen'
                loom_finishes(strip)
                colour = shuttlework.enamel(dye) if enamel else dye
                rim_role = strip.material(rim)
                shuttlework.streamer(strip, 'Root', [V((0, 0, 7)), V((0, 0, 1))],
                                     [3., 3.], 1, colour, rim, light)
                # Every course starts with the same underside, rim, raised
                # highlight and selvage. The inlaid strip is a separate face.
                self.assertEqual(strip.roles[1], rim_role)
                self.assertEqual(strip.roles[2], 'Gold')
                if enamel:
                    self.assertTrue(TEXTILES.isdisjoint(strip.roles))
                    # Legacy Linen is also the fallback for an unmarked
                    # colour. Check the turned underside and highlight
                    # on both sides of the transverse metal stripe.
                    for start in range(0, len(strip.roles), 14):
                        stripe = rim_role if start == 0 else 'Crystal'
                        self.assertEqual(strip.roles[start:start + 14], [
                            'Crystal', rim_role, 'Gold', 'Crystal', *([stripe] * 4),
                            'Crystal', rim_role, 'Rune', rim_role, 'Crystal', 'Crystal'])
                else:
                    self.assertIn('Satin', strip.roles)
                    self.assertIn('Braid', strip.roles)

    def test_the_threadbare_finale_replaces_part_of_a_ribbon_with_crystal(self):
        from bestiary import finales, knots
        from bestiary.skin import Skin

        studio.clean()
        figure = Skin('Threadbare')
        finales.make(figure, lambda m: knots.unweave(m, kind='bare'), finales.threadbare)
        self.assertIn('Crystal', figure.roles)
        self.assertIn('WashedLinen', figure.roles)
        with TemporaryDirectory() as work:
            figure.export(Path(work), 0)
            _, light, _, _, _ = read(Path(work) / 'Threadbare.fbx')
            for name in ('Crystal', 'WashedLinen'):
                self.assertTrue(np.isclose(light[:, 1], 1 + FINISH[name][1]).any())

    def test_unknown_and_missing_finishes_fail(self):
        with self.assertRaises(ValueError):
            props.panel(Model('Banner'), POINTS.reshape(2, 2, 3), fabric=None, dye=POINTS)
        with self.assertRaises(ValueError):
            mason.Textile(0xabcdef, fabric='Painted')
        with self.assertRaises(ValueError):
            Textile('Wool', 0xabcdef)
        for repeat, selector in ((0., 35), (-18., 0), (-18., 31), (-18., Fabric('Canvas').selector + .25)):
            with self.assertRaises(ValueError):
                check_selectors('Unfinished', np.array([repeat]), np.array([selector]), roles=TEXTILES)


if __name__ == '__main__':
    result = unittest.main(argv=[__file__], exit=False)
    if not result.result.wasSuccessful():
        raise RuntimeError('Fabric export check failed')
    print('Verified shared canvas, dye zones and missing finish errors')
