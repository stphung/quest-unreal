"""Cloth on the mercenaries. A dyed part and a fabric are independent decisions."""
import re

from fabrics import Fabric, Finish, TROUSERS, check_selectors, require_fabric


def cut(fabric, *parts):
    """Numbered panels on either side of the body can share one piece of cloth."""
    return dict.fromkeys(parts, require_fabric(fabric, 'garment'))


BASICS = {
    **cut(Fabric('WashedLinen'), 'bare shirt', 'bare shirt band', 'bare shirt collar', 'bare collar', 'bare sleeve', 'mask'),
    **cut(Fabric('MilledWool'), 'sleeve', 'hood', 'mantle', 'lappet', 'tabard'),
    **cut(TROUSERS, 'trousers'),
    **cut(Fabric('MilledWool', 1.12), 'cape', 'great cape', 'cloak', 'great cloak'),
    **cut(Fabric('Cord', .8), 'bare laces', 'bare shirt lace'),
}


def uniform(parts, dyed, paint):
    garments = {**BASICS, **parts}
    for name, finish in garments.items():
        require_fabric(finish, name)
    # Also check parts that are hidden by the selected grade or body.
    for name in dyed:
        if name not in paint:
            require_fabric(garments.get(name), name)
    return garments


def name_of(part):
    return re.sub(r'\d+(?= hem$)', '', re.sub(r'(Near|Far)?\d*$', '', part))


def dress_mesh(data, person):
    """Change only the finish of the worn panels, after the colour and trim pass."""
    import numpy as np
    widths, layer, base, rough = np.zeros((4, len(data.vertices)), np.float32)
    layer.fill(-1)
    cloth = np.zeros(len(data.vertices), bool)
    skin = np.zeros_like(cloth)
    gilt = np.zeros_like(cloth)
    start = 0
    for name, vertices, _, stuff, _, _ in person.worn:
        end = start + len(vertices)
        if name == 'person':
            if person.complexion is not None:
                skin[start:end] = person.complexion
            if person.gilt is not None:
                gilt[start:end] = person.gilt
        finish = person.garments.get(name_of(name))
        if finish is not None:
            require_fabric(finish, name)
            if stuff.finish is not None:
                raise ValueError(f'{name} already has a garment finish')
            cloth[start:end] = True
        else:
            finish = stuff.finish
        if finish is not None:
            widths[start:end], layer[start:end] = finish.width, finish.selector
            base[start:end] = finish.roughness
            rough[start:end] = stuff.rough
        start = end
    loops = np.empty(len(data.loops), np.int32)
    data.loops.foreach_get('vertex_index', loops)
    def uv(label):
        values = np.empty((len(loops), 2), np.float32)
        data.uv_layers[label].data.foreach_get('uv', values.ravel())
        return values
    surface, light, local = uv('Finish'), uv('Light'), uv('LocalZ')
    first = np.empty(len(data.polygons), np.int32)
    data.polygons.foreach_get('loop_start', first)
    def complete(mask):
        return np.repeat(np.logical_and.reduceat(mask, first), np.diff(np.append(first, len(loops))))

    selector, repeat = layer[loops], widths[loops]
    if skin.any():
        # Leave eye wetness, lashes and hair on the original specular path.
        # The portrait already supplies local roughness for lips and scars.
        face = complete(skin[loops])
        finish = Finish('Skin')
        selector[face], repeat[face] = finish.selector, finish.width
    if gilt.any():
        # The enameled leaf keeps the portrait's dye and roughness.
        # Hair dye occupies vertex alpha, so pack the role here instead.
        pin = complete(gilt[loops])
        gold = Finish('Gold')
        selector[pin], repeat[pin] = gold.selector, gold.width
        surface[pin, 1] = 1. - gold.metal
    fabric = cloth[loops]
    delta = base[loops] - rough[loops]
    # Scout leaves share vertices along their binding. Decide on the original
    # polygons before triangulation, then split only the loop attributes.
    # Survey counts metallic corners above .15. Catch lost bindings at export.
    metallic = surface[:, 1] < .85
    if np.any(metallic & (selector < 0)):
        raise ValueError(f'{data.name} has unnamed metal')
    inlay = fabric & metallic
    surface[fabric, 1] = 1.
    if inlay.any():
        trim = person.trim
        if trim is None or trim.finish is None or not trim.finish.metal:
            raise ValueError(f'{data.name} needs a named metal for its binding')
        rim = complete(inlay)
        selector[rim], repeat[rim] = trim.finish.selector, trim.finish.width
        surface[rim, 1] = 1. - trim.finish.metal
        delta[rim] = 0.
        # Keep the edge dye, but remove the metal's polish and glow on the wool side.
        inside = inlay & ~rim
        delta[inside] = base[loops[inside]] - trim.rough
        light[inside, 0] = 0.
    named = selector >= 0
    surface[named, 0] = np.clip(surface[named, 0] + delta[named], .14, .97)
    light[named, 1] = 1. + repeat[named]
    local[named, 1] = 1. - selector[named]
    check_selectors(data.name, 1. - light[:, 1], np.where(named, 1. - local[:, 1], -1.), first=first)
    for label, values in (('Finish', surface), ('Light', light), ('LocalZ', local)):
        data.uv_layers[label].data.foreach_set('uv', values.ravel())
