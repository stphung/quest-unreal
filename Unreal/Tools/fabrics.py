"""Shared finish catalogue and textile overrides for the Blender generators.

Grain.h is staged with the scripts. Each profile has an integer tile width
in centimetres, roughness, metal fraction and (for fabrics) nap strength.
"""
from dataclasses import dataclass
import math
from pathlib import Path
import re


def catalogue(header):
    enum = header.split('enum class Grain')[1].split('{')[1].split('Count,')[0]
    names = [part.strip() for part in enum.split(',') if part.strip()]
    rows = re.findall(r'case Grain::(\w+):\s+return \{([^}]+)\};', header)
    profiles = dict(rows)
    if len(profiles) != len(rows) or len(set(names)) != len(names) or profiles.keys() - set(names):
        raise ValueError('Duplicate or unexpected name in Grain.h')
    table, textiles = {}, set()
    for layer, name in enumerate(names):
        values = [float(x.strip().rstrip('f')) for x in profiles.get(name, '').split(',') if x.strip()]
        if len(values) not in (3, 4):
            raise ValueError(f'Missing or malformed profile for {name}')
        width, rough, metal = values[:3]
        if not width.is_integer() or width <= 0 or not (0 <= rough <= 1 and 0 <= metal <= 1):
            raise ValueError(f'Invalid profile for {name}')
        if len(values) == 4:
            if metal or not 0 < values[3] <= 1 or layer >= 64:
                raise ValueError(f'Invalid fabric profile for {name}')
            textiles.add(name)
        table[name] = (layer, int(width), rough, metal)
    return table, frozenset(textiles)


FINISH, TEXTILES = catalogue((Path(__file__).resolve().parents[1] / 'Source/Quest/Grain.h').read_text(encoding='utf-8'))


@dataclass(frozen=True)
class Fabric:
    """A piece of a shared weave. The caller keeps the dye and emission."""
    name: str
    scale: float = 1.
    wear: float = 0.
    axis: str = 'z'

    def __post_init__(self):
        if self.name not in TEXTILES:
            raise ValueError(f'Expected a fabric in Grain.h, got {self.name!r}')
        if self.axis not in ('x', 'y', 'z') or not 0 <= self.wear <= 1 or not (math.isfinite(self.scale) and self.scale > 0):
            raise ValueError(f'Invalid weave options for {self.name}')

    @property
    def layer(self):
        return FINISH[self.name][0]

    @property
    def width(self):
        return FINISH[self.name][1] * self.scale

    @property
    def roughness(self):
        return FINISH[self.name][2] - .10 * self.wear

    @property
    def selector(self):
        # Exact in a half float. UV3.y is free on named Company and Deep faces.
        return self.layer + 64 * 'zyx'.index(self.axis)


TROUSERS = Fabric("MilledWool", scale=.86, wear=.2)


def require_fabric(value, surface):
    if not isinstance(value, Fabric):
        raise ValueError(f'{surface} needs a fabric, got {value!r}')
    return value


def check_selectors(surface, spec, selector):
    """Validate both halves of the named finish before writing a Blender mesh."""
    import numpy as np
    if np.any((spec < 0) != (selector != 0)) or not np.isfinite(spec).all():
        raise ValueError(f'{surface} has a missing fabric selector or repeat')
    valid = {Fabric(name, axis=axis).selector for name in TEXTILES for axis in 'zyx'}
    if set(np.unique(selector[selector != 0])) - valid:
        raise ValueError(f'{surface} has an unknown fabric selector')
