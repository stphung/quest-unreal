"""Shared Unreal material functions for every painted surface.

MF_VertexRole and MF_PackedRole decode which finish a face carries.
MF_Finish turns that role, a dye and the wear into the inputs of Unreal's
Default Lit model. The ten parents handle masking,
wind, defeat, personal dyes, sleep, growth and emission.

Everything here is native expressions except two texture reads. Unreal 5.9's
If and IfThenElse nodes evaluate both sides for float values, which would read
all ten textures on every pixel. See named.ush and painted.ush.
"""
from pathlib import Path

import unreal as ue

lib = ue.MaterialEditingLibrary
tools = Path(__file__).resolve().parent
FOLDER = "/Game/Functions"
FUNCTIONS = ("MF_VertexRole", "MF_PackedRole", "MF_Finish")
WIDTH = {1: "SCALAR", 2: "VECTOR2", 3: "VECTOR3", 4: "VECTOR4"}


class Pin:
    """One output of a node, with arithmetic that adds the matching node."""

    def __init__(self, graph, node, output=""):
        self.graph, self.node, self.output = graph, node, output

    def _pair(self, kind, a, b):
        return self.graph.add(kind, {"A": a, "B": b})

    def __add__(self, other): return self._pair("Add", self, other)
    def __radd__(self, other): return self._pair("Add", other, self)
    def __sub__(self, other): return self._pair("Subtract", self, other)
    def __rsub__(self, other): return self._pair("Subtract", other, self)
    def __mul__(self, other): return self._pair("Multiply", self, other)
    def __rmul__(self, other): return self._pair("Multiply", other, self)
    def __truediv__(self, other): return self._pair("Divide", self, other)
    def __neg__(self): return self * -1.

    def part(self, channels):
        """Keep some channels, in order: part("xy"), part("w")."""
        return self.graph.add("ComponentMask", {"": self}, **{c: x in channels for c, x in zip("rgba", "xyzw")})


