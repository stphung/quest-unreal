"""Exercise the controller through the offscreen editor on a fresh playtest account."""
import time
from uuid import uuid4

from editor_log import has_presentation_error
from playtest import Game, ROOT, written

BUTTONS = dict(A="FaceButton_Bottom", B="FaceButton_Right", X="FaceButton_Left", Y="FaceButton_Top",
               Menu="Special_Right", View="Special_Left", LB="LeftShoulder", RB="RightShoulder",
               LT="LeftTrigger", RT="RightTrigger")


def pad(*buttons):
    return ["pad Gamepad_" + BUTTONS.get(name, "DPad_" + name) for name in buttons]


def board(game):
    frame = game.frame()
    return frame["panel"]["board"]


def pause(game, index):
    game.send([f"send Debug:Do:play.{index}", "wait 0.25"])
    before = board(game)
    assert before["waiting"] and not before["forfeit"], before["kind"]
    game.send(pad("A", "Menu"))
    paused = board(game)
    assert paused["forfeit"] and not paused["waiting"], f'{before["kind"]} did not pause on Menu'
    game.send(["wait 0.4"])
    assert board(game) == paused, f'{before["kind"]} moved while paused'
    # Back always resumes, including when Forfeit is highlighted.
    game.send(pad("Right", "B"))
    resumed = board(game)
    assert not resumed["forfeit"] and not resumed["outcome"], f'{before["kind"]} did not resume on B'
    print(before["kind"], "paused and resumed")


def timed(game):
    # A result can be requested before the first flap. There is no previous
    # flight position for the impact effect to read in that case.
    game.send(["send Debug:Do:play.10", "wait 0.5"])
    assert board(game)["waiting"]
    game.send(["send Debug:Do:game.lose", "wait 0.5"])
    assert board(game)["outcome"] == "Loss"
    for index in (11, 12, 13, 10):
        pause(game, index)
        current = board(game)
        kind = current["kind"]
        if kind == "Snake":
            game.send([*pad("Up"), "wait 0.45", *pad("Menu")])
            frozen = board(game)
            assert frozen["direction"] == [0, -1]
            assert frozen["body"][0][1] < current["body"][0][1]
        elif kind == "Jezzball":
            frozen = move(game, "X", "Menu")
            assert frozen["horizontal"] != current["horizontal"]
            assert frozen["wall"] is None
        elif kind == "RunicShift":
            frozen = move(game, "Right", "Menu")
            assert frozen["cursor"][1] == current["cursor"][1] + 1
        else:
            frozen = move(game, "A", "Menu")
            assert frozen["scroll"] > 0
        assert frozen["forfeit"] and not frozen["outcome"], kind
        game.send(pad("Menu"))
        assert "Menu:Row:" in targets(game)
        if kind == "Snake":
            game.send(pad("Up", "A"))
            assert "Menu:Row:" not in targets(game)
            game.shot("PausedQuit")
            game.send(pad("B"))
            assert "Menu:Row:" in targets(game)
        game.send(pad("B"))
        assert board(game) == frozen
        game.send(pad("Right", "A") if index == 11 else pad("Y"))
        assert board(game)["outcome"] == "Loss"
    game.send(["wait 0.5", *pad("B")])
    assert board(game)["closeInMs"] == -1
    game.send(pad("A"))
    assert board(game)["closeInMs"] >= 0


def move(game, *buttons):
    game.send(pad(*buttons))
    return board(game)


def walk(start, end):
    y, x = (b - a for a, b in zip(start, end))
    return ["Down" if y > 0 else "Up"] * abs(y) + ["Right" if x > 0 else "Left"] * abs(x)


def vault_step(start):
    """Prefer a walk. Some openings require pushing a crate into a free cell."""
    walls, boxes = start["walls"], start["boxes"]
    y, x = start["hero"]

    def free(cell):
        r, c = cell
        return (0 <= r < len(walls) and 0 <= c < len(walls[r])
                and not walls[r][c] and cell not in boxes)

    neighbors = ([y - 1, x], [y + 1, x], [y, x - 1], [y, x + 1])
    for cell in neighbors:
        if free(cell):
            return cell, None
    for cell in neighbors:
        beyond = [2 * cell[0] - y, 2 * cell[1] - x]
        if cell in boxes and free(beyond):
            return cell, beyond
    raise AssertionError(f"Vault Warden has no opening move from {start['hero']}")


