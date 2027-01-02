"""Exercise the editor rules without loading Unreal or generated assets."""
from contextlib import contextmanager
from pathlib import Path
import runpy
import sys
import tempfile
from types import SimpleNamespace
import unittest
from unittest.mock import Mock, patch

import check_assets
import deep_set

INIT = Path(__file__).resolve().parents[1] / "Content/Python/init_unreal.py"
CVAR = "AssetReferencingPolicy.CheckForMissingHardRefs 1"
MOTION_PACKAGES = {f'/Game/Motion/Hero{action}' for action in ('Walk', 'Idle', 'Guard', 'Cut', 'Rise', 'Cross', 'Thrust')}
MOTION_PACKAGES.update(('/Game/Motion/FieldBoarStrike', '/Game/Motion/GrassHareStrike'))
HEADS = {'/Game/Aspen/Heads/SK_AspenMainHead': 'Quinn', '/Game/Rowan/Heads/SK_RowanHead': 'Manny'}


class Asset:
    def __init__(self, package, **properties):
        self.get_path_name = lambda: f"{package}.{package.split('/')[-1]}"
        self.__dict__.update(properties)

    def get_editor_property(self, name):
        return getattr(self, name)


class Material(Asset):
    pass


class Call(Asset):
    def __init__(self, name, **inputs):
        super().__init__('/Node', material_function=Asset('/Game/Functions/' + name), inputs=inputs)


class UV(Asset):
    def __init__(self, index):
        super().__init__('/UV', coordinate_index=index)


class Mask(Asset):
    def __init__(self, index, channel='g'):
        super().__init__('/Mask', inputs={'': (UV(index), '')}, **{c: c == channel for c in 'rgba'})


class Vector(Asset):
    def __init__(self, name, index):
        super().__init__('/Vector', parameter_name=name, primitive_data_index=index, use_custom_primitive_data=True)


class Scalar(Asset):
    pass


class WorldPosition(Asset):
    pass


class Transform(Asset):
    pass


class Custom(Asset):
    pass


class PreviousFrameSwitch(Asset):
    pass


class Append(Asset):
    pass


def surface(name, **properties):
    """Model the editor's saved wires, including multiple outputs from one node."""
    packed = name in ('M_Deep', 'M_DeepWorks', 'M_Company', 'M_Hide')
    source = (Asset('/Data'), '')
    role = Call('MF_PackedRole', Rest=source, Code=(Mask(3), ''), Repeat=(Mask(1), '')) if packed else Call('MF_VertexRole')
    finish = Call('MF_Finish', Dye=source, Finish=(UV(0), ''), Light=(UV(1), ''), Amount=source,
                  Role=(role, 'Role'), Rest=(role, 'Rest'))
    if name in ('M_Company', 'M_Hide'):
        role.inputs['Rest'] = Append('/Rest', inputs={'A': (UV(2), ''), 'B': (Mask(3, 'r'), '')}), ''
    if name == 'M_Company':
        finish.inputs['Dye'] = Asset('/Dye', inputs={'A': (Vector('Hair', 0), ''), 'B': (Vector('Cloth', 4), '')}), ''
    if name in ('M_Deep', 'M_DeepWorks'):
        role.inputs['Rest'] = Transform('/Local', inputs={'': (WorldPosition('/World'), '')},
                                        transform_source_type='TRANSFORMPOSSOURCE_WORLD',
                                        transform_type='TRANSFORMPOSSOURCE_LOCAL'), ''
    outputs = {key: (finish, value) for key, value in (
        ('MP_BASE_COLOR', 'BaseColor'), ('MP_ROUGHNESS', 'Roughness'), ('MP_METALLIC', 'Metallic'),
        ('MP_SPECULAR', 'Specular'), ('MP_NORMAL', 'Normal'), ('MP_AMBIENT_OCCLUSION', 'AmbientOcclusion'))}
    if name in ('M_Vision', 'M_Verge'):
        times = {'Current Frame': (Scalar('/Now', parameter_name='BreezeSeconds'), ''),
                 'Previous Frame': (Scalar('/Then', parameter_name='PreviousBreezeSeconds'), '')}
        clock = PreviousFrameSwitch('/Switch', inputs=times)
        wind = Custom('/Wind', inputs={'Seconds': (clock, '')})
        if name == 'M_Vision':
            wind = Transform('/World', inputs={'': (wind, '')})
        outputs['MP_WORLD_POSITION_OFFSET'] = wind, ''
    if name in ('M_Vision', 'M_Hide', 'M_Squall'):
        wear = Append('/Join', inputs=dict(A=(finish, 'BaseColor'), B=(finish, 'Roughness')))
        cover = Custom('/Growth', inputs=dict(Paint=(wear, ''), Relief=(finish, 'Normal')))
        outputs['MP_BASE_COLOR'] = cover, 'Base'
    if name in ('M_Hide', 'M_Squall'):
        outputs.update(MP_ROUGHNESS=(cover, 'Rough'), MP_NORMAL=(cover, 'Normal'))
    if name == 'M_Deep':
        relief = dict(Tilted=(finish, 'Normal'), Gradient=(finish, 'Gradient'),
                      Strokes=(finish, 'Strokes'), Reach=(finish, 'Reach'))
        relief['StoneRelief'] = Scalar('/Relief', parameter_name='StoneRelief', primitive_data_index=0,
                                      use_custom_primitive_data=True, default_value=0.), ''
        outputs['MP_NORMAL'] = Custom('/Vault', inputs=relief), ''
    return Material('/Game/' + name, shading_model='MSM_TWO_SIDED_FOLIAGE' if name == 'M_Hide' else 'MSM_DEFAULT_LIT', tangent_space_normal=name != 'M_Deep',
                    outputs=outputs, **properties)


class Texture2D(Asset):
    pass


class Texture2DArray(Asset):
    pass


class StaticMesh(Asset):
    def __init__(self, package, *slots, channels=4, traced=True, paint=None):
        super().__init__(package, channels=channels, support_ray_tracing=traced,
                         static_materials=[SimpleNamespace(material_slot_name=name, material_interface=paint)
                                           for name in slots])

    def get_num_tex_coords(self, lod):
        return self.channels if lod == 0 else None


class SkeletalMesh(Asset):
    pass


class AnimSequence(Asset):
    def __init__(self, name, **properties):
        super().__init__("/Game/Motion/" + name, **properties)
        self.get_name = lambda: name


class NiagaraSystem(Asset):
    pass


class World(Asset):
    pass


class Rule:
    def __init__(self, name):
        self.asset_name = name


class Light:
    pass


class PostProcessVolume(Light):
    pass


def constants(names):
    return SimpleNamespace(**{name: name for name in names.split()})


