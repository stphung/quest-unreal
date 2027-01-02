"""Exercise the build without an editor, Blender, network access or player data."""
from __future__ import annotations

import ast
from concurrent.futures import ThreadPoolExecutor
from contextlib import ExitStack, redirect_stdout
from functools import lru_cache
from io import BytesIO, StringIO
import json
import math
import os
import re
from pathlib import Path
import runpy
import shutil
import struct
import subprocess
import sys
from tempfile import TemporaryDirectory
from threading import Barrier, Timer, current_thread
import unittest
from types import SimpleNamespace
from unittest.mock import MagicMock, patch

import art_cache
import build_art as art
import figure_fbx as fbx

PACKAGE = bytes.fromhex("c1832a9e") + b"\x05" * 512


def figure_fbx(seed, payload=b"figure", parent=0):
    """Small binary FBX 7400 with changing export time, object IDs, pose and connections."""
    data = bytearray(b"Kaydara FBX Binary  \x00\x1a\x00" + struct.pack("<I", 7400))

    def node(name, props=(), children=()):
        at = len(data)
        values = b"".join(props)
        data.extend(bytes(13) + name + values)
        for child in children:
            node(*child)
        if children:
            data.extend(bytes(13))
        struct.pack_into("<IIIB", data, at, len(data), len(props), len(values), len(name))

    def uid(n):
        return b"L" + struct.pack("<q", n)

    raw = b"R" + struct.pack("<I", len(payload) + 256) + payload + bytes(256)
    node(b"FBXHeaderExtension", (), [(b"CreationTimeStamp", (), [(b"Second", [b"I" + struct.pack("<I", seed)])])])
    node(b"Documents", (), [(b"Document", [uid(seed)])])
    node(b"Objects", (), [(b"Model", [uid(seed + 1), raw]),
                          (b"Pose", [uid(seed + 2)], [(b"PoseNode", (), [(b"Node", [uid(seed + 1)])])])])
    node(b"Connections", (), [(b"C", [b"S\x02\0\0\0OO", uid(seed + 1), uid(parent)])])
    return bytes(data) + bytes(13)


