"""Repeat The Pattern - Royal Unicorn case for board v0.8.

Coordinates: mm.  X = KiCad x-50,  Y = 100-(KiCad y-50)  (so "up" on the game is +Y),
Z = 0 at the top face of the PCB, + toward the player.
"""
import numpy as np
from engine import *

# ---------------------------------------------------------------- board facts (v0.8)
HOLES = [(4, 96), (96, 96), (4, 4), (96, 4)]
LEDS = [(x, y) for y in (67.5, 52.5, 37.5, 22.5) for x in (20, 35, 50, 65, 80)]
BUTTONS = [(x, 7.5) for x in (20, 35, 50, 65, 80)]
CHARGE_LED = (76.5, 97.4)
USB_Y, USB_Z = 87.0, 1.6
SW_Y = 73.0                      # middle of the slide-switch travel
BUZZER = (87.5, 22.0)
BATTERY = (23.0, 20.0, 77.0, 55.5)

# ---------------------------------------------------------------- case constants
MARGIN = 4.0                     # outer wall beyond the PCB edge
RADIUS = 9.0
CAV = 0.4                        # clearance round the PCB
FACE_IN, FACE_OUT = 5.5, 7.5
INLAY = 6.7                      # colour inlays occupy the outer 0.8 mm
STAR_IN = 6.9                    # star windows are thinner, 0.6 mm = 3 layers, to let more light out
SEAM = -1.6                      # front/back split = underside of the PCB
BACK_IN, BACK_OUT = -13.1, -15.1
HEAD_SEAT = -8.1                 # underside of the screw heads: M3 x 12 reaches 3.9 mm into the front posts
BUZZER_R = 6.0                   # 12 mm buzzer, up to 9.5 mm tall without its pins
BUZZER_SEAT = BACK_IN - 0.6      # its rim rests here, with a 0.4 mm air gap under the middle
CHAMBER_Z = 2.2
ROUND = [(0.0, 0.2, 0.12), (0.2, 0.4, 0.35), (0.4, 0.6, 0.75)]   # (from, to, inset) near an outer face


# ---------------------------------------------------------------- lettering (rounded single-stroke)
def arc(cx, cy, r, a0, a1, n=28):
    a = np.radians(np.linspace(a0, a1, n))
    return list(zip(cx + r * np.cos(a), cy + r * np.sin(a)))


GLYPHS = {
    'R': (6.0, [[(0, 0), (0, 10), (3.2, 10)] + arc(3.2, 7.5, 2.5, 90, -90) + [(0, 5)], [(2.6, 5), (6, 0)]]),
    'P': (5.9, [[(0, 0), (0, 10), (3.1, 10)] + arc(3.1, 7.2, 2.8, 90, -90) + [(0, 4.4)]]),
    'T': (7.0, [[(0, 10), (7, 10)], [(3.5, 10), (3.5, 0)]]),
    'e': (6.4, [[(0.1, 3.3), (6.4, 3.3)] + arc(3.2, 3.3, 3.2, 0, 318)]),
    'p': (6.2, [[(0, 6.5), (0, -3.4)], arc(3.1, 3.3, 3.1, 0, 360)]),
    'a': (6.2, [arc(3.1, 3.3, 3.1, 0, 360), [(6.2, 6.5), (6.2, 0)]]),
    't': (4.4, [[(1.6, 9.0), (1.6, 2.0)] + arc(3.6, 2.0, 2.0, 180, 285), [(0, 6.4), (4.2, 6.4)]]),
    'h': (5.6, [[(0, 10), (0, 0)], [(0, 3.7)] + arc(2.8, 3.7, 2.8, 180, 0) + [(5.6, 0)]]),
    'r': (4.4, [[(0, 6.5), (0, 0)], arc(3.2, 3.3, 3.2, 180, 62)]),
    'n': (5.6, [[(0, 6.5), (0, 0)], [(0, 3.7)] + arc(2.8, 3.7, 2.8, 180, 0) + [(5.6, 0)]]),
}