def fake_unreal():
    def identity(**kwargs):
        return lambda value: value

    def named(name):
        return lambda asset: getattr(asset, name)

    unreal = SimpleNamespace(uclass=identity, ufunction=identity, EditorValidatorBase=object)
    unreal.FinishSurvey = SimpleNamespace(check_figure=Mock(return_value=''), check_fragment=Mock(return_value=''))
    for kind in (Material, Texture2D, Texture2DArray, StaticMesh, SkeletalMesh, AnimSequence, NiagaraSystem, World,
                 Light, PostProcessVolume):
        setattr(unreal, kind.__name__, kind)
    unreal.DataValidationResult = constants("VALID INVALID NOT_VALIDATED")
    unreal.TextureCompressionSettings = constants("TC_MASKS TC_BC7 TC_EDITOR_ICON")
    unreal.TextureMipGenSettings = constants("TMGS_SIMPLE_AVERAGE")
    unreal.MaterialUsage = constants("MATUSAGE_SKELETAL_MESH MATUSAGE_NIAGARA_MESH_PARTICLES")
    unreal.ComponentMobility = constants("STATIC STATIONARY MOVABLE")
    unreal.DynamicGlobalIlluminationMethod = constants("LUMEN SCREEN_SPACE")
    unreal.MaterialShadingModel = constants("MSM_DEFAULT_LIT MSM_UNLIT MSM_TWO_SIDED_FOLIAGE")
    unreal.MaterialProperty = constants("MP_BASE_COLOR MP_ROUGHNESS MP_METALLIC MP_SPECULAR MP_NORMAL MP_AMBIENT_OCCLUSION MP_WORLD_POSITION_OFFSET")
    unreal.MaterialExpressionMaterialFunctionCall = Call
    unreal.MaterialExpressionTextureCoordinate = UV
    unreal.MaterialExpressionComponentMask = Mask
    unreal.MaterialExpressionVectorParameter = Vector
    unreal.MaterialExpressionScalarParameter = Scalar
    unreal.MaterialExpressionTransform = Transform
    unreal.MaterialExpressionPreviousFrameSwitch = PreviousFrameSwitch
    unreal.MaterialExpressionTransformPosition = Transform
    unreal.MaterialExpressionWorldPosition = WorldPosition
    unreal.MaterialPositionTransformSource = constants('TRANSFORMPOSSOURCE_WORLD TRANSFORMPOSSOURCE_LOCAL')
    unreal.MaterialExpressionCustom = Custom
    unreal.MaterialExpressionAppendVector = Append
    unreal.MaterialEditingLibrary = SimpleNamespace(
        get_material_property_input_node=lambda m, prop: m.outputs.get(prop, (None, ''))[0],
        get_material_property_input_node_output_name=lambda m, prop: m.outputs.get(prop, (None, ''))[1],
        get_material_expression_input_names=lambda n: list(n.inputs),
        get_inputs_for_material_expression=lambda m, n: [v for v, pin in n.inputs.values()],
        get_input_node_output_names_for_material_expression=lambda n: [pin for v, pin in n.inputs.values()],
        get_scalar_parameter_names=named("scalars"), get_vector_parameter_names=named("vectors"),
        has_material_usage=lambda asset, usage: usage in asset.usages)
    unreal.RawCurveTrackTypes = SimpleNamespace(RCT_FLOAT=0)
    unreal.AdditiveAnimationType = constants('AAT_NONE AAT_LOCAL_SPACE_BASE AAT_ROTATION_OFFSET_MESH_SPACE')
    unreal.AnimationLibrary = SimpleNamespace(
        get_animation_curve_names=lambda clip, kind: clip.curves,
        get_num_frames=named("frames"), get_sequence_length=named("seconds"),
        get_animation_sync_markers=named("markers"),
        is_root_motion_enabled=named("rooted"), get_animation_track_names=named("tracks"))
    unreal.GameplayStatics = SimpleNamespace(get_all_actors_of_class=lambda world, kind: [
        actor for actor in world.actors if type(actor) is kind])
    unreal.SystemLibrary = SimpleNamespace(execute_console_command=Mock())
    unreal.EditorValidatorSubsystem, unreal.SkeletalMeshEditorSubsystem = object(), object()
    unreal.log = Mock()
    subsystem = Mock()
    rigs = SimpleNamespace(list_bones=named("bones"), list_sockets=named("sockets"),
                           list_lo_ds=named("lods"), list_sections=lambda mesh, i: mesh.lods[i].sections)
    unreal.get_editor_subsystem = lambda kind: subsystem if kind is unreal.EditorValidatorSubsystem else rigs
    return unreal, subsystem


@contextmanager
def editor():
    """Start the editor's own script against a fake Unreal, and forget its modules afterwards."""
    unreal, subsystem = fake_unreal()
    with patch.dict(sys.modules, unreal=unreal), patch.object(sys, "path", list(sys.path)):
        sys.modules.pop("validate_scenery", None)
        runpy.run_path(str(INIT))
        yield unreal, subsystem, sys.modules["validate_scenery"]


class RuleTest(unittest.TestCase):
    def setUp(self):
        context = editor()
        self.unreal, self.subsystem, self.rules = context.__enter__()
        self.addCleanup(context.__exit__, None, None, None)
        self.result = self.unreal.DataValidationResult
        self.added = {type(call.args[0]).__name__: call.args[0] for call in self.subsystem.add_validator.call_args_list}
        for rule in self.added.values():
            rule.asset_passes, rule.asset_fails, rule.asset_warning = Mock(), Mock(), Mock()

    def check_asset(self, asset, *errors, warning=None):
        """Exactly one rule claims the asset, and reports everything wrong with it once."""
        rule, = (rule for rule in self.added.values() if rule.can_validate_asset(asset))
        for report in (rule.asset_passes, rule.asset_fails, rule.asset_warning):
            report.reset_mock()
        result = rule.validate_loaded_asset(asset)
        path = asset.get_path_name().rsplit(".", 1)[0]
        if warning:
            rule.asset_warning.assert_called_once()
            self.assertIn(warning, rule.asset_warning.call_args.args[1])
        else:
            rule.asset_warning.assert_not_called()
        if not errors:
            self.assertEqual(result, self.result.VALID)
            rule.asset_passes.assert_called_once_with(asset)
            rule.asset_fails.assert_not_called()
            return
        self.assertEqual(result, self.result.INVALID)
        rule.asset_passes.assert_not_called()
        rule.asset_fails.assert_called_once()
        for detail in (path + " ", *errors):
            self.assertIn(detail, rule.asset_fails.call_args.args[1])

    def ignored(self, *assets):
        for asset in assets:
            self.assertFalse([name for name, rule in self.added.items() if rule.can_validate_asset(asset)],
                             asset.get_path_name())


class RegistrationTest(RuleTest):
    def test_every_rule_and_the_stock_reference_check_are_on(self):
        self.assertEqual(set(self.added), {rule.__name__ for rule in self.rules.RULES})
        self.unreal.SystemLibrary.execute_console_command.assert_called_once_with(None, CVAR)

    def test_game_has_no_editor_validator_subsystem(self):
        unreal = SimpleNamespace(EditorValidatorSubsystem=object(), get_editor_subsystem=Mock(return_value=None))
        with patch.dict(sys.modules, unreal=unreal):
            runpy.run_path(str(INIT))


class SceneryTest(RuleTest):
    def setUp(self):
        super().setUp()
        self.rule = self.added["QuestSceneryValidator"]

    def test_all_scenery_including_cards(self):
        for name in deep_set.names():
            self.assertTrue(self.rule.can_validate_asset(StaticMesh("/Game/Deep/" + name)), name)

    def test_only_direct_scenery_meshes(self):
        for name in ("Aspen", "Rowan"):
            hero = SimpleNamespace(get_path_name=lambda: f"/Game/Figures/{name}.{name}",
                                   materials=["Clothes", "Hands"])
            self.assertFalse(self.rule.can_validate_asset(hero))
        self.assertFalse(self.rule.can_validate_asset(SimpleNamespace(get_path_name=lambda: "/Game/Deep/Other.Other")))
        for folder in ("/Game/Figures", "/Game/DeepOther", "/Game/Deep/Review"):
            self.assertFalse(self.rule.can_validate_asset(StaticMesh(folder + "/DeepCampGround", "A", "B")))

    def test_replacement_reads_current_slots_even_at_same_path(self):
        path = "/Game/Deep/DeepCampGround"
        clean = StaticMesh(path, "Ground")
        self.assertEqual(self.rule.validate_loaded_asset(clean), self.result.VALID)
        self.rule.asset_passes.assert_called_once_with(clean)
        self.rule.asset_fails.assert_not_called()
        for names in (("Ground", "Stray"), ()):
            self.rule.asset_fails.reset_mock()
            mesh = StaticMesh(path, *names)
            self.assertEqual(self.rule.validate_loaded_asset(mesh), self.result.INVALID)
            self.rule.asset_fails.assert_called_once()
            asset, message = self.rule.asset_fails.call_args.args
            self.assertIs(asset, mesh)
            for detail in (path, "slot 0", str(len(names)), *names, "Blender", "reimport"):
                self.assertIn(detail, message)
        self.rule.asset_passes.assert_called_once_with(clean)
        repaired = StaticMesh(path, "Ground")
        self.assertEqual(self.rule.validate_loaded_asset(repaired), self.result.VALID)
        self.rule.asset_passes.assert_called_with(repaired)

    def test_uv_order_channel_and_card_exception(self):
        for count in (4, 5):
            self.check_asset(StaticMesh('/Game/Deep/DeepRoot', 'Root', channels=count))
        self.check_asset(StaticMesh('/Game/Deep/DeepRoot', 'Root', channels=3), '3', 'Order', 'reimport')
        self.check_asset(StaticMesh('/Game/Deep/DeepCard', 'Card', channels=0))
        self.check_asset(StaticMesh('/Game/Deep/DeepCard', 'Card', 'Other', channels=0), 'slot 0')

    def test_parameters_follow_each_material_and_type(self):
        for name, scalars, vectors in (
                ('M_Deep', ['Heat', 'Sleep', 'Front', 'Blaze'], ['Ember']),
                ('M_DeepWorks', ['Heat', 'Stage', 'Drop', 'Rim'], ['Ember']),
                ('M_DeepCard', ['Paint'], ['Glow'])):
            mat = (Material('/Game/M_DeepCard', scalars=scalars, vectors=vectors) if name == 'M_DeepCard'
                   else surface(name, scalars=scalars, vectors=vectors))
            self.check_asset(mat)
            mat.scalars, mat.vectors = vectors, scalars
            self.check_asset(mat, *(f'scalar {key}' for key in scalars),
                             *(f'vector {key}' for key in vectors), 'deep_surface.py')
            mat.scalars = [key.lower() for key in scalars]
            mat.vectors = vectors
            self.check_asset(mat)
        self.ignored(Material('/Game/Review/M_Deep'))

    def test_packed_textures_and_color_exception(self):
        self.ignored(Texture2D('/Game/Review/T_Fieldwork'))
        armory = Texture2D('/Game/T_Armory', srgb=True, compression_settings='TC_EDITOR_ICON')
        self.check_asset(armory)
        armory.srgb = False
        self.check_asset(armory, 'stores color', 'enable sRGB', 'import_armory.py')
        for texture, name, compression in ((Texture2D, 'T_Fieldwork', 'TC_MASKS'), (Texture2D, 'T_Sunbreak', 'TC_MASKS'),
                                           (Texture2DArray, 'T_Grain', 'TC_BC7')):
            asset = texture('/Game/' + name, srgb=False, compression_settings=compression)
            if name == 'T_Grain':
                asset.mip_gen_settings = 'TMGS_SIMPLE_AVERAGE'
            self.check_asset(asset)
            asset.srgb = True
            self.check_asset(asset, 'sRGB', 'reimport')
            asset.srgb = False
            asset.compression_settings = 'Default'
            self.check_asset(asset, compression, 'reimport')
            asset.compression_settings = compression
            if name == 'T_Grain':
                asset.mip_gen_settings = 'None'
                self.check_asset(asset, 'TMGS_SIMPLE_AVERAGE', 'reimport')
                asset.mip_gen_settings = 'TMGS_SIMPLE_AVERAGE'
            self.check_asset(asset)

    def test_scenery_stays_in_ray_traced_lumen(self):
        self.check_asset(StaticMesh('/Game/Deep/DeepRoot', 'Root', traced=False), 'Support Ray Tracing')

    def test_one_result_names_every_repair(self):
        self.check_asset(StaticMesh('/Game/Deep/DeepRoot', 'Root', 'Stray', channels=1, traced=False),
                         'slot 0', 'found 1 channels', 'Support Ray Tracing')


