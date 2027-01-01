"""Exercise the release tool without Unreal, Steam, a signature or player data."""
import io
import json
from pathlib import Path
import re
import sys
from contextlib import redirect_stdout
from tempfile import TemporaryDirectory
import unittest
from unittest import mock

import build_art

# The film has a verify.py too, which test_departure.py has already imported.
with mock.patch.dict(sys.modules):
    sys.modules.pop("verify", None)
    import release

GOOD = {name: dict(passed=True, detail="") for name in ("contents", "play")}


def facts(**changes):
    return {**dict(version="0.1.0", revision="a" * 40, questcore="b" * 40, edited=False, edition="playtest",
                   platform="Mac", signed="notarized", steam=480, checks=GOOD), **changes}


class Folder(unittest.TestCase):
    def setUp(self):
        temporary = TemporaryDirectory()
        self.addCleanup(temporary.cleanup)
        self.root = Path(temporary.name).resolve()

    def write(self, name, data=b""):
        path = self.root / name
        path.parent.mkdir(parents=True, exist_ok=True)
        path.write_bytes(data)
        return path

    def patch(self, target, **values):
        patch = mock.patch.multiple(target, **values)
        patch.start()
        self.addCleanup(patch.stop)

    def refuses(self, text, call, *args, **kwargs):
        with self.assertRaisesRegex(release.Problem, text):
            call(*args, **kwargs)


class SourceTests(unittest.TestCase):
    """Names that C++, C#, the workflow and this tool must share."""

    def read(self, name):
        return (release.ROOT / name).read_text()

    def test_each_edition_saves_in_the_folder_that_the_check_protects(self):
        names = re.findall(r'\*Edition = TEXT\("(.+?)"\)', self.read("Source/Quest/Standalone.cpp"))
        self.assertEqual(names, [release.EDITIONS["playtest"].name, release.EDITIONS["release"].name])
        self.assertEqual(len({edition.bundle for edition in release.EDITIONS.values()}), 2)

    def test_steam_carries_the_file_that_the_check_and_the_guide_name(self):
        self.assertIn(f'PACK: &str = "{release.CLOUD_FILE}"', self.read("Bridge/src/cli_save/cloud.rs"))
        guide = self.read("RELEASING.md")
        for edition in release.EDITIONS.values():
            self.assertIn(f"`{edition.name}/{{64BitSteamID}}/Cloud`", guide)
        self.assertIn(f"`{release.CLOUD_FILE}`", guide)

    def test_unreal_packages_the_library_that_this_builds(self):
        rules, loader = self.read("Source/Quest/Quest.Build.cs"), self.read("Source/Quest/Standalone.cpp")
        for machine in (release.MAC, release.WINDOWS):
            self.assertIn(f'"{machine.triple}"', rules)
            self.assertIn(f'"{machine.library}"', rules)
            self.assertIn(f'TEXT("{machine.library}")', loader)
            self.assertEqual(release.library_path(machine).relative_to(release.bridge.CRATE).as_posix(),
                             f"target/package/{machine.triple}/release/{machine.library}")

    def test_the_mac_game_is_not_sandboxed(self):
        # A sandbox moves the saves, hides ~/.quest and stops the Steam overlay.
        self.assertEqual(release.plistlib.loads(release.ENTITLEMENTS.read_bytes()), {
            "com.apple.security.cs.allow-dyld-environment-variables": True,
            "com.apple.security.cs.disable-library-validation": True})
        self.assertIn("ShippingSpecificMacEntitlements=(FilePath=\"/Game/Build/Mac/Resources/Quest.entitlements\")",
                      self.read("Config/Mac/MacEngine.ini"))

    def test_no_source_path_is_compiled_into_the_game(self):
        # A fatal log keeps the path of its file even in a player's build. checkf leaves with the other checks.
        for path in sorted((release.ROOT / "Source/Quest").rglob("*")):
            if path.suffix in (".cpp", ".h"):
                self.assertNotRegex(path.read_text(encoding="utf-8"), r",\s*Fatal\s*,|LowLevelFatalError|__FILE__", path.name)

    def test_nothing_starts_a_release_by_itself(self):
        workflow = (release.REPO / ".github/workflows/release.yml").read_text()
        triggers = re.search(r"^on:\n((?:[ #].*\n|\n)+)", workflow, re.M).group(1)
        self.assertEqual(re.findall(r"^  (\w+):", triggers, re.M), ["workflow_dispatch", "workflow_call"])
        self.assertRegex(workflow.partition("\n  package:")[2], r"(?m)^ +clean: false$")
        for other in (release.REPO / ".github/workflows").glob("*.yml"):
            if other.name != "release.yml":
                self.assertNotRegex(other.read_text(), r"release\.(py|yml)")

    def test_version(self):
        self.assertRegex(release.version(), r"^\d+\.\d+\.\d+$")