class CacheTests(unittest.TestCase):
    def setUp(self):
        temp = TemporaryDirectory()
        self.addCleanup(temp.cleanup)
        self.root = Path(temp.name).resolve()
        self.cache = self.root / "Saved/SourceBuild"
        self.stage = self.cache / "Build-test"
        self.stage.mkdir(parents=True)
        config = patch.multiple(art, ROOT=self.root, CACHE=self.cache, MANIFEST=self.cache / "manifest.json")
        config.start()
        self.addCleanup(config.stop)
        shared = patch.object(art_cache, "HOME", self.root / "Shared")
        shared.start()
        self.addCleanup(shared.stop)
        self.rowan = art.packages("Rowan")
        self.hare = art.packages("GrassHare")
        self.name = "Import Meadow"
        self.steps = [art.Recipe(self.name, "initial", self.rowan + self.hare)]

    def write(self, root, path, data=PACKAGE):
        dest = root / path
        dest.parent.mkdir(parents=True, exist_ok=True)
        dest.write_bytes(data)
        return dest

    def install(self):
        dirty, keep = art.plan(self.steps, {})
        self.assertEqual(dirty, {self.name: set(self.rowan + self.hare)})
        self.assertFalse(keep)
        for path in self.rowan + self.hare:
            self.write(self.stage, path)
        art.publish(self.stage, self.steps, dirty, {}, keep)
        previous = art.load_manifest()
        self.assertEqual(art.plan(self.steps, previous), ({}, set()))
        return previous

    def test_staging_project_includes_all_importers(self):
        self.write(self.root, Path("Quest.uproject"))
        for folder in ("Binaries/" + art.host.PLATFORM, "Config", "Content/Slate"):
            (self.root / folder).mkdir(parents=True)
        startup = Path("Content/Python/init_unreal.py")
        self.write(self.root, startup)
        art.staging_project(self.stage)
        self.assertEqual((self.stage / startup).read_bytes(), PACKAGE)
        for name in ("import_generated.py", "import_sculpts.py", "import_scenery.py", "validate_scenery.py", "landmarks.py"):
            self.assertEqual((self.stage / "Tools" / name).read_bytes(), (art.TOOLS / name).read_bytes())

    def test_script_path_with_spaces_is_one_unquoted_argument(self):
        stage = self.stage / "Quest on a new Mac"
        (stage / "Tools").mkdir(parents=True)
        self.write(stage, Path("Art/Sculpt/Rowan.fbx"), b"FBX")

        def commandlet(root, log, *args):
            self.assertEqual(root, stage)
            self.assertEqual(args, ("-run=pythonscript", "-script=" + (stage / "Tools/import_generated.py").as_posix()))
            (stage / "Tools/complete").write_text(json.dumps(["Rowan"]))

        with patch.object(art, "editor", commandlet):
            art.import_assets(stage, {self.name: set(self.rowan)})

    def test_missing_package_repairs_pair_only(self):
        previous = self.install()
        (self.root / self.rowan[0]).unlink()
        dirty, keep = art.plan(self.steps, previous)
        self.assertEqual(dirty, {self.name: {self.rowan[0]}})
        for path in self.rowan:
            self.write(self.stage, path, PACKAGE + b"repair")
        art.publish(self.stage, self.steps, dirty, previous, keep)
        for path in self.hare:
            self.assertEqual(art.inventory(self.root / path), previous[self.name]["files"][str(path)])
        self.assertEqual(art.plan(self.steps, art.load_manifest(), full=True), ({}, set()))

    def meadow(self, *changes, blender="Blender", engine="UE"):
        with patch.object(art, "ROOT", art.TOOLS.parent), \
                patch.object(art.figures, "GROUPS", ("Meadow",)), \
                patch.object(art, "digest", lambda p: "different" if p.name in changes else "same"):
            self.steps = [s for s in art.recipes(blender, engine, "C++") if s.name in ("Meadow", self.name)]

    def rebuild(self, exports, **options):
        self.generated = set()

        def generate(stage, missing):
            for path in missing.get(self.steps[0].name, ()):
                if path.suffix == ".fbx":
                    self.generated.add(path.stem)
                self.write(stage, art.staged(stage, path).relative_to(stage), exports.get(path.stem, figure_fbx(1)))

        requested = set()

        def imports(stage, missing):
            for path in missing.get(self.name, ()):
                requested.add(path)
                self.write(stage, path, PACKAGE + b"import")

        with patch.object(art, "generate", generate), patch.object(art, "staging_project"), \
                patch.object(art, "import_assets", imports):
            self.build(**options)
        self.assertEqual(art.plan(self.steps, art.load_manifest(), full=True), ({}, set()))
        return requested

    def test_plan_is_read_only_and_names_the_model(self):
        self.meadow()
        self.rebuild({})
        self.meadow("captain.py")
        before = art.snapshot(self.steps)
        receipt = art.MANIFEST.read_bytes()
        with redirect_stdout(StringIO()) as output, patch.object(art_cache, "restore") as restore, \
                patch.object(art_cache, "store") as store, patch.object(art_cache, "claim") as claim:
            self.build(preview=True)
            self.assertIn("1 model · Captain", output.getvalue())
            self.assertNotIn("GrassHare", output.getvalue())
            with self.assertRaisesRegex(ValueError, "NoSuchModel"):
                self.build(force=["NoSuchModel"])
            restore.assert_not_called()
            store.assert_not_called()
            claim.assert_not_called()
        self.assertEqual(before, art.snapshot(self.steps))
        self.assertEqual(receipt, art.MANIFEST.read_bytes())

    def test_single_model_edit_seeds_the_gallery_and_keeps_siblings(self):
        self.meadow()
        self.rebuild({})
        before = art.snapshot(self.steps)
        self.meadow("captain.py")
        self.assertEqual(self.rebuild({"Captain": figure_fbx(2, b"new")}), set(art.packages("Captain")))
        self.assertEqual(self.generated, {"Captain"})
        for path, stamp in art.snapshot(self.steps).items():
            if path.stem not in ("Captain", "Captain_Skeleton", "Meadow"):
                self.assertEqual(before[path], stamp, path)

    def test_fresh_checkout_uses_verified_shared_siblings(self):
        self.meadow()
        self.rebuild({})
        art.MANIFEST.unlink()
        for step in self.steps:
            for p in step.outputs:
                (self.root / p).unlink()
        self.meadow("captain.py")
        self.assertEqual(self.rebuild({"Captain": figure_fbx(2, b"new")}), set(art.packages("Captain")))
        self.assertEqual(self.generated, {"Captain"})

    def test_shared_model_record_cannot_authorize_unrelated_siblings(self):
        self.meadow()
        self.rebuild({})
        source = self.steps[0]
        record = art_cache.HOME / source.name / source.key / "models.json"
        data = json.loads(record.read_text())
        self.meadow("aspen.py", "captain.py")
        data["models"]["Captain"] = self.steps[0].models["Captain"]
        record.write_text(json.dumps(data))
        self.assertEqual(art.shared_bases(self.steps[0], {}), [])

    def test_verified_old_key_upgrades_without_rewriting_files(self):
        self.meadow()
        self.rebuild({})
        old = json.loads(art.MANIFEST.read_text())
        aliases = {}
        for name, data in old["steps"].items():
            data["key"] = "prior-" + name
            data.pop("models", None)
            aliases[name] = (data["key"],)
        art.MANIFEST.write_text(json.dumps(old))
        before = art.snapshot(self.steps)
        with patch.object(art.art_upgrade, "keys", return_value=aliases), patch.object(art_cache, "restore") as restore:
            self.assertFalse(self.rebuild({}))
            restore.assert_not_called()
        self.assertEqual(before, art.snapshot(self.steps))
        self.assertEqual(art.load_manifest()["Meadow"]["models"], self.steps[0].models)

    def test_forced_export_import_and_library_are_independent(self):
        self.meadow()
        self.rebuild({})
        self.assertEqual(self.rebuild({"Rowan": figure_fbx(9)}, force=["Rowan"]), set())
        self.assertEqual(self.generated, {"Rowan"})
        self.assertEqual(self.rebuild({}, force=["Import Rowan"]), set(self.rowan))
        self.assertFalse(self.generated)
        self.assertEqual(self.rebuild({}, force=["Meadow"]), set())
        self.assertEqual(self.generated, set(self.steps[0].models))
        new = figure_fbx(2, b"changed")
        self.assertEqual(self.rebuild({"Rowan": new}, force=["Rowan"]), set(self.rowan))
        cached = art_cache.HOME / "Meadow" / self.steps[0].key / art.ART / "Sculpt/Rowan.fbx"
        self.assertEqual(cached.read_bytes(), new)

    def test_corrupt_gallery_cannot_seed_a_partial_export(self):
        self.meadow()
        self.rebuild({})
        gallery = self.root / art.ART / "Sculpt/Meadow.blend"
        stamp = gallery.stat().st_mtime_ns
        gallery.write_bytes(figure_fbx(7))
        os.utime(gallery, ns=(stamp, stamp))
        self.assertEqual(self.rebuild({}, force=["Captain"]), set())
        self.assertEqual(self.generated, set(self.steps[0].models))
        self.assertEqual(next((self.root / "Art/Preserved").rglob("Meadow.blend")).read_bytes(), figure_fbx(7))

    def test_missing_export_first_repairs_one_file_then_regenerates_only_its_model(self):
        self.meadow()
        self.rebuild({})
        before = art.snapshot(self.steps)
        target = art.ART / "Sculpt/Captain.fbx"
        (self.root / target).unlink()
        self.assertFalse(self.rebuild({}))
        self.assertFalse(self.generated)
        for path, stamp in art.snapshot(self.steps).items():
            if path != target:
                self.assertEqual(before[path], stamp, path)
        (self.root / target).unlink()
        (art_cache.HOME / "Meadow" / self.steps[0].key / target).unlink()
        self.assertFalse(self.rebuild({}))
        self.assertEqual(self.generated, {"Captain"})

    def test_only_a_changed_forced_rig_rebakes_motion(self):
        step = art.Recipe("Motion", "same", art.MOTION)
        for hero, changed, bake in (("Captain", True, False), ("Rowan", False, False), ("Rowan", True, True)):
            with self.subTest(hero=hero, changed=changed):
                dirty = {"Meadow": {art.ART / "Sculpt" / (hero + ".fbx")},
                         "Import Meadow": set(art.packages(hero)) if changed else set()}
                missing = dirty.copy()
                art.update_dependents(self.stage, [step], {}, {}, dirty, missing, {"Meadow": dirty["Meadow"]})
                self.assertEqual("Motion" in missing, bake)

    def test_armory_cache_miss_repeat_and_restore(self):
        def select(key):
            self.steps = [art.Recipe("Armory", key, (art.ART / "Surfaces/Armory.png",)),
                          art.Recipe("Materials", key, tuple(Path("Content") / (p + ".uasset")
                                                            for p in art.SURFACES))]

        def generate(stage, missing):
            if "Armory" in missing:
                self.write(stage, Path("Art/Surfaces/Armory.png"), PACKAGE)

        def imports(stage, missing):
            self.assertEqual(set(missing), {"Materials"})
            for path in missing["Materials"]:
                self.write(stage, path)

        for key, attempts, work in [("original", 2, 1), ("original", 0, 0),
                                    ("equipment", 2, 1), ("original", 2, 0)]:
            select(key)
            with self.subTest(key=key, attempts=attempts), patch.object(art, "staging_project"), \
                    patch.object(art_cache, "restore", wraps=art_cache.restore) as restore, \
                    patch.object(art, "generate", side_effect=generate) as render, \
                    patch.object(art, "import_assets", side_effect=imports) as load:
                self.build()
                self.assertEqual((restore.call_count, render.call_count, load.call_count), (attempts, work, work))
                self.assertEqual(art.plan(self.steps, art.load_manifest(), full=True), ({}, set()))

    def test_failed_import_keeps_exports_for_retry_without_installing_them(self):
        self.meadow()
        self.rebuild({})
        before = art.load_manifest()
        self.meadow("rowan.py")
        step = self.steps[0]

        def generate(stage, missing):
            for path in step.outputs:
                self.write(stage, art.staged(stage, path).relative_to(stage), figure_fbx(4, b"new"))

        with patch.object(art, "generate", generate), patch.object(art, "staging_project"), \
                patch.object(art, "import_assets", side_effect=RuntimeError("editor failed")), \
                self.assertRaisesRegex(RuntimeError, "editor failed"):
            self.build()
        self.assertEqual(art.load_manifest(), before)
        self.assertTrue(art_cache.restore(step, lambda path: self.root / "retry" / path))
        self.rebuild({})
        for path in step.outputs:
            self.assertEqual((self.root / path).read_bytes(), figure_fbx(4, b"new"))

    def test_changing_inputs_during_generation_cannot_seed_a_retry(self):
        self.meadow()
        initial = self.steps
        self.meadow("rowan.py")
        with patch.object(art, "tools", return_value=()), \
                patch.object(art, "recipes", side_effect=(initial, self.steps)), \
                patch.object(art, "generate"), patch.object(art_cache, "store") as store, \
                self.assertRaisesRegex(RuntimeError, "inputs changed"):
            art.build()
        store.assert_not_called()
        self.assertFalse(art.MANIFEST.exists())

    def test_changed_generator_imports_only_changed_figures(self):
        self.meadow()
        self.rebuild({})
        before = art.snapshot(self.steps)
        self.meadow("rowan.py")
        changed = self.rebuild({"Rowan": figure_fbx(4, b"finish"), "GrassHare": figure_fbx(9)})
        self.assertEqual(changed, set(self.rowan))
        after = art.snapshot(self.steps)
        for path in self.hare:
            self.assertEqual(after[path], before[path])

    def test_each_library_reuses_unchanged_packages_including_static_meshes(self):
        for group, changed, same in (("Deep", "DeepRoot", "DeepGate"),
                                     ("Bestiary", "SandWorm", "DeepSiren"),
                                     ("StormLeviathan", None, "StormLeviathan")):
            with self.subTest(group=group), patch.object(art.figures, "GROUPS", (group,)), \
                    patch.object(art.figures, "names", return_value={n for n in (changed, same) if n}):
                self.name = "Import " + group

                def select(source):
                    with patch.object(art, "ROOT", art.TOOLS.parent), \
                            patch.object(art, "digest", lambda p: source if p.name == "Grain.h" else "same"):
                        self.steps = list(art.recipes("Blender", "UE", "C++"))[:2]

                select("before")
                self.rebuild({})
                select("after")
                requested = self.rebuild({same: figure_fbx(8), changed: figure_fbx(3, b"revised")})
                self.assertEqual(requested, set(art.packages(changed)) if changed else set())

    def test_reuse_requires_the_same_importer_and_tools(self):
        self.meadow()
        all_pairs = self.rebuild({})
        changes = ("import_sculpts.py", "import_generated.py", "DefaultEngine.ini", "Quest.uproject")
        for change, tools in [*((name, {}) for name in changes), ("", {"blender": "new"}), ("", {"engine": "new"})]:
            with self.subTest(change=change, tools=tools):
                self.meadow("rowan.py", change, **tools)
                self.assertEqual(self.rebuild({}), all_pairs)
                self.meadow()
                self.rebuild({})
        self.meadow("aspen.py")
        self.assertEqual(self.rebuild({}, force=True), all_pairs)

    def test_reuse_checks_real_bytes_of_installed_pairs_and_exports(self):
        self.meadow()
        self.rebuild({})
        for path in (self.hare[1], art.ART / "Sculpt/Rowan.fbx"):
            target = self.root / path
            stamp = target.stat().st_mtime_ns
            target.write_bytes(target.read_bytes()[:-1] + b"x")
            os.utime(target, ns=(stamp, stamp))
        (self.root / art.packages("Aspen")[0]).unlink()
        self.meadow("cloth.py")
        self.assertEqual(self.rebuild({}), set(self.hare + self.rowan + art.packages("Aspen")))
        kept = list((self.root / "Art/Preserved").rglob("*.*"))
        self.assertCountEqual([path.name for path in kept], [self.hare[1].name, "Rowan.fbx"])

    def test_shared_edit_can_change_several_figures_or_none(self):
        self.meadow()
        self.rebuild({})
        self.meadow("cloth.py")
        exports = {"Rowan": figure_fbx(4, b"colour"), "Aspen": figure_fbx(5, parent=7)}
        self.assertEqual(self.rebuild(exports), set(self.rowan + art.packages("Aspen")))
        self.meadow("cloth.py", "hands.py")
        self.assertEqual(self.rebuild(exports), set())

    def test_damaged_import_cache_uses_verified_export_and_keeps_unchanged_pairs(self):
        self.meadow()
        self.rebuild({})
        previous = art.load_manifest()
        self.meadow("rowan.py")
        self.rebuild({"Rowan": figure_fbx(4, b"finish")})
        # Roll back through the shared cache, then damage one entry for the new revision.
        source, imported = self.steps
        self.meadow()
        self.rebuild({})
        (art_cache.HOME / imported.name / imported.key / self.rowan[1]).write_bytes(b"damage")
        self.meadow("rowan.py")
        self.assertEqual(self.rebuild({}), set(self.rowan))
        self.assertEqual(art.load_manifest()["Meadow"]["key"], source.key)
        self.assertNotEqual(previous["Meadow"]["key"], source.key)

    def test_edit_to_staged_export_stops_reuse_before_install(self):
        self.meadow()
        self.rebuild({})
        previous = art.load_manifest()
        self.meadow("rowan.py")
        publish = art.publish

        def edited(stage, *args):
            art.staged(stage, art.ART / "Sculpt/GrassHare.fbx").write_bytes(figure_fbx(5, b"edited later"))
            return publish(stage, *args)

        with patch.object(art, "publish", edited), self.assertRaisesRegex(RuntimeError, "changed while building"):
            self.rebuild({"Rowan": figure_fbx(4, b"finish")})
        self.assertEqual(art.load_manifest(), previous)

    def test_comparison_preserves_connections_pose_and_all_other_bytes(self):
        original = figure_fbx(1)
        other = figure_fbx(9)
        self.assertTrue(fbx.equivalent(original, other))
        pose = b"NodeL" + struct.pack("<q", 10)
        for different in (figure_fbx(9, parent=11), figure_fbx(9, parent=50),
                          other.replace(pose, b"NodeL" + struct.pack("<q", 11)),
                          other.replace(b"figure", b"colour"), other + b"x"):
            self.assertFalse(fbx.equivalent(original, different))
        for broken in (b"", original[:70], original.replace(b"Kaydara", b"Unknown"),
                       original.replace(b"ModelL", b"ModelI")):
            self.assertFalse(fbx.equivalent(broken, broken))

    def test_incomplete_import_cannot_replace_a_working_pair(self):
        previous = self.install()
        self.write(self.stage, self.rowan[0], PACKAGE + b"new")
        with self.assertRaisesRegex(RuntimeError, "Missing or truncated"):
            art.publish(self.stage, self.steps, {self.name: set(self.rowan)}, previous, set())
        self.assertEqual(art.load_manifest(), previous)
        self.assertEqual(art.plan(self.steps, previous, full=True), ({}, set()))

    def test_unknown_and_hand_edited_files_survive(self):
        previous = self.install()
        self.write(self.root, self.rowan[0], b"hand edit")
        dirty, keep = art.plan(self.steps, previous)
        self.assertEqual(keep, {self.rowan[0]})
        self.assertEqual(art.plan(self.steps, {})[1], set(self.rowan + self.hare))
        for path in self.rowan:
            self.write(self.stage, path)
        art.publish(self.stage, self.steps, dirty, previous, keep)
        saved = self.root / "Art/Preserved" / self.stage.name / self.rowan[0]
        self.assertEqual(saved.read_bytes(), b"hand edit")
        self.assertEqual(art.plan(self.steps, art.load_manifest(), full=True), ({}, set()))

    def test_hidden_edit_survives_a_sibling_repair(self):
        previous = self.install()
        model, skeleton = self.rowan
        stamp = (self.root / model).stat().st_mtime_ns
        edit = b"y" * len(PACKAGE)
        path = self.write(self.root, model, edit)
        os.utime(path, ns=(stamp, stamp))
        (self.root / skeleton).unlink()
        dirty, keep = art.plan(self.steps, previous)
        for dest in self.rowan:
            self.write(self.stage, dest)
        art.publish(self.stage, self.steps, dirty, previous, keep)
        self.assertEqual((self.root / "Art/Preserved" / self.stage.name / model).read_bytes(), edit)
        self.assertEqual(art.plan(self.steps, art.load_manifest(), full=True), ({}, set()))

    def test_shared_motion_retires_only_the_known_old_packages(self):
        retired = Path("Content/Motion/RowanWalk.uasset")
        other = Path("Content/Motion/RowanWaltz.uasset")
        shared = Path("Content/Motion/HeroWalk.uasset")
        self.write(self.root, retired)
        self.write(self.root, other)
        self.write(self.stage, shared)
        step = art.Recipe("Motion", "same", (shared,))
        art.publish(self.stage, [step], {"Motion": {shared}}, {}, set())
        self.assertFalse((self.root / retired).exists())
        self.assertEqual((self.root / "Art/Preserved" / self.stage.name / retired).read_bytes(), PACKAGE)
        self.assertTrue((self.root / other).is_file())
        self.assertTrue((self.root / shared).is_file())

    def test_concurrent_checks_finish_before_installing_any_package(self):
        previous = self.install()
        paths = self.steps[0].outputs
        for path in paths:
            self.write(self.stage, path, PACKAGE + b"new")
        main = current_thread()
        ready = Barrier(2, timeout=5)
        readers = {self.stage: set(), self.root: set()}

        def read(file):
            folder = self.stage if self.stage in file.parents else self.root
            readers[folder].add(current_thread())
            if current_thread() != main:
                ready.wait()
            # Even when checking the last old file, none may have been replaced.
            for path in paths:
                self.assertEqual((self.root / path).read_bytes(), PACKAGE)
            return art_cache.digest(file)

        with patch.object(art.host, "logical_cpus", return_value=4), patch.object(art, "digest", read):
            art.publish(self.stage, self.steps, {self.name: set(paths)}, previous, set())
        for threads in readers.values():
            self.assertEqual(len(threads), 2)
        self.assertEqual(art.plan(self.steps, art.load_manifest(), full=True), ({}, set()))

    def test_manifest_install_error_restores_every_prior_file(self):
        previous = self.install()
        for path in self.rowan:
            self.write(self.stage, path, PACKAGE + b"new")
        original = Path.replace

        def fail_manifest(src, dest):
            if dest == art.MANIFEST:
                raise OSError("simulated interrupted install")
            return original(src, dest)

        with patch.object(Path, "replace", fail_manifest), self.assertRaisesRegex(OSError, "simulated"):
            art.publish(self.stage, self.steps, {self.name: set(self.rowan)}, previous, set())
        self.assertEqual(art.load_manifest(), previous)
        self.assertEqual(art.plan(self.steps, previous, full=True), ({}, set()))

    def test_full_integrity_check_detects_damage_with_matching_size_and_date(self):
        previous = self.install()
        target = self.root / self.hare[1]
        mtime = target.stat().st_mtime_ns
        target.write_bytes(b"x" * len(PACKAGE))
        os.utime(target, ns=(mtime, mtime))
        dirty, keep = art.plan(self.steps, previous, full=True)
        self.assertEqual(dirty, {self.name: {self.hare[1]}})
        self.assertEqual(keep, {self.hare[1]})
        with self.assertRaisesRegex(RuntimeError, "valid package"):
            art.inventory(target)

    def test_already_modified_file_changed_during_build(self):
        previous = self.install()
        self.write(self.root, self.rowan[0], b"local edit")
        before = art.snapshot(self.steps)
        self.write(self.root, self.rowan[0], b"second longer edit")
        self.assertNotEqual(art.snapshot(self.steps), before)
        self.assertEqual(art.plan(self.steps, previous)[1], {self.rowan[0]})

    def test_a_new_checkout_copies_finished_art(self):
        files = self.install()[self.name]["files"]
        step = self.steps[0]
        art_cache.store(step, self.root, files)
        fresh = self.root / "Fresh"
        self.assertTrue(art_cache.restore(step, lambda path: fresh / path))
        for path in step.outputs:
            self.assertEqual(art_cache.digest(fresh / path), files[str(path)]["sha256"])
        changed = art.Recipe(step.name, "other inputs", step.outputs)
        self.assertFalse(art_cache.restore(changed, lambda path: self.root / "Other" / path))

    def build(self, **options):
        with patch.object(art, "recipes", return_value=self.steps), patch.object(art, "tools", return_value=()):
            art.build(**options)

    def share(self):
        previous = self.install()
        art_cache.store(self.steps[0], self.root, previous[self.name]["files"])
        self.assertTrue((art_cache.HOME / self.name / "initial/files.json").is_file())
        return previous

    def test_cached_repair_only_touches_the_affected_pair(self):
        previous = self.share()
        (self.root / self.rowan[1]).unlink()
        untouched = art.snapshot(self.steps)
        with patch.object(art_cache, "digest", wraps=art_cache.digest) as hashed, \
                patch.object(art, "staging_project") as project:
            self.build()
        self.assertCountEqual([call.args[0].name for call in hashed.call_args_list],
                              [p.name for p in self.rowan])
        project.assert_not_called()
        after = art.snapshot(self.steps)
        current = art.load_manifest()
        for path in self.hare:
            self.assertEqual(untouched[path], after[path])
            self.assertEqual(previous[self.name]["files"][str(path)], current[self.name]["files"][str(path)])
        self.assertEqual(art.plan(self.steps, current, full=True), ({}, set()))

    def test_fresh_restore_hashes_each_package_once_without_staging_an_editor(self):
        self.share()
        for path in self.steps[0].outputs:
            (self.root / path).unlink()
        art.MANIFEST.unlink()
        with patch.object(art_cache, "digest", wraps=art_cache.digest) as checked, \
                patch.object(art, "digest", wraps=art.digest) as hashed, \
                patch.object(art, "staging_project") as project:
            self.build()
        self.assertEqual(checked.call_count + hashed.call_count, len(self.steps[0].outputs))
        project.assert_not_called()
        self.assertEqual(art.plan(self.steps, art.load_manifest(), full=True), ({}, set()))

    def test_change_after_a_cache_hit_stops_before_install(self):
        previous = self.share()
        (self.root / self.rowan[0]).unlink()
        restore = art_cache.restore

        def changed(step, stage_path, *args):
            checked = restore(step, stage_path, *args)
            stage_path(self.rowan[1]).write_bytes(PACKAGE + b"later edit")
            return checked

        with patch.object(art_cache, "restore", changed), patch.object(art, "staging_project"), \
                self.assertRaisesRegex(RuntimeError, "changed while building"):
            self.build()
        self.assertFalse((self.root / self.rowan[0]).exists())
        self.assertEqual((self.root / self.rowan[1]).read_bytes(), PACKAGE)
        self.assertEqual(art.load_manifest(), previous)

    def test_warm_scan_checks_each_output_once_and_verify_still_hashes_all(self):
        self.share()
        original = Path.lstat
        reads = []

        def count(path, *args, **kwargs):
            if path.suffix == ".uasset":
                reads.append(path)
            return original(path, *args, **kwargs)

        with patch.object(Path, "lstat", count), patch.object(art, "digest", wraps=art.digest) as hashed:
            self.build()
            hashed.assert_not_called()
            self.assertCountEqual(reads, [self.root / p for p in self.steps[0].outputs])
            self.build(verify=True)
            self.assertEqual(hashed.call_count, len(self.steps[0].outputs))

    def test_damage_in_a_cached_repair_falls_back_to_reimporting_the_pair(self):
        self.share()
        (self.root / self.rowan[0]).unlink()
        (art_cache.HOME / self.name / "initial" / self.rowan[1]).write_bytes(PACKAGE + b"damage")

        def reimport(stage, missing):
            self.assertEqual(missing, {self.name: {self.rowan[0]}})
            for path in self.rowan:
                self.assertFalse((stage / path).exists())
                self.write(stage, path, PACKAGE + b"rebuilt")

        with patch.object(art, "staging_project") as project, patch.object(art, "import_assets", reimport):
            self.build()
        project.assert_called_once()
        self.assertEqual(art.plan(self.steps, art.load_manifest(), full=True), ({}, set()))

    def test_waiter_rechecks_after_publication_or_producer_failure(self):
        # A different process with a separate install tree, sharing only the cache.
        worker = """
import sys
from pathlib import Path
import build_art as art
import art_cache

art.ROOT = Path(sys.argv[1])
art.CACHE = art.ROOT / "Saved/SourceBuild"
art.CACHE.mkdir(parents=True)
art.MANIFEST = art.CACHE / "manifest.json"
art_cache.HOME = Path(sys.argv[2])
step = art.Recipe("Import Meadow", "initial", art.packages("Rowan") + art.packages("GrassHare"))
art.recipes = lambda: [step]
art.tools = lambda: ()
art.staging_project = lambda stage: None
def generate(stage, missing):
    print("producer ran")
    for path in step.outputs:
        (stage / path).parent.mkdir(parents=True, exist_ok=True)
        (stage / path).write_bytes(bytes.fromhex("c1832a9e") + b"x" * 512)
art.import_assets = generate
art.build()
"""
        files = self.install()[self.name]["files"]
        step = self.steps[0]
        for publish in (True, False):
            fresh = self.root / str(publish)
            with self.subTest(publish=publish), ExitStack() as cleanup:
                owner = cleanup.enter_context(ExitStack())
                art_cache.claim(step, owner)
                child = subprocess.Popen([sys.executable, "-B", "-c", worker, str(fresh), str(art_cache.HOME)],
                                         cwd=art.TOOLS, stdout=subprocess.PIPE, stderr=subprocess.STDOUT, text=True)
                cleanup.enter_context(child)
                cleanup.callback(child.kill)
                # Bound the wait even if a broken implementation never prints.
                timer = Timer(20, child.kill)
                timer.start()
                cleanup.callback(timer.cancel)
                output = child.stdout.readline() + child.stdout.readline()
                self.assertIn("Waiting for another worktree", output)
                if publish:
                    art_cache.store(step, self.root, files)
                owner.close()
                output += child.stdout.read()
                self.assertEqual(child.wait(), 0, output)
                self.assertEqual("producer ran" in output, not publish, output)
                for path in step.outputs:
                    self.assertEqual((fresh / path).read_bytes(), PACKAGE if publish else PACKAGE[:4] + b"x" * 512)
                shutil.rmtree(art_cache.HOME / step.name)

    def test_miss_explains_changes_from_local_or_shared_inputs(self):
        files = self.install()[self.name]["files"]
        old = art.Recipe(self.name, "old", self.rowan + self.hare, inputs={"Tools/test.py": "1", "Blender": "a"})
        new = art.Recipe(self.name, "new", old.outputs, inputs={"Tools/test.py": "2", "Blender": "b"})
        art_cache.store(old, self.root, files)
        for prior in (None, {"key": old.key, "inputs": old.inputs}):
            self.assertEqual(art_cache.reason(new, prior, new.outputs, False), "changed Blender, Tools/test.py")
        self.assertIn("Rowan", art_cache.reason(new, {"key": new.key}, self.rowan, False))
        self.assertEqual(art_cache.reason(new, None, new.outputs, True), "forced")
        (art_cache.HOME / old.name / old.key / "inputs.json").write_text("broken")
        self.assertIn("unavailable", art_cache.reason(new, None, new.outputs, False))
        self.assertTrue(art_cache.restore(old, lambda p: self.root / "Fresh" / p))

    def test_incomplete_entry_can_be_republished(self):
        step = self.steps[0]
        files = self.install()[step.name]["files"]
        entry = art_cache.HOME / step.name / step.key
        for missing in ("files.json", self.rowan[0]):
            art_cache.store(step, self.root, files)
            (entry / missing).unlink()
            self.assertIsNone(art_cache.restore(step, lambda path: self.root / "Fresh" / path))
            self.assertFalse(entry.exists())
        art_cache.store(step, self.root, files)
        self.assertTrue(art_cache.restore(step, lambda path: self.root / "Fresh" / path))

    def test_a_damaged_shared_copy_is_built_again(self):
        files = self.install()[self.name]["files"]
        step = self.steps[0]
        art_cache.store(step, self.root, files)
        shared = art_cache.HOME / step.name / step.key / self.rowan[0]
        shared.write_bytes(shared.read_bytes()[:-1] + b"x")
        fresh = self.root / "Fresh"
        self.assertFalse(art_cache.restore(step, lambda path: fresh / path))
        self.assertFalse(any((fresh / path).exists() for path in step.outputs))
        self.assertFalse(shared.exists())

    def test_the_shared_folder_forgets_old_versions(self):
        files = self.install()[self.name]["files"]
        for i in range(art_cache.KEEP + 2):
            art_cache.store(art.Recipe(self.name, f"key{i}", self.steps[0].outputs), self.root, files)
            os.utime(art_cache.HOME / self.name / f"key{i}", (i, i))
        kept = {p.name for p in (art_cache.HOME / self.name).iterdir()}
        self.assertEqual(kept, {f"key{i}" for i in range(2, art_cache.KEEP + 2)})

    def test_every_import_is_shared_out_once(self):
        names = [f"Beast{i}" for i in range(70)]
        ready = Barrier(3, timeout=5)
        dirty = {"Import Bestiary": {p for name in names for p in art.packages(name)}}
        for i, name in enumerate(names):
            # A repair may use a freshly staged file or the installed export.
            root, folder = (self.root, art.ART) if i % 2 else (self.stage, Path("Art"))
            self.write(root, folder / "Sculpt" / (name + ".fbx"), b"FBX" + bytes(i))
        requested = []

        def commandlet(project, log, *args):
            ready.wait()  # The normal cache can start all editors together.
            request = json.loads((project / "Tools/request.json").read_text())
            self.assertEqual(request["models"], [names[-1], *sorted(names[:-1])])
            subprocess.run([sys.executable, "-B", project / "Tools/import_generated.py"], check=True)
            chosen = json.loads((project / "Tools/complete").read_text())
            self.assertEqual(chosen, (project / "Tools/validated").read_text().split())
            requested.append((project, chosen))
            for name in chosen:
                self.assertEqual((project / "Art/Sculpt" / (name + ".fbx")).read_bytes(), b"FBX" + bytes(names.index(name)))
                for path in art.packages(name):
                    self.write(project, path)

        def project(folder):
            tools = folder / "Tools"
            tools.mkdir()
            (tools / "import_generated.py").write_bytes((art.TOOLS / "import_generated.py").read_bytes())
            (tools / "import_sculpts.py").write_text("for source in sources: assert source.is_file()\n")
            (tools / "validate_scenery.py").write_text(
                "from pathlib import Path\n"
                "def require(models, batch):\n"
                "    assert batch in (1, 12, 24)\n"
                "    Path(__file__).with_name('validated').write_text(' '.join(models))\n")
            (tools / "validated").touch()

        project(self.stage)
        # The Windows verifier supplies UE-LocalDataCachePath. Use the
        # default cache for this barrier on every host.
        default_cache = {prefix + key: "" for prefix in ("UE_", "UE-")
                         for key in ("ZenDataPath", "ZenSubprocessDataPath", "LocalDataCachePath")}
        with patch.object(art, "editor", commandlet), patch.object(art, "staging_project", project), \
                patch.object(art, "importers", return_value=3), \
                patch.dict(os.environ, default_cache):
            art.import_assets(self.stage, dirty)
        self.assertEqual(len({p for p, _ in requested}), 3)
        self.assertEqual(sorted(n for _, some in requested for n in some), sorted(names))
        for path in dirty["Import Bestiary"]:
            self.assertTrue((self.stage / path).exists())

    def test_cache_startup_failure_stops_other_editors(self):
        (self.stage / "Tools").mkdir()
        self.write(self.stage, Path("Art/Sculpt/Rowan.fbx"), b"FBX")
        with patch.dict(os.environ, UE_ZenDataPath=str(self.root / "Zen")), \
                patch.object(art, "importers", return_value=3), patch.object(art, "staging_project") as extra, \
                patch.object(art, "editor", side_effect=RuntimeError("editor startup failed")) as start:
            with self.assertRaisesRegex(RuntimeError, "editor startup failed"):
                art.import_assets(self.stage, {self.name: set(self.rowan)})
        start.assert_called_once()
        extra.assert_not_called()

    def test_import_rejects_missing_or_duplicate_claims(self):
        for i, claimed in enumerate(([], ["Rowan", "Rowan"], ["Other"])):
            stage = self.stage / str(i)
            (stage / "Tools").mkdir(parents=True)
            self.write(stage, Path("Art/Sculpt/Rowan.fbx"), b"FBX")

            def commandlet(project, log, *args):
                (project / "Tools/complete").write_text(json.dumps(claimed))

            with patch.object(art, "editor", commandlet), self.assertRaisesRegex(RuntimeError, "exactly once"):
                art.import_assets(stage, {self.name: set(self.rowan)})

    def test_incomplete_manifest_stops_before_install(self):
        art.MANIFEST.write_text('{"format":1,"steps":{"Meadow":{}}}')
        with self.assertRaisesRegex(RuntimeError, "metadata"):
            art.load_manifest()

    def test_redirected_folder_is_never_written(self):
        other = self.root / "unrelated"
        other.mkdir()
        (self.root / "Content").symlink_to(other, target_is_directory=True)
        with self.assertRaisesRegex(RuntimeError, "redirected"):
            art.plan(self.steps, {})
        self.assertFalse(list(other.iterdir()))


