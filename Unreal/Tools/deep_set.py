"""Build the Deep's scenery in a clean Blender: thirty halls and everything in them.

    blender -b --factory-startup --python-exit-code 1 -P Unreal/Tools/deep_set.py

QUEST_FIGURE limits the work to some models, separated by commas.
"""
from contextlib import contextmanager
import importlib
import os
from pathlib import Path
import sys
import time

TIERS = {"shallows": (1, 2, 3), "warrens": (4, 5, 6, 7), "hollows": (8, 9, 10, 11, 12), "reach": (13, 14, 15, 16, 17, 18),
         "abyss": (19, 20, 21, 22, 23, 24, 25), "void": (26, 27, 28, 29, 30)}
KINDS = ("Outpost", "Cache", "Watchtower", "Bridge")
# What stands alone: its module, the function that makes it, and what that needs to know.
PIECES = {"DeepRoot": ("root", "piece"), "DeepCard": ("rig", "piece"), "DeepDeck": ("works", "deck"), "DeepPosts": ("works", "posts"), "DeepChimney": ("works", "chimney")}
for _kind, _name in enumerate(KINDS):
    PIECES |= {f"Deep{_name}{tier.title()}": ("works", "building", _kind, tier) for tier in TIERS}
    PIECES |= {f"Deep{_name}Plot": ("works", "plot", _kind), f"Deep{_name}Scaffold": ("works", "scaffold", _kind)}
# What opens, wakes or waits: the stones of a seal, the cores, the Gateway and the camp.
STONES = 8
for _index, _tier in enumerate(TIERS):
    PIECES |= {f"DeepSeal{_tier.title()}{stone}": ("relics", "seal", _index, stone) for stone in range(STONES)}
    PIECES[f"DeepBedrock{_tier.title()}"] = ("relics", "bedrock", _index)
    PIECES[f"DeepFlank{_tier.title()}"] = ("flank", "piece", _index)  # The rock beside every hall of the region.
    PIECES[f"DeepHaul{_tier.title()}"] = ("relics", "haul", _index)  # A crate with what the region is good for.
for _layer in (3, 7, 12, 18, 25, 30):
    PIECES |= {f"DeepCore{_layer:02d}": ("relics", "core", _layer), f"DeepGem{_layer:02d}": ("relics", "gem", _layer)}
PIECES |= {f"Deep{_name.title()}": ("relics", _name) for _name in ("crate", "lamp", "mallet", "plank", "wake")}
PIECES |= {"DeepGate": ("gateway", "ring"), "DeepGateWay": ("gateway", "way")}
PIECES |= {f"DeepCamp{_name.title()}": ("camp", "piece", _name) for _name in ("far", "tree", "ground", "winch", "hearth", "booth")}
# These have no corners that light could miss.
OPEN = {"DeepCard", "DeepCampFar", "DeepGateWay"}
# Every hall comes in ten rooms: the floor and the walls of five bays.
BAYS = (-744, -248, 248, 744)
ROOMS = tuple(part + bay for part in ("Floor", "Wall") for bay in "ABCDE")


def names():
    """Everything that this script makes. The build reads it without Blender."""
    halls = [layer for layers in TIERS.values() for layer in layers]
    return [f"DeepHall{layer:02d}{room}" for layer in halls for room in ROOMS] + [f"DeepFar{layer:02d}" for layer in halls] + list(PIECES)


def room(middle):
    import numpy as np
    return np.digitize(middle[:, 1], BAYS) + 5 * (middle[:, 2] > 26)


def main():
    sys.path.insert(0, str(Path(__file__).resolve().parent))
    import bpy
    from deepset import root, sdf, studio
    sdf.COARSE = float(os.environ.get("QUEST_COARSE", "1"))
    samples = int(os.environ.get("QUEST_SAMPLES", "32"))
    output = Path(__file__).resolve().parents[1] / "Art/Sculpt"
    output.mkdir(parents=True, exist_ok=True)
    only = {n for n in os.environ.get("QUEST_FIGURE", "").split(",") if n}
    share = os.environ.get("QUEST_SHARE", "")
    if share == "join":  # Every model is a file of its own. Nothing is left to join.
        return
    claims = output.parent / "Claims"

    def mine(work):
        """Processes that share the work each take the next piece that nobody has."""
        if share:
            try:
                (claims / work).mkdir(parents=True)
            except FileExistsError:
                return False
        return True

    @contextmanager
    def temporary_data():
        # Keep bake meshes until export so Blender assigns the same FBX geometry names.
        # The mason reuses a zero-user mesh created while building the model.
        meshes = set(bpy.data.meshes)
        materials = set(bpy.data.materials)
        try:
            yield
        finally:
            for collection, existing in ((bpy.data.meshes, meshes), (bpy.data.materials, materials)):
                for item in set(collection) - existing:
                    if not item.users:
                        collection.remove(item)

    def piece(name):
        if (only and name not in only) or not mine(name):
            return
        module, make, *how = PIECES[name]
        part = getattr(importlib.import_module("deepset." + module), make)(name, *how)
        with temporary_data():
            if name not in OPEN:
                studio.occlude([part], samples=samples)
            studio.export(part, output)

    studio.clean()
    # The view through the Gateway takes several halls' worth of time.
    # One worker draws it while the others start on the halls.
    if share:
        piece("DeepGateWay")
    trunk = None
    for module, layers in TIERS.items():
        for layer in layers:
            if only and not any(name.startswith((f"DeepHall{layer:02d}", f"DeepFar{layer:02d}")) for name in only):
                continue
            if not mine(f"Layer{layer:02d}"):
                continue
            start = time.monotonic()
            tier = importlib.import_module("deepset." + module)
            made = tier.build(layer)
            with temporary_data():
                # Every hall is shaded against the same root. Only the hall
                # and its distant scenery receive paint during this bake.
                if trunk is None:
                    trunk = root.body()
                studio.occlude([made["hall"], made["far"]], [trunk], samples=samples)
                for part in made["hall"].divide((ROOMS, room)):
                    if not only or part.name in only:
                        studio.export(part, output)
                if not only or made["far"].name in only:
                    studio.export(made["far"], output, made["lamps"])
            print(f"Layer {layer} took {time.monotonic() - start:.1f} s", flush=True)
    for name in PIECES:
        if not share or name != "DeepGateWay":
            piece(name)


if __name__ == "__main__":
    main()