def puzzles(game):
    for index in range(10):
        game.send([f"send Debug:Do:play.{index}", "wait 0.35"])
        start = board(game)
        kind = start["kind"]
        game.send(["input 0 Xbox Gamepad_FaceButton_Right press", "input 0 Xbox Gamepad_FaceButton_Right repeat",
                   "input 0 Xbox Gamepad_FaceButton_Right press", "input 0 Xbox Gamepad_FaceButton_Right release"])
        assert board(game)["forfeit"], kind
        assert move(game, "Right", "B") == start, kind
        if kind == "Chess":
            assert move(game, "A")["selected"] == start["cursor"]
            assert move(game, "Up", "A")["count"] >= 1
        elif kind == "Go":
            game.send(pad("Right"))
            choose(game, "Enter")
            assert 1 in board(game)["pieces"]
        elif kind == "Gomoku":
            assert move(game, "Up", "A")["count"] >= 1
        elif kind == "Morris":
            assert move(game, "Right")["cur"] != start["cur"]
            assert move(game, "A")["played"][0] == 1
        elif kind == "Minesweeper":
            choose(game, "Text:f")
            flagged = board(game)
            assert flagged["flags"] == 1 and not flagged["started"]
            assert "Enter" not in bindings(game).values()
            row, col = flagged["cursor"]
            reveal = f"QuestPick:square:{row},{col}:Enter"
            assert reveal not in targets(game)
            game.send(["send Enter", f"send {reveal}"])
            assert board(game) == flagged
            choose(game, "Text:f")
            assert reveal in targets(game)
            game.send(pad("Right"))
            choose(game, "Enter")
            assert board(game)["started"]
        elif kind == "Sudoku":
            row, col = next((r, c) for r, line in enumerate(start["given"])
                            for c, fixed in enumerate(line) if not fixed)
            game.send(pad(*walk(start["cursor"], (row, col)), "LB"))
            for digit in (9, *range(1, 9)):
                assert len(actions(bindings(game))) == 9
                choose(game, f"Text:{digit}")
                assert board(game)["grid"][row][col] == digit, digit
                assert len(actions(bindings(game))) == 10
                choose(game, "BackSpace")
                assert board(game)["open"] == start["open"]
                game.send(pad("RB"))
        elif kind == "Rune":
            assert move(game, "Right", "Up")["draft"][1] == 0
            choose(game, "Text:f")
            assert board(game)["draft"][1] is None
        elif kind == "RunicLights":
            assert move(game, "Right", "A")["moves"] == 1
        elif kind == "VaultWarden":
            dest, pushed = vault_step(start)
            after = move(game, *walk(start["hero"], dest))
            assert after["hero"] == dest and after["moves"] == start["moves"] + 1
            expected = [pushed if box == dest else box for box in start["boxes"]]
            assert sorted(after["boxes"]) == sorted(expected)
        elif kind == "ShardFusion":
            # Move a tile into the first gap beside it.
            direction = next("Left" if b else "Right" for row in start["grid"]
                             for a, b in zip(row, row[1:]) if bool(a) != bool(b))
            game.send([*pad(direction), "wait 0.6"])
            assert board(game)["grid"] != start["grid"]
        else:
            raise AssertionError(kind)
        print(kind, "move accepted", flush=True)


def bindings(game):
    file = game.home / "buttons.txt"
    game.send([f"buttons {file}"])
    return dict(line.split(" ", 1) for line in written(file).decode().splitlines())


