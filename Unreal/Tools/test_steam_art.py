"""Check the icons that ship, the store artwork sizes and the license list, without Unreal or Steam."""
import json
from pathlib import Path
import struct
from tempfile import TemporaryDirectory
import unittest
from unittest import mock

import icon
import notices
import steam_art


def picture(width, height, kind=6):
    return b"\x89PNG\r\n\x1a\n" + struct.pack(">I4s2I5B", 13, b"IHDR", width, height, 8, kind, 0, 0, 0)


def jpeg(width, height):
    return (b"\xff\xd8\xff\xe0" + struct.pack(">H", 16) + bytes(14)
            + b"\xff\xc0" + struct.pack(">HB2H", 17, 8, height, width) + bytes(12))


class IconTests(unittest.TestCase):
    CATALOG = icon.MAC / "AppIcon.appiconset"

    def test_every_size_that_windows_and_a_mac_ask_for_is_there(self):
        images = icon.unpack_ico(icon.WINDOWS.read_bytes())
        self.assertEqual(sorted(images), sorted(icon.ICO))
        for size, data in images.items():
            if size == 256:
                self.assertTrue(data.startswith(b"\x89PNG"))
            else:
                self.assertEqual(struct.unpack_from("<3I2H", data), (40, size, size * 2, 1, 32))
        found = json.loads((self.CATALOG / "Contents.json").read_text())["images"]
        self.assertEqual({(image["size"], image["scale"]) for image in found},
                         {(f"{p}x{p}", f"{s}x") for p in icon.POINTS for s in (1, 2)})
        for image in found:
            with self.subTest(image):
                wanted = int(image["size"].split("x")[0]) * int(image["scale"][0])
                self.assertEqual(steam_art.measure(self.CATALOG / image["filename"]), (wanted, wanted, True))

    def test_the_pictures_came_from_this_drawing(self):
        # Without this, a change to icon.py could pass while the old icon ships.
        for data in [icon.unpack_ico(icon.WINDOWS.read_bytes())[256],
                     *(path.read_bytes() for path in self.CATALOG.glob("*.png"))]:
            self.assertIn(icon.source().encode(), data[:200], "Run python3 -B Unreal/Tools/icon.py")

    def test_a_small_icon_is_solid_and_shows_the_sun(self):
        rows = icon.draw(16)
        r, g, b, alpha = rows[7][32:36]
        self.assertEqual(alpha, 255)
        self.assertTrue(r > g > b and r > 200, (r, g, b))
        self.assertLess(rows[0][3], 255, "the corner is not rounded")


class ArtTests(unittest.TestCase):
    def setUp(self):
        temporary = TemporaryDirectory()
        self.addCleanup(temporary.cleanup)
        self.root = Path(temporary.name)
        for name, size in {**steam_art.LIBRARY, "library_logo": (1280, 400), "shortcut_icon": (512, 512)}.items():
            (self.root / f"{name}.png").write_bytes(picture(*size))
        (self.root / "mac_icon.icns").write_bytes(b"icns")

    def faults(self, **options):
        return {name: fault for name, fault in steam_art.judge(self.root, **options) if fault}

    def test_a_complete_playtest_passes_and_a_store_page_needs_more(self):
        self.assertEqual(self.faults(), {})
        self.assertEqual(set(self.faults(store=True)), {*steam_art.STORE, "screenshots"})
        for name, size in steam_art.STORE.items():
            (self.root / f"{name}.jpg").write_bytes(jpeg(*size))
        (self.root / "screenshots").mkdir()
        for number in range(steam_art.SHOTS):
            (self.root / f"screenshots/{number}.png").write_bytes(picture(2560, 1440, 2))
        self.assertEqual(self.faults(store=True), {})
        (self.root / "screenshots/0.png").write_bytes(picture(1920, 1200))
        self.assertIn("16:9", self.faults(store=True)["screenshots/0.png"])

    def test_wrong_missing_opaque_and_broken_pictures_fail(self):
        (self.root / "library_hero.png").write_bytes(picture(1920, 620))
        (self.root / "library_capsule.png").unlink()
        (self.root / "library_logo.png").write_bytes(picture(1280, 400, 2))
        (self.root / "library_header.png").write_bytes(b"GIF89a")
        (self.root / "shortcut_icon.png").write_bytes(picture(128, 128))
        faults = self.faults()
        for name, text in dict(library_hero="1920 × 620", library_capsule="missing", library_logo="transparent",
                               library_header="not a PNG", shortcut_icon="512 × 512").items():
            self.assertIn(text, faults[name])