class ContentTests(Folder):
    def setUp(self):
        super().setUp()
        self.patch(build_art.figures, names=lambda tools: {"Rowan"})
        self.manifest([f"Quest/{path.as_posix()}" for path in build_art.packages("Rowan")] +
                      [f"Quest/{path.as_posix()}" for path in build_art.MOTION] +
                      [f"Quest/Content/ActOneAudio/{name}.uasset" for name in release.gameplay_audio.MASTERS] +
                      [f"Quest/Content/{name}.uasset" for name in build_art.SURFACES] + ["Quest/Config/Smooth.txt", "Quest/Config/Performance.txt"])

    def manifest(self, names):
        for machine in (release.MAC, release.WINDOWS):
            self.write(f"logs/Manifest_UFSFiles_{machine.platform}.txt",
                       "\n".join(name + "\t2026-12-24T00:00:00Z" for name in names).encode())

    def game(self, machine):
        inside = "game/Quest.app/Contents/UE/" if machine is release.MAC else "game/"
        for kind in ("pak", "ucas", "utoc"):
            self.write(f"{inside}Quest/Content/Paks/Quest-{machine.name}.{kind}")
        self.write(f"{inside}Quest/Binaries/{machine.platform}/{machine.library}")
        self.write("game/" + release.notices.NAME)
        if machine is release.WINDOWS:
            self.write("game/Quest.exe")
            for name in ("Quest-Win64-Shipping.exe", "msvcp140.dll", "vcruntime140.dll", "vcruntime140_1.dll"):
                self.write("game/Quest/Binaries/Win64/" + name)
        return self.root / "game", self.root / "logs", machine

    def test_a_complete_game_passes_on_both_platforms(self):
        for machine in (release.MAC, release.WINDOWS):
            with self.subTest(machine.name):
                release.shutil.rmtree(self.root / "game", ignore_errors=True)
                self.assertIn("all 1 models", release.check_contents(*self.game(machine)))

    def test_only_approved_gameplay_audio_can_ship(self):
        for platform in (release.MAC, release.WINDOWS):
            game = self.game(platform)
            manifest = self.root / f"logs/Manifest_UFSFiles_{platform.platform}.txt"
            complete = manifest.read_text()
            for bank in ("QuestAudio", "ActOneAudio"):
                manifest.write_text(complete + f"\nQuest/Content/{bank}/PlateLight.uasset\t2026-12-24T00:00:00Z")
                self.refuses("must not ship", release.check_contents, *game)
            manifest.write_text(complete.replace("ActOneAudio/Tide", "Other/Tide"))
            self.refuses("Tide", release.check_contents, *game)

    def test_particle_systems_and_every_paint_must_be_cooked(self):
        for machine in (release.MAC, release.WINDOWS):
            game = self.game(machine)
            manifest = self.root / f"logs/Manifest_UFSFiles_{machine.platform}.txt"
            complete = manifest.read_text()
            for asset in ["NS_ForgeSparks", "NS_ForgeMotes", "NS_ForgeStars", "NS_LanternStars",
                          "NS_TrialMotes", "NS_VictoryStars", "NS_ReceiptStars",
                          "NS_FusionTrail", "NS_FusionSpawn", "NS_FusionMerge",
                          "NS_Impact", *(f"SM_Chip{i}" for i in range(6)),
                          "NS_Embers", "SM_Ember0", "SM_Ember1", "NS_Cinder", *(f"SM_Cinder{i}" for i in range(3)),
                          "NS_Plumes", "SM_Plume0", "SM_Plume1",
                          "NS_Prism", *(f"SM_Prism{i}" for i in range(4)),
                          "NS_Wind", *(f"SM_Wind{i}" for i in range(6)),
                          "NS_Lightning", *(f"SM_Lightning{i}" for i in range(4)),
                          "NS_Origin", *(f"SM_Origin{i}" for i in range(6)),
                          "NS_Strands", *(f"SM_Strands{i}" for i in range(5)),
                          "NS_Pollen", "SM_Pollen0",
                          "NS_Drift", *(f"SM_Drift{i}" for i in range(9)),
                          "NS_Whitecaps", "SM_Whitecaps0", "NS_GaleRain", "SM_GaleRain0",
                          "NS_Shore", "SM_Shore0", "SM_Shore1",
                          "NS_Vents", "SM_Vent0", "SM_Vent1", "NS_DeepAir", "NS_DeepEvents",
                          "NS_DeepBreak", "NS_DeepRise", "NS_DeepGateway",
                          "NS_Flock", *(f"SM_Flock{i}" for i in range(8)),
                          "NS_Crystals", *(f"SM_Crystal{i}" for i in range(7)),
                          "NS_Spray", *(f"SM_Spray{i}" for i in range(12)),
                          "NS_Earth", "SM_Clod0", "SM_Clod1", "SM_Dust"]:
                with self.subTest(machine=machine.name, asset=asset):
                    path = f"Quest/Content/Impacts/{asset}.uasset"
                    manifest.write_text(complete.replace(path, "absent"))
                    self.refuses("not cooked.*" + asset, release.check_contents, *game)

    def test_the_windows_library_hides_the_paths_of_its_rust_and_c_sources(self):
        settings = {}
        self.patch(release, run=lambda *command, **env: settings.update(env))
        self.patch(release.os, environ={"CARGO_HOME": "C:/Users/Some One/.cargo"})
        release.build_library(release.WINDOWS, None)
        cargo = release.Path("C:/Users/Some One/.cargo")
        self.assertIn(f"--remap-path-prefix={cargo}=cargo", settings["CARGO_ENCODED_RUSTFLAGS"].split("\x1f"))
        self.assertEqual(settings["CL"], f'"/d1trimfile:{cargo}"')

    def test_the_mac_library_uses_relocatable_paths(self):
        settings = {}
        self.patch(release, run=lambda *command, **env: settings.update(env))
        release.build_library(release.MAC, None)
        flags = settings["CARGO_ENCODED_RUSTFLAGS"].split("\x1f")
        self.assertIn(f"--remap-path-prefix={release.REPO}=quest", flags)
        self.assertIn(f"-Clink-arg=-Wl,-install_name,@rpath/{release.MAC.library}", flags)

    def test_a_missing_library_or_windows_runtime_fails(self):
        for machine, name in ((release.MAC, "libquest_bridge.dylib"), (release.WINDOWS, "vcruntime140.dll")):
            with self.subTest(name):
                release.shutil.rmtree(self.root / "game", ignore_errors=True)
                game = self.game(machine)
                next(game[0].rglob(name)).unlink()
                self.refuses("missing .*" + name, release.check_contents, *game)

    def test_a_game_without_its_notices_fails(self):
        game = self.game(release.WINDOWS)
        (self.root / "game" / release.notices.NAME).unlink()
        self.refuses("missing " + release.notices.NAME, release.check_contents, *game)

    def test_both_windows_programs_must_have_quests_icon(self):
        game = self.game(release.WINDOWS)
        picture = release.icon.unpack_ico(release.icon.WINDOWS.read_bytes())[256]
        inside = "game/Quest/Binaries/Win64/Quest-Win64-Shipping.exe"
        self.write("game/Quest.exe", b"MZ" + picture + b"more")
        self.write(inside, b"MZ Unreal's icon")
        self.refuses("Shipping.exe does not have Quest's icon", release.check_icon, *game)
        self.write(inside, b"MZ" + picture)
        self.assertIn("both programs", release.check_icon(*game))

    def test_a_mac_app_without_an_icon_fails_and_one_with_it_is_shown_to_a_person(self):
        game, asked = self.game(release.MAC), []
        self.patch(release, tool=lambda *command: asked.append(command))
        plist = self.write("game/Quest.app/Contents/Info.plist", release.plistlib.dumps({}))
        self.refuses("no icon", release.check_icon, *game)
        plist.write_bytes(release.plistlib.dumps(dict(CFBundleIconFile="AppIcon")))
        self.refuses("no icon", release.check_icon, *game)
        self.write("game/Quest.app/Contents/Resources/AppIcon.icns")
        self.assertIn("sunrise crest", release.check_icon(*game))
        self.assertEqual(asked[0][0], "sips")

    def test_the_steam_library_ships_only_with_a_steam_app(self):
        game = self.game(release.MAC)
        self.refuses("Steam's library is missing", release.check_contents, *game, 480)
        self.write("game/Quest.app/Contents/UE/Quest/Binaries/Mac/libsteam_api.dylib")
        release.check_contents(*game, 480)
        self.refuses("must not ship without a Steam app", release.check_contents, *game)

    def test_saves_editable_art_and_debug_files_never_ship(self):
        game = self.game(release.WINDOWS)
        for name in ("Quest/Saved/QuestProfiles/rowan", "Quest/rowan.json", "Quest/Rowan.blend",
                     "Quest/Quest.pdb", "notary.p8", "Quest/Content/Movies/Ending.mp4"):
            with self.subTest(name):
                extra = self.write("game/" + name)
                self.refuses("must not ship", release.check_contents, *game)
                extra.unlink()

    def test_a_film_or_a_movie_player_in_the_archive_fails(self):
        game = self.game(release.WINDOWS)
        log = self.root / f"logs/Manifest_UFSFiles_{release.WINDOWS.platform}.txt"
        complete = log.read_text(encoding="utf-8-sig")
        for name, reason in (("Quest/Content/Movies/Ending.mov", "must not ship"),
                             ("Engine/Plugins/Media/ElectraPlayer/ElectraPlayer.uplugin", "movie player")):
            with self.subTest(name):
                log.write_text(complete.rstrip("\n") + f"\n{name}\t0\n", encoding="utf-8")
                self.refuses(reason, release.check_contents, *game)

    def test_a_model_that_was_not_cooked_fails(self):
        self.manifest(["Quest/Config/Smooth.txt", "Quest/Config/Performance.txt"])
        self.refuses("were not cooked", release.check_contents, *self.game(release.MAC))

    def test_a_missing_motion_fails_even_when_the_bodies_are_present(self):
        game = self.game(release.WINDOWS)
        log = self.root / f"logs/Manifest_UFSFiles_{release.WINDOWS.platform}.txt"
        lines = log.read_text(encoding="utf-8-sig").splitlines()
        missing = "Quest/Content/Motion/AspenCut.uasset"
        self.assertTrue(any(missing in line for line in lines))
        self.manifest([line.split("\t")[0] for line in lines if missing not in line])
        self.refuses("AspenCut", release.check_contents, *game)

    def test_private_folders_are_found_in_either_encoding_and_across_reads(self):
        home = str(Path.home())
        for text in (home.encode(), home.encode("utf-16-le")):
            with self.subTest(text):
                path = self.write("game/Quest.exe", b"x" * ((1 << 24) - 5) + text)
                self.refuses("folder name", release.check_privacy, self.root / "game")
                path.unlink()
        self.write("game/Quest.exe", b"/Users/someone-at-epic/Engine")
        release.check_privacy(self.root / "game")

    def test_the_playtest_tools_never_ship(self):
        for text in ("Debug:Toggle".encode("utf-16-le"), release.bridge.PLAYTEST_MARK.encode()):
            self.write("game/Quest.exe", b"x" + text)
            self.refuses("playtest tools", release.check_privacy, self.root / "game")


