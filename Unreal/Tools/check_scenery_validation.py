"""Check rule execution separately from the editor's validation outcome."""
import argparse
from pathlib import Path
import re

import host  # Read Unreal logs as UTF-8 on Windows.


def check(log, expected):
    # UE 5.9 logs "Validating" even when CanValidateAsset declines the asset.
    checked = re.findall(r"LogContentValidation: VeryVerbose: Checking (\S+) with \S+\.QuestSceneryValidator took ", log)
    if sorted(checked) != sorted(expected):
        raise ValueError(f"QuestSceneryValidator checked {checked}, expected {expected}")


if __name__ == "__main__":
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("log", type=Path)
    parser.add_argument("objects", nargs="+", help="Expected object paths, e.g. /Game/Deep/Prop.Prop")
    args = parser.parse_args()
    try:
        check(args.log.read_text(errors="replace"), args.objects)
    except ValueError as error:
        parser.error(str(error))