class NoticeTests(unittest.TestCase):
    def setUp(self):
        temporary = TemporaryDirectory()
        self.addCleanup(temporary.cleanup)
        self.root = Path(temporary.name)

    def crate(self, name, files, kind="lib", source="registry"):
        for file, text in files.items():
            path = self.root / name / file
            path.parent.mkdir(parents=True, exist_ok=True)
            path.write_text(text)
        return dict(id=name, name=name, version="1.0.0", source=source, license="MIT", repository=None, license_file=None,
                    manifest_path=str(self.root / name / "Cargo.toml"), targets=[dict(kind=[kind])])

    def test_only_code_that_ships_is_listed(self):
        packages = [self.crate("quest", {}, source=None), self.crate("used", {}), self.crate("deep", {}),
                    self.crate("macro", {}, "proc-macro"), self.crate("syntax", {}), self.crate("cc", {}),
                    self.crate("openssl-src", {}), self.crate("tests", {})]

        def link(name, kind=None):
            return dict(pkg=name, dep_kinds=[dict(kind=kind)])
        links = dict(quest=[link("used"), link("macro"), link("tests", "dev")], macro=[link("syntax")],
                     used=[link("deep"), link("cc", "build"), link("openssl-src", "build")])
        found = notices.shipped(dict(packages=packages, resolve=dict(root="quest", nodes=[
            dict(id=package["id"], deps=links.get(package["id"], [])) for package in packages])))
        self.assertEqual([package["name"] for package in found], ["deep", "openssl-src", "used"])

    def test_each_license_appears_once_with_everyone_who_uses_it(self):
        one = self.crate("one", {"LICENSE-MIT": "Shared text \n", "src/lib.rs": "", "license.rs": "code"})
        two = self.crate("two", {"LICENSE": "Shared text", "vendored/COPYING": "A C library's terms"})
        text = notices.compose([one, two], "2026")
        self.assertEqual(text.count("Shared text"), 1)
        self.assertIn("one 1.0.0, two 1.0.0", text)
        self.assertIn("A C library's terms", text)
        self.assertIn("SIL OPEN FONT LICENSE", text)
        self.assertNotIn("code", text.split("Shared text")[1].split("====")[0])
        with self.assertRaisesRegex(RuntimeError, "bare 1.0.0"):
            notices.compose([one, self.crate("bare", {})], "2026")

    def test_the_file_beside_the_game_opens_in_notepad(self):
        packages = [self.crate("quest", {}, source=None), self.crate("used", {"LICENSE": "Terms"})]
        nodes = [dict(id="quest", deps=[dict(pkg="used", dep_kinds=[dict(kind=None)])]), dict(id="used", deps=[])]
        metadata = json.dumps(dict(packages=packages, resolve=dict(root="quest", nodes=nodes))).encode()
        with mock.patch.object(notices.subprocess, "run", return_value=mock.Mock(stdout=metadata)):
            notices.write(self.root, "aarch64-apple-darwin", "2026")
        written = (self.root / notices.NAME).read_bytes()
        self.assertTrue(written.startswith(b"\xef\xbb\xbfThird-party notices"))
        self.assertIn("used 1.0.0 · MIT".encode(), written)
        self.assertNotIn(b"\r", written)


if __name__ == "__main__":
    unittest.main()