class PlayTests(Folder):
    def runs(self):
        hero = dict(hero="Rowan", level=1, xp=0)
        return (dict(created=True, heroes=1, closing=40, start=hero, finish=dict(hero, level=3, xp=68)),
                dict(created=False, heroes=1, closing=1, start=dict(hero, level=3, xp=68), finish=dict(hero, level=4)))

    def test_a_saved_hero_that_returns_passes(self):
        self.assertIn("reached level 3", release.judge(*self.runs()))

    def test_lost_heroes_lost_progress_and_idle_runs_fail(self):
        def forgotten(first, second):
            second["created"] = True

        def reset(first, second):
            second["start"]["level"] = 1

        def idle(first, second):
            first["finish"] = first["start"]

        for change in (forgotten, reset, idle):
            with self.subTest(change.__name__):
                runs = self.runs()
                change(*runs)
                with self.assertRaises(release.Problem):
                    release.judge(*runs)

    def test_a_scene_that_never_starts_fails(self):
        self.assertIn("Haven", release.judge_scenes(dict(Haven=4.1)))
        self.refuses("did not play: Haven", release.judge_scenes, dict(Deep=4.1, Haven=0))
        self.refuses("the package has none", release.judge_scenes, {})


class SigningTests(Folder):
    """Apple's tools are stand-ins here. The real ones need a Mac and a paid account."""

    def setUp(self):
        super().setUp()
        self.asked = []
        self.patch(release, tool=self.tool)
        self.patch(release.os, environ={"QUEST_SIGN_IDENTITY": "Developer ID Application: Q", "QUEST_NOTARY_PROFILE": "quest"})

    def tool(self, *command):
        self.asked.append(" ".join(map(str, command)))
        if "log" in command:
            Path(command[-1]).write_text("{}")
        return '1) ABC "Developer ID Application: Q"' if command[0] == "security" else ""

    def test_a_missing_certificate_or_login_is_found_before_the_build(self):
        release.signing(release.MAC)
        self.assertIn("xcrun notarytool history --keychain-profile quest", self.asked)
        release.os.environ["QUEST_SIGN_IDENTITY"] = "Developer ID Application: Someone else"
        self.refuses("no valid certificate", release.signing, release.MAC)
        del release.os.environ["QUEST_SIGN_IDENTITY"]
        self.refuses("needs QUEST_SIGN_IDENTITY", release.signing, release.MAC)
        self.asked.clear()
        release.signing(release.WINDOWS)
        release.os.environ.clear()
        release.signing(release.MAC)
        self.assertEqual(self.asked, [])

    def answer(self, text, error=""):
        self.patch(release.subprocess, run=lambda *command, **options: mock.Mock(stdout=text, stderr=error, returncode=0))
        release.notarize(self.root / "Quest.app", "quest", self.root)

    def test_apples_refusal_stops_the_build_and_keeps_its_reasons(self):
        # notarytool itself reports success here.
        self.refuses("Invalid. Read .*notarization.json", self.answer, '{"id": "1", "status": "Invalid"}')
        self.assertFalse(any("staple" in line for line in self.asked))
        self.refuses("failed: no network", self.answer, "", "no network")
        self.answer('{"id": "2", "status": "Accepted"}')
        self.assertIn("staple", self.asked[-1])


