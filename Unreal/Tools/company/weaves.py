"""Cloth on the mercenaries. A dyed part and a fabric are independent decisions."""
import re

from fabrics import Fabric, TROUSERS, check_selectors, require_fabric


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


def dress_mesh(data, worn, garments):
    """Change only the finish of the worn panels, after the colour and trim pass."""
    import numpy as np
    widths, layer, rough = np.zeros((3, len(data.vertices)), np.float32)
    layer.fill(-1)
    cloth = np.zeros(len(data.vertices), bool)
    start = 0
    for name, vertices, _, stuff, _, _ in worn:
        end = start + len(vertices)
        finish = garments.get(name_of(name))
        if finish is not None:
            require_fabric(finish, name)
            if stuff.finish is not None:
                raise ValueError(f'{name} already has a garment finish')
            cloth[start:end] = True
        else:
            finish = stuff.finish
        if finish is not None:
            widths[start:end], layer[start:end] = finish.width, finish.selector
            rough[start:end] = finish.roughness - stuff.rough
        start = end
    loops = np.empty(len(data.loops), np.int32)
    data.loops.foreach_get('vertex_index', loops)
    def uv(label):
        values = np.empty((len(loops), 2), np.float32)
        data.uv_layers[label].data.foreach_get('uv', values.ravel())
        return values
    surface, light, local = uv('Finish'), uv('Light'), uv('LocalZ')
    # A single part can carry metal inlay. Keep the entire rim triangle
    # on the old paint path so the array index never blends across it.
    first = np.empty(len(data.polygons), np.int32)
    data.polygons.foreach_get('loop_start', first)
    trim = np.minimum.reduceat(surface[:, 1], first) < .8
    selector = layer[loops]
    selector[cloth[loops] & np.repeat(trim, np.diff(np.append(first, len(loops))))] = -1
    named = selector >= 0
    v = loops[named]
    surface[named, 0] = np.clip(surface[named, 0] + rough[v], .14, .97)
    surface[named & cloth[loops], 1] = 1.
    light[named, 1] = 1. + widths[v]
    local[named, 1] = 1. - selector[named]
    check_selectors(data.name, 1. - light[:, 1], np.where(named, 1. - local[:, 1], -1.), first=first)
    for label, values in (('Finish', surface), ('Light', light), ('LocalZ', local)):
        data.uv_layers[label].data.foreach_set('uv', values.ravel())
