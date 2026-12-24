"""Repeat The Pattern - case designs for board v0.8.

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
SEAM = -1.6                      # front/back split = underside of the PCB
BACK_IN, BACK_OUT = -10.1, -12.1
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


def flower(cx, cy, r):
    s = _sdf(cx, cy, r + 4).circle(cx, cy, r * 0.52)
    for i in range(5):
        a = np.radians(90 + 72 * i)
        s = s.circle(cx + r * 0.58 * np.cos(a), cy + r * 0.58 * np.sin(a), r * 0.43)
    return s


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

    def holes(self):
        return heart(BUZZER[0], BUZZER[1], 17)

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
        m.cut(hole, CHAMBER_Z, INLAY)
        m.add(hole, INLAY, FACE_OUT, 'lamp')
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

    # buzzer cradle and sound holes
    bx, by = BUZZER
    m.add(circle(bx, by, 10.0) - circle(bx, by, 8.75), BACK_IN, BACK_IN + 3.0, 'body')
    m.cut(rect(bx - 2.5, by + 7, bx + 2.5, by + 12), BACK_IN, BACK_IN + 3.0)   # wire exit
    mask = th.holes()
    for i in range(-4, 5):
        for j in range(-4, 5):
            x, y = bx + i * 2.7 + (j % 2) * 1.35, by + j * 2.4
            col, row = int(round((x - mask.x[0]) / mask.step)), int(round((y - mask.y[0]) / mask.step))
            if 0 <= row < mask.d.shape[0] and 0 <= col < mask.d.shape[1] and mask.d[row, col] < -0.4 \
                    and np.hypot(x - bx, y - by) < 7.6:
                m.cut(circle(x, y, 0.85, 14), BACK_OUT, BACK_IN)

    # screw posts: M3 x 12 from behind, head recessed
    for x, y in HOLES:
        m.add(circle(x, y, 4.1), BACK_IN, SEAM, 'body')
        m.cut(circle(x, y, 1.75), BACK_OUT, SEAM)
        m.cut(circle(x, y, 3.2), BACK_OUT, BACK_OUT + 4.0)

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


# ================================================================ the four designs
def scatter(m, face, spots, colour='glitter'):
    for x, y, r in spots:
        m.paint(sparkle(x, y, r).region() & face.reg, INLAY, FACE_OUT, colour)


GRID_SPARKS = [(x, y, 2.3) for x in (27.5, 72.5) for y in (60, 30)] + [(x, 45, 2.3) for x in (42.5, 57.5)]


class Sweetheart(Theme):
    name, key = 'Sweetheart Bow', '1-sweetheart-bow'
    topper_colour = 'accent'
    colours = {'body': ('Basic Hot Pink', '#F5547C', False), 'white': WHITE,
               'accent': ('Basic Purple', '#5E43B7', False), 'glitter': GOLD}

    @staticmethod
    def loop(sign, grow=0.0):
        t = np.linspace(0, 2 * np.pi, 90, endpoint=False)
        u = (1 - np.cos(t)) / 2
        return np.c_[50 + sign * (2 + 26 * u), 111 + (10.5 + grow) * np.sin(t) * u ** 0.45 + 2.5 * u]

    def outline(self, s):
        bow = s.like(np.full(s.d.shape, 1e3))
        for sign in (-1, 1):
            loop = bow.like(np.full(s.d.shape, 1e3)).polygon(self.loop(sign))
            tail = bow.like(np.full(s.d.shape, 1e3)).polygon([(50 + sign * 5, 106), (50 + sign * 27, 101.5),
                                                             (50 + sign * 31, 97), (50 + sign * 4, 98)])
            bow = bow.like(np.minimum(bow.d, np.minimum(loop.d - 1.5, tail.d - 1.0)))
        return bow.rbox(43.5, 101, 56.5, 118, 5.5)

    def window(self, cx, cy):
        return heart(cx, cy, 11.0)

    def cap_shape(self):
        return heart(0, 0, 10.6)

    def holes(self):
        return heart(BUZZER[0], BUZZER[1], 17)

    def decorate(self, m, face):
        # bow detail: folds, knot and jewel
        for sign in (-1, 1):
            fold = SDF(10, 98, 90, 130, 0.08)
            for dy, x1 in ((3.6, 19), (-3.6, 20)):
                xs = np.linspace(8, x1, 20)
                fold = fold.stroke([(50 + sign * x, 111 + dy * ((x - 4) / 15) ** 0.8 + 1.2) for x in xs], 1.7)
            m.paint(fold.region() & face.reg, INLAY, FACE_OUT, 'body')
        m.paint(rrect(43.8, 103.0, 56.2, 117.6, 5.0) & face.reg, INLAY, FACE_OUT, 'body')
        m.paint(heart(50, 110.5, 8.5).region() & face.reg, INLAY, FACE_OUT, 'glitter')
        for cx, cy in LEDS:                       # fine glitter halo round every heart
            w = heart(cx, cy, 11.0)
            m.paint((w.region(1.5) - w.region(0.7)) & face.reg, INLAY, FACE_OUT, 'glitter')
        self.title(m, face, 'accent', 'white')
        scatter(m, face, GRID_SPARKS)
        scatter(m, face, [(6, 88, 4.2), (10, 76, 2.4), (93, 58, 4.2), (6, 46, 3.6), (93, 38, 2.6),
                          (8, 20, 4.5), (93, 76, 2.2), (5, 62, 2.2), (95, 20, 3.6)])
        for x, y, w in ((7, 33, 6), (93, 48, 5), (7, 70, 5), (94, 88, 0.1), (93, 28, 4)):
            if w > 1:
                m.paint(heart(x, y, w).region() & face.reg, INLAY, FACE_OUT, 'white')


class Crown(Theme):
    name, key = 'Royal Crown', '2-royal-crown'
    topper_colour = 'glitter'
    colours = {'body': ('Matte Sakura Pink', '#E8AFCF', False), 'white': WHITE,
               'accent': ('Basic Magenta', '#EC008C', False), 'glitter': GOLD}
    TIPS = [(12, 118, 4.0), (31, 124, 4.0), (50, 130, 4.6), (69, 124, 4.0), (88, 118, 4.0)]

    def outline(self, s):
        c = s.like(np.full(s.d.shape, 1e3)).polygon(
            [(8, 99), (12, 118), (22, 108), (31, 124), (40, 109), (50, 130), (60, 109), (69, 124), (78, 108), (88, 118),
             (92, 99)])
        d = c.d - 0.8
        t = s.like(d)
        for x, y, r in self.TIPS:
            t = t.circle(x, y, r)
        return t

    def window(self, cx, cy):
        return gem(cx, cy, 10.4)

    def cap_shape(self):
        return gem(0, 0, 10.4)

    def holes(self):
        x, y = BUZZER
        return _sdf(x, y, 13).polygon([(x - 8, y - 5), (x - 8, y + 6), (x - 4, y + 1), (x, y + 8), (x + 4, y + 1),
                                       (x + 8, y + 6), (x + 8, y - 5)])

    def decorate(self, m, face):
        for x, y, r in self.TIPS:
            m.paint(circle(x, y, r - 1.5) & face.reg, INLAY, FACE_OUT, 'accent')
        for x, y, w in ((50, 113, 8.5), (30, 107.5, 6.0), (70, 107.5, 6.0)):
            m.paint(gem(x, y, w).region(0.9) & face.reg, INLAY, FACE_OUT, 'white')
            m.paint(gem(x, y, w).region(0.0) & face.reg, INLAY, FACE_OUT, 'accent')
        for cx, cy in LEDS:                       # gold bezel round each jewel
            w = gem(cx, cy, 10.4)
            m.paint((w.region(1.5) - w.region(0.0)) & face.reg, INLAY, FACE_OUT, 'glitter')
        self.title(m, face, 'accent', 'white')
        scatter(m, face, GRID_SPARKS, 'white')
        scatter(m, face, [(6, 90, 4.4), (94, 62, 4.0), (6, 60, 3.0), (7, 30, 4.2), (93, 34, 3.0), (6, 12, 2.6),
                          (94, 12, 2.6)], 'glitter')
        for x, y in ((8, 75), (92, 48), (8, 45), (93, 80)):
            m.paint(gem(x, y, 5.0).region(0.8) & face.reg, INLAY, FACE_OUT, 'glitter')
            m.paint(gem(x, y, 5.0).region(0.0) & face.reg, INLAY, FACE_OUT, 'accent')


class Unicorn(Theme):
    name, key = 'Unicorn Stars', '3-unicorn-stars'
    topper_colour = 'body'
    colours = {'body': ('Matte Lilac Purple', '#AE96D4', False), 'white': WHITE,
               'accent': ('Basic Hot Pink', '#F5547C', False), 'glitter': GOLD}
    HORN = [(40.5, 101), (50, 130), (59.5, 101)]

    def outline(self, s):
        t = s.like(np.full(s.d.shape, 1e3))
        horn = t.polygon(self.HORN)
        t = t.like(horn.d - 2.2)
        for pts in ([(5, 99), (9, 122), (31, 101)], [(95, 99), (91, 122), (69, 101)]):
            e = t.like(np.full(s.d.shape, 1e3)).polygon(pts)
            t = t.like(np.minimum(t.d, e.d - 2.2))
        return t

    def window(self, cx, cy):
        return star(cx, cy - 0.45, 6.4, 0.60, 5, 1.0)

    def cap_shape(self):
        return star(0, -0.2, 6.0, 0.64, 5, 1.1)

    def holes(self):
        return star(BUZZER[0], BUZZER[1], 11, 0.6)

    def decorate(self, m, face):
        m.paint(poly(self.HORN) & face.reg, INLAY, FACE_OUT, 'white')
        for y in (105, 112.5, 120, 127):          # spiral stripes on the horn
            band = SDF(30, 96, 70, 140, 0.08).stroke([(38, y - 3), (62, y + 3)], 2.4)
            m.paint(band.region() & poly(self.HORN) & face.reg, INLAY, FACE_OUT, 'glitter')
        for pts in ([(9.5, 103), (11, 116), (24, 103.5)], [(90.5, 103), (89, 116), (76, 103.5)]):
            m.paint(SDF(0, 95, 100, 126, 0.08).polygon(pts).region(0.8) & face.reg, INLAY, FACE_OUT, 'accent')
        self.title(m, face, 'white', 'accent')
        for cx, cy in LEDS:
            w = self.window(cx, cy)
            m.paint((w.region(1.2) - w.region(0.0)) & face.reg, INLAY, FACE_OUT, 'accent')
        scatter(m, face, GRID_SPARKS)
        scatter(m, face, [(7, 90, 4.6), (93, 57, 3.0), (7, 16, 3.0), (94, 14, 4.4), (5, 40, 2.4)])
        # mane: three flowing ribbons down the left edge
        for k, colour in enumerate(('accent', 'glitter', 'white')):
            yy = np.linspace(24, 82, 80)
            xx = 1.0 + 3.1 * k + 1.5 * np.sin(yy / 7.0 + k * 0.5)
            r = SDF(-6, 20, 16, 86, 0.08).stroke(list(zip(xx, yy)), 1.9)
            m.paint(r.region() & face.reg, INLAY, FACE_OUT, colour)
        for x, y, r in ((94, 42, 3.6), (93, 27, 2.6)):
            m.paint(star(x, y, r).region() & face.reg, INLAY, FACE_OUT, 'white')


class Flower(Theme):
    name, key = 'Flower Garden', '4-flower-garden'
    topper_colour = 'body'
    colours = {'body': ('Matte Sakura Pink', '#E8AFCF', False), 'white': WHITE,
               'accent': ('Basic Magenta', '#EC008C', False), 'glitter': ('Matte Grass Green', '#61C680', False)}

    def wall_outline(self, s):
        """Scalloped petal edge on the top, left and bottom; right side stays flat for USB and switch."""
        t = s
        for x in np.linspace(5, 95, 7):
            t = t.circle(x, 100 + MARGIN - 5.5, 8.6).circle(x, -MARGIN + 5.5, 8.6)
        for y in np.linspace(12, 88, 6):
            t = t.circle(-MARGIN + 5.5, y, 8.6)
        return t

    def window(self, cx, cy):
        return flower(cx, cy, 6.1)

    def cap_shape(self):
        return flower(0, 0, 5.9)

    def holes(self):
        return flower(BUZZER[0], BUZZER[1], 10)

    def decorate(self, m, face):
        for cx, cy in LEDS:
            w = self.window(cx, cy)
            m.paint((w.region(1.3) - w.region(0.0)) & face.reg, INLAY, FACE_OUT, 'accent')
        self.title(m, face, 'accent', 'white')

        def bloom(x, y, r, petal, eye):
            m.paint(flower(x, y, r).region() & face.reg, INLAY, FACE_OUT, petal)
            m.paint(circle(x, y, r * 0.32) & face.reg, INLAY, FACE_OUT, eye)

        def leaf(x, y, ang, L=6.5):
            a = np.radians(ang)
            u = np.array([np.cos(a), np.sin(a)])
            v = np.array([-u[1], u[0]])
            pts = [(x, y) + u * L * t + v * s * L * 0.27 * np.sin(np.pi * t) for s, ts in
                   ((1, np.linspace(0, 1, 16)), (-1, np.linspace(1, 0, 16))) for t in ts]
            m.paint(SDF(x - 9, y - 9, x + 9, y + 9, 0.08).polygon(pts).region(0.1) & face.reg, INLAY, FACE_OUT, 'glitter')

        vine = SDF(-6, 8, 16, 96, 0.08).stroke(
            [(5 + 3.5 * np.sin(y / 9.0), y) for y in np.linspace(12, 90, 90)], 1.3)
        m.paint(vine.region() & face.reg, INLAY, FACE_OUT, 'glitter')
        for y, ang in ((20, 30), (34, 150), (50, 25), (66, 155), (80, 30)):
            leaf(5 + 3.5 * np.sin(y / 9.0), y, ang)
        for x, y, r in ((6, 90, 6.0), (8, 57, 4.6), (5, 10, 4.6), (7, 40, 3.2)):
            bloom(x, y, r, 'white', 'accent')
        for x, y, r, a in ((94, 57, 5.0, 130), (94, 30, 4.2, 230), (93.5, 12, 3.2, 110)):
            leaf(x, y, a)
            bloom(x, y, r, 'white', 'accent')
        for x, y in ((27.5, 60), (72.5, 60), (42.5, 45), (57.5, 45), (27.5, 30), (72.5, 30)):
            bloom(x, y, 2.6, 'white', 'glitter')


class RoyalUnicorn(Unicorn):
    """Unicorn body and star windows, heart buttons, gold highlights, a little crown on the horn."""
    name, key = 'Royal Unicorn', '5-royal-unicorn'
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
        t = super().outline(s)
        c = s.like(np.full(s.d.shape, 1e3)).polygon(self.crown_pts())
        t = t.like(np.minimum(t.d, c.d - 1.15))
        for x, y, r in self.TIPS:
            t = t.circle(50 + x, self.BASE + y, r)
        return t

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


THEMES = [Sweetheart(), Crown(), Unicorn(), Flower(), RoyalUnicorn()]
for _th in THEMES:
    _th.colours = {**BUTTON_COLOURS, **_th.colours}