class FinishTest(RuleTest):
    def test_all_saved_parents_must_keep_their_material_channels(self):
        wanted = check_assets.expected()
        for name in ('M_Meadow', 'M_Verge', 'M_Flurry', 'M_Defeat', 'M_Company', 'M_Vision', 'M_Deep', 'M_DeepWorks', 'M_Hide', 'M_Squall'):
            with self.subTest(name=name):
                path = f'/Game/{name}.{name}'
                scalars, vectors = self.rules.PARAMETERS.get(path, ((), ()))
                mat = surface(name, scalars=scalars, vectors=vectors, usages=self.rules.USAGES.get(path, ()))
                self.check_asset(mat)
                self.assertEqual(wanted['/Game/' + name], {check_assets.REFERENCES, 'QuestSceneryValidator'})
                mat.outputs['MP_METALLIC'] = mat.outputs['MP_ROUGHNESS']
                self.check_asset(mat, 'Metallic', 'MF_Finish', 'rebuild')
        self.ignored(Material('/Game/Review/M_Meadow'), Material('/Game/M_Haze'))

    def test_both_wind_graphs_need_the_actual_previous_sample(self):
        for name in ('M_Verge', 'M_Vision'):
            mat = surface(name)
            wind = mat.outputs['MP_WORLD_POSITION_OFFSET'][0]
            if name == 'M_Vision':
                wind = wind.inputs[''][0]
            pins = wind.inputs['Seconds'][0].inputs
            pins['Previous Frame'] = pins['Current Frame']
            self.check_asset(mat, 'PreviousBreezeSeconds')
            wind.inputs['Seconds'] = pins['Current Frame']
            self.check_asset(mat, 'Previous Frame Switch')

    def test_unwired_vision_transform_reports_missing_displacement(self):
        mat = surface('M_Vision')
        mat.outputs['MP_WORLD_POSITION_OFFSET'][0].inputs.clear()
        self.check_asset(mat, 'rooted wind')

    def test_open_and_split_outputs_and_unlit_surfaces(self):
        mat = surface('M_Verge')
        del mat.outputs['MP_NORMAL']
        mat.outputs['MP_BASE_COLOR'] = Call('MF_Finish'), 'BaseColor'
        mat.shading_model = 'MSM_UNLIT'
        self.check_asset(mat, 'BaseColor', 'Normal', 'Default Lit')
        mat = surface('M_Verge')
        del mat.outputs['MP_METALLIC']
        self.check_asset(mat, 'Metallic')
        mat = surface('M_Verge')
        mat.outputs['MP_METALLIC'][0].material_function = Asset('/Game/Review/MF_Finish')
        self.check_asset(mat, 'MF_Finish')

    def test_packed_selectors_and_input_connections(self):
        mat = surface('M_Company', usages=self.rules.USAGES['/Game/M_Company.M_Company'])
        finish = mat.outputs['MP_ROUGHNESS'][0]
        role = finish.inputs['Role'][0]
        role.inputs['Code'][0].r = True
        self.check_asset(mat, 'Code', 'UV3')
        role.inputs['Code'] = role.inputs['Repeat']
        self.check_asset(mat, 'Code', 'UV3')
        role.inputs['Code'] = None, ''
        self.check_asset(mat, 'Code', 'MF_PackedRole')
        role.material_function = Asset('/Game/Functions/MF_VertexRole')
        finish.inputs['Light'] = None, ''
        self.check_asset(mat, 'Light', 'MF_PackedRole')
        mat = surface('M_Verge')
        finish = mat.outputs['MP_NORMAL'][0]
        finish.inputs['Finish'] = finish.inputs['Light']
        self.check_asset(mat, 'Finish', 'UV0')
        finish.inputs['Role'] = finish.inputs['Rest']
        self.check_asset(mat, 'Role', 'MF_VertexRole')

    def test_personal_dyes_must_reach_the_finish_from_separate_slots(self):
        mat = surface('M_Company', usages=self.rules.USAGES['/Game/M_Company.M_Company'])
        dye = mat.outputs['MP_METALLIC'][0].inputs['Dye'][0]
        hair, cloth = (v for v, pin in dye.inputs.values())
        hair.primitive_data_index, cloth.primitive_data_index = 4, 0
        self.check_asset(mat, 'Hair', 'Cloth')
        hair.primitive_data_index, cloth.primitive_data_index = 0, 4
        cloth.use_custom_primitive_data = False
        self.check_asset(mat, 'Cloth')
        dye.inputs['B'] = None, ''
        self.check_asset(mat, 'Cloth')

    def test_stone_relief_requires_opt_in_on_slot_zero(self):
        mat = surface('M_Deep', scalars=['Heat', 'Sleep', 'Front', 'Blaze'], vectors=['Ember'])
        relief = mat.outputs['MP_NORMAL'][0].inputs['StoneRelief'][0]
        for prop, wrong in [('default_value', 1.), ('primitive_data_index', 2), ('use_custom_primitive_data', False)]:
            with patch.object(relief, prop, wrong):
                self.check_asset(mat, 'StoneRelief')

    def test_packed_grain_stays_on_its_resting_shape(self):
        for name in ('M_Company', 'M_Hide', 'M_Deep', 'M_DeepWorks'):
            path = f'/Game/{name}.{name}'
            scalars, vectors = self.rules.PARAMETERS.get(path, ((), ()))
            mat = surface(name, scalars=scalars, vectors=vectors, usages=self.rules.USAGES.get(path, ()))
            role = mat.outputs['MP_METALLIC'][0].inputs['Role'][0]
            rest = role.inputs['Rest'][0]
            if isinstance(rest, Append):
                rest.inputs['B'] = Mask(3), ''
                self.check_asset(mat, 'Rest')
                rest.inputs.update(A=(UV(0), ''), B=(Mask(3, 'r'), ''))
            else:
                rest.transform_type = 'TRANSFORMPOSSOURCE_WORLD'
                self.check_asset(mat, 'Rest')
                role.inputs['Rest'] = WorldPosition('/World'), ''
            self.check_asset(mat, 'Rest')

    def test_vision_hide_and_deep_still_use_the_same_finish(self):
        mat = surface('M_Vision')
        paint = mat.outputs['MP_BASE_COLOR'][0].inputs['Paint'][0]
        paint.inputs['A'] = paint.inputs['B']
        self.check_asset(mat, 'BaseColor')
        usages = self.rules.USAGES['/Game/M_Hide.M_Hide']
        mat = surface('M_Hide', usages=usages)
        mat.outputs['MP_BASE_COLOR'][0].inputs['Relief'] = None, ''
        self.check_asset(mat, 'Relief', 'vision.py')
        mat = surface('M_Hide', usages=usages)
        mat.outputs['MP_ROUGHNESS'] = mat.outputs['MP_METALLIC'][0], 'Roughness'
        mat.shading_model = 'MSM_DEFAULT_LIT'
        self.check_asset(mat, 'Paint', 'Two Sided Foliage')
        mat = surface('M_Deep', scalars=['Heat', 'Sleep', 'Front', 'Blaze'], vectors=['Ember'])
        normal = mat.outputs['MP_NORMAL'][0]
        normal.inputs['Tilted'] = normal.inputs['Gradient']
        mat.tangent_space_normal = True
        self.check_asset(mat, 'Normal', 'world')