SPACE = 5.2


def lettering(text, cx, baseline, cap, width, right=None):
    """SDF of a line of text centred on cx; cap = capital height in mm; width = stroke width."""
    k = cap / 10.0
    space = (width / k) + 1.15
    total = 0
    for i, ch in enumerate(text):
        total += SPACE if ch == ' ' else GLYPHS[ch][0] + (space if i + 1 < len(text) and text[i + 1] != ' ' else space * 0.5)
    if right is not None:
        cx = min(cx, right - total * k / 2)
    x = cx - total * k / 2
    s = SDF(x - 3, baseline - cap * 0.5 - 2, x + total * k + 3, baseline + cap + 3, 0.08)
    for i, ch in enumerate(text):
        if ch == ' ':
            x += SPACE * k
            continue
        w, strokes = GLYPHS[ch]
        for st in strokes:
            s = s.stroke([(x + px * k, baseline + py * k) for px, py in st], width)
        x += (w + (space if i + 1 < len(text) and text[i + 1] != ' ' else space * 0.5)) * k
    return s


# ---------------------------------------------------------------- shapes
def _sdf(cx, cy, r, step=0.06):
    return SDF(cx - r, cy - r, cx + r, cy + r, step)


def heart(cx, cy, w):
    t = np.linspace(0, 2 * np.pi, 160, endpoint=False)
    x = 16 * np.sin(t) ** 3
    y = 13 * np.cos(t) - 5 * np.cos(2 * t) - 2 * np.cos(3 * t) - np.cos(4 * t)
    k = w / 32.0
    return _sdf(cx, cy, w * 0.5 + 4).polygon(np.c_[cx + x * k, cy + (y + 2.5) * k])


def star(cx, cy, r, inner=0.52, points=5, round_=0.5, rot=90):
    a = np.radians(rot + np.arange(points * 2) * 180 / points)
    rr = np.where(np.arange(points * 2) % 2 == 0, r, r * inner) - round_
    s = _sdf(cx, cy, r + 4).polygon(np.c_[cx + rr * np.cos(a), cy + rr * np.sin(a)])
    return s.like(s.d - round_)


def gem(cx, cy, w):
    h = w / 2
    c = h * 0.55
    return _sdf(cx, cy, h + 4).polygon([(cx - c, cy + h), (cx + c, cy + h), (cx + h, cy + c), (cx + h, cy - c),
                                        (cx + c, cy - h), (cx - c, cy - h), (cx - h, cy - c), (cx - h, cy + c)])


def sparkle(cx, cy, r):
    """Four-point twinkle."""
    pts = []
    for q in range(4):
        a0 = q * np.pi / 2
        for t in np.linspace(0, 1, 12, endpoint=False):
            p0 = np.array([np.cos(a0), np.sin(a0)]) * r
            p2 = np.array([np.cos(a0 + np.pi / 2), np.sin(a0 + np.pi / 2)]) * r
            p1 = (p0 + p2) * 0.12
            pts.append((1 - t) ** 2 * p0 + 2 * (1 - t) * t * p1 + t ** 2 * p2 + (cx, cy))
    s = _sdf(cx, cy, r + 4).polygon(pts)
    return s.like(s.d - 0.22)


def base_outline_sdf():
    s = SDF(-22, -18, 122, 150, 0.16)
    return s.rbox(-MARGIN, -MARGIN, 100 + MARGIN, 100 + MARGIN, RADIUS)


# ---------------------------------------------------------------- themes
# Names and hex values from Bambu Lab's published PLA colour tables
BUTTON_COLOURS = {'red': ('Basic Red', '#C12E1F', False), 'blue': ('Basic Cobalt Blue', '#0056B8', False),
                  'green': ('Basic Bambu Green', '#00AE42', False), 'yellow': ('Basic Yellow', '#F4EE2A', False),
                  'white': ('Basic Jade White', '#FFFFFF', False)}
