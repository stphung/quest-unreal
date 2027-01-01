"""The local shortcut must hand uncertain builds back to the compilers."""
import json
import os
from pathlib import Path
from tempfile import TemporaryDirectory
import unittest
from unittest.mock import patch

import binary_cache
import build_art
import build_status as status
import host


@unittest.skipIf(host.WINDOWS, "The Mac launcher uses Unix file identities")
class BuildStatus(unittest.TestCase):
    def setUp(self):
        temp = TemporaryDirectory()
        self.addCleanup(temp.cleanup)
        self.base = Path(temp.name).resolve()
        self.root = self.base / "Checkout here/Unreal"
        self.root.mkdir(parents=True)
        self.addCleanup(os.chdir, Path.cwd())
        os.chdir(self.root)
        self.receipt = Path(status.RECEIPT)
        self.art = Path("Content/Figures/Monster.uasset")
        self.plugin = binary_cache.METALFX
        self.library = binary_cache.EDITOR_DIR / host.EDITOR_MODULE
        self.tool = self.base / "toolchain"
        self.shared = self.base / "Shared"
        manifest = self.root / self.receipt.parent / "manifest.json"
        for change in (patch.dict(os.environ, {}, clear=True), patch.object(Path, "home", return_value=self.base),
                       patch.object(host, "MAC", True), patch.object(host, "ENGINE", self.base / "Engine"),
                       patch.object(host, "mac_build_tools", return_value=[self.tool]),
                       patch.object(build_art.art_cache, "HOME", self.shared), patch.object(build_art, "MANIFEST", manifest)):
            change.start()
            self.addCleanup(change.stop)
        for name in ("Source/Game.cpp", "Config/DefaultEngine.ini", "Build/icon", "Quest.uproject",
                     "Tools/play.py", "Motion/Strike.json", "Content/Python/init_unreal.py", "Content/Slate/font",
                     "play.sh", "../QuestCore/src/lib.rs", "Bridge/src/lib.rs", "Bridge/Presentation/lib.rs",
                     self.plugin / "Source/QuestMetalFX.cpp", self.plugin / "Shaders/Prepare.usf",
                     self.plugin / "QuestMetalFX.uplugin", host.ENGINE / "Build/InstalledBuild.txt",
                     self.tool, self.art, self.shared / "Figures/model/files.json", manifest,
                     binary_cache.destination(self.root, "Bridge") / host.LIBRARY):
            self.write(name)
        for name in (*binary_cache.editor_outputs(self.root), *(Path("..") / p for p in binary_cache.RUST_SOURCES)):
            if not name.is_dir():
                self.write(name)
        entry = {"key": "model", "files": {str(self.art): {"mtime": 1, "size": 5, "sha256": "test"}}}
        manifest.write_text(json.dumps({"format": build_art.FORMAT, "steps": {"Figures": entry}}))

    def write(self, name):
        path = Path(name)
        path.parent.mkdir(parents=True, exist_ok=True)
        path.write_bytes(b"first")

    def build(self):
        before = status.begin(self.root)
        self.assertIsNotNone(before)
        status.remember(self.root, before)
        self.assertTrue(status.current())

    def test_same_size_backdated_changes_and_new_inputs(self):
        for name in ("Source/Game.cpp", "Bridge/src/lib.rs", "../QuestCore/src/lib.rs", "Tools/play.py",
                     "Motion/Strike.json", self.plugin / "Shaders/Prepare.usf", self.tool, self.library, self.art):
            with self.subTest(name):
                self.build()
                path = Path(name)
                times = path.stat()
                path.write_bytes(b"other")
                os.utime(path, ns=(times.st_atime_ns, times.st_mtime_ns))
                self.assertFalse(status.current())
        for path in ("Source/Added.cpp", self.plugin / "Config/Settings.ini", ".cargo/config.toml"):
            self.build()
            self.write(path)
            self.assertFalse(status.current())
            Path(path).unlink()
            if path != "Source/Added.cpp":
                Path(path).parent.rmdir()

    def test_changed_while_compiling_or_missing_outputs_cannot_be_certified(self):
        before = status.begin(self.root)
        Path("Source/Game.cpp").write_text("edited during build")
        status.remember(self.root, before)
        self.assertFalse(status.current())
        self.build()
        self.art.unlink()
        self.assertFalse(status.current())
        status.remember(self.root, status.begin(self.root))
        self.assertFalse(status.current())
        self.write(self.art)
        self.build()
        (self.plugin / binary_cache.EDITOR_DIR / host.METALFX_FILES[0]).unlink()
        self.assertFalse(status.current())

    def test_receipt_corruption_links_and_redirected_outputs_are_misses(self):
        self.build()
        self.receipt.write_bytes(self.receipt.read_bytes()[:-8])
        self.assertFalse(status.current())
        self.build()
        saved = self.receipt.with_suffix(".old")
        self.receipt.rename(saved)
        self.receipt.symlink_to(saved)
        self.assertFalse(status.current())
        self.receipt.unlink()
        self.art.unlink()
        self.art.symlink_to(self.tool)
        status.remember(self.root, status.begin(self.root))
        self.assertFalse(status.current())

    def test_settings_custom_compilation_and_configured_audio(self):
        self.build()
        for name in ("QUEST_BINARY_CACHE", "QUEST_RUST_CACHE", "QUEST_UBA_CACHE", "QUEST_AUDIO_WAVES",
                     "RUSTFLAGS", "CARGO_TARGET_DIR", "CXX", "DEVELOPER_DIR",
                     "UnrealBuildTool_UnrealBuildAccelerator__CacheLinkActions"):
            with patch.dict(os.environ, {name: "0"}):
                self.assertFalse(status.current(), name)
                self.assertIsNone(status.begin(self.root), name)
        with patch.dict(os.environ, BUILD_COMMIT="different"):
            self.assertFalse(status.current())
        with patch.dict(os.environ, RUST_LOG="info"):
            self.assertTrue(status.current())
        self.write("Saved/Audio/ActOne.json")
        self.assertFalse(status.current())
        self.assertIsNone(status.begin(self.root))