class EffectTest(RuleTest):
    def test_materials_keep_the_usages_that_a_cooked_game_needs(self):
        for path, usages in self.rules.USAGES.items():
            name = path.split('.')[1]
            mat = Material(path.split('.')[0], usages=usages) if name in ('M_Flame', 'M_Smoke', 'M_Whitecaps') else surface(name, usages=usages)
            self.check_asset(mat)
            mat.usages = usages[1:]
            self.check_asset(mat, usages[0], 'vision.py' if path.endswith(('M_Flame', 'M_Smoke', 'M_Whitecaps', 'M_Hide', 'M_Squall')) else 'material.py')

    def test_only_the_cinder_trail_and_plume_cards_use_fire(self):
        fire = Material('/Game/M_Flame')
        paint = Material('/Game/M_Meadow')
        for name in ('SM_Cinder1', 'SM_Cinder2', 'SM_Plume0', 'SM_Plume1'):
            path = f'/Game/Impacts/{name}'
            self.check_asset(StaticMesh(path, 'Dye', paint=fire))
            self.check_asset(StaticMesh(path, 'Dye', paint=paint), 'must use only M_Flame')
        self.check_asset(StaticMesh('/Game/Impacts/SM_Cinder0', 'Dye', paint=fire), 'must use only M_Meadow')
        self.check_asset(Material('/Game/M_Flame', usages=()), 'MATUSAGE_NIAGARA_MESH_PARTICLES', 'vision.py')

    def test_solid_fragments_need_real_finishes_even_with_the_right_material(self):
        check = self.unreal.FinishSurvey.check_fragment
        check.return_value = "has unexpected paint at LOD 0 triangle 2"
        for name in ('SM_Crystal0', 'SM_Crystal4', 'SM_Crystal6', 'SM_Drift7', 'SM_Drift8', 'SM_Clod0', 'SM_Clod1'):
            paint = 'M_Flurry' if name.startswith('SM_Drift') else 'M_Meadow'
            mesh = StaticMesh('/Game/Impacts/' + name, 'Dye', paint=Material('/Game/' + paint))
            self.check_asset(mesh, 'unexpected paint at LOD 0 triangle 2', 'BuildImpacts.cpp')
            check.assert_called_with(mesh)
        self.check_asset(StaticMesh('/Game/Impacts/SM_Drift5', 'Dye', paint=Material('/Game/M_Flurry')))

    def test_whitecaps_use_the_particle_version_of_thrown_water(self):
        path = '/Game/Impacts/SM_Whitecaps0'
        self.check_asset(StaticMesh(path, 'Dye', paint=Material('/Game/M_Whitecaps')))
        self.check_asset(StaticMesh(path, 'Dye', paint=Material('/Game/M_Spume')), 'must use only M_Whitecaps')

    def test_only_dust_uses_smoke(self):
        smoke = Material('/Game/M_Smoke')
        self.check_asset(StaticMesh('/Game/Impacts/SM_Dust', 'Dye', paint=smoke))
        for index, expected in enumerate(('M_Smoke', 'M_Haze')):
            path = f'/Game/Impacts/SM_Vent{index}'
            self.check_asset(StaticMesh(path, 'Dye', paint=Material('/Game/' + expected)))
            self.check_asset(StaticMesh(path, 'Dye', paint=Material('/Game/M_Meadow')), 'must use only ' + expected)
        self.check_asset(StaticMesh('/Game/Impacts/SM_Dust', 'Dye', paint=Material('/Game/M_Meadow')), 'must use only M_Smoke')
        self.check_asset(StaticMesh('/Game/Impacts/SM_Clod0', 'Dye', paint=smoke), 'must use only M_Meadow')
        self.check_asset(Material('/Game/M_Smoke', usages=()), 'MATUSAGE_NIAGARA_MESH_PARTICLES', 'vision.py')

    def test_particles_use_the_painted_material(self):
        paint = Material('/Game/M_Meadow')
        for name in ('Drift4', 'Drift5', 'Drift6', 'Drift7', 'Drift8', 'Shore0', 'Shore1', 'GaleRain0'):
            path = f'/Game/Impacts/SM_{name}'
            self.check_asset(StaticMesh(path, 'Dye', paint=Material('/Game/M_Flurry')))
            self.check_asset(StaticMesh(path, 'Dye', paint=paint), 'must use only M_Flurry')
        self.check_asset(StaticMesh('/Game/Impacts/SM_Chip0', 'Chip', paint=paint))
        for mesh in (StaticMesh('/Game/Impacts/SM_Chip0', 'Chip'),
                     StaticMesh('/Game/Impacts/SM_Chip0', 'Chip', paint=Material('/Engine/WorldGridMaterial')),
                     StaticMesh('/Game/Impacts/SM_Chip0')):
            self.check_asset(mesh, 'must use only M_Meadow', 'BuildImpacts.cpp')

    def test_a_system_may_disable_some_emitters_but_not_all(self):
        def system(*enabled):
            return NiagaraSystem('/Game/Impacts/NS_Spray', emitter_handles=[
                SimpleNamespace(export_text=lambda on=on: f'(bIsEnabled={on})') for on in enabled])
        self.check_asset(system(True))
        self.check_asset(system(False, True))
        self.check_asset(system(False), 'no enabled emitter')
        self.check_asset(system(), 'no enabled emitter')


def bone(name, parent, at=(0, 0, 0), scale=1):
    def vector(x, y, z):
        return SimpleNamespace(x=x, y=y, z=z)
    return SimpleNamespace(name=name, parent_name=parent,
                           local_transform=SimpleNamespace(scale3d=vector(scale, scale, scale)),
                           component_transform=SimpleNamespace(translation=vector(*at),
                                                               rotation=SimpleNamespace(x=0, y=0, z=0, w=1)))