class InstalledTests(Folder):
    def setUp(self):
        super().setUp()
        self.patch(release, check_signature=lambda *game: self.sealed.append(game))
        self.sealed = []
        names = ("Quest.exe", "Quest/Content/Paks/Quest-Windows.pak")
        info = {name: dict(size=4, sha256=release.digest(self.write("steam/" + name, b"game"))) for name in names}
        self.record = lambda **changes: self.write("made/release.json", json.dumps(facts(files=info, **changes)).encode())
        self.record(platform="Windows")

    def compare(self):
        with redirect_stdout(io.StringIO()) as output:
            release.installed(self.root / "made", self.root / "steam")
        return output.getvalue()

    def test_what_steam_installed_must_be_the_release(self):
        self.assertIn("2 files match", self.compare())
        self.assertEqual(self.sealed, [])
        self.record(platform="Mac")
        self.compare()
        self.assertEqual(self.sealed, [(self.root / "steam", "notarized")])

    def test_an_old_changed_or_missing_file_fails(self):
        old = self.write("steam/Quest/Content/Paks/Old.pak")
        self.refuses("not in the release  Quest/Content/Paks/Old.pak", self.compare)
        old.unlink()
        self.write("steam/Quest.exe", b"lame")
        self.refuses("missing or changed  Quest.exe", self.compare)
        (self.root / "steam/Quest.exe").unlink()
        self.refuses("1 missing or changed, 0 extra", self.compare)

    def test_a_wrong_folder_is_explained(self):
        self.write("made/release.json", json.dumps(facts()).encode())
        self.refuses("no list of files", self.compare)


