"""A player for the Deep that reads the frame and presses real keys. It has no window.

deep_play.py bot runs it. The careful style follows warband() in
Bridge/src/ascent.rs and also fills the other mission slots. The single style
sends one squad at a time, exactly as warband() does. The reckless style looks
for trouble, so that every bad ending gets seen too.
"""
from __future__ import annotations

from collections import Counter
import json
from pathlib import Path

SQUAD = 5
LAST = 30
LAYERS, ACTIVE, DEPLOY, ROSTER, RECRUIT = range(5)
TABS = ("layers", "active", "deploy", "roster", "recruit")
TOURS = (1, 5, 10, 15, 22, 28)
CORES = (3, 7, 12, 18, 25, 30)
SAFE = ("SUP", "BLD")
SEALS = ("BRK", "GAT")
NAMES = {"SUP": "supply", "RCN": "recon", "EXP": "expedition", "BRK": "breakthrough", "GAT": "gateway",
         "BLD": "construction"}
HOUR = 3_600_000


def label(text):
    return "-".join("".join(c if c.isalnum() else " " for c in str(text).lower()).split())


class Camera:
    """Keeps the first frame of each kind, for stills."""

    def __init__(self, folder=None, photograph=None):
        self.folder, self.taken, self.photograph = folder and Path(folder), [], photograph

    def shoot(self, name, frame):
        name = label(name)
        if name in self.taken or not self.folder and not self.photograph:
            return
        self.taken.append(name)
        if self.folder:
            self.folder.mkdir(parents=True, exist_ok=True)
            kept = {k: v for k, v in frame.items() if k != "playClock"}
            (self.folder / f"{name}.json").write_text(json.dumps(kept, ensure_ascii=False))
        if self.photograph:
            self.photograph(name)

    def __bool__(self):
        return bool(self.folder or self.photograph)


class Interrupted(Exception):
    """A report opened over what the player was doing."""