class FigureTest(RuleTest):
    def hero(self, slots=('Clothes', 'Hands_001'), traced=True, body='Rowan', **parents):
        bones = {**self.rules.HERO_BONES, **parents}
        marks = self.rules.landmarks.HEROES[body]

        def joint(name, parent):
            x, y, z = marks.get(name, (0, 0, 0))
            return bone(name, parent, (y, -x, z))

        helmet = SimpleNamespace(name='Helmet', bone_name='Head', is_on_skeleton=True, force_always_animated=True,
                                 relative_location=SimpleNamespace(x=0, y=0, z=0),
                                 relative_rotation=SimpleNamespace(pitch=0, yaw=0, roll=0),
                                 relative_scale=SimpleNamespace(x=1, y=1, z=1))
        return SkeletalMesh('/Game/Figures/' + body, support_ray_tracing=traced, sockets=[helmet],
                            bones=[joint(*pair) for pair in bones.items() if pair[1] != 'gone'],
                            materials=[SimpleNamespace(material_slot_name=name) for name in slots])

    def test_imported_landmarks_follow_the_equipped_mesh(self):
        for body in self.rules.landmarks.HEROES:
            hero = self.hero(body=body)
            self.check_asset(hero)
            marks = self.rules.landmarks.HEROES[body]
            self.assertEqual(marks.keys(), self.rules.landmarks.HERO_PARENTS.keys())
            for item in hero.bones:
                if item.name in marks:
                    with self.subTest(body=body, name=item.name):
                        point = item.component_transform.translation
                        point.z += .011
                        self.check_asset(hero, body + '/' + item.name, 'expected', 'observed', 'reimport')
                        point.z -= .011
            self.check_asset(hero)

    def test_imported_axes_units_and_tolerance(self):
        for body in self.rules.landmarks.HEROES:
            hero = self.hero(body=body)
            joints = {item.name: item.component_transform.translation for item in hero.bones}
            joints['Grip'].z += .009
            self.check_asset(hero)
            joints['Grip'].y *= -1
            self.check_asset(hero, body + '/Grip', 'FBX axes')
            joints['Grip'].y *= -1
            joints['Head'].z *= 100
            self.check_asset(hero, body + '/Head', 'Blender units')

    def test_helmet_owner_bone_and_lod(self):
        for body in self.rules.landmarks.HEROES:
            for change, reason in ((dict(is_on_skeleton=False), 'mesh on Head'), (dict(bone_name='Neck'), 'on Neck'),
                                   (dict(force_always_animated=False), 'always animated False')):
                with self.subTest(body=body, change=change):
                    hero = self.hero(body=body)
                    vars(hero.sockets[0]).update(change)
                    self.check_asset(hero, body + '/Helmet', 'expected', 'observed', reason)
            hero.sockets.append(SimpleNamespace(name='hElMeT', bone_name='Head'))
            self.check_asset(hero, body + '/Helmet', 'observed 2')
            hero.sockets.clear()
            self.check_asset(hero, body + '/Helmet', 'observed 0')
            hero.bones.append(bone('Helmet', 'Head'))
            self.check_asset(hero, body + '/Helmet', 'observed a bone')

    def test_helmet_offset_rotation_and_scale_are_not_applied_twice(self):
        for body in self.rules.landmarks.HEROES:
            for field, axis, changed in (('location', 'z', 1), ('rotation', 'yaw', 90),
                                         ('scale', 'y', 100), ('scale', 'x', float('nan'))):
                with self.subTest(body=body, field=field, axis=axis):
                    hero = self.hero(body=body)
                    setattr(getattr(hero.sockets[0], 'relative_' + field), axis, changed)
                    self.check_asset(hero, body + '/Helmet', field, 'expected', 'observed')

    def test_socket_cannot_override_a_bone_name(self):
        for body in self.rules.landmarks.HEROES:
            hero = self.hero(body=body)
            hero.sockets.append(SimpleNamespace(name='gRiP', bone_name='Chest'))
            self.check_asset(hero, body + '/gRiP', 'expected a bone', 'socket on Chest')

    def monster(self, *slots, package='/Game/Figures/GrassHare', at=(-100, 0, 0), scale=1, without=None):
        return SkeletalMesh(package, support_ray_tracing=True,
                            bones=[item for item in (bone('body', 'None', scale=scale), bone('Impact', 'body'),
                                                     bone('Forward', 'body', at)) if item.name != without],
                            materials=[SimpleNamespace(material_slot_name=name) for name in slots or ('Skin',)])

    def test_heroes_keep_bones_parents_and_glove_sections(self):
        self.check_asset(self.hero())
        self.check_asset(self.hero(Grip='gone'), 'missing the bones Grip', 'Blender rig')
        self.check_asset(self.hero(Grip='Chest'), 'hangs Grip from Chest instead of Forearm')
        for slots in (('Hands', 'Clothes'), ('Clothes',), ('Clothes', 'Hands', 'Spare')):
            self.check_asset(self.hero(slots), 'bare hands in slot 1')
        self.check_asset(self.hero(traced=False), 'Support Ray Tracing')

    def test_unreal_may_return_another_spelling_of_a_bone(self):
        self.check_asset(self.monster())

    def test_only_people_allow_legacy_paint(self):
        check = self.unreal.FinishSurvey.check_figure
        for mesh, legacy in ((self.hero(), True), (self.monster(package='/Game/Figures/MercVanguardCommonOne'), True),
                             (self.monster(), False), (self.monster(package='/Game/Legends/StormLeviathan'), False)):
            self.check_asset(mesh)
            check.assert_called_with(mesh, legacy)
        check.return_value = 'has mixed finishes at LOD 0 triangle 17'
        self.check_asset(self.hero(), 'mixed finishes', 'LOD 0 triangle 17', 'reimport')
        self.check_asset(self.monster(), 'mixed finishes', 'LOD 0 triangle 17', 'reimport')

    def test_figures_keep_aim_impact_scale_and_paint(self):
        self.check_asset(self.monster(package='/Game/Legends/StormLeviathan'))
        self.check_asset(self.monster(without='Impact'), 'missing the bones Impact')
        self.check_asset(self.monster(at=(100, 0, 0)), 'faces the wrong way', '100, 0, 0')
        self.check_asset(self.monster(scale=.01), 'scales the bones body')
        bare = self.monster()
        bare.materials = []
        self.check_asset(bare, 'no material slot')

    def test_a_person_in_a_scene_needs_joints_and_no_target(self):
        def person(**changes):
            bones = {name: parent or 'Root' for name, parent in self.rules.PERSON_BONES.items()} | changes
            return SkeletalMesh('/Game/Figures/Captain', support_ray_tracing=True,
                                bones=[bone(*pair) for pair in bones.items() if pair[1] != 'gone'],
                                materials=[SimpleNamespace(material_slot_name='Skin')])
        captain = person()
        self.check_asset(captain)
        self.unreal.FinishSurvey.check_figure.assert_called_with(captain, True)
        self.check_asset(person(HandL='gone'), 'missing the bones HandL', 'Blender rig')
        self.check_asset(person(HandR='ArmR'), 'hangs HandR from ArmR instead of ForearmR')

    def test_a_spare_slot_is_a_review_and_not_a_failure(self):
        self.check_asset(self.monster('Skin', 'Spare'), warning='2 material slots')
        self.check_asset(self.monster('Skin', 'Spare', without='Impact'), 'Impact', warning='2 material slots')

    def test_only_generated_figures(self):
        self.ignored(self.monster(package='/Game/Review/GrassHare'), self.monster(package='/Game/Deep/DeepRoot'))


class HeadTest(RuleTest):
    def pair(self, path):
        body = HEADS[path]
        suit = f'{self.rules.MESHES}/SKM_{body}_Simple'
        skeleton = Asset(self.rules.MESHES + '/SK_Mannequin')

        def mesh(package):
            bones = [bone('root', 'None'), bone('head', 'neck_02', (1, 2, 160 if body == 'Quinn' else 172)),
                     bone('hand_r', 'lowerarm_r', (30, -42, 80)), bone('neck_02', 'root'), bone('lowerarm_r', 'root')]
            bones += [bone(f'joint_{i}', 'root') for i in range(89 - len(bones))]
            return SkeletalMesh(package, skeleton=skeleton, bones=bones, sockets=[])

        leader = mesh(suit)
        self.unreal.load_asset = {suit: leader}.get
        head = mesh(path)
        head.materials = [SimpleNamespace(material_slot_name=name, material_interface=paint)
                          for name, paint in [('Portrait', 'Face'), ('Iris', 'Eye'), ('Locks', 'Hair'), ('Features', 'Hair')]]
        head.lods = [SimpleNamespace(index=i, sections=[
            SimpleNamespace(material_slot_name=s.material_slot_name, num_triangles=12) for s in head.materials
        ]) for i in range(3)]
        return leader, head

    def test_a_hat_cannot_hide_the_brows_or_change_their_material(self):
        _, head = self.pair(next(iter(HEADS)))
        head.lods[2].sections[-1].num_triangles = 0
        self.check_asset(head, 'LOD 2', 'Features')
        head.lods[2].sections[-1].num_triangles = 12
        head.materials[-1].material_interface = 'Face'
        self.check_asset(head, 'Features', 'Locks')

    def test_compare_component_space_centimeters_on_both_visible_bodies(self):
        for path, body in HEADS.items():
            with self.subTest(body=body):
                leader, head = self.pair(path)
                pose = head.bones[1].component_transform
                pose.rotation.w = -1  # q and -q describe the same orientation.
                pose.translation.z += .049
                self.check_asset(head)
                pose.translation.z += .002
                self.check_asset(head, body, 'head', 'expected', 'cm', 'observed', 'reimport')
                pose.translation.z = leader.bones[1].component_transform.translation.z
                self.check_asset(head)
                leader.bones[2].component_transform.translation.y *= -1
                self.check_asset(head, body, 'hand_r', '42', '-42')
        self.ignored(SkeletalMesh('/Game/Aspen/Heads/Study'), Material('/Game/Rowan/Heads/MI_RowanIris'))

    def test_rotation_checks_angle_independently_of_unit_length_rounding(self):
        for path in HEADS:
            leader, head = self.pair(path)
            a = leader.bones[1].component_transform.rotation
            b = head.bones[1].component_transform.rotation
            a.w, b.w = .9999994, -.9999994
            self.check_asset(head)
            for x, w in ((.002, 1.000001), (0, 0), (0, 2), (0, float('nan')), (0, float('inf'))):
                b.x, b.w = x, w
                self.check_asset(head, 'head', 'rotation', 'expected', 'observed')

    def test_parent_scale_rotation_and_complete_bind(self):
        for path in HEADS:
            leader, head = self.pair(path)
            head.bones[2].parent_name = 'root'
            self.check_asset(head, 'hand_r', 'parent', 'lowerarm_r', 'root')
            head.bones[2].parent_name = 'LOWERARM_R'
            head.bones[2].name = 'Hand_R'
            self.check_asset(head)
            leader.bones[2].local_transform.scale3d.x = 100
            self.check_asset(head, 'hand_r', 'scale', '100')
            leader.bones[2].local_transform.scale3d.x = 1
            head.bones[-1].component_transform.rotation = SimpleNamespace(x=1, y=0, z=0, w=0)
            self.check_asset(head, head.bones[-1].name, 'rotation', 'expected', 'observed')
            lost = head.bones.pop()
            self.check_asset(head, '89', '88', lost.name)
            head.bones.append(bone('other', 'root'))
            self.check_asset(head, lost.name, 'other')

    def test_a_socket_cannot_redirect_a_live_bone_on_either_mesh(self):
        for path, body in HEADS.items():
            leader, head = self.pair(path)
            for mesh, name in ((leader, 'hEaD'), (head, 'Hand_R')):
                mesh.sockets.append(SimpleNamespace(name=name, bone_name='root'))
                self.check_asset(head, body, name, 'expected a bone', 'socket on root', 'reimport')
                mesh.sockets[0].name = 'HandSocket'
                self.check_asset(head)

    def test_both_meshes_need_the_shared_skeleton(self):
        for path, body in HEADS.items():
            leader, head = self.pair(path)
            head.skeleton = Asset('/Game/Other')
            self.check_asset(head, 'SK_Mannequin', '/Game/Other')
            head.skeleton = leader.skeleton
            leader.skeleton = None
            self.check_asset(head, 'SK_Mannequin', 'None')
            self.unreal.load_asset = lambda path: None
            self.check_asset(head, 'missing', f'SKM_{body}_Simple')