def resume_hero(game, name, frame, limit=60):
    """Continue a returning hero past the optional time-away report."""
    assert frame["hero"] == name, frame["hero"]
    panel = frame["panel"]
    if panel is None:
        return frame
    decision = panel.get("decision")
    assert decision and decision["mode"] == "OfflineWelcome", panel
    card = frame["moments"]["card"]
    assert card in ("ShortReturn", "LongReturn"), card

    # Quest publishes the report before the campfire gives it the keys.
    # The film has a full-screen Enter target, but only Continue offers
    # Enter as a button without a corresponding Escape.
    end = time.monotonic() + limit
    while time.monotonic() < end:
        layout = bindings(game)
        current = game.frame()
        assert current["hero"] == name, current["hero"]
        assert (current["panel"] or {}).get("decision") == decision, current["panel"]
        assert current["moments"]["card"] == card, current["moments"]
        if "Enter" in layout.values() and "Escape" not in layout.values():
            break
    else:
        raise AssertionError(f"{card} did not offer Continue for {name}")

    # A held film cannot finish until the report closes. Check that it
    # closed before waiting for the fade to release the next input.
    print(f"Acknowledging time away for {name} ({card})")
    for order in ("key Enter", "wait-scene"):
        game.send([order])
        frame = game.frame()
        assert frame["hero"] == name and frame["panel"] is None, (frame["hero"], frame["panel"])
    return frame


def actions(layout):
    return [v for k, v in layout.items() if k.startswith("action")]


def choose(game, command, *, cancel=False):
    """Use only directions, confirm and back, even when a shortcut exists."""
    # A panel's model can arrive before its transition has finished painting.
    for _ in range(20):
        layout = bindings(game)
        if len(layout) > 1:
            break
        game.send(["wait 0.2"])
    primary = layout.get("Gamepad_FaceButton_Bottom")
    if primary == command and not cancel:
        game.send(pad("A"))
        return
    assert primary == "Pad:Actions" and command in actions(layout), (command, layout)
    game.send(pad("A"))
    opened = bindings(game)
    rows = actions(opened)
    distance = (rows.index(command) - rows.index(opened["focus"])) % len(rows)
    if distance:
        game.send(pad(*(["Down"] * distance)))
    assert bindings(game)["focus"] == command
    game.send(pad("B" if cancel else "A"))
    assert "focus" not in bindings(game)


def lobby(game):
    return game.frame()["panel"]["lobby"]


def heroes(game):
    # First device change only reveals the controller layout.
    game.send(pad("A"))
    assert lobby(game)["name"] == ""
    assert "Gamepad_FaceButton_Top" not in bindings(game)
    game.shot("NameGrid")
    game.send(pad("View"))
    assert game.frame()["panel"]["accounts"]["import"]
    game.send(pad("Down"))
    assert not game.frame()["panel"]["accounts"]["import"]
    game.send(pad("Up", "B"))
    assert lobby(game)["page"] == "create" and lobby(game)["name"] == ""
    game.send(["input 0 Xbox Gamepad_FaceButton_Bottom press",
               "input 0 Xbox Gamepad_FaceButton_Bottom repeat",
               "input 0 Xbox Gamepad_FaceButton_Bottom press",
               "input 0 Xbox Gamepad_FaceButton_Bottom release"])
    assert lobby(game)["name"] == "A"
    game.send(pad("Right", "Down", "Down", "A", "Right", "A"))
    assert lobby(game)["name"] == "Abc"
    # Navigate from c to the row of controls beneath the last letter.
    game.send(pad("Down", "Down", "Down"))
    for command in ("BackSpace", "Right", "Enter"):
        for _ in range(5):
            if bindings(game)["Gamepad_FaceButton_Bottom"] == command:
                break
            game.send(pad("Right"))
        else:
            raise AssertionError(command)
        game.send(pad("A"))
    assert lobby(game)["heroes"][0]["name"] == "Ab"
    assert lobby(game)["heroes"][0]["figure"] == "female"
    game.send(pad("Left"))
    assert lobby(game)["heroes"][0]["figure"] == "male"
    game.send(pad("Right"))
    roster = bindings(game)
    assert {"Enter", "Text:n", "Text:a", "Text:r", "Text:d", "Text:w", "Text:!"} <= set(actions(roster)), roster
    game.send(pad("A"))
    game.shot("RosterActions")
    for item in actions(roster):
        assert bindings(game)["focus"] == item
        game.send(pad("Down"))
    game.send(pad("B", "Down"))
    assert "Text:r" not in actions(bindings(game))
    game.send(pad("Up"))
    choose(game, "Text:d", cancel=True)
    assert lobby(game)["page"] == "heroes"
    assert bindings(game)["Gamepad_RightTrigger"] == "Text:d"
    game.send(pad("RT"))
    assert lobby(game)["page"] == "delete" and lobby(game)["name"] == ""
    game.send(pad("B"))
    assert lobby(game)["heroes"][0]["name"] == "Ab"
    choose(game, "Text:r")
    assert lobby(game)["page"] == "rename"
    game.send(pad("A", "Right", "A", "B"))
    assert lobby(game)["heroes"][0]["name"] == "Ab"
    choose(game, "Enter")
    game.skip_opening(pad("B"))
    assert game.frame()["hero"] == "Ab"
    print("Controller name entry, figures, roster and Play passed")


