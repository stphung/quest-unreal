"""Layer 9. The Echo was sorting supplies when we arrived. It kept working until we touched the crates."""
import sys
from pathlib import Path
sys.path.insert(0, str(Path(__file__).resolve().parents[1]))
from stage import *  # noqa

reset(fog=(.02, 0x5f86cc, 2, 34), sky=0x050912, glow=.46, exposure=.62)
COLD = paint(0x364460, .85, top=0x587298, under=0x090c16)
flags(COLD, -9, 9, -5, 6.5, 0, 6, 1.2)
cave(COLD, -10, 11, 0, 8, 6.6, 7, 1.8, 1.4)
cave(COLD, -10, 11, 6.6, 9, 3, 8, 1.9, 2.)
for x in (-7.6, 8.2):
    cave(COLD, x - 1, x + 1.2, 0, 7, 2., 9, 1.8, 3)
cyan = own(gemstone(0x2fc4f5, .4))
for i, (x, y, h) in enumerate(((-5.6, 5.4, 2.6), (6.4, 5.2, 3.), (5., 6, 1.6))):
    spire((x, y, 0), cyan, h, 6, i)
light((6, 4, 2.4), 0x59c8ff, 260, .6, shadow=False)
wood = paint(0x4d3422, .85)
for x in (-.1, 4.5):
    timber((x, 4.6, 0), (x, 4.6, 3.2), .2, wood)
for z in (1.15, 2.25, 3.1):
    block((5., .9, .1), wood, .03, (2.2, 4.5, z))
stock = [((.45, 4.45, 1.2), .62), ((1.25, 4.5, 1.2), .7), ((2.2, 4.45, 1.2), .6), ((3.1, 4.5, 1.2), .74), ((.6, 4.5, 2.3), .56), ((1.5, 4.45, 2.3), .62), ((3.6, 4.5, 2.3), .6), ((3.95, 4.45, 1.2), .6)]
for i, (at, k) in enumerate(stock):
    crate(at, k, .06 * (-1) ** i)
barrel((5.2, 3.6, 0), 1.1), barrel((5.9, 2.9, 0), 1.)
pile = [crate((-1.6, 1.5, 0), .85, .2), crate((-.75, 1.75, 0), .8, -.1), crate((-1.25, 1.55, .85), .72, .5)]
SHADE = 0x64d8ff
echo = Figure("Medic", (2.4, 2.4, 0), 0, .97, ghost=SHADE)
shade = echo.mesh.data.materials[0]
strength = shade.node_tree.nodes["Principled BSDF"].inputs["Emission Strength"].links[0].from_node
level = shade.node_tree.nodes.new("ShaderNodeMath")
level.operation = "MULTIPLY"
shade.node_tree.links.new(strength.outputs[0], level.inputs[0])
shade.node_tree.links.new(level.outputs[0], shade.node_tree.nodes["Principled BSDF"].inputs["Emission Strength"])
box = crate((0, 0, 0), .52)
aura = light((0, 0, 0), SHADE, 90, .4)
ash = Ash(900, SHADE)
crew = party((("Vanguard", -7.6, -.6, 0, 8), ("Scout", -6., .4, 0, 14)), 80)
light((-7, -5, 5.5), 0xffc490, 180, 3, "AREA", look=(-3, 1, 1))
light((1, -7, 6), 0x7fb0ff, 210, 5, "AREA", look=(1, 2, 1))
dust = Motes(130, ((-7, -4, 0), (7, 5, 6)), 0xbfe6ff, .01, 2.4, (0, 0, .05), 3)
LENGTH, TOUCH = 7.4, 4.5


def frame(t):
    camera((lerp(1.7, -.7, ease(0, LENGTH, t)), lerp(-7.4, -8.3, ease(0, LENGTH, t)), 2.05), (lerp(1.5, -.5, ease(.4, 4., t)), 2, 1.55), 31, (1., 1.8, 1.4), 3.)
    # Shelf to pile and back, forever, until a living hand joins in.
    beat = 2.6
    u = (min(t, TOUCH) / beat) % 1
    out = u < .5
    k = ease(.08, .42, u) if out else 1 - ease(.58, .92, u)
    x = lerp(2.7, .35, k)
    walking = .08 < u < .42 or .58 < u < .92
    done = ease(TOUCH, TOUCH + .35, t)
    turn = (180 if out else 0) if walking else (150 if .42 <= u <= .58 else 80)
    if t >= TOUCH:
        turn = lerp(turn, 205, ease(TOUCH + .15, TOUCH + .8, t))
    echo.root.location = (x, 2.3, 0)
    echo.face(turn)
    if walking and t < TOUCH:
        echo.walk(t, 1.1, 20)
    else:
        echo.stand(t if t < TOUCH else TOUCH, 1)
    hold = 0 if (.5 < u < .97) else 1
    echo.pitch("BicepFar", 14 - 20 * hold).pitch("ElbowFar", 26 - 40 * hold)
    if t > TOUCH:
        echo.pitch("Head", -4, yaw=0)
    echo.apply()
    fade = 1 + 1.6 * done * (1 - ease(TOUCH + 1., TOUCH + 1.7, t))
    gone = ease(TOUCH + 1.1, TOUCH + 1.75, t)
    level.inputs[1].default_value = max(0., fade * (1 - gone)) * (.92 + .08 * sin(t * 19))
    for o in (echo.mesh,):
        hide(o, gone >= .97)
    a = radians(turn)
    front = V((cos(a), sin(a), 0))
    box.location = V((x, 2.3, 1.0)) + front * .62 if hold and t < TOUCH + 1.35 else V((0, 0, -9))
    if t > TOUCH + 1.05:
        drop = t - TOUCH - 1.05
        box.location = V((x, 2.3, max(0., 1.0 - 4.9 * drop * drop))) + front * .62
    box.rotation_euler = (0, 0, a)
    aura.location = (x, 1.5, 1.3)
    aura.data.energy = 120 * fade * (1 - gone)
    if t > TOUCH + 1. and ash.from_ is None:
        bpy.context.view_layer.update()
        ash.take(echo)
    ash.update(t - TOUCH - 1.1)
    for i, (m, lamp) in enumerate(crew):
        stop = 3.3 + .15 * i
        k = ease(.3, stop, t)
        home = V(((-4.1, -.9, 0), (-2.75, .75, 0))[i])
        start = V(((-8.8, -1.2, 0), (-7.6, .2, 0))[i])
        m.root.location = start.lerp(home, k)
        if .35 < t < stop - .05:
            m.walk(t, 1.05, 21, i * .4)
        else:
            m.stand(t, i * 2)
        if i == 1:
            r = ease(TOUCH - .7, TOUCH, t) * (1 - ease(TOUCH + .25, TOUCH + .8, t))
            m.pitch("BicepFar", 14 - 26 * r).pitch("ElbowFar", 26 - 44 * r).pitch("Chest", 9 * r)
        m.apply()
        lamp.update(t, i, 1., 1.6)
    power(cyan, .4 + .2 * sin(t * 2.4))
    dust.update(t)


shoot("echo", LENGTH, frame)
