"""Finished builds are optional. A miss must leave the checkout to its compiler."""
from concurrent.futures import ThreadPoolExecutor
import json
import os
from pathlib import Path
import shutil
from tempfile import TemporaryDirectory
import unittest
from unittest.mock import Mock, patch

import binary_cache as cache
import host

PLUGIN = Path("Plugins/QuestMetalFX")
PLUGIN_LIBRARY = "libUnrealEditor-QuestMetalFX.dylib"


@unittest.skipIf(host.WINDOWS, "The Mac cache uses Unix file ownership and locking")
class BinaryCache(unittest.TestCase):
    def setUp(self):
        temp = TemporaryDirectory()
        self.addCleanup(temp.cleanup)
        self.base = Path(temp.name).resolve()
        self.home = self.base / "Binaries"
        for change in (patch.dict(os.environ, {"QUEST_COMPILER_CACHE": str(self.base)}, clear=True),
                       patch.object(Path, "home", return_value=self.base),
                       patch.object(host, "MAC", True), patch.object(host, "ENGINE", self.base / "Engine"),
                       patch.object(host, "mac_build_configs", return_value=[]),
                       patch.object(host, "mac_toolchain", return_value=["clang", "SDK"]),
                       patch.object(host, "copy", self.copy),
                       patch("subprocess.check_output", return_value="_quest_contract")):
            change.start()
            self.addCleanup(change.stop)
        self.modules = host.ENGINE / "Binaries" / host.PLATFORM / host.EDITOR_FILES[1]
        for file in (self.modules, host.ENGINE / "Build/Build.version", host.ENGINE / "Build/InstalledBuild.txt",
                     host.ENGINE / "Binaries/DotNET/UnrealBuildTool/UnrealBuildTool.dll"):
            file.parent.mkdir(exist_ok=True, parents=True)
            file.write_text('{"BuildId": "59"}')
        self.first = self.tree("one")
        self.second = self.tree("two")

    def copy(self, files, dest):
        for file in files:
            shutil.copy(file, dest)

    def tree(self, name):
        root = self.base / name / "Unreal"
        for file in ("../rust-toolchain.toml", "../QuestCore/src/lib.rs", "../QuestCore/Cargo.toml",
                     "Bridge/Cargo.lock", "Bridge/Cargo.toml", "Bridge/src/lib.rs", "Bridge/Presentation/lib.rs",
                     "Bridge/build.rs", "Bridge/frame.contract", "Bridge/upstream.lock", "Source/Game.cpp",
                     "Config/test.ini", "Build/icon", "Quest.uproject", "Tools/play.py", "Tools/host.py",
                     "Tools/binary_cache.py", "Tools/bridge.py"):
            (root / file).parent.mkdir(exist_ok=True, parents=True)
            (root / file).write_text("original")
        return root

    def add_plugin(self, *roots):
        for root in roots:
            plugin = root / PLUGIN
            (plugin / "Source").mkdir(parents=True)
            (plugin / "Shaders").mkdir()
            (plugin / "QuestMetalFX.uplugin").write_text(json.dumps(
                {"EnabledByDefault": True, "Modules": [{"Name": "QuestMetalFX", "Type": "Runtime"}]}))
            (plugin / "Source/QuestMetalFX.cpp").write_text("code")
            (plugin / "Shaders/Prepare.usf").write_text("shader")

    def compile(self, root, name="Bridge"):
        folder = cache.destination(root, name)
        folder.mkdir(parents=True, exist_ok=True)
        if name == "QuestEditor":
            module, manifest, classes, target = host.EDITOR_FILES
            products = []
            modules = [(folder, "Quest", module)]
            if (root / PLUGIN).exists():
                modules.append((root / PLUGIN / "Binaries" / host.PLATFORM, "QuestMetalFX", PLUGIN_LIBRARY))
            for dest, key, library in modules:
                dest.mkdir(parents=True, exist_ok=True)
                (dest / library).write_text(key)
                for path in (manifest, classes):
                    (dest / path).write_text(json.dumps({"BuildId": "59", "Modules": {key: str(library)}}))
                for path in (library, manifest, classes):
                    products.append({"Path": "$(ProjectDir)/" + (dest / path).relative_to(root).as_posix(),
                                     "Type": "DynamicLibrary" if path == library else "RequiredResource"})
            (folder / target).write_text(json.dumps(dict(TargetName=name, Platform=host.PLATFORM, Version={"BuildId": "59"},
                                                        Configuration="Development", Architecture=cache.platform.machine(),
                                                        Project="../../Quest.uproject", BuildProducts=products)))
        else:
            (folder / host.LIBRARY).write_text("library")
        return 0, True

    def test_logging_does_not_disable_finished_rust_libraries(self):
        with patch.dict(os.environ, RUST_LOG="info"):
            cache.build(self.first, "Bridge", lambda: self.compile(self.first))
            self.assertEqual(cache.build(self.second, "Bridge", self.fail), 0)

    def test_editor_and_metalfx_travel_together_without_build_state(self):
        name = "QuestEditor"
        self.add_plugin(self.first, self.second)
        cache.build(self.first, name, lambda: self.compile(self.first, name))
        plugin = self.second / PLUGIN
        for _ in range(2):
            self.assertEqual(cache.build(self.second, name, self.fail), 0)
        self.assertFalse((plugin / "Intermediate").exists())
        library = plugin / "Binaries" / host.PLATFORM / PLUGIN_LIBRARY
        self.assertEqual(library.read_text(), "QuestMetalFX")
        library.write_text("damaged")
        self.assertEqual(cache.build(self.second, name, lambda: (7, False)), 7)

    def test_changes_to_the_plugin_or_another_plugin_require_a_native_build(self):
        name = "QuestEditor"
        self.add_plugin(self.first, self.second)
        cache.build(self.first, name, lambda: self.compile(self.first, name))
        for file in ("Source/QuestMetalFX.cpp", "QuestMetalFX.uplugin", "Shaders/Prepare.usf"):
            path = self.second / PLUGIN / file
            original = path.read_text()
            path.write_text(original + " ")
            self.assertEqual(cache.build(self.second, name, lambda: (1, False)), 1)
            path.write_text(original)
        (self.second / "Plugins/Other").mkdir()
        self.assertEqual(cache.build(self.second, name, lambda: (2, False)), 2)

    def test_an_existing_plugin_output_is_never_replaced(self):
        name = "QuestEditor"
        self.add_plugin(self.first, self.second)
        cache.build(self.first, name, lambda: self.compile(self.first, name))
        dest = self.second / PLUGIN / "Binaries" / host.PLATFORM
        dest.mkdir(parents=True)
        (dest / PLUGIN_LIBRARY).write_text("local")
        self.assertEqual(cache.build(self.second, name, lambda: (4, False)), 4)
        self.assertEqual((dest / PLUGIN_LIBRARY).read_text(), "local")
        self.assertFalse(cache.destination(self.second, name).exists())

    def test_a_wrong_plugin_build_or_unexpected_product_cannot_seed_the_cache(self):
        name = "QuestEditor"
        for failure in ("build", "product"):
            with self.subTest(failure):
                root = self.tree(failure)
                self.add_plugin(root)

                def mismatch():
                    self.compile(root, name)
                    if failure == "build":
                        manifest = root / PLUGIN / "Binaries" / host.PLATFORM / host.EDITOR_FILES[1]
                        manifest.write_text(manifest.read_text().replace('"59"', '"60"'))
                    else:
                        target = cache.destination(root, name) / host.EDITOR_FILES[-1]
                        data = json.loads(target.read_text())
                        data["BuildProducts"].append({"Path": "$(ProjectDir)/extra", "Type": "RequiredResource"})
                        target.write_text(json.dumps(data))
                    return 0, True

                self.assertEqual(cache.build(root, name, mismatch), 0)
                self.assertFalse(list(self.home.rglob("files.json")))

    def test_a_corrupt_plugin_cache_never_installs_the_main_module(self):
        name = "QuestEditor"
        self.add_plugin(self.first, self.second)
        cache.build(self.first, name, lambda: self.compile(self.first, name))
        entries = list(self.home.rglob(PLUGIN_LIBRARY))
        self.assertEqual(len(entries), 1)
        entries[0].write_text("bad")
        self.assertEqual(cache.build(self.second, name, lambda: (3, False)), 3)
        self.assertFalse(cache.destination(self.second, name).exists())
        self.assertFalse((self.second / PLUGIN / "Binaries").exists())

    def test_a_late_collision_rolls_back_only_our_own_install(self):
        self.add_plugin(self.first, self.second)
        name = "QuestEditor"
        self.compile(self.first, name)
        destination = cache.destination(self.second, name)
        destination.mkdir(parents=True)
        (destination / "local").write_text("existing")
        with self.assertRaises(OSError):
            cache.install(cache.recipe(self.first, name), self.first, self.second)
        self.assertEqual((destination / "local").read_text(), "existing")
        self.assertFalse((self.second / PLUGIN / "Binaries" / host.PLATFORM).exists())

    def test_linked_or_already_compiled_plugin_stays_native(self):
        name = "QuestEditor"
        self.add_plugin(self.first, self.second)
        cache.build(self.first, name, lambda: self.compile(self.first, name))
        output = self.second / PLUGIN / "Binaries"
        output.symlink_to(self.base, target_is_directory=True)
        self.assertEqual(cache.build(self.second, name, lambda: (2, False)), 2)
        output.unlink()
        (self.second / PLUGIN / "Intermediate/Build" / host.PLATFORM).mkdir(parents=True)
        self.assertEqual(cache.build(self.second, name, lambda: (3, False)), 3)
        self.assertFalse(cache.destination(self.second, name).exists())

    def test_source_identity_is_independent_of_location_and_other_target(self):
        for name, path, other in (("Bridge", "../QuestCore/src/lib.rs", "QuestEditor"),
                                  ("QuestEditor", "Source/Game.cpp", "Bridge")):
            step = cache.recipe(self.first, name)
            self.assertEqual(step, cache.recipe(self.second, name))
            (self.second / path).write_text("modified")
            self.assertNotEqual(step, cache.recipe(self.second, name))
            self.assertEqual(cache.recipe(self.first, other), cache.recipe(self.second, other))
            (self.second / path).write_text("original")
        self.assertNotEqual(cache.recipe(self.first, "Bridge").key, cache.recipe(self.first, "Playtest").key)
        editor = cache.recipe(self.first, "QuestEditor")
        self.assertNotEqual(editor, cache.recipe(self.tree("deeper/three"), "QuestEditor"))
        self.modules.write_text('{"BuildId": "60"}')
        self.assertNotEqual(editor, cache.recipe(self.first, "QuestEditor"))

    def test_fresh_restore_and_repeat_then_native_after_edit(self):
        for name in ("Bridge", "QuestEditor"):
            self.assertEqual(cache.build(self.first, name, lambda: self.compile(self.first, name)), 0)
            shutil.rmtree(cache.destination(self.first, name))
            for _ in range(2):
                self.assertEqual(cache.build(self.second, name, self.fail), 0)
            folder = cache.destination(self.second, name)
            outputs = host.EDITOR_FILES if name == "QuestEditor" else (Path(host.LIBRARY),)
            self.assertEqual(set(folder.iterdir()), {folder / path for path in (*outputs, cache.RECEIPT)})
            (folder / outputs[0]).write_text("damaged")
            self.assertEqual(cache.build(self.second, name, lambda: (7, False)), 7)

    def test_editor_launch_only_creates_xml_cache_while_native_compile_has_platform_state(self):
        name = "QuestEditor"
        cache.build(self.first, name, lambda: self.compile(self.first, name))
        intermediate = self.second / "Intermediate/Build"
        intermediate.mkdir(parents=True)
        (intermediate / "XmlConfigCache.bin").touch()
        self.assertEqual(cache.build(self.second, name, self.fail), 0)
        (intermediate / host.PLATFORM).mkdir()
        self.assertEqual(cache.build(self.second, name, lambda: (9, False)), 9)

    def test_changed_source_invalidates_restored_library(self):
        cache.build(self.first, "Bridge", lambda: self.compile(self.first))
        cache.build(self.second, "Bridge", self.fail)
        (self.second / "Bridge/src/new.rs").touch()
        self.assertEqual(cache.build(self.second, "Bridge", lambda: (6, False)), 6)

    def test_corrupt_cache_falls_back_without_installing_partial_output(self):
        cache.build(self.first, "QuestEditor", lambda: self.compile(self.first, "QuestEditor"))
        step = cache.recipe(self.first, "QuestEditor")
        (self.home / step.name / step.key / step.outputs[1]).write_text("broken")
        self.assertEqual(cache.build(self.second, step.name, lambda: (2, False)), 2)
        self.assertFalse(cache.destination(self.second, step.name).exists())

    def test_incomplete_or_incompatible_editor_build_cannot_seed_an_entry(self):
        def different_engine():
            result = self.compile(self.first, "QuestEditor")
            target = cache.destination(self.first, "QuestEditor") / "QuestEditor.target"
            target.write_text(target.read_text().replace('"59"', '"60"'))
            return result

        self.assertEqual(cache.build(self.first, "QuestEditor", different_engine), 0)
        self.assertEqual(cache.build(self.second, "QuestEditor", lambda: (0, True)), 0)
        self.assertFalse(list(self.home.rglob("files.json")))

    def test_native_outputs_overrides_and_tool_failures_stay_local(self):
        cache.build(self.first, "Bridge", lambda: self.compile(self.first))
        for env in ({"QUEST_BINARY_CACHE": "0"}, {"RUSTFLAGS": "-Copt-level=1"}, {"CARGO_PROFILE_RELEASE_LTO": "true"}):
            with patch.dict(os.environ, env):
                self.assertEqual(cache.build(self.second, "Bridge", lambda: (3, False)), 3)
        with patch.object(host, "mac_toolchain", side_effect=OSError()):
            self.assertEqual(cache.build(self.second, "Bridge", lambda: (4, False)), 4)
        self.compile(self.second)
        self.assertEqual(cache.build(self.second, "Bridge", lambda: (5, False)), 5)
        with self.assertRaisesRegex(RuntimeError, "compiler"):
            cache.build(self.second, "Bridge", Mock(side_effect=RuntimeError("compiler")))

    def test_no_publication_after_source_change_failure_or_wrong_feature(self):
        def changed():
            (self.first / "Bridge/src/lib.rs").write_text("edited")
            return self.compile(self.first)

        self.assertEqual(cache.build(self.first, "Bridge", changed), 0)
        self.assertEqual(cache.build(self.first, "Playtest", lambda: self.compile(self.first, "Playtest")), 0)
        self.assertEqual(cache.build(self.second, "Bridge", lambda: (1, True)), 1)
        self.assertFalse(list(self.home.rglob("files.json")))

    def test_same_key_has_one_producer(self):
        compiled = []

        def launch(root):
            def build():
                compiled.append(root)
                return self.compile(root)
            return cache.build(root, "Bridge", build)

        with ThreadPoolExecutor(2) as pool:
            self.assertEqual(list(pool.map(launch, (self.first, self.second))), [0, 0])
        self.assertEqual(len(compiled), 1)