def settings_navigation(game):
    """Exercise the selected Settings row before changing any preferences."""
    def row():
        return int(bindings(game)["settingsRow"])

    assert row() == 0
    game.send(pad("Down"))
    assert row() == 1
    game.send(pad("Up"))
    assert row() == 0

    # Allow for variable frame time. A hold must repeat, then stop on release.
    down = "input 0 Xbox Gamepad_DPad_Down "
    game.send([down + "press", "wait 0.55", down + "release"])
    held = row()
    assert 2 <= held <= 5, held
    game.send(["wait 0.25"])
    assert row() == held

    # Turning a page cancels the old row's repeat, even before the D-pad comes up.
    game.send([down + "press", *pad("RB"), "wait 0.5", down + "release"])
    audio = targets(game)
    assert "Menu:Tab:1" in audio and "Menu:Tab:2" not in audio and row() == 0
    assert bindings(game)["masterVolume"] == "100"
    game.send(pad("Left"))
    assert bindings(game)["masterVolume"] == "95"  # Exactly one Slate slider step.
    game.send(pad("Right"))
    assert bindings(game)["masterVolume"] == "100"
    game.send(pad("LB"))
    assert "Menu:Choose:Quality:3" in targets(game) and row() == 0

    # Enter the diagonal below activation, move down, then drift back to
    # diagonal before releasing. A new excursion can move down again.
    x, y = "input 0 Xbox Gamepad_LeftX ", "input 0 Xbox Gamepad_LeftY "
    game.send([y + "-0.45", x + "0.45"])
    assert row() == 0
    game.send([y + "-0.9", x + "0.9", x + "0", y + "0"])
    assert row() == 1
    game.send([y + "-1", y + "0"])
    assert row() == 2

    # The new controller only wakes its prompts. Neither its first press
    # nor the old controller's still-held direction may move the selection.
    up = "input 4 DualSense Gamepad_DPad_Up "
    game.send([down + "press", up + "press", up + "release", "wait 0.5", down + "release"])
    assert bindings(game)["style"] == "PlayStation" and row() == 3
    game.send(["input 0 Xbox Gamepad_DPad_Up press", "input 0 Xbox Gamepad_DPad_Up release"])
    assert bindings(game)["style"] == "Xbox" and row() == 3
    game.send(pad("Up", "Up", "Up"))
    assert row() == 0

    # A second controller can take over with the same button still down.
    other = "input 4 DualSense Gamepad_DPad_Down "
    game.send([down + "press", other + "press", other + "release", down + "release"])
    assert bindings(game)["style"] == "PlayStation" and row() == 1
    # Rolling the stick from one direction to another after waking does
    # not navigate until it passes through neutral.
    game.send(["key Up", y + "-1", y + "1", y + "0"])
    assert bindings(game)["style"] == "Xbox" and row() == 1
    game.send([y + "1", y + "0"])
    assert row() == 0

    # A different device can send the same axis value without a neutral
    # frame between them. Only an actual release clears the wake lock.
    second = "input 4 DualSense Gamepad_LeftY "
    game.send([y + "-1", second + "-1", second + "0", y + "0"])
    assert bindings(game)["style"] == "PlayStation" and row() == 1
    game.send(pad("Up", "Up"))
    assert row() == 0
    game.send([y + "-1", "refocus", "wait 0.2", y + "-1", "wait 0.45", y + "0"])
    assert row() == 1
    game.send([y + "-1", *pad("RB"), y + "1", "wait 0.45", y + "0"])
    assert row() == 0
    game.send(pad("LB"))

    # Two separate presses can straddle a slow frame without a neutral tick.
    game.send([down + "press", down + "release Gamepad_DPad_Down press", down + "release"])
    assert row() == 2
    game.send(pad("Up", "Up"))
    assert row() == 0

    # A single input tick can deliver D-pad and stick movement together.
    game.send([down + "press Gamepad_LeftY -1", down + "release Gamepad_LeftY 0"])
    assert row() == 1
    game.send([down + "press", "refocus", "wait 0.55", down + "release"])
    assert row() == 2
    game.send([down + "press", "disconnect 0", "wait 0.55"])
    assert row() == 3 and bindings(game)["style"] == "Keyboard"
    game.send([down + "press", down + "release"])
    assert row() == 3 and bindings(game)["style"] == "Xbox"
    game.send(pad("Up", "Up", "Up"))
    assert row() == 0
    print(f"Settings tap, hold to row {held}, release, tabs, stick and controller handoff passed")