WHITE = ('Basic Jade White', '#FFFFFF', False)
GOLD = ('Sparkle Classic Gold', '#C9A24A', True)     # no published hex; shade is approximate


class Theme:
    name = key = ''
    colours = {}             # model colour -> (display name, hex, is_glitter)
    body = 'body'

    def outline(self, s):    # extra silhouette added to the face (and walls if in_walls)
        return None

    def wall_outline(self, s):
        return s

    def window(self, cx, cy):
        raise NotImplementedError

    def cap_shape(self):
        raise NotImplementedError

    def cap_colours(self):
        return list(BUTTON_COLOURS)          # red, blue, green, yellow, white for Simon says

    def decorate(self, m, face):
        pass

    def title(self, m, face, colour='accent', halo=None):
        for text, base, cap, w, right in (('Repeat The', 88.6, 6.8, 1.3, 73.8), ('Pattern', 75.7, 7.9, 1.5, None)):
            t = lettering(text, 50, base, cap, w, right)
            if halo:
                m.paint(t.region(0.75) & face.reg, INLAY, FACE_OUT, halo)
            m.paint(t.region(0.0) & face.reg, INLAY, FACE_OUT, colour)


# ---------------------------------------------------------------- front shell
class Painter:
    def __init__(self, reg):
        self.reg = reg


def front_shell(th, crop=None):     # crop=(x0,y0,x1,y1) cuts out a test piece
    m = Model()
    base = base_outline_sdf()
    walls = th.wall_outline(base)
    extra = th.outline(walls)                      # SDF of topper (may overlap the square)
    full = walls if extra is None else walls.like(np.minimum(walls.d, extra.d))
    cavity = rect(-CAV, -CAV, 100 + CAV, 100 + CAV)

    m.add(walls.region() - cavity, SEAM, FACE_IN, 'body')
    m.cut(rect(-1.75, -1.75, 101.75, 101.75), SEAM, 0.2)            # seat for the back's lip
    if extra is not None:
        m.add(extra.region() - walls.region(), 2.5, FACE_IN, 'body')
    # face plate with softened outer edge
    def plate(off):                                    # square outline plus topper, sharing edges
        return walls.region(off) if extra is None else walls.region(off) | extra.region(off)
    m.add(plate(0.0), FACE_IN, FACE_OUT - 0.6, 'body')
    for a, b, inset in ROUND:
        m.add(plate(-inset), FACE_OUT - 0.6 + a, FACE_OUT - 0.6 + b, 'body')
    face = plate(-0.9)
    if extra is not None and th.topper_colour != 'body':
        m.paint(extra.region(0.4) - walls.region(), 2.5, FACE_OUT, th.topper_colour)

    # decorations and title (colour inlays)
    th.decorate(m, Painter(face))

    # posts for the four M3 screws
    for x, y in HOLES:
        m.add(circle(x, y, 3.25), 0.0, FACE_IN, 'body')
        m.cut(circle(x, y, 1.3), 0.0, 5.0)

    # LED light chambers and diffuser windows
    for cx, cy in LEDS:
        w = th.window(cx, cy)
        hole = w.region(0.0)
        m.add(w.region(1.45) - w.region(0.45), CHAMBER_Z, FACE_IN, 'body')
        m.cut(hole, CHAMBER_Z, STAR_IN)
        m.add(hole, STAR_IN, FACE_OUT, 'lamp')
    # charging indicator (red LED under a tiny window)
    cx, cy = CHARGE_LED
    m.add(circle(cx, cy, 2.4) - circle(cx, cy, 1.6), 1.3, FACE_IN, 'body')
    m.cut(circle(cx, cy, 1.6), 1.3, INLAY)
    m.add(circle(cx, cy, 1.6), INLAY, FACE_OUT, 'white')

    # button holes
    cap = th.cap_shape()
    for cx, cy in BUTTONS:                           # white collar so every button colour stands out
        m.paint(shift(cap.region(1.5), cx, cy) & face, INLAY, FACE_OUT, 'white')
    for cx, cy in BUTTONS:
        m.cut(shift(cap.region(0.3), cx, cy), FACE_IN - 0.01, FACE_OUT + 0.01)

    # side openings
    m.cut(rect(99.5, USB_Y - 6.9, 130, USB_Y + 6.9), -2.15, 5.3)
    m.cut(rect(99.5, SW_Y - 3.35, 130, SW_Y + 3.35), SEAM, 4.4)
    if crop:
        m.cut(rect(-60, -60, 170, 200) - rect(*crop), -30, 30)
    return m.build()


