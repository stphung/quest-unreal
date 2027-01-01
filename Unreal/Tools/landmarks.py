"""Rest marks in cm (lateral, forward, up). See PLAYTEST.md.

Hero pivots follow the approved bodies in #262. Recruits retain the 26814bf baseline.
"""
import csv
import math

TOLERANCE = .01  # Existing FBX comparison allowance, one tenth of a millimeter.
# Every fitted head carries a copy of its visible leader's complete reference pose.
HEADS = {
    "/Game/Aspen/Heads/SK_AspenMainHead": "Quinn",
    "/Game/Rowan/Heads/SK_RowanHead": "Manny",
}
HEROES = {
    "Rowan": dict(Pelvis=(0, 0, 116), Spine=(0, 0, 134), Chest=(0, 5, 158),
                  Neck=(0, 6, 195), Head=(0, 9, 210),
                  ClavicleR=(-4, 6, 190), ClavicleL=(4, 8, 190),
                  Forearm=(-24, -2, 155.36), GuardForearm=(21.832, 20.852, 155.544),
                  SwordArm=(-24, -2, 194), GuardArm=(22, 8, 192),
                  ForearmTwistR=(-29.62, 29.59, 153.18), ForearmTwistL=(16.96, 39.59, 181.42),
                  Grip=(-24, 38.32, 155.36), GuardGrip=(12.76, 48.32, 183.6),
                  RearThigh=(-11, 0, 119), LeadThigh=(11, 0, 119),
                  RearCalf=(-13.5, -12.396, 64.344), LeadCalf=(13.5, 24.498, 68.594),
                  RearFoot=(-16, -34, 13), LeadFoot=(16, 28, 13),
                  RearToe=(-16, -22, 25 / 3), LeadToe=(16, 40, 25 / 3)),
    "Aspen": dict(Pelvis=(0, 0, 116), Spine=(0, 0, 134), Chest=(0, 3.2, 160),
                  Neck=(0, 4.6, 185.5), Head=(0, 8.6, 197.5),
                  ClavicleR=(-3.6, 5, 179), ClavicleL=(3.6, 6.6, 179),
                  Forearm=(-13.6, -1.6, 142), GuardForearm=(13.9, 19.5, 142.2),
                  SwordArm=(-13.6, -1.6, 181.5), GuardArm=(13.9, 6.6, 179.5),
                  ForearmTwistR=(-17.65, 31.52, 139.91), ForearmTwistL=(8.35, 39.62, 168.71),
                  Grip=(-13.6, 39.9, 142), GuardGrip=(4.4, 48, 170.8),
                  RearThigh=(-11, 0, 116), LeadThigh=(11, 0, 116),
                  RearCalf=(-12, -12, 66), LeadCalf=(12, 32, 66),
                  RearFoot=(-14, -30, 13), LeadFoot=(14, 25, 13),
                  RearToe=(-14, -21, 25 / 3), LeadToe=(14, 34, 25 / 3)),
}
# Stowed weapons are deliberately off the body. Hip is relative to Base,
# back to Origin before chest rotation. The moving hand is not a back hook.
STOWED = {
    "Rowan": dict(HipTarget=(-34.92, -4.52, 140.24), BackHook=(-13.2414, -51.3448, 135)),
    "Aspen": dict(HipTarget=(-24.793, -4.183, 126.396), BackHook=(-7.5034, -41.6621, 135)),
}
# The belt adds clearance after Physique::Hand scales the shared hip target.
HIP_EASE = {
    "Rowan": dict(HipHook=(0, 0, 0), ArmoredHipHook=(0, 0, 0)),
    "Aspen": dict(HipHook=(-2, 5, 1), ArmoredHipHook=(-3.8, .1, 4)),
}
RECRUITS = {
    "MercVanguardCommonOne": dict(BicepNear=(-11.1879, -2.4845, 151.2359), BicepFar=(15.526, -.1474, 149.6427),
                                  HandNear=(-26.5, 9.5, 106.5), HandFar=(27, 8, 104),
                                  Maul=(-28, 17, 101), Guard=(27.6, 15.5, 98),
                                  LegNear=(-8.9832, .9314, 97.188), LegFar=(10.0517, -.5268, 98.8577),
                                  LegNearShin=(-10.8, 11, 53.5), LegFarShin=(9.4, 2.5, 53),
                                  LegNearFoot=(-14, 9, 9.5), LegFarFoot=(8.4, -5, 9.5)),
    "MercVanguardCommonThree": dict(BicepNear=(-20.1402, -3.2678, 151.0818), BicepFar=(22.321, .4471, 149.8913),
                                    HandNear=(-37.5, 9.5, 106.5), HandFar=(38, 8, 104),
                                    Maul=(-39, 17, 101), Guard=(38.6, 15.5, 98),
                                    LegNear=(-9.3457, .9905, 97.6686), LegFar=(9.7901, -.5131, 98.3387),
                                    LegNearShin=(-15.5, 10.5, 53.5), LegFarShin=(12.5, 2.5, 53),
                                    LegNearFoot=(-20.5, 8, 9.5), LegFarFoot=(15, -6, 9.5)),
}