def settings(game):
    game.send(pad("Menu", "Down", "A"))
    choose(game, "Menu:Page:1")
    assert "Menu:Choose:Quality:3" in targets(game)
    settings_navigation(game)
    game.send(pad("Down", "Down"))
    assert int(bindings(game)["settingsRow"]) == 2
    choose(game, "Enter")
    game.send(pad("Right"))
    comparison = targets(game)
    assert "Menu:Choose:Quality:5" in comparison and "Menu:Tab:0" not in comparison, comparison
    game.send(pad("B"))
    assert int(bindings(game)["settingsRow"]) == 2
    game.send(pad("Up", "Up", "Left", "Down", "Down", "Down", "Right", "Up", "Up", "Up", "Right"))
    choose(game, "Menu:Page:-1")
    choose(game, "Menu:Page:-1")
    assert "Menu:Set:FilterStrength" not in targets(game)
    game.send(pad("Right"))
    assert "Menu:Set:FilterStrength" in targets(game)
    game.send(pad("Left"))
    assert "Menu:Set:FilterStrength" not in targets(game)
    choose(game, "Menu:Page:-1")
    game.send(pad("Left"))
    assert bindings(game)["style"] == "PlayStation"
    game.shot("PlayStation")
    game.send(pad("Down", "Right"))
    assert bindings(game)["Gamepad_FaceButton_Bottom"] == "Escape"
    game.send(pad("A"))
    assert "Menu:Row:" in targets(game) and "settingsRow" not in bindings(game)
    game.send(pad("B", "RB", "RB", "RB"))
    assert bindings(game)["style"] == "PlayStation" and "settingsRow" in bindings(game)
    game.send(pad("X"))
    assert bindings(game)["Gamepad_FaceButton_Right"] == "Escape"
    assert bindings(game)["style"] == "Xbox"
    # Changing the dead zone takes effect on the next excursion.
    game.send(pad("Down", "Down", *(["Right"] * 5)))
    y = "input 0 Xbox Gamepad_LeftY "
    game.send([y + "-0.7", y + "0"])
    assert bindings(game)["settingsRow"] == "2"
    game.send([y + "-0.9", y + "0"])
    assert bindings(game)["settingsRow"] == "3"
    game.send(pad("X"))
    game.send(pad("B", "B"))