def shift(reg, dx, dy):
    if reg.op == 'p':
        return Reg('p', rings=[r + (dx, dy) for r in reg.rings])
    return Reg(reg.op, shift(reg.a, dx, dy), shift(reg.b, dx, dy))


# ---------------------------------------------------------------- back shell
def sound_holes():
    """Centre hole plus the ten corners of a star, all inside the buzzer's air gap."""
    pts = [BUZZER]
    for k in range(10):
        a, r = np.radians(90 + 36 * k), 4.1 if k % 2 == 0 else 2.5
        pts.append((BUZZER[0] + r * np.cos(a), BUZZER[1] + r * np.sin(a)))
    return pts


def back_shell(th):
    m = Model()
    walls = th.wall_outline(base_outline_sdf())
    cavity = rect(-CAV, -CAV, 100 + CAV, 100 + CAV)
    for a, b, inset in ROUND:          # rounded outer bottom edge
        m.add(walls.region(-inset), BACK_OUT + 0.6 - b, BACK_OUT + 0.6 - a, 'body')
    m.add(walls.region(), BACK_OUT + 0.6, BACK_IN, 'body')
    m.add(walls.region() - cavity, BACK_IN, SEAM, 'body')
    m.add(rect(-1.5, -1.5, 101.5, 101.5) - rect(-0.6, -0.6, 100.6, 100.6), SEAM, 0.0, 'body')   # lip

    # battery fence (gap toward the battery socket)
    x0, y0, x1, y1 = BATTERY
    fence = rect(x0 - 1.3, y0 - 1.3, x1 + 1.3, y1 + 1.3) - rect(x0, y0, x1, y1)
    m.add(fence - rect(44, y1 - 0.5, 68, y1 + 2) - rect(x1 - 0.5, 34, x1 + 2, 42), BACK_IN, BACK_IN + 4.5, 'body')

    # buzzer cradle: three springy fingers with small grip ribs, over a shallow pocket in the floor
    bx, by = BUZZER
    ring = circle(bx, by, BUZZER_R + 1.8) - circle(bx, by, BUZZER_R + 0.3)
    for a in np.radians((30, 150, 270)):
        ring = ring | circle(bx + (BUZZER_R + 0.55) * np.cos(a), by + (BUZZER_R + 0.55) * np.sin(a), 0.5)
    for a in np.radians((90, 210, 330)):
        u, v = np.array([np.cos(a), np.sin(a)]), np.array([-np.sin(a), np.cos(a)])
        ring = ring - poly([(bx, by) + u * p + v * q for p, q in ((3, -1), (10, -1), (10, 1), (3, 1))])
    m.add(ring, BACK_IN, BACK_IN + 4.4, 'body')
    m.cut(circle(bx, by, BUZZER_R + 0.3), BUZZER_SEAT, BACK_IN)
    m.cut(circle(bx, by, BUZZER_R - 1.0), BUZZER_SEAT - 0.4, BACK_IN)
    for x, y in sound_holes():
        m.cut(circle(x, y, 0.8), BACK_OUT, BACK_IN)

    # screw posts: M3 x 12 from behind, head recessed
    for x, y in HOLES:
        m.add(circle(x, y, 4.1), BACK_IN, SEAM, 'body')
        m.add(circle(x, y, 4.7), BACK_IN, HEAD_SEAT + 2.0, 'body')       # thicker round the deep recess
        m.cut(circle(x, y, 1.75), BACK_OUT, SEAM)
        m.cut(circle(x, y, 3.2), BACK_OUT, HEAD_SEAT)

    m.cut(rect(99.5, USB_Y - 6.9, 130, USB_Y + 6.9), -2.15, 5.3)
    m.add(rect(100.5, SW_Y - 3.15, 100 + MARGIN, SW_Y + 3.15), SEAM, 0.4, 'body')   # fills under the slider
    return m.build()