class SteamTests(Folder):
    def release(self, name, **changes):
        self.write(f"{name}/release.json", json.dumps(facts(**changes)).encode())
        return self.root / name

    def steam(self, *folders, branch=None, upload=False, depots=None):
        output = io.StringIO()
        with redirect_stdout(output):
            release.steam(folders, 480, depots or {"Mac": 481, "Windows": 482}, branch, upload, self.root / "steam")
        return output.getvalue(), (self.root / "steam/app_build_480.vdf").read_text()

    def test_both_platforms_share_one_preview(self):
        output, script = self.steam(self.release("mac"), self.release("windows", platform="Windows", signed="unsigned"))
        self.assertIn('"Preview" "1"', script)
        self.assertIn('"SetLive" ""', script)
        self.assertIn('"481" "depot_build_481.vdf"', script)
        self.assertIn('"482" "depot_build_482.vdf"', script)
        depot = (self.root / "steam/depot_build_482.vdf").read_text()
        self.assertIn(f'"ContentRoot" "{(self.root / "windows/game").as_posix()}"', depot)
        self.assertIn("uploads nothing", output)

    def test_an_unfinished_release_can_only_be_previewed(self):
        failed = {"play": dict(passed=False, detail="")}
        for why, changes in (("uncommitted", dict(edited=True)), ("notarized", dict(signed="ad hoc")), ("--steam-app", dict(steam=0)),
                             ("checks", dict(checks=failed)), ("checks", dict(checks={}))):
            with self.subTest(changes):
                folder = self.release("mac", **changes)
                self.assertIn("NOT READY TO UPLOAD", self.steam(folder)[0])
                self.refuses(why, self.steam, folder, upload=True)
        self.assertIn('"SetLive" ""', self.steam(self.release("mac"), branch="internal")[1])
        script = self.steam(self.release("mac"), upload=True, branch="internal")[1]
        self.assertIn('"Preview" "0"', script)
        self.assertIn('"SetLive" "internal"', script)

    def test_a_game_damaged_on_its_way_from_the_other_computer(self):
        # Only the computer that built a game can check it, so the one that uploads compares the files.
        info = dict(size=4, sha256=release.digest(self.write("whole", b"game")))
        for damage in (None, b"gam", b"lame"):
            with self.subTest(damage):
                folder = self.release("windows", platform="Windows", files={"Quest.exe": info, "Quest/Quest.pak": info})
                for name in ("Quest.exe", "Quest/Quest.pak"):
                    self.write(f"windows/game/{name}", b"game")
                self.steam(folder)
                if damage is None:
                    (folder / "game/Quest/Quest.pak").unlink()
                else:
                    self.write("windows/game/Quest/Quest.pak", damage)
                self.refuses("Quest.pak", self.steam, folder)

    def test_mistakes_that_steam_would_accept(self):
        mac = self.release("mac")
        self.refuses("default branch", self.steam, mac, branch="Default")
        self.refuses("same revision", self.steam, mac,
                     self.release("other", platform="Windows", revision="c" * 40))
        self.refuses("same revision", self.steam, mac, self.release("other", platform="Windows", edition="release"))
        self.refuses("one release for each", self.steam, mac, mac)
        self.refuses("another Steam app", self.steam, self.release("wrong", steam=481))
        self.refuses("own Steam ID", self.steam, mac, depots={"Mac": 480})
        self.refuses("a depot", self.steam, mac, depots={"Windows": 482})