class MotionTest(RuleTest):
    def setUp(self):
        super().setUp()
        folder = '/Game/Characters/Mannequins/Meshes'
        self.skeleton = Asset(folder + '/SK_Mannequin')
        tracks = 'root pelvis spine_05 head hand_l hand_r foot_l foot_r ik_foot_root ik_foot_l ik_foot_r'.split()
        self.tracks = tracks + [f'joint_{i}' for i in range(89 - len(tracks))]
        self.meshes = {f'{folder}/SKM_{body}_Simple': SkeletalMesh(
            f'{folder}/SKM_{body}_Simple', skeleton=self.skeleton,
            bones=[SimpleNamespace(name=name) for name in self.tracks]) for body in ('Quinn', 'Manny')}
        self.unreal.load_asset = self.meshes.get

    def clip(self, name='HeroCut', frames=69, seconds=2.3, rooted=False, rig='SK_Mannequin', without=None):
        skeleton = self.skeleton if rig == 'SK_Mannequin' else Asset(f'/Game/Figures/{rig}_Skeleton') if rig else None
        markers = []
        if name.endswith('Walk'):
            markers.append(SimpleNamespace(marker_name='LeadHeel', time=0.))
            markers += [SimpleNamespace(marker_name=side, time=i * .35) for i, side in enumerate('LR' * (4 if frames == 123 else 2))]
        elif not name.endswith(('Idle', 'Guard')):
            contact = 15 if name.endswith('Strike') else 36 if name == 'HeroThrust' else 34
            markers.append(SimpleNamespace(marker_name='Contact', time=contact / 30))
        return AnimSequence(name, frames=frames, seconds=seconds, rooted=rooted, markers=markers,
                            additive_anim_type=self.unreal.AdditiveAnimationType.AAT_NONE,
                            curves=['contact_l', 'contact_r', 'movedata_speed', 'phase', 'enable_warping'],
                            tracks=[bone.upper() for bone in self.tracks if bone != without], skeleton=skeleton)

    def test_clips_match_the_lengths_that_the_game_times(self):
        for action, frames in self.rules.CLIPS.items():
            self.check_asset(self.clip('Hero' + action, frames, frames / 30))
        self.check_asset(self.clip(frames=40, seconds=40 / 30), '40 frames', 'instead of 69 frames at 30 Hz')
        self.check_asset(self.clip(seconds=69 / 24), 'instead of 69 frames at 30 Hz')

    def test_reject_missing_ambiguous_or_invalid_contact(self):
        for times in ([], [1., 1.5], [0.], [2.3], [float('nan')]):
            clip = self.clip()
            clip.markers = [SimpleNamespace(marker_name='Contact', time=t) for t in times]
            self.check_asset(clip, 'one valid Contact')
        for action, frame in [('Cut', 34), ('Rise', 34), ('Cross', 34), ('Thrust', 36)]:
            clip = self.clip('Hero' + action)
            clip.markers[0].time = (frame + 1) / 30
            self.check_asset(clip, f'Contact on frame {frame}')
        clip = self.clip('HeroWalk', frames=45, seconds=1.5)
        clip.markers[0].time = .7
        self.check_asset(clip, 'first L marker')
        clip.markers[0].marker_name = 'Contact'
        self.check_asset(clip, 'one valid LeadHeel')

    def test_walk_uses_source_strides_and_preserves_sample_curves(self):
        clip = self.clip('HeroWalk', frames=123, seconds=4.1)
        self.check_asset(clip)
        clip.curves.remove('phase')
        self.check_asset(clip, 'lost sample curves phase')
        clip.markers.pop()
        self.check_asset(clip, 'alternating L/R')

    def test_foot_markers_need_distinct_increasing_times_inside_the_loop(self):
        for time in (float('nan'), -.1, 0., .8, 1.6):
            with self.subTest(time=time):
                clip = self.clip('HeroWalk', frames=45, seconds=1.5)
                clip.markers[2].time = time
                self.check_asset(clip, 'alternating L/R')

    def test_idle_and_all_shared_actions_play_full_poses(self):
        self.check_asset(self.clip('HeroIdle', 300, 10))
        for frames, seconds in ((300, 9), (45, 1.5), (227, float('nan'))):
            self.check_asset(self.clip('HeroIdle', frames, seconds), 'idle at 30 Hz')
        for action, frames in self.rules.CLIPS.items():
            clip = self.clip('Hero' + action, frames, frames / 30)
            for kind in ('AAT_LOCAL_SPACE_BASE', 'AAT_ROTATION_OFFSET_MESH_SPACE'):
                clip.additive_anim_type = getattr(self.unreal.AdditiveAnimationType, kind)
                self.check_asset(clip, 'non-additive')

    def test_rig_root_and_tracks(self):
        for hero in ('Aspen', 'Rowan'):
            self.check_asset(self.clip(rig=hero), hero + '_Skeleton', 'instead of ' + self.skeleton.get_path_name())
        self.check_asset(self.clip(rig=None), 'the skeleton nothing')
        self.check_asset(self.clip(rooted=True), 'moves its root')
        for bone in ('root', 'hand_l', 'foot_r', 'ik_foot_root', 'ik_foot_l', 'ik_foot_r'):
            self.check_asset(self.clip(without=bone), 'no track for ' + bone, 'bake_motion.py')

    def test_both_visible_meshes_must_work_with_the_same_tracks(self):
        for path, mesh in list(self.meshes.items()):
            self.meshes.pop(path)
            self.check_asset(self.clip(), 'missing mesh ' + path)
            self.meshes[path] = mesh
            with patch.object(mesh, 'skeleton', None):
                self.check_asset(self.clip(), path + ' must use ' + self.skeleton.get_path_name())
            with patch.object(mesh, 'bones', []):
                self.check_asset(self.clip(), path + ' has 0 bones')
            with patch.object(mesh.bones[-1], 'name', 'unexpected_joint'):
                self.check_asset(self.clip(), 'no track for unexpected_joint')

    def test_quadrupeds_use_their_own_bind_pose_and_strike_apex(self):
        for rig in self.rules.QUADRUPEDS:
            clip = self.clip(rig + 'Strike', 30, 1., rig=rig)
            clip.tracks = list(self.rules.CHARGE_BONES)
            self.check_asset(clip, 'strike apex')
            clip.markers[0].time = .4
            self.check_asset(clip)
            clip.tracks.remove('FrontNearFoot')
            self.check_asset(clip, 'no track for FrontNearFoot')
        self.check_asset(self.clip('GrassHareStrike'), 'instead of /Game/Figures/GrassHare_Skeleton')

    def test_per_hero_and_unknown_clips_cannot_replace_shared_assets(self):
        for name in ('AspenCut', 'RowanWalk', 'HeroJump', 'GoblinCut'):
            self.check_asset(self.clip(name), 'not a shared hero or quadruped clip')