# The two skeletons can put a joint in the same place with a different
# parent. Pin these links even when the source and export change together.
HERO_PARENTS = dict(Pelvis="Root", Spine="Pelvis", Chest="Spine", Neck="Chest", Head="Neck",
                    ClavicleR="Chest", ClavicleL="Chest", SwordArm="ClavicleR", GuardArm="ClavicleL",
                    Forearm="SwordArm", GuardForearm="GuardArm", RearToe="RearFoot", LeadToe="LeadFoot",
                    ForearmTwistR="Forearm", ForearmTwistL="GuardForearm",
                    Grip="Forearm", GuardGrip="GuardForearm",
                    RearThigh="Pelvis", LeadThigh="Pelvis",
                    RearCalf="RearThigh", LeadCalf="LeadThigh",
                    RearFoot="RearCalf", LeadFoot="LeadCalf")
RECRUIT_PARENTS = dict(BicepNear="Chest", BicepFar="Chest",
                       HandNear="ElbowNear", HandFar="ElbowFar",
                       Maul="HandNear", Guard="HandFar",
                       LegNear="Body", LegFar="Body",
                       LegNearShin="LegNear", LegFarShin="LegFar",
                       LegNearFoot="LegNearShin", LegFarFoot="LegFarShin")


def compare(body, stage, expected, observed):
    for key, target in expected.items():
        actual = observed.get(key)
        if actual is None or not math.dist(target, actual) <= TOLERANCE:
            raise ValueError(f"{body}/{key} ({stage}) expected {target} cm, observed {actual} cm")


def wrists(body, heels):
    marks = HEROES[body]
    for side, grip, wrist in [(-1, "Grip", "ForearmTwistR"), (1, "GuardGrip", "ForearmTwistL")]:
        x, y, z = heels[side]
        seat = tuple(a + b for a, b in zip(marks[grip], (side * x, y, z)))
        compare(body, "grip to wrist", {wrist: marks[wrist]}, {wrist: seat})


def runtime(body, observed, reference=HEROES):
    pivots = ("Chest", "Head", "SwordArm", "GuardArm", "RearCalf", "LeadCalf", "RearFoot", "LeadFoot")
    expected = {key: reference[body][key] for key in pivots}
    expected["BackHook"] = STOWED[body]["BackHook"]
    x, _, z = expected["SwordArm"]
    expected["GreatswordHook"] = (x, expected["BackHook"][1], z)
    for key, offset in HIP_EASE[body].items():
        expected[key] = tuple(a + b for a, b in zip(STOWED[body]["HipTarget"], offset))
    compare(body, "runtime", expected, observed)


def read_reference(path):
    """Read the mesh reference poses written by Bestiary::Audit before gameplay scaling."""
    reference = {}
    with path.open(encoding="utf-8") as rows:
        for row in csv.DictReader(rows, delimiter="\t"):
            joints = reference.setdefault(row["mesh"], {})
            name = row["bone"].casefold()
            if name in joints:
                raise ValueError(f"Duplicate bone {name} in {row['mesh']}")
            joints[name] = row["parent"].casefold(), tuple(float(row[k]) for k in "xyz")
    return reference


def hero_point(x, y, z):
    """Convert the imported mesh component axes to Quest's lateral, forward and up axes."""
    return -y, x, z


def imported(reference):
    fitted = {}
    for body, marks in {**HEROES, **RECRUITS}.items():
        parents = HERO_PARENTS if body in HEROES else RECRUIT_PARENTS
        observed = {}
        for key in marks:
            entry = reference.get(body, {}).get(key.casefold())
            if entry:
                parent, (x, y, z) = entry
                if parent != parents[key].casefold():
                    raise ValueError(f"{body}/{key} (Unreal) expected parent {parents[key]}, observed {parent}")
                # Invert FBX's Y flip and the two distinct generator conventions.
                observed[key] = hero_point(x, y, z) if body in HEROES else (-y, -x, z)
        compare(body, "Unreal", marks, observed)
        fitted[body] = observed
    return fitted


def source():
    """Evaluate the generators in Blender without creating a mesh or loading a save."""
    import aspen
    import rowan
    import warband
    from company.anatomy import Stance
    from company.figure import Figure
    from company.road import Guard

    for name, module, face in (("Rowan", rowan, "Three"), ("Aspen", aspen, "One")):
        joints = {key: at for key, at, _, _ in module.skeleton()}
        size = module.FIGURE
        # Guard.hold replaces the temporary twist pivots with the wrist seats.
        pose = Guard(name == "Aspen", joints, size["guard"], size["yaw"], size["palm"], size["heels"])
        compare(name, "generator", HEROES[name], {k: tuple(map(float, v)) for k, v in pose.at.items()})

        recruit = f"MercVanguardCommon{face}"
        if face not in warband.CASTS[name]:
            raise ValueError(f"{recruit} expected {name} base, observed {warband.CASTS}")
        rig = Figure(recruit)
        Stance(name == "Aspen", **warband.WARBAND["Vanguard"].MOVES).bones(rig)
        points = {k: tuple(map(float, v)) for k, (v, _, _) in rig.bones.items()}
        # The weapon and shield are children at the tips of the two hands.
        points["Maul"] = tuple(map(float, rig.bones["HandNear"][1]))
        points["Guard"] = tuple(map(float, rig.bones["HandFar"][1]))
        compare(recruit, "generator", RECRUITS[recruit], points)
