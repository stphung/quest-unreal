"""Exercise the editor callbacks without loading Unreal or generated assets."""
from pathlib import Path
import runpy
import sys
from types import SimpleNamespace
import unittest
from unittest.mock import Mock, patch

import check_scenery_validation
import deep_set


class StaticMesh:
    def __init__(self, package, *slots):
        self.get_path_name = lambda: f"{package}.{package.split('/')[-1]}"
        self.static_materials = [SimpleNamespace(material_slot_name=name) for name in slots]

    def get_editor_property(self, name):
        return getattr(self, name)


class SceneryTest(unittest.TestCase):
    def setUp(self):
        def identity(**kwargs):
            return lambda value: value

        self.result = SimpleNamespace(VALID=object(), INVALID=object())
        unreal = SimpleNamespace(uclass=identity, ufunction=identity, EditorValidatorBase=object,
                                 StaticMesh=StaticMesh, DataValidationResult=self.result)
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