def journey(game):
    def open_page(command):
        for _ in range(14):
            if bindings(game).get("Gamepad_FaceButton_Bottom") == command:
                game.send(pad("A"))
                # Do not send Back or turn a page while a fade still mutes input.
                for _ in range(30):
                    if bindings(game).get("Gamepad_FaceButton_Right") == "Escape":
                        return
                    game.send(["wait 0.2"])
                raise AssertionError(f"{command} did not offer Back")
            game.send(pad("Right"))
        raise AssertionError(f"Could not focus {command} on the road")

    def travel(where):
        game.send(["send Debug:Do:" + where, "wait 0.7"])

    def sheet():
        for button, tab in (("X", "Sheet:1"), ("View", "Sheet:2")):
            game.send(pad(button))
            assert tab in targets(game)
            game.send(pad("B"))
        open_page("Text:c")
        game.send(pad("Right"))
        assert "Sheet:1" in targets(game)
        game.send(pad("B"))
        open_page("Text:j")
        assert "Sheet:2" in targets(game)
        game.send(pad("B"))

    travel("jump.start")
    travel("fish")
    assert game.frame()["fish"]
    sheet()
    travel("dungeon:0")
    assert game.frame()["dungeon"]
    sheet()
    travel("jump.prestige")
    open_page("Text:p")
    assert game.frame()["panel"]["decision"]["mode"].startswith("Prestige")
    game.send(pad("B"))
    assert not game.frame().get("panel")
    # Freeze only late-game menus. Otherwise a random catch or a new
    # achievement can replace the road between focus and confirm. The timed
    # challenges, fishing and dungeon above all run on the normal clock.
    game.send(["send Debug:Do:jump.vessel", "send Debug:Do:speed:0", "wait 1"])
    assert game.frame()["debug"]["speed"] == "Paused"
    assert game.frame()["journal"]["ready"]
    open_page("Text:j")
    assert "Sheet:2" in targets(game)
    choose(game, "Text:v")
    assert "Reel:" in targets(game)
    game.send(pad("Down", "B"))
    game.send(pad("B"))
    for key, page in zip("ahsgdul", ("achievements", "haven", "forge", "exchange", "deep", "decision", "loom")):
        open_page("Text:" + key)
        assert page in game.frame()["panel"], page
        if page == "deep":
            game.send(["wait 1.5"])
            orders = [row for row in actions(bindings(game)) if "QuestPick:crew:" in row]
            assert orders and len(actions(bindings(game))) > 10
            game.send(pad("A", "Up"))
            game.shot("DeepActions")
            game.send(pad("B"))
            # This order has no shortcut. Choosing it should take us to Deploy.
            choose(game, orders[-1])
            assert game.frame()["panel"]["deep"]["tab"] == 2
            choose(game, "QuestPick:tabs:0,1")
            choose(game, "QuestPick:tabs:0,0")
            for tab in (1, 2, 3, 4, 0):
                choose(game, f"QuestPick:tabs:0,{tab}")
                deep = game.frame()["panel"]["deep"]
                assert deep["tab"] == tab
                if tab == 4:
                    # Unreal draws this confirmation from the recruit pool, outside the bridge's modal.
                    assert deep["rows"][deep["selected"]]["available"]
                    choose(game, "Enter")
                    prompt = targets(game)
                    assert "Enter" in prompt and "Escape" in prompt and "QuestPick:tabs:" not in prompt, prompt
                    game.shot("Hire")
                    game.send(pad("B"))
                    back = game.frame()["panel"]["deep"]
                    assert back["marks"] == deep["marks"] and back["rosterCount"] == deep["rosterCount"]
                    assert "QuestPick:tabs:" in targets(game)
        game.send([*pad("B"), "wait 0.3"])
        assert not game.frame().get("panel"), page
    travel("ready")
    travel("invite")
    row = set()
    for _ in range(16):
        command = bindings(game)["Gamepad_FaceButton_Bottom"]
        if command in row:
            break
        row.add(command)
        game.send(pad("Right"))
    expected = {"Text:" + c for c in "cjaphsgdul"} | {"Tab", "Menu:Open"}
    assert expected <= row, row
    game.shot("FullBar")
    open_page("Text:p")
    assert game.frame()["panel"]["decision"]["mode"].startswith("Prestige")
    game.send(pad("B"))
    open_page("Menu:Open")
    assert bindings(game)["Gamepad_FaceButton_Bottom"] == "Enter"
    # Change hero must warn about all pending invitations. Back keeps them.
    count = game.frame()["journal"]["challenges"]
    assert count == 14, count
    game.send(pad("Down", "Down", "Down", "A"))
    warning = game.frame()["panel"]["decision"]
    assert warning["mode"] == "QuitConfirm" and len(warning["rows"]) == count, warning
    game.shot("ChangeHero")
    game.send(pad("B"))
    assert not game.frame()["panel"] and game.frame()["journal"]["challenges"] == count
    open_page("Tab")
    game.send(pad("Down"))
    choose(game, "Enter")
    game.send(pad("Down"))
    invitation = board(game)
    assert invitation["detail"] and invitation["tier"] == 1
    game.send(pad("B", "B"))
    assert not game.frame().get("panel")
    print("Field, equipment, Journey, fishing, dungeon, progression pages and invitations passed")