class SourceTests(unittest.TestCase):
    def test_only_exact_inputs_and_intact_model_analysis_skip_the_python_scan(self):
        planner = art.model_inputs
        with TemporaryDirectory() as folder, patch.object(planner, "analyze", wraps=planner.analyze) as scan:
            memo = Path(folder) / "analysis.json"

            def plan(value="original", names=("One",), path=memo):
                with planner.reuse_analysis(path):
                    return planner.model_keys("Example", names, art.TOOLS, {"source": value})

            expected = plan()
            self.assertEqual(plan(), expected)
            self.assertEqual(scan.call_count, 1)
            data = json.loads(memo.read_text())
            data["Example"]["models"]["One"] = "incorrect"
            memo.write_text(json.dumps(data))
            self.assertEqual(plan(), expected)
            self.assertEqual(scan.call_count, 2)
            memo.write_text("unfinished")
            self.assertEqual(plan(), expected)
            self.assertNotEqual(plan("other"), expected)
            self.assertEqual(set(plan("other", ("Two",))), {"Two"})
            self.assertEqual(scan.call_count, 5)
            old = memo.read_bytes()
            self.assertEqual(plan(path=None), expected)
            self.assertEqual(memo.read_bytes(), old)
            self.assertEqual(scan.call_count, 6)

    def test_process_limits_respect_memory_cpu_and_independent_overrides(self):
        capacity = art.host.Capacity
        with patch.dict(os.environ):
            os.environ.pop("QUEST_BLENDER_JOBS", None)
            os.environ.pop("QUEST_IMPORTERS", None)
            # Capacity in logical CPUs, total GiB and currently available GiB.
            for spec, jobs, editors, readers in (
                    ((8, 15, 13), 5, 3, 4), ((8, 15, 6), 3, 1, 4),
                    ((10, 24, 20), 8, 4, 5), ((10, 24, 9), 4, 2, 5),
                    ((8, 8, 6), 2, 1, 4), ((12, 32, 24), 10, 4, 6),
                    ((32, 64, 55), 21, 6, 8), ((2, 64, 30), 2, 1, 1),
                    ((1, 3, 0), 1, 1, 1)):
                machine = capacity(*spec)
                with self.subTest(machine=machine):
                    self.assertEqual(art.figures.jobs(machine), jobs)
                    self.assertEqual(art.importers(824, machine), editors)
                    self.assertEqual(art.readers(machine.cpus), readers)
            machine = capacity(8, 15, 13)
            self.assertEqual(art.importers(59, machine), 1)
            self.assertEqual(art.importers(60, machine), 2)
            os.environ["QUEST_BLENDER_JOBS"] = "1"
            self.assertEqual(art.figures.jobs(machine), 1)
            self.assertEqual(art.importers(824, machine), 3)
            os.environ.update(QUEST_IMPORTERS="1", QUEST_BLENDER_JOBS="99")
            self.assertEqual(art.importers(824, machine), 1)
            self.assertEqual(art.figures.jobs(machine), 5)
            os.environ["QUEST_IMPORTERS"] = "99"
            self.assertEqual(art.importers(824, machine), 3)
            os.environ["QUEST_BLENDER_JOBS"] = "many"
            with self.assertRaisesRegex(ValueError, "QUEST_BLENDER_JOBS"):
                art.figures.jobs(machine)
            os.environ["QUEST_IMPORTERS"] = "many"
            with self.assertRaisesRegex(ValueError, "QUEST_IMPORTERS"):
                art.importers(824, machine)

    def test_only_scenery_uses_the_graphics_memory_limit(self):
        machine = art.host.Capacity(16, 64, 40)
        with patch.object(art.host, "free_gpu_memory") as free:
            self.assertEqual(art.figures.shares(art.TOOLS, "Warband", 16, machine), 10)
            self.assertEqual(art.figures.shares(art.TOOLS, "Bestiary", 16, machine), 16)
            self.assertEqual(art.figures.shares(art.TOOLS, "Meadow", 16, machine), 1)
            free.assert_not_called()
            for gib, expected in ((7.4, 3), (23.4, 11), (None, 13), (0, 1)):
                free.return_value = gib
                self.assertEqual(art.figures.shares(art.TOOLS, "Deep", 16, machine), expected)
            free.return_value = None
            self.assertEqual(art.figures.shares(art.TOOLS, "Deep", 8, art.host.Capacity(10, 24, 20)), 6)
            self.assertEqual(art.figures.shares(art.TOOLS, "Deep", 8, art.host.Capacity(10, 24, 7)), 2)

    def test_validation_leaves_room_for_the_editor(self):
        for gib, batch in ((5, 24), (3.5, 12), (1, 1)):
            self.assertEqual(art.validation_batch(art.host.Capacity(2, 8, gib), 1), batch)

    def test_two_cpus_keep_checks_serial(self):
        with patch.object(art.host, "logical_cpus", return_value=2):
            readers = list(art.file_checks([1, 2, 3], lambda _: current_thread()))
        self.assertEqual(readers, [current_thread()] * 3)

    def test_cycles_checks_the_driver_and_handles_cpu_only_machines(self):
        with patch.dict(sys.modules, bpy=MagicMock(), numpy=MagicMock()):
            choose = runpy.run_path(str(art.TOOLS / "deepset/studio.py"))["lighting_device"]
        for advertised, usable, expected in (
                (("NONE", "OPTIX", "CUDA"), ("CUDA", "OPTIX"), "OPTIX"),
                (("NONE", "CUDA", "OPTIX"), ("CUDA",), "CUDA"),
                (("NONE", "METAL"), ("METAL",), "METAL"),
                (("NONE", "HIP"), ("HIP",), "HIP"),
                (("NONE", "ONEAPI"), ("ONEAPI",), "ONEAPI"),
                (("NONE", "CUDA"), (), None),
                (("NONE",), (), None), ((), (), None)):
            with self.subTest(advertised=advertised, usable=usable):
                prefs = MagicMock(compute_device_type="NONE")
                prefs.devices = [SimpleNamespace(type=k, name=k, id=k, use=True, meets_driver_requirement=k in usable)
                                 for k in (*advertised, "CPU") if k != "NONE"]
                prefs.get_device_types.return_value = [(kind,) for kind in advertised]
                prefs.get_devices_for_type.side_effect = lambda k: [d for d in prefs.devices if d.type in (k, "CPU")]
                prefs.has_active_device.side_effect = lambda: prefs.compute_device_type in usable
                context = SimpleNamespace(preferences=SimpleNamespace(addons={"cycles": SimpleNamespace(preferences=prefs)}))
                self.assertEqual(choose(context), "GPU" if expected else "CPU")
                if expected:
                    self.assertEqual(prefs.compute_device_type, expected)
                    self.assertEqual([device.type for device in prefs.devices if device.use], [expected])

    def test_generation_limit_includes_every_library_joins_and_portraits(self):
        work = []

        def generate(command, *, env=None, **options):
            if env is None:
                work.append((current_thread(), "Paint", ""))
                return
            script, share = Path(command[-1]), env["QUEST_SHARE"]
            group = next(name for name, path in art.figures._SCRIPTS.items() if path == script.name)
            work.append((current_thread(), group, share))
            folder = script.parents[1] / "Art/Sculpt"
            folder.mkdir(parents=True, exist_ok=True)
            if share in ("", "join") and group not in art.figures.SCENERY:
                (folder / f"{group}.blend").write_bytes(bytes(1024))
            return subprocess.CompletedProcess(command, 0, stdout="")

        def portraits(*args):
            work.append((current_thread(), "Armory", ""))

        for limit in (1, 2):
            work.clear()
            with self.subTest(limit=limit), TemporaryDirectory() as temp, \
                    patch.object(art, "CACHE", Path(temp)), patch.object(art.host, "capacity", return_value=art.host.Capacity(8, 16, 12)), \
                    patch.object(art.figures, "jobs", return_value=limit), patch.object(art.figures, "names", return_value=set()), \
                    patch.object(art.host, "free_gpu_memory", return_value=None), \
                    patch.object(art.build_armory, "export", portraits), patch("subprocess.run", generate), \
                    patch.object(art.host, "compile_cpp"), patch.object(art, "PAINT", {"grain.cpp": "Grain.dds"}):
                art.generate(Path(temp), {*art.figures.GROUPS, "Armory", "Paint"})
                self.assertLessEqual(len({thread for thread, _, _ in work}), limit)
                for group in (*art.figures.GROUPS, "Armory", "Paint"):
                    shares = [share for _, name, share in work if name == group]
                    if limit == 1 or group in ("Meadow", "StormLeviathan", "Armory", "Paint"):
                        self.assertEqual(shares, [""])
                    else:
                        if group != "Deep":
                            self.assertEqual(shares.pop(), "join")
                        self.assertCountEqual(shares, ["0", "1"])

    # A Mac asks vm_stat for its free memory. That must not reach a replaced subprocess.run.
    MACHINE = art.figures.host.Capacity(cpus=8, total=32., available=24.)

    def test_failed_share_does_not_join_or_publish(self):
        shares = []

        def broken(command, *, env, **options):
            share = env["QUEST_SHARE"]
            shares.append(share)
            return subprocess.CompletedProcess(command, int(share == "1"), stdout="test output")

        with TemporaryDirectory() as temp, patch.object(art.figures, "jobs", return_value=2), \
                patch.object(art.figures.host, "capacity", return_value=self.MACHINE), \
                patch("subprocess.run", broken):
            log, output = Path(temp) / "log", Path(temp) / "exports"
            with self.assertRaises(subprocess.CalledProcessError):
                art.figures.build(art.TOOLS, output, Path("blender"), "Bestiary", log=log)
            self.assertEqual(log.read_text().count("test output"), 2)
            self.assertCountEqual(shares, ["0", "1"])
            self.assertFalse(output.exists())

    def test_single_warband_worker_writes_the_final_library(self):
        def blender(command, *, env, **options):
            share = env["QUEST_SHARE"]
            sculpt = Path(command[-1]).parents[1] / "Art/Sculpt"
            sculpt.mkdir(parents=True)
            name = f"Warband-{share}.blend" if share else "Warband.blend"
            (sculpt / name).write_bytes(bytes(1024))
            return subprocess.CompletedProcess(command, 0, stdout="")

        with TemporaryDirectory() as folder, patch.object(art.figures, "jobs", return_value=1), \
                patch.object(art.figures, "names", return_value=set()), \
                patch.object(art.figures.host, "capacity", return_value=self.MACHINE), \
                patch("subprocess.run", blender):
            output = Path(folder) / "exports"
            art.figures.build(art.TOOLS, output, Path("blender"), "Warband", log=Path(folder) / "log")
            self.assertTrue((output / "Warband.blend").is_file())

    @staticmethod
    def keys():
        return {step.name: step.key for step in art.recipes("Blender", "UE", "C++")}

    def test_individual_builders_and_shared_rigs(self):
        self.reuse_fixed_inputs()

        def libraries():
            return {s.name: s.models for s in art.recipes("Blender", "UE", "C++") if s.models}

        before = libraries()
        original = lru_cache(None)(art.digest)
        for relative, group, expected in (
                ("aspen.py", "Meadow", {"Aspen"}),
                ("captain.py", "Meadow", {"Captain"}),
                ("rowan.py", "Meadow", {"Rowan", "Captain", "FieldBoar", "GrassHare"}),
                ("rowan.py", "Warband", {n for n in before["Warband"] if n.endswith(("Three", "Four"))}),
                ("company/scout.py", "Warband", {n for n in before["Warband"] if n.startswith("MercScout")}),
                ("deepset/shallows.py", "Deep", {n for n in before["Deep"] if re.match(r"Deep(Hall|Far)0[123]", n)})):
            with self.subTest(relative=relative, group=group), patch.object(
                    art, "digest", lambda p: "changed" if p == art.TOOLS / relative else original(p)):
                values = libraries()[group]
                self.assertEqual({n for n in values if values[n] != before[group][n]}, expected)

    def test_one_monster_registration_only_changes_its_own_export(self):
        script = art.TOOLS / "bestiary.py"
        original = Path.open
        edit = script.read_bytes().replace(b"'AmberWasp': carapace.wasp,", b"'AmberWasp': partial(carapace.wasp,moth=True),")

        def read(path, *args, **kwargs):
            return BytesIO(edit) if path == script else original(path, *args, **kwargs)

        def monsters():
            return next(s.models for s in art.recipes("Blender", "UE", "C++") if s.name == "Bestiary")

        before = monsters()
        with patch.object(Path, "open", read):
            after = monsters()
        self.assertEqual({name for name in before if before[name] != after[name]}, {"AmberWasp"})

    def reuse_fixed_inputs(self, *, edit_driver=False):
        # These cases override digests or a single script. The model lists
        # and files on disk stay fixed for the duration of this test.
        fixed = [(art.figures, "names"), (art.figures, "sources"),
                 (art, "digest" if edit_driver else "driver_keys")]
        for owner, name in fixed:
            cached = patch.object(owner, name, lru_cache(None)(getattr(owner, name)))
            cached.start()
            self.addCleanup(cached.stop)

        # Always build every recipe. Reuse its per-model analysis only for
        # exactly the same library, builders, tool versions and source hashes.
        model_keys = art.model_inputs.model_keys

        @lru_cache(None)
        def library(group, names, tools, inputs):
            return model_keys(group, names, tools, dict(inputs))

        cached = patch.object(art.model_inputs, "model_keys", lambda group, names, tools, inputs:
                              library(group, tuple(names), tools, tuple(inputs.items())))
        cached.start()
        self.addCleanup(cached.stop)

    def test_armory_stops_at_the_export_exit(self):
        self.reuse_fixed_inputs()
        meadow = art.ROOT / "Source/Quest/Meadow.cpp"
        source = meadow.read_bytes()
        original = Path.open

        def keys(data):
            def read(path, *args, **kwargs):
                return BytesIO(data) if path == meadow else original(path, *args, **kwargs)

            with patch.object(Path, "open", read):
                return self.keys()

        baseline = keys(source)
        camera = b"Lens->SetFieldOfView(38)"
        flag = b'FParse::Param(FCommandLine::Get(), TEXT("QuestArmory"))'
        export = b"Meadow::Armory::Export()"
        pose = b"void AMeadowHUD::Pose()"
        for old, new in [(camera, b"Lens->SetFieldOfView(39)"), (pose, pose + b" // gameplay")]:
            self.assertIn(old, source)
            self.assertEqual(keys(source.replace(old, new)), baseline)

        self.assertNotEqual(keys(b"// setup\n" + source)["Armory"], baseline["Armory"])
        for old, new in [(flag, b"false"), (export, b"false"), (export, export + b" && true"),
                         (b"QuestDepartureParts", b"OtherParts"),
                         (flag, flag.replace(b"QuestArmory", b"OtherFlag")),
                         (b"", b"\n// " + export), (b"", b"\n// " + flag)]:
            data = source.replace(old, new) if old else source + new
            with self.subTest(new=new):
                changed = keys(data)
                self.assertEqual({k for k in baseline if baseline[k] != changed[k]}, {"Armory", "Materials"})
                # An unrecognized or ambiguous route must track the whole file.
                self.assertNotEqual(changed["Armory"], keys(data + b"\n")["Armory"])

    def test_python_315_upgrade_keeps_only_matching_paint_inputs(self):
        # The old d0eee67 and c7fc711 recipes with these synthetic source and compiler inputs.
        inputs = {"Tools/ground.cpp": "4" * 64, "Compiler": "Test compiler"}
        paint = art.Recipe("Paint", "", (), inputs=inputs)
        expected = {
            "93b141c0fb2f51196d8847acd06d12550f5c58fca837bb7ef55dc33eb40fc90f",
            "5cf05d8202c2a63de02838b1d13ece52e5831e9922ad4070a55ad579b2c323de",
        }
        with patch.object(art.art_upgrade, "digest", return_value=art.art_upgrade.CURRENT):
            self.assertTrue(expected.issubset(art.art_upgrade.keys([paint], art.TOOLS)["Paint"]))
            inputs["Tools/ground.cpp"] = "5" * 64
            self.assertTrue(expected.isdisjoint(art.art_upgrade.keys([paint], art.TOOLS)["Paint"]))

    def test_driver_changes_only_spare_figures_for_known_data(self):
        self.reuse_fixed_inputs(edit_driver=True)
        driver = art.TOOLS / "build_art.py"
        source = driver.read_bytes()
        baseline = self.keys()
        original = Path.open
        for edit, expected in [
            (source + b"\n# Build notes\n", set()),
            (source.replace(b'Painting the terrain', b'Preparing the terrain'), set()),
            (source.replace(b'budget // 4', b'budget // 5'), set()),
            (source.replace(b'Unknown art recipe', b'Unknown target'), set()),
            (source.replace(b'build_motion.SOURCES', b'build_motion.STRIKES'), {"Motion"}),
            (source.replace(b'QuestLandscapeBrush.h', b'OtherBrush.h'), {"Materials"}),
            (source.replace(b'QuestLandscapeBrush.h', b'../Other.h'), set(baseline)),
            (source.replace(b'"M_Meadow"', b'"M_Field"'), {"Materials"}),
            (source.replace(b'"impact.ush"', b'"other.ush"'), {"Materials"}),
            (source.replace(b'"impact.ush"', b'pick_shader()'), set(baseline)),
            (source.replace(b'"impact.ush"', b'"other.py"'), set(baseline)),
            (source.replace(b'"impact.ush"', b'"../other.ush"'), set(baseline)),
            (source.replace(b', "landmarks.py"', b''), set()),
            (source.replace(b'"landmarks.py"', b'"unknown.py"'),
             {"Motion", "Armory", "Materials", *("Import " + g for g in art.figures.GROUPS)}),
            (source.replace(b'figures.submit(', b'figures.export('), set(baseline)),
            (source + b"\nUNKNOWN = 1\n", set(baseline)),
        ]:
            self.assertNotEqual(edit, source)

            def read(path, *args, **kwargs):
                return BytesIO(edit) if path == driver else original(path, *args, **kwargs)

            with self.subTest(expected=expected), patch.object(Path, "open", read):
                changed = {name for name, key in self.keys().items() if key != baseline[name]}
                self.assertEqual(changed, expected)

    def test_previous_imports_are_reusable_only_outside_the_hero_library(self):
        migration = art.art_upgrade
        original = art.digest

        def recipes(importer, version="UE"):
            with patch.object(art, "digest", lambda p: importer if p.name == "import_sculpts.py" else original(p)):
                return list(art.recipes("Blender", version, "C++"))

        steps = recipes(migration.SOCKET_IMPORT)
        before = {s.name: s.key for s in recipes(migration.BEFORE_SOCKET)}

        def restored(steps):
            aliases = migration.keys(steps, art.TOOLS)
            return {name for name in aliases if before[name] in aliases[name]}

        expected = {"Import Bestiary", "Import Warband", "Import StormLeviathan"}
        self.assertEqual(restored(steps), expected)
        self.assertFalse(restored(recipes("unknown")))
        self.assertFalse(restored(recipes(migration.SOCKET_IMPORT, "new engine")))
        self.assertFalse({"Motion", "Import Meadow"} & migration.keys(steps, art.TOOLS).keys())

    def test_shared_inputs_are_read_once_per_recipe_scan(self):
        with patch.object(art, "digest", wraps=art.digest) as hashed:
            self.keys()
            inputs = [call.args[0] for call in hashed.call_args_list]
            self.assertEqual(len(inputs), len(set(inputs)))
            self.keys()
            self.assertEqual(hashed.call_count, 2 * len(inputs))

    def test_equipment_harness_only_rebuilds_portraits_and_materials(self):
        self.reuse_fixed_inputs()
        # An older checkout can draw the gear inline. Exercise both split files
        # without writing into the real source tree.
        exists = Path.is_file
        harness = {"Harness.h", "Harness.cpp"}
        with patch.object(Path, "is_file", lambda p: p.name in harness or exists(p)):
            with patch.object(art, "digest", lambda p: "before"):
                baseline = self.keys()
            for name in harness:
                with self.subTest(name=name), patch.object(
                        art, "digest", lambda p: "after" if p.name == name else "before"):
                    changed = {key for key, value in self.keys().items() if value != baseline[key]}
                    self.assertEqual(changed, {"Armory", "Materials"})

    def test_invalidation_follows_sources(self):
        self.reuse_fixed_inputs()
        # Each case overrides just one digest. No source on disk changes.
        original = lru_cache(None)(art.digest)
        baseline = self.keys()
        # Substitute a digest without changing the real working tree.
        for edited, expected in [
            ("build_figures.py", set(baseline) - {"Armory", "Paint", "Materials"}),
            # The mercenaries are the two heroes in other gear.
            ("rowan.py", {"Meadow", "Import Meadow", "Motion", "Warband", "Import Warband"}),
            ("bestiary.py", {"Bestiary", "Import Bestiary"}),
            ("finales.py", {"Bestiary", "Import Bestiary"}),
            ("warband.py", {"Warband", "Import Warband"}),
            ("captain.py", {"Meadow", "Import Meadow"}),
            ("saboteur.py", {"Warband", "Import Warband"}),
            # Both wear the same bodies.
            ("hands.py", {"Meadow", "Import Meadow", "Motion", "Warband", "Import Warband"}),
            ("road.py", {"Meadow", "Import Meadow", "Motion", "Warband", "Import Warband"}),
            ("Traveler.cpp", {"Armory", "Materials"}),
            ("Forging.h", {"Armory", "Materials"}),
            ("Armory.h", {"Armory", "Materials"}),
            ("equipment_atlas.py", {"Armory", "Materials"}),
            ("Gloves.cpp", {"Armory", "Materials"}),
            ("Hand.h", {"Armory", "Materials"}),
            ("Grain.h", set(baseline)),
            ("fabrics.py", set(baseline) - {"Armory", "Paint", "Materials"}),
            ("grain.cpp", {"Paint", "Materials"}),
            ("sunbreak.cpp", {"Paint", "Materials"}),
            ("breeze.ush", {"Materials"}),
            ("impact.ush", {"Materials"}),
            ("board_sine.ush", {"Materials"}),
            ("forge_sparks.ush", {"Materials"}),
            ("forge_motes.ush", {"Materials"}),
            ("forge_stars.ush", {"Materials"}),
            ("lantern_stars.ush", {"Materials"}),
            ("trial_motes.ush", {"Materials"}),
            ("victory_stars.ush", {"Materials"}),
            ("receipt_stars.ush", {"Materials"}),
            ("fusion_trail.ush", {"Materials"}),
            ("fusion_spawn.ush", {"Materials"}),
            ("fusion_merge.ush", {"Materials"}),
            ("embers.ush", {"Materials"}),
            ("cinder.ush", {"Materials"}),
            ("plumes.ush", {"Materials"}),
            ("prism.ush", {"Materials"}),
            ("wind.ush", {"Materials"}),
            ("lightning.ush", {"Materials"}),
            ("origin.ush", {"Materials"}),
            ("strands.ush", {"Materials"}),
            ("pollen.ush", {"Materials"}),
            ("drift.ush", {"Materials"}),
            ("whitecaps.ush", {"Materials"}),
            ("gale_rain.ush", {"Materials"}),
            ("shore.ush", {"Materials"}),
            ("vents.ush", {"Materials"}),
            ("deep_air.ush", {"Materials"}),
            ("deep_events.ush", {"Materials"}),
            ("deep_break.ush", {"Materials"}),
            ("deep_rise.ush", {"Materials"}),
            ("deep_gateway.ush", {"Materials"}),
            ("flock.ush", {"Materials"}),
            ("crystals.ush", {"Materials"}),
            ("QuestLandscapeBrush.h", {"Materials"}),
            ("QuestTerrainArt.h", {"Materials"}),
            ("drift_wind.ush", {"Materials"}),
            ("draw_four.ush", {"Materials"}),
            ("trail_axis.ush", {"Materials"}),
            ("spray.ush", {"Materials"}),
            ("earth.ush", {"Materials"}),
            ("BuildImpacts.cpp", {"Materials"}),
            ("named.ush", {"Materials"}),
            ("painted.ush", {"Materials"}),
            ("vault.ush", {"Materials"}),
            ("finish_graph.py", {"Materials"}),
            ("shallows.py", {"Deep", "Import Deep"}),
            ("deep_surface.py", {"Materials"}),
            # Scenery has an importer of its own.
            ("import_scenery.py", {"Import Deep"}),
            ("build_armory.py", {"Armory", "Materials"}),
            ("build_motion.py", {"Motion"}),
            ("bake_motion.py", {"Motion"}),
            ("measure_mannequins.py", {"Motion"}),
            ("sculpt_heads.py", {"Motion"}),
            ("import_heads.py", {"Motion"}),
            ("Cleave.json", {"Motion"}),
            ("import_sculpts.py", {"Motion"} | {"Import " + g for g in art.figures.GROUPS if g not in art.figures.SCENERY}),
            ("import_generated.py", {"Materials", "Motion", *("Import " + g for g in art.figures.GROUPS)}),
        ]:
            with self.subTest(edited=edited), patch.object(
                    art, "digest", lambda p: "changed" if p.name == edited else original(p)):
                current = self.keys()
                self.assertEqual({key for key, value in current.items() if value != baseline[key]}, expected)

    def test_a_generator_brings_every_module_it_imports(self):
        # The build runs each one in a folder that holds its sources and nothing else.
        for group in art.figures.GROUPS:
            files = set(art.figures.sources(art.TOOLS, group))
            for file in sorted(files):
                package = file.parent.relative_to(art.TOOLS).parts
                for node in ast.walk(ast.parse(file.read_text(encoding="utf-8"))):
                    if isinstance(node, ast.Import):
                        names = [name.name for name in node.names]
                    elif isinstance(node, ast.ImportFrom):
                        # A name after "import" can be a module of its own.
                        start = ".".join(package[:len(package) - node.level + 1]) if node.level else ""
                        start = ".".join(filter(None, (start, node.module)))
                        names = [start, *(f"{start}.{name.name}" for name in node.names)]
                    else:
                        continue
                    for name in names:
                        # Without a package around it, a script finds only what lies beside it in Tools.
                        module = art.TOOLS.joinpath(*name.split("."))
                        # Python resolves a package before a sibling script with the same name.
                        # Importing bestiary must find its table, never execute the Blender exporter.
                        for found in (module / "__init__.py", module.with_suffix(".py")):
                            if found.is_file():
                                with self.subTest(group=group, file=file.name, module=name):
                                    self.assertIn(found, files, "Add it to sources in build_figures.py, or don't import it")
                                break

    def test_a_generator_renders_on_any_graphics_card(self):
        # Blender refuses the name of a card that the computer cannot have, and the build stops there.
        for group in art.figures.GROUPS:
            for file in sorted(art.figures.sources(art.TOOLS, group)):
                with self.subTest(group=group, file=file.name):
                    self.assertNotRegex(file.read_text(encoding="utf-8"), r"compute_device_type\s*=\s*['\"]", "Ask Blender which kinds there are")

    def test_a_hero_never_redefines_the_shared_kit(self):
        # Both sculpts import every name from figure.py. A table called HEAD in
        # one of them once replaced the part number and broke its mesh.
        def names(file):
            for stmt in ast.parse((art.TOOLS / file).read_bytes()).body:
                if isinstance(stmt, (ast.FunctionDef, ast.ClassDef)):
                    yield stmt.name
                for target in getattr(stmt, "targets", ()):
                    yield from (n.id for n in ast.walk(target) if isinstance(n, ast.Name))
        shared = set(names("figure.py"))
        self.assertIn("HEAD", shared)
        for hero in ("rowan.py", "aspen.py"):
            self.assertFalse(shared & set(names(hero)), hero)

    def surfaces(self):
        """Run every graph builder against a recording stand-in for Unreal."""
        engine = MagicMock()
        engine.Texture2D = MagicMock
        assets, nodes, wires, outputs = {}, {}, {}, {}

        def load(path):
            return assets.setdefault(path, MagicMock())

        def create(owner, kind, *args):
            made = SimpleNamespace(kind=kind, props={}, function=None)
            made.set_editor_property = made.props.__setitem__
            made.set_material_function = lambda f: setattr(made, "function", f) or True
            nodes.setdefault(id(owner), []).append(made)
            return made

        engine.load_asset.side_effect = load
        # Name each class after itself so a test can ask for a kind of node.
        for kind in ("Custom", "MaterialFunctionCall", "FunctionInput", "FunctionOutput", "ScalarParameter",
                     "ParticleColor", "DynamicParameter", "VectorParameter", "VertexColor", "Multiply", "If"):
            setattr(engine, "MaterialExpression" + kind, kind)
        library = engine.MaterialEditingLibrary
        library.create_material_expression.side_effect = create
        library.create_material_expression_in_function.side_effect = create
        library.connect_material_expressions.side_effect = (
            lambda source, out, node, pin: wires.__setitem__((id(node), pin), (source, out)) or True)
        library.connect_material_property.side_effect = (
            lambda source, out, prop: outputs.setdefault(id(source), []).append((prop, out)) or True)
        graphs = {}
        with patch.dict(sys.modules, unreal=engine), patch.object(sys, "path", [str(art.TOOLS), *sys.path]):
            sys.modules.pop("finish_graph", None)
            import finish_graph
            finish_graph.rebuild()
            for flag, name in ((None, "M_Meadow"), ("QUEST_BUILD_SCENERY", "M_Verge"), ("QUEST_BUILD_DEFEAT", "M_Defeat"),
                               ("QUEST_BUILD_COMPANY", "M_Company"), ("QUEST_BUILD_FLURRY", "M_Flurry")):
                with patch.dict(os.environ, {flag: "1"} if flag else {}):
                    runpy.run_path(str(art.TOOLS / "material.py"))
            runpy.run_path(str(art.TOOLS / "vision.py"))
            runpy.run_path(str(art.TOOLS / "deep_surface.py"))
            sys.modules.pop("finish_graph", None)
        for path, asset in assets.items():
            graphs[path.rsplit("/", 1)[1]] = nodes.get(id(asset), [])
        return SimpleNamespace(engine=engine, assets=assets, graphs=graphs, wires=wires, outputs=outputs)

    def test_the_surface_import_finds_its_modules_in_a_bare_interpreter(self):
        # Unreal runs the entry script by path, without its folder on sys.path.
        script = ("import os, runpy, sys\n"
                  "from unittest.mock import MagicMock\n"
                  "ue = sys.modules['unreal'] = MagicMock()\n"
                  "ue.Texture2D = ue.Texture2DArray = ue.Material = ue.MaterialFunction = ue.NiagaraSystem = MagicMock\n"
                  "ue.AssetImportTask().imported_object_paths = [f'/Game/{t}.{t}' for t in ('T_Sunbreak', 'T_Armory')]\n"
                  "runpy.run_path(sys.argv[1])\n")
        result = subprocess.run([sys.executable, "-I", "-B", "-c", script, art.TOOLS / "import_surfaces.py"],
                                capture_output=True, text=True)
        self.assertEqual(result.returncode, 0, result.stderr)

    PARENTS = {"M_Meadow": "MF_VertexRole", "M_Verge": "MF_VertexRole", "M_Defeat": "MF_VertexRole", "M_Flurry": "MF_VertexRole",
               "M_Vision": "MF_VertexRole", "M_Company": "MF_PackedRole", "M_Deep": "MF_PackedRole",
               "M_DeepWorks": "MF_PackedRole", "M_Hide": "MF_PackedRole", "M_Squall": "MF_VertexRole"}

    def test_company_uses_native_dyes_on_the_same_finish_and_glow(self):
        built = self.surfaces()
        nodes = built.graphs["M_Company"]
        self.assertFalse([n.kind for n in nodes if n.kind == "Custom"])
        finish, = (n for n in nodes if n.function is built.assets["/Game/Functions/MF_Finish"])
        def source(node, pin):
            return built.wires[id(node), pin][0]
        dye = source(finish, "Dye")
        self.assertEqual(dye.kind, "Multiply")
        color = source(dye, "A")
        self.assertEqual(color.kind, "VertexColor")
        choice = source(dye, "B")
        self.assertEqual(choice.kind, "If")
        self.assertEqual(built.wires[id(choice), "A"], (color, "A"))
        self.assertEqual(source(choice, "B").props["r"], .45)
        cloth = source(choice, "ALessThanB")
        hair = source(source(choice, "AGreaterThanB"), "B")
        for branch, name, index in ((cloth, "Cloth", 4), (hair, "Hair", 0)):
            parameter = source(branch, "A")
            self.assertEqual(parameter.kind, "VectorParameter")
            self.assertTrue(parameter.props["use_custom_primitive_data"])
            self.assertEqual((parameter.props["parameter_name"], parameter.props["primitive_data_index"]), (name, index))
        glow, = (n for n in nodes if (built.engine.MaterialProperty.MP_EMISSIVE_COLOR, "") in built.outputs.get(id(n), []))
        self.assertIs(source(glow, "A"), dye)

    def test_flurries_take_dye_and_emission_from_the_particle(self):
        built = self.surfaces()
        color, = (n for n in built.graphs["M_Flurry"] if n.kind == "ParticleColor")
        finish, = (n for n in built.graphs["M_Flurry"] if n.function is built.assets["/Game/Functions/MF_Finish"])
        self.assertEqual(built.wires[id(finish), "Dye"], (color, "RGB"))
        self.assertEqual([pin for source, pin in built.wires.values() if source is color and pin == "A"], ["A"])
        lean, = (n for n in built.graphs["M_Flurry"] if n.kind == "DynamicParameter")
        offset, = (n for n in built.graphs["M_Flurry"]
                   if (built.engine.MaterialProperty.MP_WORLD_POSITION_OFFSET, "") in built.outputs.get(id(n), []))
        glint, _ = built.wires[id(offset), "A"]
        shear, _ = built.wires[id(glint), "A"]
        self.assertEqual(built.wires[id(shear), "A"], (lean, "Param1"))
        block, _ = built.wires[id(offset), "B"]
        xyz, _ = built.wires[id(block), "A"]
        xy, _ = built.wires[id(xyz), "A"]
        self.assertEqual(built.wires[id(xy), "A"], (lean, "Param2"))
        self.assertEqual(built.wires[id(xy), "B"], (lean, "Param3"))
        self.assertEqual(built.wires[id(xyz), "B"], (lean, "Param4"))

    def test_every_surface_shares_one_finish_function(self):
        # A pin that the importer leaves open still saves in the headless
        # editor. Only the renderer would notice, so check each one here.
        built = self.surfaces()
        shared = {name: built.assets["/Game/Functions/" + name] for name in ("MF_VertexRole", "MF_PackedRole", "MF_Finish")}
        for name in shared:
            self.assertIn("Functions/" + name, art.SURFACES)
        takes = {name: {n.props["input_name"] for n in built.graphs[name] if n.kind == "FunctionInput"} for name in shared}
        gives = {name: {n.props["output_name"] for n in built.graphs[name] if n.kind == "FunctionOutput"} for name in shared}
        for parent, decoder in self.PARENTS.items():
            with self.subTest(parent=parent):
                calls = [n for n in built.graphs[parent] if n.kind == "MaterialFunctionCall"]
                self.assertCountEqual([n.function for n in calls], [shared[decoder], shared["MF_Finish"]])
                for call in calls:
                    name = next(k for k, f in shared.items() if f is call.function)
                    self.assertEqual({pin for node, pin in built.wires if node == id(call)}, takes[name])
                    used = {out for source, out in built.wires.values() if source is call}
                    used |= {out for _, out in built.outputs.get(id(call), [])}
                    self.assertLessEqual(used, gives[name])
                # No parent may bring back its own copy of the shared shading.
                code = "".join(n.props.get("code", "") for n in built.graphs[parent])
                self.assertNotIn("GrainMapSampler", code)
                self.assertNotIn("PaintSampler", code)

    def test_only_the_texture_reads_stay_in_code(self):
        built = self.surfaces()
        code = [n.props["code"] for n in built.graphs["MF_Finish"] if n.kind == "Custom"]
        self.assertEqual(len(code), 2)
        self.assertTrue(all("[branch]" in text for text in code), "Unreal's If nodes would read all ten textures")
        for name in ("MF_VertexRole", "MF_PackedRole"):
            self.assertFalse([n for n in built.graphs[name] if n.kind == "Custom"], name)
        for file in ("named.ush", "painted.ush", "vault.ush", "finish_graph.py"):
            self.assertIn(file, art.MATERIALS)
        self.assertIn(art.TOOLS / "bestiary/__init__.py", art.figures.sources(art.TOOLS, "Warband"))

    def test_fire_reads_the_card_and_keeps_its_opacity(self):
        # The importer can save a disconnected custom output. In the game
        # that turns the transparent space above the flame into a solid card.
        engine = MagicMock()
        engine.Texture2D = MagicMock
        library = engine.MaterialEditingLibrary
        library.create_material_expression.side_effect = lambda *_: MagicMock()
        with patch.dict(sys.modules, unreal=engine):
            graph = runpy.run_path(str(art.TOOLS / "vision.py"))
        fire = graph["flame"]
        inputs = {pin: source for (source, _, node, pin), _ in library.connect_material_expressions.call_args_list
                  if node is fire}
        for pin, channel in (("Coord", 0), ("Gain", 1), ("Fuel", 2)):
            inputs[pin].set_editor_property.assert_any_call("coordinate_index", channel)
        inputs["Seconds"].set_editor_property.assert_any_call("parameter_name", "BreezeSeconds")
        library.connect_material_property.assert_any_call(fire, "return", engine.MaterialProperty.MP_OPACITY)
        library.connect_material_property.assert_any_call(fire, "Shade", engine.MaterialProperty.MP_EMISSIVE_COLOR)

    def test_deep_stone_relief_is_per_piece_and_off_by_default(self):
        # The buildings share the finish, but their normals must stay in
        # tangent space and ignore the component switch.
        built = self.surfaces()
        for name, enabled in (("M_Deep", True), ("M_DeepWorks", False)):
            flags = [n for n in built.graphs[name] if n.props.get("use_custom_primitive_data")]
            vault = [n for n in built.graphs[name] if n.kind == "Custom" and "StoneRelief" in n.props["code"]]
            self.assertEqual((len(flags), len(vault)), (int(enabled), int(enabled)), name)
            normal = built.engine.MaterialProperty.MP_NORMAL
            finish = next(n for n in built.graphs[name] if n.function is built.assets["/Game/Functions/MF_Finish"])
            if enabled:
                flag, = flags
                self.assertEqual((flag.props["primitive_data_index"], flag.props["default_value"]), (0, 0.))
                self.assertIs(built.wires[id(vault[0]), "StoneRelief"][0], flag)
                self.assertIn((normal, ""), built.outputs[id(vault[0])])
            else:
                self.assertIn((normal, "Normal"), built.outputs[id(finish)])
            built.assets["/Game/" + name].set_editor_property.assert_any_call("tangent_space_normal", not enabled)

    def test_blender_and_unreal_agree_on_grain(self):
        from bestiary import FINISH
        header = (art.ROOT / "Source/Quest/Grain.h").read_text()
        roles = header.split("enum class Grain")[1].split("{")[1].split("Count,")[0]
        order = re.findall(r"\w+", roles)
        profiles = re.findall(r"case Grain::(\w+):\s+return \{(\d+), ([.\d]+)f?, ([.\d]+)f?(?:, [.\d]+f?)?\};", header)
        from material_study import PAGES, FABRIC_PAGE
        board = (art.ROOT / "Source/Quest/Debug.cpp").read_text().split("const Finish Dyes[] = {")[1].split("};")[0]
        labels = [name for page in PAGES for name in page] + list(FABRIC_PAGE)
        # The eighth fabric is the Saboteur's worn, cross-cut canvas variant.
        self.assertEqual(re.findall(r"Grain::(\w+)", board), [*labels[:-1], "Canvas"])
        self.assertCountEqual(labels[:-1], order)
        self.assertEqual(list(FINISH), order)
        self.assertEqual(FINISH, {name: (order.index(name), int(cm), float(rough), float(metal))
                                  for name, cm, rough, metal in profiles})

    def check_grain(self, data):
        header = struct.unpack_from("<37I", data)
        self.assertEqual(data[:4], b"DDS ")
        self.assertEqual(data[84:88], b"DX10")
        self.assertEqual(header[32:35], (28, 3, 0))  # Linear RGBA8, 2D, no cube flag.
        height, width, layers = header[3], header[4], header[35]
        self.assertEqual(width, height)
        self.assertGreaterEqual(width, 512)
        from bestiary import FINISH
        self.assertEqual(layers, 2 * len(FINISH))
        self.assertEqual(layers % 2, 0)
        stride = width * height * 4
        self.assertEqual(len(data), 148 + stride * layers)
        maps = [data[i:i+stride] for i in range(148, len(data), stride)]
        self.assertEqual(len(set(maps)), layers)
        # At a distance the small ridges filter away. The dry, scuffed
        # shell should still have a broader highlight than wet scales.
        def mean_roughness(name):
            layer, _, rough, _ = FINISH[name]
            values = maps[2*layer+1][1::4]
            return rough + sum(values) / (255 * len(values)) - .5

        self.assertGreater(mean_roughness("Chitin"), mean_roughness("Scales") + .05)
        # Pile strength lives in the blue channel of the slope slice. A lost
        # channel would leave two very different cuts with the same sheen.
        def mean_nap(name):
            values = maps[2 * FINISH[name][0]][2::4]
            return sum(values) / (255 * len(values))

        self.assertGreater(mean_nap("CutVelvet"), mean_nap("Satin"))
        self.assertGreater(mean_nap("Satin"), mean_nap("MilledWool"))
        self.assertGreater(mean_nap("MilledWool"), mean_nap("WashedLinen"))
        self.assertGreater(mean_roughness("Canvas"), mean_roughness("Satin") + .2)
        from fabrics import TEXTILES
        for name in TEXTILES:
            # A repeated tile mustn't draw a stripe at its join. Compare both
            # pairs of edges to typical neighbours a pixel apart in the tile.
            albedo = maps[2 * FINISH[name][0] + 1][::4]
            for step in (1, width):
                rows = range(0, width*height, width) if step == 1 else range(width)
                def contrast(column):
                    return sum(abs(albedo[p + column*step] - albedo[p + ((column-1) % width)*step]) for p in rows)

                seam = contrast(0)
                inside = sum(contrast(x) for x in range(1, width, 11))
                self.assertLess(seam * len(range(1, width, 11)), 2 * inside, name)
        # Bark should read as long, interrupted grooves. A closed cell
        # pattern produces strong slopes along the trunk as well as across it.
        bark = maps[2 * FINISH["Bark"][0]]
        across = sum(abs(value - 127.5) for value in bark[3::4])
        along = sum(abs(value - 127.5) for value in bark[1::4])
        self.assertGreater(across, 4 * along)
        # Test both gradient axes and variation in albedo, roughness and
        # cavity. Pure dielectrics have constant metal coverage.
        for i, tile in enumerate(maps):
            for channel in ((0, 1, 3) if i % 2 else (1, 3)):
                values = tile[channel::4]
                self.assertGreater(max(values) - min(values), 3, (i, channel))
                if not i % 2:
                    self.assertAlmostEqual(sum(values) / len(values), 127.5, delta=2.)

    def test_a_forearm_turns_in_the_game_as_it_was_sculpted(self):
        # road.py makes the skin for a wrist that Anatomy.h turns. Apart, they wring it.
        body = (art.TOOLS / "company/road.py").read_text(encoding="utf-8")
        game = (art.ROOT / "Source/Quest/Anatomy.h").read_text(encoding="utf-8")
        ease = re.search(r"^EASE = \{NEAR: (\S+), FAR: (\S+)\}\nSHARE = (\S+)$", body, re.M)
        turn = re.search(r"Rests = \(Left \? (\S+) : (\S+)\) \* Pi / 180\., Share = (\S+);", game)
        self.assertEqual([float(n) for n in ease.groups()], [float(turn[n]) for n in (2, 1, 3)])

    def test_arm_study_uses_the_sculpted_guards(self):
        study = (art.TOOLS / "anatomy_study.cpp").read_text(encoding="utf-8")
        casts = re.findall(r"Cast\{\{(.+?)\}\}", study)
        for index, hero in enumerate(("aspen", "rowan")):
            body = (art.TOOLS / f"{hero}.py").read_text(encoding="utf-8")
            for side, bones in enumerate((("SwordArm", "Forearm", "Grip"), ("GuardArm", "GuardForearm", "GuardGrip"))):
                expected = [float(n) for name in bones for n in re.search(rf"\b{name}=\(([^)]+)\)", body)[1].split(",")]
                actual = [float(n) for n in re.findall(r"-?[\d.]+", casts[2 * index + side])]
                self.assertEqual(expected, actual, (hero, bones))

    def test_both_arms_of_a_hero_are_equally_long(self):
        # An elbow that sits too far ahead leaves one forearm stubby, and that hand short of the chest.
        point = r"\((-?[\d.]+), ?(-?[\d.]+), ?(-?[\d.]+)\)"
        rowan = (art.TOOLS / "rowan.py").read_text(encoding="utf-8")
        aspen = (art.TOOLS / "aspen.py").read_text(encoding="utf-8")
        joints = lambda text: [tuple(map(float, p)) for p in re.findall(point, text)]
        # Rowan's arm bones now share a chain of shoulder, elbow and grip points.
        skeleton = next(node for node in ast.parse(rowan).body if isinstance(node, ast.FunctionDef) and node.name == "skeleton")
        chains = {node.targets[0].id: ast.literal_eval(node.value) for node in skeleton.body
                  if isinstance(node, ast.Assign) and isinstance(node.targets[0], ast.Name) and node.targets[0].id in ("r", "l")}
        arms = re.search(r"^ARMS = \{True: (.*)\n +False: (.*)\}$", aspen, re.M)
        heroes = {"rowan": [chains["r"], chains["l"]],
                  "aspen": [joints(arms[1]), joints(arms[2])]}
        for hero, (sword, guard) in heroes.items():
            for part in (0, 1):
                self.assertAlmostEqual(math.dist(*sword[part:part + 2]), math.dist(*guard[part:part + 2]), delta=1.5, msg=hero)

    def test_only_scenery_arrives_without_a_skeleton(self):
        # A monster without one is invisible in the game. The Deep Siren only sounds like scenery.
        scenery = {name for group in art.figures.SCENERY for name in art.figures.names(art.TOOLS, group)}
        figures = art.figures.names(art.TOOLS) - scenery
        self.assertEqual([], sorted(name for name in figures if len(art.packages(name)) != 2))
        self.assertEqual([], sorted(name for name in scenery if len(art.packages(name)) != 1))
        with TemporaryDirectory() as temp, patch.dict(sys.modules, unreal=MagicMock()):
            tools, sculpts = Path(temp) / "Tools", Path(temp) / "Art/Sculpt"
            tools.mkdir()
            sculpts.mkdir(parents=True)
            script = tools / "import_sculpts.py"
            script.write_bytes((art.TOOLS / script.name).read_bytes())
            (tools / "import_scenery.py").write_text("def bring(source):\n    raise LookupError(source.stem)\n")
            for name in sorted(figures) + sorted(scenery):
                model = sculpts / f"{name}.fbx"
                model.touch()
                # Nothing really arrives, so the importer of the figures complains about the first one.
                refusal = LookupError if name in scenery else RuntimeError
                with self.subTest(name), self.assertRaisesRegex(refusal, name):
                    runpy.run_path(str(script))
                model.unlink()

    def test_binding_check_skips_scenery_but_still_requires_the_siren(self):
        # With no imported rigs, only the monster should be reported missing.
        with TemporaryDirectory() as temp, patch.dict(sys.modules, bpy=MagicMock()), patch.object(sys, "path", sys.path[:]):
            root = Path(temp)
            tools = root / "Tools"
            tools.mkdir()
            for name in ("check_bindings.py", "deep_set.py"):
                (tools / name).write_bytes((art.TOOLS / name).read_bytes())
            reference = root / "Saved/ArtReview/Reference.tsv"
            reference.parent.mkdir(parents=True)
            reference.write_text("mesh\tbone\tparent\tx\ty\tz\n")
            sculpts = root / "Saved/SourceBuild/Art/Sculpt"
            sculpts.mkdir(parents=True)
            for name in ("DeepRoot", "DeepHall12FloorA", "DeepSiren"):
                (sculpts / f"{name}.fbx").touch()
            with self.assertRaisesRegex(ValueError, r"^Missing or stale imports \['DeepSiren'\]$"):
                runpy.run_path(str(tools / "check_bindings.py"))

    def test_binding_check_rejects_rig_missing_from_all_three_inputs(self):
        # The exported, imported and Blender lists agree, but all omit the Siren.
        blender = MagicMock()
        bone = SimpleNamespace(name="root", parent=None, head_local=(0, 0, 0))
        rig = SimpleNamespace(type="ARMATURE", data=SimpleNamespace(bones=[bone]))
        rowan = SimpleNamespace(name="Rowan", type="MESH", parent=rig)
        with TemporaryDirectory() as temp, patch.dict(sys.modules, bpy=blender), patch.object(sys, "path", sys.path[:]):
            root = Path(temp)
            tools = root / "Tools"
            tools.mkdir()
            script = tools / "check_bindings.py"
            script.write_bytes((art.TOOLS / script.name).read_bytes())
            reference = root / "Saved/ArtReview/Reference.tsv"
            reference.parent.mkdir(parents=True)
            reference.write_text("mesh\tbone\tparent\tx\ty\tz\nRowan\troot\t\t0\t0\t0\n")
            sculpts = root / "Saved/SourceBuild/Art/Sculpt"
            sculpts.mkdir(parents=True)
            (sculpts / "Rowan.fbx").touch()
            groups = {"Meadow": {"Rowan"}, "Bestiary": {"DeepSiren"}, "Deep": {"DeepRoot"}}

            def open_library(*, filepath, **kwargs):
                blender.data.objects = [rowan] if Path(filepath).stem == "Meadow" else []

            blender.ops.wm.open_mainfile.side_effect = open_library
            with patch.object(art.figures, "names", side_effect=lambda tools, group: groups.get(group, set())):
                with self.assertRaisesRegex(ValueError, r"^Missing rig exports \['DeepSiren'\]$"):
                    runpy.run_path(str(script))

    def test_helmet_socket_is_regenerated_before_saving_both_skeletons(self):
        engine = MagicMock()
        engine.SkeletalMesh = MagicMock
        mesh = engine.load_asset.return_value
        editor = engine.get_editor_subsystem.return_value
        editor.get_num_verts.return_value = 123
        events = []
        editor.remove_sockets.side_effect = lambda m, keys: events.append(('remove', m, keys))
        editor.add_socket.side_effect = lambda *args: events.append(('attach', *args))
        engine.EditorAssetLibrary.save_loaded_asset.side_effect = lambda a, force: events.append(('save', a)) or True
        import landmarks
        for name in (*landmarks.HEROES, 'GrassHare', 'Captain'):
            for existing in ([], [SimpleNamespace(name='HELMET', is_on_skeleton=True)]):
                with self.subTest(name=name, existing=existing), patch.dict('sys.modules', unreal=engine):
                    engine.AssetImportTask.return_value.imported_object_paths = [f'/Game/Figures/{name}.{name}']
                    editor.list_sockets.return_value = existing
                    events.clear()
                    runpy.run_path(str(art.TOOLS / 'import_sculpts.py'), init_globals={'sources': [Path(name + '.fbx')]})
                    expected = []
                    if name in landmarks.HEROES:
                        if existing:
                            expected.append(('remove', mesh, ['Helmet']))
                        expected.append(('attach', mesh, 'Helmet', 'Head', engine.Transform.return_value, True))
                    self.assertEqual(events, expected + [('save', mesh), ('save', mesh.get_editor_property('skeleton'))])
        for name in landmarks.HEROES:
            socket = SimpleNamespace(name='Helmet', is_on_skeleton=True)
            for existing in ([SimpleNamespace(name='Helmet', is_on_skeleton=False)], [socket, socket]):
                with self.subTest(name=name, existing=existing), patch.dict('sys.modules', unreal=engine):
                    engine.AssetImportTask.return_value.imported_object_paths = [f'/Game/Figures/{name}.{name}']
                    editor.list_sockets.return_value = existing
                    events.clear()
                    with self.assertRaisesRegex(RuntimeError, name + '/Helmet'):
                        runpy.run_path(str(art.TOOLS / 'import_sculpts.py'), init_globals={'sources': [Path(name + '.fbx')]})
                    self.assertEqual(events, [])

    def test_scenery_never_lands_on_an_older_mesh(self):
        # Unreal would keep the old paint where a vertex has not moved and leave everything else white.
        events, engine = [], MagicMock()
        engine.EditorAssetLibrary.does_asset_exist.return_value = True
        engine.EditorAssetLibrary.delete_asset.side_effect = lambda path: events.append("delete " + path) or True
        engine.AssetToolsHelpers.get_asset_tools().import_asset_tasks.side_effect = lambda tasks: events.append("import")
        engine.StaticMesh = MagicMock
        engine.load_asset().get_num_vertices.return_value = 3
        with patch.dict("sys.modules", unreal=engine):
            bring = runpy.run_path(str(art.TOOLS / "import_scenery.py"))["bring"]
            bring(Path("DeepRoot.fbx"))
            self.assertEqual(events, ["delete /Game/Deep/DeepRoot", "import"])
            engine.EditorAssetLibrary.delete_asset.side_effect = lambda path: False
            with self.assertRaises(RuntimeError):
                bring(Path("DeepRoot.fbx"))

    def test_scenery_finishes_the_first_build_before_the_factory_rebuilds(self):
        engine, listeners = MagicMock(), set()
        engine.StaticMesh = MagicMock
        mesh = engine.load_asset.return_value
        mesh.get_num_vertices.return_value = 3
        event = engine.get_editor_subsystem().on_asset_post_import
        event.add_callable.side_effect = listeners.add
        event.remove_callable.side_effect = listeners.remove
        finish = engine.SystemLibrary.execute_console_command

        def import_mesh(tasks):
            self.assertEqual(len(listeners), 1)
            for callback in listeners:
                callback(None, None)
                finish.assert_not_called()
                callback(None, mesh)
            # UFactory calls PostEditChange before returning control to Python.
            finish.assert_called_once_with(None, "Editor.AsyncAssetCompilationFinishAll")

        importer = engine.AssetToolsHelpers.get_asset_tools().import_asset_tasks
        with patch.dict("sys.modules", unreal=engine):
            bring = runpy.run_path(str(art.TOOLS / "import_scenery.py"))["bring"]
            importer.side_effect = import_mesh
            bring(Path("DeepRoot.fbx"))
            self.assertFalse(listeners)
            importer.side_effect = RuntimeError("bad FBX")
            with self.assertRaisesRegex(RuntimeError, "bad FBX"):
                bring(Path("DeepGate.fbx"))
            self.assertFalse(listeners)
            engine.EditorAssetLibrary.save_loaded_asset.assert_called_once_with(mesh, False)

    def test_maps_build_twice_from_cpp(self):
        with TemporaryDirectory() as temp, ThreadPoolExecutor(1) as pool:
            for source, image in art.PAINT.items():
                output = Path(temp) / image
                repeat = Path(temp) / ("repeat-" + image)
                exe = art.host.compile_cpp(art.TOOLS / source, Path(temp) / Path(source).stem, "-ffp-contract=off")
                second = pool.submit(subprocess.run, [exe, repeat], check=True)
                subprocess.run([exe, output], check=True)
                first = output.read_bytes()
                if image.endswith(".dds"):
                    self.check_grain(first)
                else:
                    width, height, depth, origin = struct.unpack_from("<HHBB", first, 12)
                    self.assertEqual((depth, origin), (32, 40))
                    self.assertEqual(len(first), 18 + 4 * width * height)
                    self.assertGreaterEqual(min(width, height), 512)
                    self.assertGreater(len(set(first[18:])), 64)
                second.result()
                self.assertEqual(first, repeat.read_bytes())


if __name__ == "__main__":
    unittest.main()
