"""Exercise the editor callbacks without loading Unreal or generated assets."""
from pathlib import Path
import runpy
import sys
from types import SimpleNamespace
import unittest
from unittest.mock import Mock, patch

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
        with patch.dict(sys.modules, unreal=unreal):
            module = runpy.run_path(str(Path(__file__).with_name("validate_scenery.py")))
        self.rule = module["QuestSceneryValidator"]()
        self.rule.asset_passes = Mock()
        self.rule.asset_fails = Mock()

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