class Graph:
    """Add expressions to a material or to a material function."""

    def __init__(self, owner, function=False):
        self.owner, self.count, self.function = owner, 0, function

    def node(self, kind, **settings):
        make = lib.create_material_expression_in_function if self.function else lib.create_material_expression
        self.count += 1
        made = make(self.owner, getattr(ue, "MaterialExpression" + kind),
                    -2600 + 190 * (self.count // 12), 130 * (self.count % 12))
        for key, value in settings.items():
            made.set_editor_property(key, value)
        return made

    def wind_time(self, current):
        # Only displacement needs both samples. Lighting and growth
        # in M_Vision always follow the current presentation time.
        previous = self.add("ScalarParameter", parameter_name="PreviousBreezeSeconds")
        return self.add("PreviousFrameSwitch", {"Current Frame": Pin(self, current),
                                                "Previous Frame": previous}).node

    def pin(self, value):
        if isinstance(value, Pin):
            return value
        if isinstance(value, tuple):
            made = self.node("Constant3Vector", constant=ue.LinearColor(*value, 0.))
        else:
            made = self.node("Constant", r=float(value))
        return Pin(self, made)

    def add(self, kind, inputs=None, **settings):
        made = self.node(kind, **settings)
        for name, value in (inputs or {}).items():
            source = self.pin(value)
            if not lib.connect_material_expressions(source.node, source.output, made, name):
                raise RuntimeError(f"{kind} has no input {name!r}")
        return Pin(self, made)

    # The few operations the surfaces need, by the names a shader uses.
    def uv(self, index): return self.add("TextureCoordinate", coordinate_index=index)
    def dot(self, a, b): return self.add("DotProduct", {"A": a, "B": b})
    def cross(self, a, b): return self.add("CrossProduct", {"A": a, "B": b})
    def abs(self, a): return self.add("Abs", {"": a})
    def sign(self, a): return self.add("Sign", {"": a})
    def floor(self, a): return self.add("Floor", {"": a})
    def round(self, a): return self.add("Round", {"": a})
    def sqrt(self, a): return self.add("SquareRoot", {"": a})
    def ddx(self, a): return self.add("DDX", {"": a})
    def ddy(self, a): return self.add("DDY", {"": a})
    def unit(self, a): return self.add("Normalize", {"": a})
    def saturate(self, a): return self.add("Saturate", {"": a})
    def max(self, a, b): return self.add("Max", {"A": a, "B": b})
    def clamp(self, a, low, high): return self.add("Clamp", {"": a}, min_default=low, max_default=high)
    def mix(self, a, b, t): return self.add("LinearInterpolate", {"A": a, "B": b, "Alpha": t})
    def length(self, a): return self.sqrt(self.dot(a, a))
    def join(self, a, b): return self.add("AppendVector", {"A": a, "B": b})

    def share(self, a, least):
        """Divide three weights by their sum."""
        return a / self.max(self.dot(a, (1., 1., 1.)), least)

    def vertex_alpha(self): return Pin(self, self.node("VertexColor"), "A")

    def tangent(self, a):
        return self.add("Transform", {"": a},
                        transform_source_type=ue.MaterialVectorCoordTransformSource.TRANSFORMSOURCE_WORLD,
                        transform_type=ue.MaterialVectorCoordTransform.TRANSFORM_TANGENT)

    def ramp(self, low, high, a):
        return self.add("SmoothStep", {"Value": a}, const_min=low, const_max=high)

    def below(self, a, limit, yes, no):
        """yes where a < limit, otherwise no."""
        return self.add("If", {"A": a, "B": limit, "AGreaterThanB": no, "ALessThanB": yes})

    def custom(self, title, code, size, inputs, extra=()):
        kinds = ue.CustomMaterialOutputType
        made = self.node("Custom", description=title, code=code, output_type=getattr(kinds, f"CMOT_FLOAT{size}"))
        pins, outputs = [], []
        for name in inputs:
            pin = ue.CustomInput()
            pin.set_editor_property("input_name", name)
            pins.append(pin)
        made.set_editor_property("inputs", pins)
        for name, width in extra:
            pin = ue.CustomOutput()
            pin.set_editor_property("output_name", name)
            pin.set_editor_property("output_type", getattr(kinds, f"CMOT_FLOAT{width}"))
            outputs.append(pin)
        made.set_editor_property("additional_outputs", outputs)
        for name, value in inputs.items():
            source = self.pin(value)
            if not lib.connect_material_expressions(source.node, source.output, made, name):
                raise RuntimeError(f"{title} has no input {name!r}")
        return (Pin(self, made, "return" if extra else ""), *(Pin(self, made, name) for name, _ in extra))

    def texture(self, path, sampler):
        return self.add("TextureObject", texture=ue.load_asset(path),
                        sampler_type=getattr(ue.MaterialSamplerType, "SAMPLERTYPE_" + sampler))

    # The interface of a function.
    def take(self, name, size, order):
        return self.add("FunctionInput", input_name=name, sort_priority=order,
                        input_type=getattr(ue.FunctionInputType, "FUNCTION_INPUT_" + WIDTH[size]))

    def give(self, name, value, order):
        self.add("FunctionOutput", {"": value}, output_name=name, sort_priority=order)

    def call(self, name, inputs):
        """Place a shared function and return its outputs by name."""
        function = ue.load_asset(f"{FOLDER}/{name}")
        made = self.node("MaterialFunctionCall")
        if not made.set_material_function(function):
            raise RuntimeError(f"Could not place {name}")
        for key, value in inputs.items():
            source = self.pin(value)
            if not lib.connect_material_expressions(source.node, source.output, made, key):
                raise RuntimeError(f"{name} has no input {key!r}")
        return lambda output: Pin(self, made, output)

    def out(self, source, prop):
        if not lib.connect_material_property(source.node, source.output, getattr(ue.MaterialProperty, "MP_" + prop)):
            raise RuntimeError(f"{self.owner.get_name()} could not connect {prop}")


def function(name, purpose, build):
    """Create or rebuild one shared function, then save it."""
    path = f"{FOLDER}/{name}"
    made = (ue.load_asset(path) if ue.EditorAssetLibrary.does_asset_exist(path) else
            ue.AssetToolsHelpers.get_asset_tools().create_asset(name, FOLDER, ue.MaterialFunction,
                                                               ue.MaterialFunctionFactoryNew()))
    lib.delete_all_material_expressions_in_function(made)
    made.set_editor_property("description", purpose)
    made.set_editor_property("expose_to_library", True)
    build(Graph(made, function=True))
    lib.update_material_function(made)
    if not ue.EditorAssetLibrary.save_loaded_asset(made, False):
        raise RuntimeError(f"Could not save {path}")


def vertex_role(g):
    # Vertex alpha names the finish. UV2 and UV3.x hold the resting position.
    g.give("Role", g.round(g.vertex_alpha() * 255.), 0)
    g.give("Rest", g.join(g.uv(2), g.uv(3).part("x")), 1)


def packed_role(g):
    # Alpha is a dye zone on the company and light on the Deep, so UV3.y names
    # the finish there, plus 64 or 128 to lay the warp along another axis.
    rest, code, repeat = g.take("Rest", 3, 0), g.take("Code", 1, 1), g.take("Repeat", 1, 2)
    code = g.below(repeat, 0., g.round(code), 0.)
    axis = g.floor(code / 64.)
    x, y, z = (rest.part(c) for c in "xyz")
    across, along = g.join(g.join(x, z), y), g.join(g.join(z, y), x)
    g.give("Role", code - axis * 64., 0)
    g.give("Rest", g.below(axis, .5, rest, g.below(axis, 1.5, across, along)), 1)


def finish(g):
    dye, coat, light = g.take("Dye", 3, 0), g.take("Finish", 2, 1), g.take("Light", 2, 2)
    rest, role, amount = g.take("Rest", 3, 3), g.take("Role", 1, 4), g.saturate(g.take("Amount", 1, 5))
    rough, metal, repeat = coat.part("x"), g.saturate(coat.part("y")), light.part("y")

    # Project from the resting shape so grain stays put on a moving limb.
    du, dv = g.ddx(rest), g.ddy(rest)
    pixel = g.max(g.length(du), g.length(dv))
    facing = g.share(g.abs(g.cross(du, dv)), .0001)
    facing = g.share(facing * facing, .0001)
    weight = g.share(facing * facing, 1.e-12)

    # UV0 and UV1 hold finishes, so the stored tangents are no texture basis.
    # Screen derivatives carry a slope in the resting shape onto the surface.
    world, normal = g.add("WorldPosition"), g.add("VertexNormalWS")
    dx, dy = g.ddx(world), g.ddy(world)
    across, along = g.cross(dy, normal), g.cross(normal, dx)
    turn = g.dot(dx, across)
    spin, spread = g.sign(turn), g.abs(turn)

    def drape(slope):
        return (g.dot(du, slope) * across + g.dot(dv, slope) * along) * spin

    # A named finish: a pair of slices from the library.
    tile = g.max(-repeat, .01)
    masks, slope, warmth, nap = g.custom(
        "Read a named finish", (tools / "named.ush").read_text(), 4,
        {"GrainMap": g.texture("/Game/T_Grain", "LINEAR_COLOR"), "Repeat": repeat, "Cut": rest / tile,
         "Layer": role * 2., "Weight": weight}, (("Slope", 3), ("Warmth", 1), ("Nap", 1)))
    gradient = drape(slope) / g.max(spread, 1.e-8)
    named = dye * (masks.part("x") * 2.) * ((.36, .04, -.41) * warmth + 1.)

    # Cloth also has a lay. The sheen follows the warp and the camera.
    eye, warp = g.add("CameraVectorWS"), g.mix((0., 0., 1.), (0., 1., 0.), weight.part("z"))
    fibre = drape(warp)
    lay = g.dot(fibre, eye) / g.sqrt(g.max(g.dot(fibre, fibre), 1.e-12))
    graze = 1. - g.saturate(g.abs(g.dot(normal, eye)))
    toward = g.saturate(.45 - lay * .53)
    # Satin's long floats catch a broad band across the warp.
    offset = lay + .11
    band = g.saturate(1. - offset * offset * 13.) * g.below(g.abs(role - 36.), .5, 1., 0.)
    satin = g.below(g.abs(role - 36.), .5, band * band * .86 - .17, 0.)
    sheen = nap * (graze * graze * .83 + toward * toward * .72 + .08 + satin)
    gloss = nap * (toward * .30 + .25) + .30 + band * .12
    # Fade subpixel yarn before a walking fold can catch a single bright sample.
    calm = 1. - g.ramp(.0028, .012, pixel / tile)

    def cloth(yes, no):
        return g.below(g.abs(role - 35.), 3.5, yes, no)
    named = named * cloth(sheen + 1., 1.)
    gradient = gradient * cloth(calm, 1.)

    # Plain paint, as on hair, distant scenery and the older film meshes.
    grain, broad = g.custom(
        "Read the painted tile", (tools / "painted.ush").read_text(), 4,
        {"Paint": g.texture("/Game/T_Fieldwork", "MASKS"), "Repeat": repeat, "Rest": rest, "Weight": facing},
        (("Broad", 4),))
    bare = 1. - metal
    brush = grain.part("y") * .94 + broad.part("y") * .72
    fibres = grain.part("z") * g.ramp(.80, .944, rough) * bare
    chips = grain.part("w") * (metal * .93 + .47)
    wear = amount * g.clamp(brush * .7 + fibres * .34 + chips * .76, -.42, .39)
    # Slightly cooler hollows, and warmth where the paint is rubbed.
    tint = g.mix((.89, .95, 1.12), (1.085, 1.025, .90), g.saturate(wear * .94 + .565))
    painted = dye * (wear + 1.) * g.mix((1., 1., 1.), tint, g.saturate(amount * 1.65))
    satiny = g.clamp(rough + amount * (brush * .107 + fibres * .25 - chips * .33)
                     + g.saturate(amount * 3.) * bare * .033, .245, .97)
    relief = grain.part("x") * .88 + broad.part("x") * .32 + fibres * .26 + chips * .52
    reach = amount * (1. - g.ramp(1.6, 5.5, pixel))
    strokes = (g.ddx(relief) * across + g.ddy(relief) * along) * (reach * spin / g.max(spread, .0001))
    hollow = g.saturate(amount * (grain.part("x") * .22 + brush * .19 + chips * .34) + 1.)

    def choose(library, paint):
        return g.below(repeat, 0., library, paint)
    tilt = choose(-g.tangent(gradient).part("xy"), g.clamp(-g.tangent(strokes).part("xy"), -.29, .29))
    for order, (name, value) in enumerate((
            ("BaseColor", g.saturate(choose(named, painted))),
            ("Roughness", choose(g.clamp(rough + masks.part("y") - .5, .14, .97), satiny)),
            ("Metallic", choose(metal * masks.part("z"), metal)),
            ("Specular", choose(cloth(gloss, .47), repeat)),
            ("Normal", g.unit(g.join(tilt, 1.))),
            ("AmbientOcclusion", choose(masks.part("w"), hollow)),
            # World-space slopes, for the vaults of the Deep.
            ("Gradient", gradient), ("Strokes", strokes), ("Reach", reach))):
        g.give(name, value, order)


def import_tile():
    """The painted tile, imported once per rebuild and shared by every graph."""
    task = ue.AssetImportTask()
    for key, value in dict(filename=str(tools.parent / "Art/Surfaces/Fieldwork.tga"),
                           destination_path="/Game", destination_name="T_Fieldwork",
                           replace_existing=True, automated=True, save=False).items():
        task.set_editor_property(key, value)
    ue.AssetToolsHelpers.get_asset_tools().import_asset_tasks([task])
    paint = ue.load_asset("/Game/T_Fieldwork")
    if not isinstance(paint, ue.Texture2D):
        raise RuntimeError(f"Failed to import T_Fieldwork, got {task.imported_object_paths}")
    paint.set_editor_property("srgb", False)
    paint.set_editor_property("compression_settings", ue.TextureCompressionSettings.TC_MASKS)
    if not ue.EditorAssetLibrary.save_loaded_asset(paint, False):
        raise RuntimeError("Could not save T_Fieldwork")


def rebuild():
    import_tile()
    function("MF_VertexRole", "The finish in vertex alpha and the resting position in UV2 and UV3.x", vertex_role)
    function("MF_PackedRole", "The finish and warp direction in UV3.y, for dyed or lit vertices", packed_role)
    function("MF_Finish", "Quest's shared surfaces. Choose the finish on the mesh, never here", finish)
