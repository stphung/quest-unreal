"""Exercise the editor callbacks without loading Unreal or generated assets."""
from pathlib import Path
import runpy
import sys
from types import SimpleNamespace
import unittest
from unittest.mock import Mock, patch

import check_scenery_validation
import deep_set


class Asset:
    def __init__(self, package, **properties):
        self.get_path_name = lambda: f"{package}.{package.split('/')[-1]}"
        self.__dict__.update(properties)

    def get_editor_property(self, name):
        return getattr(self, name)


class Material(Asset):
    pass


class Texture2D(Asset):
    pass


class Texture2DArray(Asset):
    pass


class StaticMesh(Asset):
    def __init__(self, package, *slots, channels=4):
        super().__init__(package, channels=channels,
                         static_materials=[SimpleNamespace(material_slot_name=name) for name in slots])

    def get_num_tex_coords(self, lod):
        return self.channels if lod == 0 else None


class SceneryTest(unittest.TestCase):
    def setUp(self):
        def identity(**kwargs):
            return lambda value: value

        self.result = SimpleNamespace(VALID=object(), INVALID=object())
        unreal = SimpleNamespace(uclass=identity, ufunction=identity, EditorValidatorBase=object,
                                 StaticMesh=StaticMesh, DataValidationResult=self.result)
        unreal.Material = Material
        unreal.MaterialEditingLibrary = SimpleNamespace(get_scalar_parameter_names=lambda a: a.scalars,
                                                       get_vector_parameter_names=lambda a: a.vectors)
        unreal.Texture2D = Texture2D
        unreal.Texture2DArray = Texture2DArray
        unreal.TextureCompressionSettings = SimpleNamespace(TC_MASKS='Masks', TC_BC7='BC7')
        unreal.TextureMipGenSettings = SimpleNamespace(TMGS_SIMPLE_AVERAGE='Average')
        subsystem = Mock()
        unreal.EditorValidatorSubsystem = object()
        unreal.get_editor_subsystem = Mock(return_value=subsystem)
        with patch.dict(sys.modules, unreal=unreal):
            runpy.run_path(str(Path(__file__).resolve().parents[1] / "Content/Python/init_unreal.py"))
        unreal.get_editor_subsystem.assert_called_once_with(unreal.EditorValidatorSubsystem)
        subsystem.add_validator.assert_called_once()
        self.rule = subsystem.add_validator.call_args.args[0]
        self.rule.asset_passes = Mock()
        self.rule.asset_fails = Mock()

    def test_game_has_no_editor_validator_subsystem(self):
        unreal = SimpleNamespace(EditorValidatorSubsystem=object(), get_editor_subsystem=Mock(return_value=None))
        with patch.dict(sys.modules, unreal=unreal):
            runpy.run_path(str(Path(__file__).resolve().parents[1] / "Content/Python/init_unreal.py"))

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

    def check_asset(self, asset, *errors):
        self.assertTrue(self.rule.can_validate_asset(asset))
        self.rule.asset_fails.reset_mock()
        result = self.rule.validate_loaded_asset(asset)
        if not errors:
            self.assertEqual(result, self.result.VALID)
            self.rule.asset_fails.assert_not_called()
            return
        self.assertEqual(result, self.result.INVALID)
        self.rule.asset_fails.assert_called_once()
        for detail in (asset.get_path_name(), *errors):
            self.assertIn(detail, self.rule.asset_fails.call_args.args[1])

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
            mat = Material('/Game/' + name, scalars=scalars, vectors=vectors)
            self.check_asset(mat)
            mat.scalars, mat.vectors = vectors, scalars
            self.check_asset(mat, *(f'scalar {key}' for key in scalars),
                             *(f'vector {key}' for key in vectors), 'deep_surface.py')
            mat.scalars = [key.lower() for key in scalars]
            mat.vectors = vectors
            self.check_asset(mat)
        self.assertFalse(self.rule.can_validate_asset(Material('/Game/Review/M_Deep')))

    def test_packed_textures_and_color_exception(self):
        self.assertFalse(self.rule.can_validate_asset(Texture2D('/Game/T_Armory', srgb=True)))
        self.assertFalse(self.rule.can_validate_asset(Texture2D('/Game/Review/T_Fieldwork')))
        for texture, name, compression in ((Texture2D, 'T_Fieldwork', 'Masks'), (Texture2DArray, 'T_Grain', 'BC7')):
            asset = texture('/Game/' + name, srgb=False, compression_settings=compression)
            if name == 'T_Grain':
                asset.mip_gen_settings = 'Average'
            self.check_asset(asset)
            asset.srgb = True
            self.check_asset(asset, 'sRGB', 'reimport')
            asset.srgb = False
            asset.compression_settings = 'Default'
            self.check_asset(asset, compression, 'reimport')
            asset.compression_settings = compression
            if name == 'T_Grain':
                asset.mip_gen_settings = 'None'
                self.check_asset(asset, 'SimpleAverage', 'reimport')
                asset.mip_gen_settings = 'Average'
            self.check_asset(asset)


class ExecutionTest(unittest.TestCase):
    def test_successful_exit_or_validator_listing_cannot_prove_execution(self):
        asset = "/Game/Deep/Prop.Prop"
        stock = (f"LogContentValidation: Verbose: Validating '{asset}' with 'QuestSceneryValidator'...\n"
                 f"AssetCheck: '{asset}' contains valid data.\nExitCode=0")
        checked = (f"LogContentValidation: VeryVerbose: Checking {asset} with "
                   "/Game/Tools/validate_scenery_PY.QuestSceneryValidator took 0.00000 ms.\n")
        check_scenery_validation.check(checked + stock, [asset])
        for log in (stock, checked.replace("QuestSceneryValidator", "OtherValidator"),
                    checked.replace("/Deep/", "/Deep/Review/"), checked * 2):
            with self.assertRaises(ValueError):
                check_scenery_validation.check(log, [asset])