def targets(game):
    file = game.home / "targets.txt"
    game.send([f"targets {file}"])
    return file.read_text()


def devices(game):
    game.send(["send Debug:Do:play.5", "wait 0.5"])
    assert board(game)["cursor"] == [0, 0]
    assert move(game, "Up", "Left")["cursor"] == [8, 8]
    assert move(game, "Right", "Down")["cursor"] == [0, 0]
    # A switch to a new device with Back down must not pause. Ignore orphan repeats.
    game.send(["input 4 DualSense Gamepad_FaceButton_Right press",
               "input 4 DualSense Gamepad_FaceButton_Right repeat",
               "input 4 DualSense Gamepad_FaceButton_Right release",
               "input 4 DualSense Gamepad_DPad_Right repeat"])
    assert bindings(game)["style"] == "PlayStation"
    assert not board(game)["forfeit"] and board(game)["cursor"] == [0, 0]
    game.send(["input 4 DualSense Gamepad_DPad_Right press", "wait 0.65",
               "input 4 DualSense Gamepad_DPad_Right release"])
    pos = board(game)["cursor"]
    assert pos[0] == 0 and 1 < pos[1] < 8, pos
    game.send(["input 4 DualSense Gamepad_LeftY -0.2", "wait 0.45"])
    assert board(game)["cursor"] == pos
    game.send(["input 4 DualSense Gamepad_LeftY -1", "wait 0.55",
               "input 4 DualSense Gamepad_LeftY 0"])
    row, col = board(game)["cursor"]
    assert col == pos[1] and 1 < row < 8
    game.send(["input 4 DualSense Gamepad_LeftX -1", "key Up",
               "input 4 DualSense Gamepad_DPad_Down repeat", "wait 0.45"])
    assert bindings(game)["style"] == "Keyboard"
    assert board(game)["cursor"] == [row, col - 1]
    game.send(["input 5 Xbox Gamepad_LeftX 1", "wait 0.6", "input 5 Xbox Gamepad_LeftX 0"])
    assert board(game)["cursor"] == [row, col - 1]
    assert bindings(game)["style"] == "Xbox"
    game.send(["send Debug:Do:play.11", "wait 0.5", *pad("A", "A"), "disconnect 0"])
    paused = board(game)
    assert paused["forfeit"] and not paused["waiting"]
    game.send(["disconnect 0", *pad("Y"), "wait 0.45"])
    assert board(game) == paused
    game.send(pad("B"))
    resumed = board(game)
    assert not resumed["forfeit"] and not resumed["outcome"]
    print("Holds, repeats, device changes and disconnect passed")


def main():
    game = Game("Pad" + uuid4().hex[:12])
    # The offscreen window can count as unfocused and throttle every input and
    # query to 30 Hz. Use the foreground cap and keep the real clock for holds.
    smooth = (ROOT / "Config/Smooth.txt").read_text().strip()
    game.start(False, [f"-ExecCmds={smooth},t.MaxFPS 60"])
    try:
        game.send(["tune r.SetRes 1280x800w", "wait 0.5"])
        heroes(game)
        settings(game)
        timed(game)
        devices(game)
        puzzles(game)
        journey(game)
        game.send(pad("Menu", "Up", "A"))
        game.shot("Quit")
        game.send(pad("A"))
        assert game.process.wait(timeout=30) == 0, "Controller confirmation did not exit cleanly"
    finally:
        if game.running():
            game.stop()
    log = game.drive / "game.log"
    faults = [line for line in log.read_text(errors="replace").splitlines() if has_presentation_error(line)]
    assert not faults, (log, faults[:5])
    print("Controller replay passed on 14 boards")


if __name__ == "__main__":
    main()