class SceneTest(RuleTest):
    def light(self, label, mobility):
        light = Light()
        light.get_actor_label = lambda: label
        light.light_component = SimpleNamespace(get_editor_property=lambda name: mobility)
        return light

    def volume(self, label, method, override=True):
        volume = PostProcessVolume()
        values = dict(override_dynamic_global_illumination_method=override, dynamic_global_illumination_method=method)
        settings = SimpleNamespace(get_editor_property=values.get)
        volume.get_actor_label, volume.get_editor_property = lambda: label, lambda name: settings
        return volume

    def test_authored_levels_keep_live_light_and_lumen(self):
        self.check_asset(World('/Game/Maps/Good', actors=[
            self.light('Sun', 'MOVABLE'), self.light('Moon', 'STATIONARY'),
            self.volume('Lumen', 'LUMEN'), self.volume('Plain', 'SCREEN_SPACE', override=False)]))
        self.check_asset(World('/Game/Maps/Bad', actors=[self.light('Lamp', 'STATIC'), self.volume('Fog', 'SCREEN_SPACE')]),
                         'Lamp', 'turns Lumen off in Fog')
        self.ignored(World('/Engine/Maps/Entry', actors=[]))


class GateTest(RuleTest):
    """The import gate starts from the files, so nothing that Unreal skips can pass."""

    def run_gate(self, files, outcomes, root='/Game', twice=None, batch_error=None, **scope):
        unreal, asked = self.unreal, []
        self.batches = []
        self.settings = {}
        unreal.ValidateAssetsSettings = lambda: SimpleNamespace(set_editor_property=self.settings.__setitem__)
        unreal.DataValidationUsecase = constants('SCRIPT')
        registry = SimpleNamespace(search_all_assets=Mock(), scan_paths_synchronous=Mock(), get_assets_by_path=lambda *a, **k: [
            SimpleNamespace(package_name=name, asset_name='Extra' if first else name.rsplit('/', 1)[1],
                            package_path=name.rsplit('/', 1)[0],
                            asset_class_path=SimpleNamespace(asset_name='Skeleton' if name.endswith('_Skeleton') else 'Mesh'),
                            first=first)
            for name in outcomes for first in ((True, False) if twice else (False,))])
        unreal.AssetRegistryHelpers = SimpleNamespace(get_asset_registry=lambda: registry)

        def validate(assets, settings):
            self.batches.append(len(assets))
            if batch_error and len(assets) > 1:
                raise batch_error
            details, counts = {}, {}
            for data in assets:
                asked.append(data.package_name)
                outcome = twice if data.first else outcomes[data.package_name]
                if isinstance(outcome, Exception):
                    raise outcome
                if outcome is None:
                    continue
                detail = dict(result=outcome[0], validation_errors=outcome[1],
                              validation_warnings=outcome[3] if len(outcome) > 3 else [])
                details[f'{data.package_name}.{data.asset_name}'] = SimpleNamespace(get_editor_property=detail.get)
                for name, count in outcome[2].items():
                    counts[name] = counts.get(name, 0) + count
            values = dict(assets_details=details, validator_statistics={
                Rule(name): SimpleNamespace(get_editor_property=lambda key, count=count: count)
                for name, count in counts.items()})
            return None, SimpleNamespace(get_editor_property=values.get)
        self.subsystem.validate_assets_with_settings = validate
        with tempfile.TemporaryDirectory() as content:
            for name in files:
                path = Path(content) / name
                path.parent.mkdir(parents=True, exist_ok=True)
                path.touch()
            unreal.Paths = SimpleNamespace(project_content_dir=lambda: content, convert_relative_path_to_full=str)
            self.rules.require(root, **scope)
        # A forced scan drops authored levels unless it ignores Unreal's filters.
        registry.scan_paths_synchronous.assert_called_once_with([root], force_rescan=True, ignore_deny_list_scan_filters=True)
        return asked

    valid = ('VALID', [], {'QuestFigureValidator': 1, 'Declined': 0})

    def test_a_clean_import_passes_once_per_asset(self):
        self.assertEqual(self.run_gate(['Figures/Aspen.uasset'], {'/Game/Figures/Aspen': self.valid}),
                         ['/Game/Figures/Aspen'])
        report = self.unreal.log.call_args.args[0]
        self.assertIn('validated 1 imported assets', report)

    def test_motion_import_needs_all_nine_sequences_and_their_rule(self):
        files = {name: name.removeprefix('/Game/') + '.uasset' for name in MOTION_PACKAGES}
        outcomes = {name: ('VALID', [], {'QuestMotionValidator': 1}) for name in files}
        self.assertEqual(set(self.run_gate(files.values(), outcomes, '/Game/Motion')), MOTION_PACKAGES)
        for missing in ('/Game/Motion/HeroGuard', '/Game/Motion/GrassHareStrike'):
            with self.assertRaisesRegex(RuntimeError, 'No package for ' + missing):
                self.run_gate([p for name, p in files.items() if name != missing], outcomes, '/Game/Motion')
        outcomes['/Game/Motion/HeroIdle'] = self.valid
        with self.assertRaisesRegex(RuntimeError, 'QuestMotionValidator did not check /Game/Motion/HeroIdle'):
            self.run_gate(files.values(), outcomes, '/Game/Motion')

    def test_head_import_needs_the_fitted_mesh_and_its_rule(self):
        for name in HEADS:
            root = name.rsplit('/', 1)[0]
            material = root + '/MI_Iris'
            files = [package.removeprefix('/Game/') + '.uasset' for package in (name, material)]
            stock = ('VALID', [], {check_assets.REFERENCES: 1})
            outcomes = {name: self.valid, material: stock}
            self.assertEqual(set(self.run_gate(files, outcomes, root)), set(outcomes))
            with self.assertRaisesRegex(RuntimeError, 'No package for ' + name):
                self.run_gate(files[1:], outcomes, root)
            outcomes[name] = stock
            with self.assertRaisesRegex(RuntimeError, 'QuestFigureValidator did not check ' + name):
                self.run_gate(files, outcomes, root)

    def test_an_audit_attributes_only_rules_that_checked_each_asset(self):
        outcomes = {'/Game/M_A': (*self.valid, ['extra slot']), '/Game/M_B': ('VALID', [], {'QuestSceneryValidator': 1})}
        self.run_gate(['M_A.uasset', 'M_B.uasset'], outcomes)
        self.assertEqual(self.batches, [2])
        report = self.rules.validate(outcomes)
        self.assertEqual(self.batches, [2, 1, 1])
        self.assertEqual(report['/Game/M_A']['validators'], ['QuestFigureValidator'])
        self.assertEqual(report['/Game/M_B']['validators'], ['QuestSceneryValidator'])
        self.assertEqual(report['/Game/M_A']['warnings'], ['extra slot'])
        self.assertEqual(self.rules.validate(outcomes, batch=2), report)
        self.assertEqual(self.batches, [2, 1, 1, 2, 1, 1])

    def test_matching_validators_need_one_request_and_exclude_declined_rules(self):
        outcomes = {'/Game/M_A': self.valid, '/Game/M_B': self.valid}
        self.run_gate(['M_A.uasset', 'M_B.uasset'], outcomes)
        report = self.rules.validate(outcomes, batch=2)
        self.assertEqual(self.batches, [2, 2])
        for name in outcomes:
            self.assertEqual(report[name]['validators'], ['QuestFigureValidator'])

    def test_interleaved_meshes_and_skeletons_form_separate_batches(self):
        names = ['A', 'A_Skeleton', 'B', 'B_Skeleton']
        outcomes = {'/Game/' + name: self.valid if '_' not in name else ('VALID', [], {}) for name in names}
        self.run_gate([name + '.uasset' for name in names], outcomes)
        report = self.rules.validate(outcomes, batch=24)
        self.assertEqual(self.batches, [4, 2, 2])
        self.assertEqual(report['/Game/B']['validators'], ['QuestFigureValidator'])
        self.assertEqual(report['/Game/B_Skeleton']['validators'], [])

    def test_missing_batch_detail_still_fails_after_a_successful_retry(self):
        outcomes = {'/Game/M_A': self.valid, '/Game/M_B': self.valid}
        self.run_gate(['M_A.uasset', 'M_B.uasset'], outcomes)
        original = self.subsystem.validate_assets_with_settings

        def omit(assets, settings):
            status, result = original(assets, settings)
            if len(assets) > 1:
                result.get_editor_property('assets_details').pop('/Game/M_A.M_A')
            return status, result

        self.subsystem.validate_assets_with_settings = omit
        report = self.rules.validate(outcomes, batch=2)
        self.assertFalse(report['/Game/M_A']['valid'])
        self.assertTrue(report['/Game/M_B']['valid'])

    def test_a_batch_failure_cannot_be_hidden_by_successful_retries(self):
        with self.assertRaisesRegex(RuntimeError, 'batch failed'):
            self.run_gate(['M_A.uasset', 'M_B.uasset'], {'/Game/M_A': self.valid, '/Game/M_B': self.valid},
                          batch_error=RuntimeError('batch failed'))

    def test_validation_does_not_keep_every_model_in_memory(self):
        # Unreal keeps what it loads unless told otherwise. A 15 GB computer ran out during an import.
        names = [f'Figures/Model{i}' for i in range(49)]
        for size, expected in ((24, [24, 24, 1]), (12, [12] * 4 + [1]), (1, [1] * len(names))):
            with self.subTest(size=size):
                self.run_gate([f'{name}.uasset' for name in names], {f'/Game/{name}': self.valid for name in names},
                              batch=size)
                self.assertIs(self.settings.get('unload_assets_loaded_for_validation'), True)
                self.assertEqual(self.batches, expected)

    def test_failures_stop_the_build(self):
        broken = ('INVALID', ['Aspen lost a bone'], {})
        for files, outcomes, message in (
                (['Figures/Aspen.uasset'], {'/Game/Figures/Aspen': broken}, 'Aspen lost a bone'),
                (['Figures/Aspen.uasset', 'M_New.uasset'], {'/Game/Figures/Aspen': self.valid}, '/Game/M_New returned no result'),
                (['M_New.uasset'], {'/Game/M_New': ('NOT_VALIDATED', [], {})}, 'returned no result'),
                (['M_New.uasset'], {'/Game/M_New': RuntimeError('cannot load')}, 'cannot load'),
                ([], {}, 'Nothing to validate')):
            with self.subTest(message), self.assertRaisesRegex(RuntimeError, message):
                self.run_gate(files, outcomes)

    def test_one_unreadable_asset_keeps_the_other_results(self):
        with self.assertRaisesRegex(RuntimeError, '1 of 2 imported assets'):
            self.run_gate(['M_A.uasset', 'M_B.uasset'], {'/Game/M_A': RuntimeError('cannot load'), '/Game/M_B': self.valid})

    def test_models_from_another_editor_are_left_to_it(self):
        """Each import editor owns its claimed models and its own non-model packages."""
        mine = ['Figures/Aspen.uasset', 'Figures/Aspen_Skeleton.uasset', 'Deep/DeepRoot.uasset', 'M_Haze.uasset']
        others = ['Figures/Rowan.uasset', 'Figures/Rowan_Skeleton.uasset', 'Deep/DeepCard.uasset', 'Legends/StormLeviathan.uasset']
        made = {'/Game/' + name[:-7]: self.valid for name in mine}
        asked = self.run_gate(mine + others, {**made, '/Game/Figures/Rowan': RuntimeError('half moved')},
                              models=['Aspen', 'DeepRoot'])
        self.assertEqual(sorted(asked), sorted(made))
        with self.assertRaisesRegex(RuntimeError, 'M_Haze returned no result'):
            self.run_gate(mine, {k: v for k, v in made.items() if k != '/Game/M_Haze'}, models=['Aspen', 'DeepRoot'])
        with self.assertRaisesRegex(RuntimeError, 'No package for DeepRoot'):
            self.run_gate(mine[:2], made, models=['Aspen', 'DeepRoot'])

    def test_a_package_with_two_assets_needs_both(self):
        registry = {'/Game/M_A': self.valid}
        with self.assertRaisesRegex(RuntimeError, 'first is broken'):
            self.run_gate(['M_A.uasset'], registry, twice=('INVALID', ['first is broken'], {}))
        with self.assertRaisesRegex(RuntimeError, 'returned no result'):
            self.run_gate(['M_A.uasset'], {'/Game/M_A': None}, twice=self.valid)

    def test_unregistered_rules_cannot_pass(self):
        self.rules.registered.clear()
        with self.assertRaisesRegex(RuntimeError, 'not registered'):
            self.run_gate(['M_A.uasset'], {'/Game/M_A': self.valid})


