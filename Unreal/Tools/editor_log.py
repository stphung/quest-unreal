"""Treat lost symbols and misread game data as failures in visual playtests.

Run with a log and the line that a finished run prints to check one capture.
"""
import sys

import host  # Text is UTF-8 on Windows too.

_FAULTS = (
    "Error:",
    "Fatal error",
    "Ensure condition failed",
    "LogJson: Warning:",
    "Could not find Glyph Index",
)


def has_presentation_error(text: str) -> bool:
    """Accept a log line for diagnostics, or a whole capture log."""
    return any(marker in text for marker in _FAULTS)


if __name__ == "__main__":
    path, finished = sys.argv[1:]
    with open(path, errors="replace") as log:
        lines = log.read().splitlines()
    faults = [line for line in lines if has_presentation_error(line)]
    if not any(finished in line for line in lines):
        faults.append(f"The run ended before “{finished}”")
    if faults:
        sys.exit("\n".join([*faults[:20], f"FAILED  Read {path}"]))
