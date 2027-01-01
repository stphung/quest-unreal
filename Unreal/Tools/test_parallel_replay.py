"""Exercise the isolated renderers without starting Unreal."""
import json
import os
from pathlib import Path
from tempfile import TemporaryDirectory
import unittest
from unittest.mock import Mock, patch

import frame_check
import host
import parallel_replay as replay
import targets


def report(names):
    return "".join(f"QuestTarget {name}\t0\t0\t40\t40\tEnter\t\n"
                   f"QuestTargetCount {name}\t1\nQuest saved still Melee-{name}.png\n" for name in names)


class ReplayTests(unittest.TestCase):
    shots = {k: {"reviewName": k} for k in ("Board", "Road", "SheetPath", "Last")}

    def test_only_check_captures_skip_mac_editor_python_in_a_single_game(self):
        with TemporaryDirectory() as folder, patch.dict(os.environ, {}, clear=True), \
                patch.multiple(frame_check, ROOT=Path(folder), DATA=Path(folder), RESULTS=Path(folder)), \
                patch.object(frame_check.subprocess, "run", side_effect=InterruptedError) as launch:
            for supervised, capture, queued in ((False, True, False), (False, True, True),
                                                 (True, True, False), (True, False, False)):
                if supervised:
                    os.environ["QUEST_CHECK_PROJECT"] = str(Path(folder) / "Quest.uproject")
                with self.assertRaises(InterruptedError):
                    frame_check.run("Test", self.shots, 1, [], capture, queue_writes=queued)
                cmd = launch.call_args.args[0]
                self.assertNotIn("-Multiprocess", cmd)
                self.assertEqual("-DisablePython" in cmd, host.MAC and capture and (supervised or queued))

    def test_two_workers_need_an_explicit_request_and_room(self):
        with patch.dict(os.environ, {}, clear=True), patch.object(host, "capacity") as capacity:
            self.assertFalse(replay.enabled())
            capacity.assert_not_called()
            os.environ["QUEST_REPLAY_WORKERS"] = "2"
            for cpus, memory, enabled in ((8, 12, True), (7, 16, False), (16, 11, False)):
                capacity.return_value = host.Capacity(cpus, 24, memory)
                self.assertEqual(replay.enabled(), enabled)
            os.environ["QUEST_REPLAY_WORKERS"] = "0"
            with self.assertRaises(SystemExit):
                replay.enabled()

    def test_the_join_checks_both_copies_of_the_crossing(self):
        groups = replay.parts(self.shots)
        self.assertEqual([list(g) for g in groups], [["Board", "Road"], ["Road", "SheetPath", "Last"]])
        first, second = map(report, groups)
        self.assertEqual(replay.combine([first, second], groups).split(), report(self.shots).split())
        for bad in (second.replace("Enter", "Back", 1), second.replace("40", "50", 1),
                    second.replace("QuestTargetCount Road\t1", ""), second + "Error: missing asset",
                    second.replace("Quest saved still Melee-Road.png", ""), second + report(["Last"])):
            with self.subTest(bad=bad), self.assertRaises(SystemExit):
                replay.combine([first, bad], groups)

    def test_deep_card_history_survives_a_long_gap_before_the_next_mission(self):
        shots = {key: {} for key in ("Tall", "Short", "A", "B", "C", "D", "E", "F", "Return", "Last")}
        for name in ("Tall", "Short", "Return"):
            shots[name] = {"panel": {"deep": {"mode": "Active"}}}
        groups = replay.parts(shots)
        self.assertEqual(list(groups[1]), ["Tall", "Short", "E", "F", "Return", "Last"])
        first, second = map(report, groups)
        combined = replay.combine([first, second], groups)
        self.assertEqual(combined.split(), report(shots).split())
        with self.assertRaisesRegex(SystemExit, "Tall"):
            replay.combine([first, second.replace("40", "95", 1)], groups)

    def test_a_run_of_inexpensive_boards_stays_in_order_on_the_longer_side(self):
        shots = {key: {"panel": {"board": {"kind": "Go"}}} if key in "ABCDEF" else {} for key in "ABCDEFGHIJKL"}
        left, right = replay.parts(shots)
        self.assertEqual(list(left), list("ABCDEFG"))
        self.assertEqual(list(right), list("GHIJKL"))
        self.assertEqual(replay.combine([report(left), report(right)], (left, right)).split(), report(shots).split())

    def test_only_a_switch_between_visible_ledger_pages_resets_both_layouts(self):
        shots = {key: {} for key in ("Order", "Road", "Mission", "A", "B", "C", "D", "E", "F", "Last")}
        shots["Order"] = {"panel": {"deep": {"mode": "Deploy"}}}
        for mode, modal, reset in (("Active", None, True), ("Roster", None, False),
                                   ("Active", {"kind": "Report"}, False), ("Deploy", None, False)):
            with self.subTest(mode=mode, modal=modal):
                shots["Mission"] = {"panel": {"deep": {"mode": mode, "modal": modal}}}
                groups = replay.parts(shots)
                self.assertIn("Mission", groups[1])
                self.assertEqual("Order" in groups[1], not reset)
                self.assertEqual(replay.combine(list(map(report, groups)), groups).split(), report(shots).split())

    def test_independent_paths_and_ports_publish_only_new_complete_outputs(self):
        with TemporaryDirectory() as directory:
            root = Path(directory)
            images = root / "Saved/Screenshots" / host.EDITOR_FOLDER
            images.mkdir(parents=True)
            last = images / "Melee-Last.png"
            last.write_bytes(b"stale")
            homes = []
            png = (b"\x89PNG\r\n\x1a\n" + bytes(8) + b"\x00\x00\x06\x40\x00\x00\x03\x84"
                   + b"\x00\x00\x00\x00IEND\xaeB\x60\x82")

            def draw(jobs, timeout):
                self.assertEqual(timeout, frame_check.frame_timeout(4))
                self.assertEqual(len(jobs), 2)
                for i, (cmd, env, log) in enumerate(jobs):
                    home = Path(env["HOME"])
                    homes.append(home)
                    self.assertIn("-UserDir=" + home.as_posix(), cmd)
                    self.assertIn("-Multiprocess", cmd)
                    self.assertIn("-NoAssetRegistryCacheWrite", cmd)
                    self.assertNotIn("-MultiprocessSaveConfig", cmd)
                    self.assertIn(f"-AssetRegistryCacheRootFolder={root.as_posix()}/Intermediate", cmd)
                    self.assertIn("-QuestWriteStills", cmd)
                    self.assertIn("-QuestQuality=Smooth", cmd)
                    self.assertFalse(any(str(arg).startswith("-ExecCmds=") for arg in cmd))
                    self.assertIn(f"-ModelContextProtocolPort={10000 + i}", cmd)
                    self.assertNotIn("QUEST_PERSONAL_SAVE", env)
                    if personal and i == 1:
                        (home / ".quest").mkdir()
                    take = json.loads((home / "Saved/ArtReview/TimingContract.json").read_text())
                    log.write_text(report(take))
                    folder = home / "Saved/Screenshots" / host.EDITOR_FOLDER
                    folder.mkdir(parents=True)
                    for name in take:
                        if complete or name != "Last":
                            (folder / f"Melee-{name}.png").write_bytes(png)

            with patch.multiple(frame_check, ROOT=root, RESULTS=root / "Saved/Playtests", DATA=root / "Saved/ArtReview"), \
                    patch.dict(os.environ, QUEST_PERSONAL_SAVE="1"), patch.object(replay, "render", draw), \
                    patch.object(host, "free_port", side_effect=[10000, 10001] * 3), \
                    patch.object(host, "apart", return_value={}) as apart:
                personal, complete = True, True
                with self.assertRaisesRegex(SystemExit, "wrote to ~/.quest"):
                    replay.capture(self.shots, preset="Smooth")
                apart.assert_called_once_with(root / "Saved/Zen")
                personal = False
                complete = False
                with self.assertRaises(FileNotFoundError):
                    replay.capture(self.shots, preset="Smooth")
                self.assertEqual(last.read_bytes(), b"stale")
                complete = True
                log = replay.capture(self.shots, preset="Smooth")
                self.assertEqual(len(set(homes)), 6)
                self.assertFalse(any(home.exists() for home in homes))
                self.assertEqual(last.read_bytes(), png)
                targets.check(log, list(self.shots))
                frame_check.check_writes(log, self.shots)

    def test_failed_game_or_shared_deadline_reaps_both_children(self):
        for status in (1, None):
            with self.subTest(status=status), TemporaryDirectory() as folder:
                games = [Mock(pid=i) for i in (34, 35)]
                games[0].poll.return_value = status
                games[1].poll.return_value = None
                jobs = [(["editor"], {}, Path(folder) / f"{i}.log") for i in range(2)]
                with patch("subprocess.Popen", side_effect=games), patch.object(host, "WINDOWS", False), \
                        self.assertRaisesRegex(SystemExit, "exited" if status else "timed out"):
                    replay.render(jobs, 0)
                games[1].kill.assert_called_once()
                for game in games:
                    game.wait.assert_called_once()


if __name__ == "__main__":
    unittest.main()