class ReportTest(unittest.TestCase):
    wanted = {'/Game/Deep/Prop': {'Stock', 'QuestSceneryValidator'}, '/Game/M_Haze': {'Stock'}}

    def report(self, **changes):
        clean = {name: dict(valid=True, errors=[], warnings=[], validators=sorted(rules))
                 for name, rules in self.wanted.items()}
        clean['/Game/Deep/Prop'].update(changes)
        return clean

    def test_clean_and_extra_assets(self):
        self.assertEqual(check_assets.problems(self.wanted, self.report()), [])
        extra = dict(valid=True, errors=[], warnings=['spare slot'], validators=['Stock'])
        self.assertEqual(check_assets.problems(self.wanted, {**self.report(), '/Game/Mine': extra}), [])

    def test_each_way_to_prove_nothing(self):
        for report, message in ((None, 'no assets'), ({}, 'no assets'),
                                (self.report(validators=['Stock']), 'QuestSceneryValidator did not check 1 assets'),
                                (self.report(valid=False, errors=['Prop is broken']), 'Prop is broken'),
                                (self.report(valid=False), '/Game/Deep/Prop returned no result'),
                                ({'/Game/M_Haze': self.report()['/Game/M_Haze']}, '1 assets are missing, such as /Game/Deep/Prop')):
            with self.subTest(message):
                found = check_assets.problems(self.wanted, report)
                self.assertEqual(len(found), 1)
                self.assertIn(message, found[0])

    def test_every_built_asset_has_a_rule_or_only_the_reference_check(self):
        wanted = check_assets.expected()
        self.assertEqual({name for name in wanted if name.startswith('/Game/Motion/')}, MOTION_PACKAGES)
        for name in MOTION_PACKAGES:
            self.assertEqual(wanted[name], {check_assets.REFERENCES, 'QuestMotionValidator'})
        for name in HEADS:
            self.assertEqual(wanted[name], {check_assets.REFERENCES, 'QuestFigureValidator'})
        self.assertEqual(wanted['/Game/Aspen/Heads/MI_AspenIris'], {check_assets.REFERENCES})
        self.assertIn('QuestFigureValidator', wanted['/Game/Legends/StormLeviathan'])
        self.assertIn('QuestEffectValidator', wanted['/Game/M_Flame'])
        # Manny's second material uses both the normal and the bent normal.
        for channel in ('N', 'BN'):
            texture = f'/Game/Characters/Mannequins/Textures/Manny/T_Manny_02_{channel}'
            self.assertEqual(wanted[texture], {check_assets.REFERENCES})
        self.assertIn('QuestSceneryValidator', wanted['/Game/T_Grain'])
        for name, rules in wanted.items():
            self.assertIn(check_assets.REFERENCES, rules, name)
            covered = name.startswith(('/Game/Deep/', '/Game/Impacts/', '/Game/Figures/', '/Game/Legends/', '/Game/Motion/'))
            if covered and not name.endswith('_Skeleton'):
                self.assertEqual(len(rules), 2, name)

    def test_validation_can_read_the_editor_registry_without_competing_to_replace_it(self):
        import build_art
        with tempfile.TemporaryDirectory() as folder, patch.object(build_art, 'editor') as editor:
            check_assets.check(Path(folder))
        args = editor.call_args.args
        self.assertIn('-NoAssetRegistryCacheWrite', args)
        self.assertNotIn('-NoAssetRegistryCacheRead', args)
        self.assertNotIn('-NoAssetRegistryCache', args)

    def test_a_stale_report_or_a_failed_editor_cannot_pass(self):
        import build_art
        with tempfile.TemporaryDirectory() as folder:
            project = Path(folder)
            stale = project / check_assets.REPORT
            stale.parent.mkdir()
            for error, message in ((None, 'wrote no report'), (RuntimeError('Unreal exited with 3'), 'exited with 3')):
                stale.write_text('{"/Game/Deep/Prop": {}}')
                with patch.object(build_art, 'editor', side_effect=error):
                    entries, faults = check_assets.check(project)
                self.assertIsNone(entries)
                self.assertIn(message, faults[0])


if __name__ == "__main__":
    unittest.main()
