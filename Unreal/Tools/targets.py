"""Check the places that a mouse can press in the interface.

Unreal logs a line for each target of a still that has a reviewName. A person
must be able to see, reach and tell apart every one of them.
"""
from collections import defaultdict
from typing import NamedTuple

WIDTH, HEIGHT = 1600, 900
SMALLEST = 24  # The least that WCAG 2.2 asks for, on the 1600 × 900 canvas.
SLACK = 4      # Neighbors may share a border.
MARK = "QuestTarget "
COUNT = "QuestTargetCount "


class Target(NamedTuple):
    left: float
    top: float
    right: float
    bottom: float
    press: str
    other: str = ""

    def holds(self, inner):
        return (self.left - SLACK <= inner.left and self.top - SLACK <= inner.top
                and self.right + SLACK >= inner.right and self.bottom + SLACK >= inner.bottom)


def read(log):
    """The targets of each still in drawing order. A later one lies on top."""
    found = defaultdict(list)
    for line in log.splitlines():
        if MARK in line:
            name, *box, press, other = line.split(MARK, 1)[1].split("\t")
            found[name].append(Target(*map(float, box), press, other))
    return found


def problems(name, targets):
    for i, target in enumerate(targets):
        width, height = target.right - target.left, target.bottom - target.top
        if min(width, height) < SMALLEST:
            yield f"{name}: {target.press} is only {width:.0f} × {height:.0f}"
        if (target.left < -SLACK or target.top < -SLACK
                or target.right > WIDTH + SLACK or target.bottom > HEIGHT + SLACK):
            yield f"{name}: {target.press} reaches outside the screen"
        for above in targets[i + 1:]:
            across = min(target.right, above.right) - max(target.left, above.left)
            down = min(target.bottom, above.bottom) - max(target.top, above.top)
            if across <= SLACK or down <= SLACK or target.press == above.press:
                continue
            # A small button on a row is clear. The reverse hides the button.
            if above.holds(target):
                yield f"{name}: {above.press} hides {target.press}"
            elif not target.holds(above):
                yield f"{name}: {above.press} covers part of {target.press}"


def reports(log, stills):
    """Each capture must report once, including a screen with no controls."""
    found = read(log)
    reports = [line.split(COUNT, 1)[1].strip() for line in log.splitlines() if COUNT in line]
    expected = [f"{name}\t{len(found.get(name, []))}" for name in stills]
    if reports != expected or set(found).difference(stills):
        for actual, wanted in zip(reports, expected):
            if actual != wanted:
                raise SystemExit(f"Wrong target report: expected {wanted!r}, saw {actual!r}")
        raise SystemExit(f"Missing or extra target report: {len(reports)} reports for {len(stills)} captures")
    return found


def check(log, stills):
    found = reports(log, stills)
    wrong = [line for name in stills for line in problems(name, found.get(name, []))]
    # Last repeats the road. Validate it, but don't let it pad the coverage of the original screens.
    original = [name for name in stills if name != "Last"]
    offered = sum(bool(found.get(name)) for name in original)
    if offered < len(original) * .8:
        wrong.append(f"Only {offered} of {len(original)} stills offered anything to press")
    if wrong:
        raise SystemExit("\n".join(wrong[:40]))
    print(f"{sum(map(len, found.values()))} mouse targets in {len(found)} stills are clear and within reach")