# ---------------------------------------------------------------- loose parts
def button_cap(th, colour):
    m = Model()
    s = th.cap_shape()
    m.add(circle(0, 0, 2.3), 1.7, 4.25, colour)
    m.add(s.region(1.2), 4.25, 5.0, colour)
    for k, off in enumerate((0.9, 0.6, 0.3)):
        m.add(s.region(off), 5.0 + 0.15 * k, 5.15 + 0.15 * k, colour)
    m.add(s.region(0.0), 5.45, 9.2, colour)
    for a, b, inset in ROUND:
        m.add(s.region(-inset), 9.2 + a, 9.2 + b, colour)
    return m.build()


def slider():
    m = Model()
    y = SW_Y
    out = 100 + MARGIN
    lo, hi = 0.65, 4.2                      # one height throughout: prints flat, no supports
    m.add(rect(99.55, y - 4.6, 100.3, y + 4.6), lo, hi, 'accent')             # inner flange (keeps it captive)
    m.add(rect(100.3, y - 2.0, out + 0.25, y + 2.0), lo, hi, 'accent')        # neck
    m.add(rect(out + 0.25, y - 2.7, out + 2.6, y + 2.7), lo, hi, 'accent')    # thumb pad
    for dy in (-1.8, 0, 1.8):
        m.add(rect(out + 2.6, y + dy - 0.45, out + 3.2, y + dy + 0.45), lo, hi, 'accent')
    m.cut(rect(99.5, y - 1.15, out + 0.5, y + 1.15), 0.0, 5.0)                 # fork for the switch lever
    return m.build()


# ================================================================ the design
def scatter(m, face, spots, colour='glitter'):
    for x, y, r in spots:
        m.paint(sparkle(x, y, r).region() & face.reg, INLAY, FACE_OUT, colour)


GRID_SPARKS = [(x, y, 2.3) for x in (27.5, 72.5) for y in (60, 30)] + [(x, 45, 2.3) for x in (42.5, 57.5)]


