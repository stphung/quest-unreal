"""The bodies of Rowan and Aspen, sculpted from the inside out.

base.py says what a body offers. rowan.py and aspen.py hold torso, arms, legs and feet,
hands.py holds both pairs of forearms and hands. Every form is a signed distance, so the
same muscle carries skin, a shirt or a breastplate, in any pose that Stance describes.
"""


def body(name, m, s, fine=1.):
    from . import aspen, rowan
    return {'Rowan': rowan.Rowan, 'Aspen': aspen.Aspen}[name](m, s, fine)