class Player:
    """The hands and eyes. Everything goes through keys, and every key is counted."""

    def __init__(self, quest, mouse=False, say=print):
        self.quest, self.mouse, self.say = quest, mouse, say
        self.presses, self.covered, self.inside = 0, [], False

    @property
    def frame(self):
        return self.quest.frame

    @property
    def deep(self):
        return (self.frame.get("panel") or {}).get("deep")

    @property
    def decision(self):
        return (self.frame.get("panel") or {}).get("decision")

    @property
    def now(self):
        return self.frame["playClock"]["now"]

    def press(self, *keys):
        for key in keys:
            self.presses += 1
            self.quest.press(key)
            # The game ticks ten times a second, so there is a tick between two keys.
            if not self.quest.paced:
                self.quest.step()
            self.watch(leaving=key == "Escape")
        return self.deep

    def skip(self, request="next"):
        self.quest.skip(request)
        self.watch()

    def watch(self, leaving=False):
        """Write down whatever takes the place of the Deep without the player leaving it."""
        if self.inside and not self.deep and not leaving:
            self.covered.append(self.what())
        self.inside = bool(self.deep)

    def open(self):
        """Bring the Deep to the front, and close whatever stands before it."""
        for _ in range(40):
            if self.deep:
                return self.deep
            if self.frame.get("panel"):
                self.press("Enter")
                if self.frame.get("panel") and not self.deep:
                    self.press("Escape")
            else:
                self.press("Text:d")
        raise SystemExit(f"The Deep does not open. The screen shows {self.what()}")

    def what(self):
        """What the screen shows, by the names in the frame."""
        shown = self.decision
        if shown:
            # An achievement and a sea monster also say which one.
            return " ".join(dict.fromkeys(str(shown.get(k)) for k in ("mode", "id") if shown.get(k)))
        rest = [k for k, v in (self.frame.get("panel") or {}).items() if v and k not in ("bounds", "runs")]
        return ", ".join(rest) or ("a text panel" if self.frame.get("panel") else "nothing")

    def undisturbed(self, deep):
        if not deep or deep["modal"]:
            raise Interrupted
        return deep

    def tab(self, index):
        deep = self.undisturbed(self.open())
        if self.mouse and deep["tab"] != index:
            return self.press(f"QuestPick:tabs:0,{index}")
        if self.quest.paced and deep["tab"] != index:
            # The window turns to a page at once. Left and Right choose people on some of them.
            deep = self.undisturbed(self.press(f"Text:{index + 1}"))
        while deep["tab"] != index:
            before = deep["tab"]
            right = (index - before) % len(deep["tabs"])
            deep = self.undisturbed(self.press("Right" if right <= len(deep["tabs"]) // 2 else "Left"))
            if deep["tab"] == before:
                raise SystemExit(f"The tabs cannot be turned in {deep['mode']}")
        return deep

    def row(self, index):
        deep = self.deep
        if self.mouse and deep["selected"] != index:
            deep = self.press(f"QuestPick:crew:{index},0")
        while deep["selected"] != index:
            before = deep["selected"]
            # The window walks among people in the order in which they stand, and around from the last to the first.
            ring = self.quest.paced and deep["mode"] in ("Squad", "Roster", "Recruit")
            deep = self.undisturbed(self.press("Down" if ring or before < index else "Up"))
            if deep["selected"] == before:
                raise SystemExit(f"Row {index} of {deep['mode']} cannot be reached from {before}")
        return self.undisturbed(deep)

    def toggle_member(self, index):
        """A squad click both moves the cursor and toggles the person, even on the current row."""
        if self.mouse:
            self.undisturbed(self.press(f"QuestPick:crew:{index},0:SpaceBar"))
        else:
            self.row(index)
            self.undisturbed(self.press("SpaceBar"))


class Log:
    """What happened while each layer was the frontier."""

    def __init__(self, player):
        self.player, self.layers, self.places = player, {}, []
        self.modals = Counter()
        self.after = []
        self.mark = None

    def at(self, layer):
        return self.layers.setdefault(layer, Counter())

    def pass_time(self, layer):
        """Give the time and the keys since the last call to this layer."""
        here = (self.player.now, self.player.presses)
        if self.mark:
            self.at(layer).update(ms=here[0] - self.mark[0], keys=here[1] - self.mark[1])
        self.mark = here


class Bot:
    def __init__(self, player, camera, style="careful", say=print):
        self.player, self.camera, self.style, self.say = player, camera, style, say
        self.log = Log(player)
        self.toured, self.idle, self.refused = set(), 0, 0
        # Great moments to look at, once no report is in the way.
        self.great = []
        self.layer = 1

    def shoot(self, name):
        self.camera.shoot(name, self.player.frame)

    # Reading

    @staticmethod
    def sealed(deep, layer=LAST):
        """Whether the seal of this layer is broken."""
        return any(l["layer"] == layer and l["cleared"] for l in deep["world"]["layers"])

    def finished(self, deep):
        return self.sealed(deep) and deep["world"]["gateway"]

    # Playing

    def play(self, until=LAST, days=1000, trouble=()):
        """Until the seal of `until` is broken, or until everything in `trouble` was seen."""
        player = self.player
        deep = player.open()
        started = player.now
        self.layer = deep["frontier"]
        self.shoot("first-visit" if not deep["history"] and deep["frontier"] == 1 else f"arrival-l{self.layer:02}")
        self.log.pass_time(self.layer)
        over = None
        while over is None:
            deep = player.open()
            self.log.pass_time(self.layer)
            if deep["frontier"] != self.layer and not deep["modal"]:
                self.layer = deep["frontier"]
                self.say(f"Layer {self.layer} on day {(player.now - started) / HOUR / 24:.1f}, "
                         f"rank {deep['rank']}, {deep['marks']} marks, squad {deep['world']['goal']['power']} "
                         f"of {deep['world']['goal']['need']}")
            try:
                over = self.turn(deep, until, trouble)
            except Interrupted:
                continue
            if player.now - started > days * 24 * HOUR:
                over = bool(over)
        return over

    def turn(self, deep, until, trouble):
        """One thing to do or to wait for. True at the end, False when nothing helps any more, else None."""
        if deep["modal"]:
            return self.answer(deep)
        if deep["mode"] == "Squad":
            self.player.press("Escape")
            return None
        if self.great:
            self.aftermath(self.great[0])
            self.great.pop(0)
            return None
        if self.camera and self.layer in TOURS and self.layer not in self.toured:
            self.tour(self.layer)
            self.toured.add(self.layer)
            return None
        if self.finished(deep) if until >= LAST else self.sealed(deep, until):
            return True
        if trouble and set(trouble) <= set(self.camera.taken):
            return True
        if self.act(deep):
            self.idle = 0
            return None
        return None if self.wait(self.player.deep) else False

    def wait(self, deep):
        """Skip to the next event. With nothing under way this is a dead end, for as long as it lasts."""
        player = self.player
        before, stuck = player.now, deep["active"] == 0
        what = (player.frame["playClock"]["next"] or {}).get("kind", "nothing")
        why = (f"{deep['marks']} marks, {deep['ready']} of {deep['rosterCount']} ready, "
               f"{deep['injured']} injured, {len(deep['world']['orders'])} orders")
        if stuck:
            self.idle += 1
            self.shoot("nothing-to-do")
            if not deep["ready"] and deep["injured"]:
                self.shoot("everyone-injured")
        player.skip()
        if stuck:
            hours = (player.now - before) / HOUR
            self.log.at(self.layer).update(dead=1)
            self.log.places.append(f"Layer {self.layer}: waited {hours:.1f} h for {what} with {why}")
            if self.idle >= 60:
                self.say(f"Nothing helps any more on layer {self.layer}: {why}")
                return False
        return True

    def answer(self, deep):
        modal, player = deep["modal"], self.player
        self.log.modals[modal["kind"]] += 1
        if modal["kind"] == "Report":
            return self.collect(deep)
        if modal["kind"] == "Event":
            self.shoot("event")
            rows = modal["rows"]
            best = next((i for i, r in enumerate(rows) if r["badge"] == "Safe"), 0)
            player.press(*["Down"] * best, "Enter")
        elif modal["kind"] == "Help":
            player.press("Text:?")
        else:
            player.press("Escape")

    def collect(self, deep):
        modal = deep["modal"]
        layer, result = modal["layer"], modal["badge"]
        mission = next(m for m in deep["world"]["missions"] if m["row"] == 0)
        kind = mission["kind"]
        lost = [r for r in modal["rows"] if r["badge"] == "Lost"]
        hurt = [r for r in modal["rows"] if r["badge"] == "Injured"]
        here = self.log.at(self.layer)
        here.update({"missions": 1, kind: 1, result: 1, "lost": len(lost), "hurt": len(hurt)})
        self.shoot(f"report-{result}")
        self.shoot(f"report-{NAMES[kind]}-{result}")
        if lost:
            self.shoot("report-with-loss")
            self.shoot(f"report-with-loss-{result}")
        if hurt:
            self.shoot("report-with-injury")
        if deep["reports"] > 1:
            self.shoot("report-one-of-several")
        if kind == "BLD":
            self.shoot(f"report-built-{mission['build']}")
        opened = kind in SEALS and result == "Success"
        if opened:
            self.shoot("report-gateway-open" if kind == "GAT" else f"report-breakthrough-l{layer:02}")
        deep = self.player.press("Enter")
        if deep and not deep["modal"]:
            if kind == "BLD" and self.camera:
                self.building(layer, mission["build"])
            if opened and (layer in CORES or kind == "GAT"):
                self.great.append("gateway" if kind == "GAT" else f"l{layer:02}")

    def building(self, layer, build):
        """Look at what was built, on the tab of the layers."""
        if f"layer-with-{label(build)}" in self.camera.taken:
            return
        deep = self.player.tab(LAYERS)
        rows = [i for i, r in enumerate(deep["rows"]) if r["layer"] == layer]
        self.player.row(rows[0])
        self.shoot(f"layer-with-{build}")

    def aftermath(self, name):
        """After a great moment: does anything cover the Deep, and what waits outside it?"""
        player = self.player
        player.tab(LAYERS)
        self.shoot(f"after-{name}")
        before = len(player.covered)
        for _ in range(100):
            player.quest.step()
            player.watch()
        covered = player.covered[before:]
        if covered:
            self.shoot(f"covered-{name}")
        outside = []
        player.press("Escape")
        # The first of a queue may take a few ticks to come up.
        quiet = 0
        while quiet < 30 and len(outside) < 20:
            if player.frame.get("panel"):
                quiet = 0
                kind = player.what()
                outside.append(kind)
                self.shoot(f"outside-{name}-{kind}")
                player.press("Enter")
                if player.frame.get("panel") and player.what() == kind:
                    player.press("Escape")
            else:
                player.quest.step()
                quiet += 1
        self.log.after.append({"after": name, "while open": covered, "once closed": outside})

    def tour(self, layer):
        """One still of every tab, and of choosing a squad."""
        player, name = self.player, f"l{layer:02}"
        for index, tab in enumerate(TABS):
            deep = player.tab(index)
            self.shoot(f"{name}-{tab}")
        deep = player.tab(LAYERS)
        if deep["rows"]:
            # Quest lists the frontier only after a mission has been there.
            player.row(len(deep["rows"]) - 1)
            self.shoot(f"{name}-layers-deepest")
        deep = player.tab(DEPLOY)
        if not deep["rows"] or deep["active"] >= deep["capacity"] or not deep["ready"]:
            return
        rows = [i for i, r in enumerate(deep["rows"]) if r["kind"] in SEALS] or [0]
        player.row(rows[0])
        self.shoot(f"{name}-deploy-seal")
        deep = player.undisturbed(player.press("Enter"))
        if deep["mode"] != "Squad":
            return
        self.shoot(f"{name}-squad-empty")
        for i in range(min(SQUAD, len(deep["rows"]))):
            player.toggle_member(i)
            if i == 1:
                self.shoot(f"{name}-squad-two")
        self.shoot(f"{name}-squad-full")
        player.press("Escape")

    def act(self, deep):
        """Do one useful thing. False when there is none."""
        reckless = self.style == "reckless"
        world, marks = deep["world"], deep["marks"]
        size, full = len(world["mercs"]), deep["rosterMax"]
        self.poor(deep)
        # The reckless one hires nobody until all are gone.
        if size < (1 if reckless else SQUAD) and self.hire(marks):
            return True
        ranks = deep["guildCost"] and deep["guildGateMet"]
        if ranks and marks >= deep["guildCost"] and not reckless:
            self.player.tab(ROSTER)
            self.shoot(f"guild-rank-{deep['rank'] + 1}-available")
            after = self.player.undisturbed(self.player.press("Text:G"))
            if after["rank"] == deep["rank"]:
                raise SystemExit(f"G did not raise the guild: {after['flash']}")
            self.shoot(f"guild-rank-{after['rank']}-reached")
            self.log.at(self.layer).update(ranks=1)
            return True
        due = [m for m in world["mercs"] if m["promotable"]]
        if due and not reckless:
            return self.promote(max(due, key=lambda m: m["power"]))
        if self.style == "careful":
            # More slots need more people. Save for the next rank first.
            target = min(full, SQUAD + 3 * (deep["capacity"] - 1))
            spare = marks - (deep["guildCost"] if ranks else 0) - 60 - 20 * self.layer
            if size < target and self.hire(spare):
                return True
        slots = 1 if self.style == "single" else deep["capacity"]
        return deep["active"] < slots and self.deploy()

    def poor(self, deep):
        if not deep["world"]["mercs"]:
            for index, tab in enumerate(TABS):
                if f"empty-roster-{tab}" not in self.camera.taken:
                    self.player.tab(index)
                    self.shoot(f"empty-roster-{tab}")
        elif not deep["ready"] and not deep["active"]:
            self.player.tab(ROSTER)
            self.shoot("everyone-injured")
        if deep["marks"] < 6:
            self.player.tab(DEPLOY)
            self.shoot("broke")

    def hire(self, budget):
        open_ = [r for r in self.player.deep["world"]["recruits"] if r["cost"] <= budget]
        if not open_:
            return False
        best = max(open_, key=lambda r: r["power"])
        before = self.player.tab(RECRUIT)["rosterCount"]
        self.player.row(best["row"])
        self.shoot("recruit-can-hire")
        after = self.player.press("Enter")
        if after["rosterCount"] == before:
            return False
        self.shoot("recruit-hired")
        self.log.at(self.layer).update(hired=1)
        return True

    def promote(self, merc):
        player = self.player
        player.tab(ROSTER)
        player.row(merc["row"])
        self.shoot("roster-can-promote")
        deep = player.press("Text:P")
        modal = deep["modal"] or {}
        if modal.get("kind") != "Promotion":
            # A report came in between. The next look at the panel handles it.
            return True
        self.log.modals["Promotion"] += 1
        self.shoot("promotion-prompt")
        self.shoot(f"promotion-prompt-{modal['badge']}")
        player.press("Enter")
        self.shoot(f"promotion-{modal['badge']}-done")
        self.log.at(self.layer).update(promoted=1)
        return True

    # Missions

    def crew(self, deep):
        """Who may leave now. The five for the seal stay home while they can break it."""
        ready = sorted((m for m in deep["world"]["mercs"] if m["status"] == "Ready"), key=lambda m: -m["power"])
        goal = deep["world"]["goal"]
        if self.style != "careful" or goal["underWay"] or goal["row"] is None:
            return ready, []
        able = [m for m in deep["world"]["mercs"] if m["status"] in ("Ready", "Deployed")]
        five = sorted(able, key=lambda m: -m["power"])[:SQUAD]
        cost = deep["rows"][goal["row"]]["cost"]
        if sum(m["power"] for m in five) < goal["need"] or deep["marks"] < cost:
            return ready, []
        held = [m["id"] for m in five]
        return ready, held

    def choose(self, deep):
        """The order to send, and who goes. None when nothing is worth sending."""
        marks, orders = deep["marks"], deep["rows"]
        ready, held = self.crew(deep)
        slots = deep["capacity"] - deep["active"]

        def power(squad):
            return sum(m["power"] for m in squad)

        if self.style == "reckless":
            affordable = [i for i, o in enumerate(orders) if o["cost"] <= marks]
            if not affordable or not ready:
                return None
            row = max(affordable, key=lambda i: (orders[i]["minimum"], orders[i]["cost"]))
            return row, ready[-1:] if orders[row]["minimum"] else ready
        goal = deep["world"]["goal"]
        best = ready[:SQUAD]
        if held and best and power(best) >= goal["need"]:
            return goal["row"], best
        free = [m for m in ready if m["id"] not in held]
        if not free:
            return None
        squad = free[:SQUAD]
        side = deep["active"] > 0 or bool(held)

        def value(i):
            order = orders[i]
            kind, enough = order["kind"], power(squad) >= order["minimum"]
            rank = {"BRK": 9, "GAT": 9, "EXP": 6, "RCN": 5}.get(kind, 0) if enough else 0
            if kind == "SUP":
                rank = 4
            elif kind == "RCN" and not enough and not side:
                rank = 3
            elif kind == "BLD" and self.style == "careful" and (side or slots > 1 or marks > 4 * order["cost"]):
                # A building pays off later. It may not take the money of the next seal.
                rank = 7 if marks - order["cost"] >= 150 + 10 * self.layer else 0
            elif not enough and not rank and self.style == "single":
                rank = 1
            return rank, order["layer"], -order["cost"]

        affordable = [i for i, o in enumerate(orders) if o["cost"] <= marks]
        row = max(affordable, key=value, default=None)
        if row is None or not value(row)[0]:
            return None
        if orders[row]["kind"] in SAFE and self.style == "careful" and slots > 1 and len(free) > 1:
            # Nothing can go wrong there. Keep the strong ones for the next order.
            squad = free[SQUAD:][-SQUAD:] or free[-1:]
        return row, squad

    def deploy(self):
        player = self.player
        deep = player.tab(DEPLOY)
        if deep["modal"]:
            return True
        choice = self.choose(deep)
        if not choice:
            return False
        row, squad = choice
        order = deep["rows"][row]
        job = deep["world"]["orders"][row]
        player.row(row)
        self.shoot(f"deploy-{NAMES[order['kind']]}")
        deep = player.undisturbed(player.press("Enter"))
        if deep["mode"] != "Squad":
            return True
        self.shoot("squad-empty")
        places = {r["id"]: i for i, r in enumerate(deep["rows"])}
        for i in sorted(places[m["id"]] for m in squad):
            player.toggle_member(i)
        self.shoot(f"squad-for-{NAMES[order['kind']]}")
        deep = player.undisturbed(player.press("Enter"))
        if deep["mode"] == "Squad":
            # In the real game a report can still open and be collected by this key.
            self.refused += 1
            if self.refused > 3:
                raise SystemExit(f"Enter does not launch {order['name']}: {deep['flash']}")
            raise Interrupted
        self.idle = self.refused = 0
        self.shoot(f"launched-{NAMES[order['kind']]}")
        if deep["mode"] == "Active":
            self.shoot(f"active-{deep['active']}")
            if order["kind"] == "BLD":
                self.shoot("building-underway")
                self.shoot(f"building-underway-{job['build']}")
        if deep["active"] >= deep["capacity"] and "deploy-slots-full" not in self.camera.taken and self.camera:
            deep = player.tab(DEPLOY)
            player.press("Enter")
            self.shoot("deploy-slots-full")
        return True


HEAD = ("Frontier", "Days", "Missions", "Sup", "Rcn", "Exp", "Bld", "Seal", "Partial", "Failed", "Hurt", "Lost",
        "Waits", "Keys")


def table(log):
    """The run as lines of text, one for each layer."""
    rows = [HEAD]
    total = Counter()
    for layer, c in sorted(log.layers.items()):
        total.update(c)
        rows.append(line(layer, c))
    rows.append(line("All", total))
    widths = [max(len(r[i]) for r in rows) for i in range(len(HEAD))]
    return [" | ".join(cell.rjust(w) for cell, w in zip(r, widths)) for r in rows]


def line(name, c):
    seals = sum(c[k] for k in SEALS)
    return tuple(str(v) for v in (name, f"{c['ms'] / HOUR / 24:.1f}", c["missions"], c["SUP"], c["RCN"], c["EXP"],
                                  c["BLD"], seals, c["Partial success"], c["Failure"], c["hurt"], c["lost"],
                                  c["dead"], c["keys"]))
