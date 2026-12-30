#!/usr/bin/env python3
"""Compile the reference film of the departure for this computer, down to the shaders on its graphics card.

Needs no Blender, art or finished movie. Linux has no renderer, so it only checks the scene.
"""
from pathlib import Path
import subprocess
import sys
from tempfile import TemporaryDirectory

import host

FILM = Path(__file__).resolve().parents[2] / "Cinematics/Departure-07"
sys.path.insert(0, str(FILM))
import render


def main():
    with TemporaryDirectory(prefix="quest-film-") as folder:
        if not host.FILM:
            render.compiled("film.cpp", "-c", folder=Path(folder))
            print("The film's scene compiles. Drawing it takes a Mac or Windows.")
            return 0
        film = render.compiled("film.cpp", *host.FILM, folder=Path(folder))
        # With no times to draw, it opens the graphics card, compiles every shader and stops.
        if subprocess.run([str(film), "256"], cwd=FILM).returncode:
            sys.exit(f"The film's shaders do not compile. Read the message above, then {host.FILM[0]}.")
        print("The film's scene, renderer and shaders compile.")
    return 0


if __name__ == "__main__":
    sys.exit(main())