class RoyalUnicorn(Theme):
    """Unicorn ears and horn, star windows, heart buttons, gold highlights, a little crown on the horn."""
    name, key = 'Royal Unicorn', 'royal-unicorn'
    topper_colour = 'body'
    colours = {'body': ('Matte Lilac Purple', '#AE96D4', False), 'white': WHITE,
               'accent': ('Basic Hot Pink', '#F5547C', False), 'glitter': GOLD}
    HORN = [(40.5, 101), (50, 134), (59.5, 101)]
    BASE = 101.0                              # crown rests on the head, hung over the horn
    PTS = [(-12.5, 0), (-11.5, 8), (-8.5, 5), (-5.8, 10), (-3, 6.5), (0, 13), (3, 6.5), (5.8, 10), (8.5, 5),
           (11.5, 8), (12.5, 0)]
    TIPS = [(-11.5, 8, 1.8), (-5.8, 10, 1.9), (0, 13, 2.2), (5.8, 10, 1.9), (11.5, 8, 1.8)]

    def crown_pts(self):
        return [(50 + x, self.BASE + y) for x, y in self.PTS]

    def outline(self, s):
        t = s.like(np.full(s.d.shape, 1e3))
        horn = t.polygon(self.HORN)
        t = t.like(horn.d - 2.2)
        for pts in ([(5, 99), (9, 122), (31, 101)], [(95, 99), (91, 122), (69, 101)]):
            e = t.like(np.full(s.d.shape, 1e3)).polygon(pts)
            t = t.like(np.minimum(t.d, e.d - 2.2))
        c = s.like(np.full(s.d.shape, 1e3)).polygon(self.crown_pts())
        t = t.like(np.minimum(t.d, c.d - 1.15))
        for x, y, r in self.TIPS:
            t = t.circle(50 + x, self.BASE + y, r)
        return t

    def window(self, cx, cy):
        return star(cx, cy - 0.45, 6.4, 0.60, 5, 1.0)

    def cap_shape(self):
        return heart(0, 0, 10.6)

    def decorate(self, m, face):
        horn = poly(self.HORN) & face.reg
        m.paint(horn, INLAY, FACE_OUT, 'white')
        for y in (119, 125.5, 131.5):
            band = SDF(30, 96, 70, 140, 0.08).stroke([(38, y - 3), (62, y + 3)], 2.6)
            m.paint(band.region() & horn, INLAY, FACE_OUT, 'glitter')
        for pts in ([(9.5, 103), (11, 116), (24, 103.5)], [(90.5, 103), (89, 116), (76, 103.5)]):
            m.paint(SDF(0, 95, 100, 126, 0.08).polygon(pts).region(0.8) & face.reg, INLAY, FACE_OUT, 'accent')
        # the little crown, edged in the case colour so it stands apart from the horn behind it
        for x, y, r in self.TIPS:
            m.paint(circle(50 + x, self.BASE + y, r + 0.5) & face.reg, INLAY, FACE_OUT, 'body')
        edge = SDF(20, 90, 80, 125, 0.08).polygon(self.crown_pts())
        m.paint(edge.region(0.9) & face.reg, INLAY, FACE_OUT, 'body')
        m.paint(poly(self.crown_pts()) & face.reg, INLAY, FACE_OUT, 'glitter')
        for x, y, r in self.TIPS:
            m.paint(circle(50 + x, self.BASE + y, r - 0.4) & face.reg, INLAY, FACE_OUT, 'glitter')
            m.paint(circle(50 + x, self.BASE + y, r - 0.82) & face.reg, INLAY, FACE_OUT, 'accent')
        jewel = gem(50, self.BASE + 3.6, 4.6)
        m.paint(jewel.region(0.8) & face.reg, INLAY, FACE_OUT, 'white')
        m.paint(jewel.region(0.0) & face.reg, INLAY, FACE_OUT, 'accent')

        self.title(m, face, 'white', 'glitter')
        for cx, cy in LEDS:
            w = self.window(cx, cy)
            m.paint((w.region(1.2) - w.region(0.0)) & face.reg, INLAY, FACE_OUT, 'glitter')
        scatter(m, face, GRID_SPARKS)
        scatter(m, face, [(7, 90, 4.6), (93, 57, 3.0), (7, 16, 3.0), (94, 14, 4.4), (91, 87, 4.6), (94, 73, 2.8)])
        for k, colour in enumerate(('glitter', 'white', 'glitter')):      # mane down the left edge
            yy = np.linspace(24, 82, 80)
            xx = 1.0 + 3.1 * k + 1.5 * np.sin(yy / 7.0 + k * 0.5)
            r = SDF(-6, 20, 16, 86, 0.08).stroke(list(zip(xx, yy)), 1.9)
            m.paint(r.region() & face.reg, INLAY, FACE_OUT, colour)
        for x, y, w in ((94, 42, 7.4), (93, 27, 5.6)):
            m.paint(heart(x, y, w).region() & face.reg, INLAY, FACE_OUT, 'white')


THEMES = [RoyalUnicorn()]
for _th in THEMES:
    _th.colours = {**BUTTON_COLOURS, **_th.colours}