class ArtTests(Folder):
    PACKAGE = bytes.fromhex("c1832a9e") + b"\x05" * 512

    def setUp(self):
        super().setUp()
        cache = self.root / "Saved/SourceBuild"
        cache.mkdir(parents=True)
        self.patch(build_art, ROOT=self.root, CACHE=cache, MANIFEST=cache / "manifest.json",
                   recipes=lambda *tools: self.steps, tools=lambda: ["Blender", "Unreal", "c++"])
        self.patch(release, ROOT=self.root, ART_PACK=cache / "pack.json", machine=lambda: release.MAC)
        self.steps = [build_art.Recipe("Import Meadow", "one", build_art.packages("Rowan")),
                      build_art.Recipe("Meadow", "blend", (build_art.ART / "Sculpt/Meadow.blend",))]
        self.pack = self.root / "art.zip"
        step = self.steps[0]
        for path in step.outputs:
            self.write(path, self.PACKAGE)
        build_art.MANIFEST.write_text(json.dumps(dict(format=build_art.FORMAT, steps={
            step.name: dict(key="one", files={str(p): build_art.inventory(self.root / p) for p in step.outputs})})))
        with redirect_stdout(io.StringIO()):
            release.save_art(self.pack)

    def load(self):
        with redirect_stdout(io.StringIO()):
            release.load_art(self.pack)

    def clear(self):
        release.shutil.rmtree(self.root / "Content")
        build_art.MANIFEST.unlink()

    def test_another_computer_gets_the_same_art(self):
        self.clear()
        # Nothing made art here, and this computer need not have the tools to.
        self.patch(build_art, tools=lambda: ("other", "tools", "here"))
        self.refuses("does not match this source.*play.sh --build", release.check_art)
        self.load()
        self.assertEqual((self.root / self.steps[0].outputs[0]).read_bytes(), self.PACKAGE)
        release.check_art()
        self.steps[0] = build_art.Recipe("Import Meadow", "two", self.steps[0].outputs)
        self.refuses("does not match this source.*load a new pack", release.check_art)

    def test_art_from_other_sources_is_refused(self):
        self.clear()
        self.steps[0] = build_art.Recipe("Import Meadow", "two", self.steps[0].outputs)
        self.refuses("other art sources", self.load)
        self.assertFalse((self.root / "Content").exists())

    def test_a_hand_edit_is_never_replaced(self):
        edited = self.write(self.steps[0].outputs[1], b"by hand")
        self.refuses("other work", self.load)
        self.assertEqual(edited.read_bytes(), b"by hand")


if __name__ == "__main__":
    unittest.main()
