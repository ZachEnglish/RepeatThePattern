"""Small 2.5-D solid modeller: polygon regions + z-intervals -> watertight meshes per colour.

Every solid is a prism (2-D region, z0, z1).  All region outlines are merged into one
conforming Delaunay triangulation, so colours share exact boundaries and each colour's
mesh is closed by construction.
"""
import numpy as np
from scipy.spatial import Delaunay, cKDTree
from scipy import ndimage
from skimage import measure
from matplotlib.path import Path

Q = 0.004  # mm, coordinate quantum


# ---------------------------------------------------------------- 2-D regions
class Reg:
    """Region = boolean expression over primitive rings (even-odd inside one primitive)."""
    def __init__(self, op, a=None, b=None, rings=None):
        self.op, self.a, self.b, self.rings = op, a, b, rings

    def __or__(s, o): return Reg('|', s, o)
    def __and__(s, o): return Reg('&', s, o)
    def __sub__(s, o): return Reg('-', s, o)

    def prims(s, out):
        if s.op == 'p':
            out[id(s)] = s
        else:
            s.a.prims(out); s.b.prims(out)

    def eval(s, masks):
        if s.op == 'p':
            return masks[id(s)]
        a, b = s.a.eval(masks), s.b.eval(masks)
        return a | b if s.op == '|' else a & b if s.op == '&' else a & ~b


def poly(*rings):
    return Reg('p', rings=[np.asarray(r, float) for r in rings if len(r) >= 3])


def rect(x0, y0, x1, y1):
    return poly([(x0, y0), (x1, y0), (x1, y1), (x0, y1)])


def circle(cx, cy, r, n=None):
    n = n or max(20, int(2 * np.pi * r / 0.35))
    t = np.linspace(0, 2 * np.pi, n, endpoint=False)
    return poly(np.c_[cx + r * np.cos(t), cy + r * np.sin(t)])


def rrect(x0, y0, x1, y1, r, n=12):
    r = max(0.05, min(r, (x1 - x0) / 2 - 0.01, (y1 - y0) / 2 - 0.01))
    pts = []
    for cx, cy, a0 in ((x1 - r, y1 - r, 0), (x0 + r, y1 - r, 90), (x0 + r, y0 + r, 180), (x1 - r, y0 + r, 270)):
        for a in np.radians(np.linspace(a0, a0 + 90, n)):
            pts.append((cx + r * np.cos(a), cy + r * np.sin(a)))
    return poly(pts)


# ---------------------------------------------------------------- signed distance fields
class SDF:
    """Signed distance on a local grid (negative inside).  Offsetting is exact to ~0.02 mm."""
    def __init__(self, x0, y0, x1, y1, step=0.1):
        self.x = np.arange(x0, x1 + step, step)
        self.y = np.arange(y0, y1 + step, step)
        self.X, self.Y = np.meshgrid(self.x, self.y)
        self.step = step
        self.d = np.full(self.X.shape, 1e3)

    def like(self, d):
        s = SDF.__new__(SDF)
        s.x, s.y, s.X, s.Y, s.step, s.d = self.x, self.y, self.X, self.Y, self.step, d
        return s

    def circle(self, cx, cy, r):
        return self.like(np.minimum(self.d, np.hypot(self.X - cx, self.Y - cy) - r))

    def rbox(self, x0, y0, x1, y1, r=0.0):
        cx, cy, hx, hy = (x0 + x1) / 2, (y0 + y1) / 2, (x1 - x0) / 2 - r, (y1 - y0) / 2 - r
        qx, qy = np.abs(self.X - cx) - hx, np.abs(self.Y - cy) - hy
        d = np.hypot(np.maximum(qx, 0), np.maximum(qy, 0)) + np.minimum(np.maximum(qx, qy), 0) - r
        return self.like(np.minimum(self.d, d))

    def polygon(self, pts):
        P = np.asarray(pts, float)
        q = np.c_[self.X.ravel(), self.Y.ravel()]
        d = np.full(len(q), 1e9)
        for a, b in zip(P, np.roll(P, -1, 0)):
            ab = b - a
            t = np.clip(((q - a) @ ab) / max(ab @ ab, 1e-12), 0, 1)
            d = np.minimum(d, np.hypot(*(q - a - t[:, None] * ab).T))
        inside = Path(P).contains_points(q)
        d = np.where(inside, -d, d).reshape(self.X.shape)
        return self.like(np.minimum(self.d, d))

    def stroke(self, pts, width):
        P = np.asarray(pts, float)
        d = np.full(self.X.shape, 1e3)
        segs = list(zip(P[:-1], P[1:])) if len(P) > 1 else [(P[0], P[0])]
        for a, b in segs:
            ab = b - a
            px, py = self.X - a[0], self.Y - a[1]
            t = np.clip((px * ab[0] + py * ab[1]) / max(ab @ ab, 1e-12), 0, 1)
            d = np.minimum(d, np.hypot(px - t * ab[0], py - t * ab[1]))
        return self.like(np.minimum(self.d, d - width / 2))

    def region(self, offset=0.0, tol=0.035):
        """Polygon region of all points with distance <= offset."""
        d = np.pad(self.d - offset - 1.7e-4, 1, constant_values=10.0)
        rings = []
        for c in measure.find_contours(d, 0.0):
            c = measure.approximate_polygon(c, tol / self.step)
            if len(c) < 4:
                continue
            c = c[:-1]
            r = np.c_[self.x[0] + (c[:, 1] - 1) * self.step, self.y[0] + (c[:, 0] - 1) * self.step]
            keep = [r[0]]
            for p in r[1:]:
                if np.hypot(*(p - keep[-1])) > 0.07:
                    keep.append(p)
            if len(keep) > 3 and np.hypot(*(keep[-1] - keep[0])) <= 0.07:
                keep.pop()
            r = np.array(keep)
            if len(r) < 3:
                continue
            x, y = r[:, 0], r[:, 1]
            if abs(np.dot(x, np.roll(y, -1)) - np.dot(y, np.roll(x, -1))) / 2 > 0.15:
                rings.append(r)
        return poly(*rings)


# ---------------------------------------------------------------- the model
class Model:
    def __init__(self):
        self.ops = []  # (region, z0, z1, colour or None)

    def add(self, reg, z0, z1, colour):
        self.ops.append((reg, round(z0, 3), round(z1, 3), colour))

    def paint(self, reg, z0, z1, colour):
        """Recolour material that already exists; never adds any."""
        self.ops.append((reg, round(z0, 3), round(z1, 3), ('paint', colour)))

    def cut(self, reg, z0, z1):
        self.ops.append((reg, round(z0, 3), round(z1, 3), None))

    def build(self):
        prims = {}
        for reg, *_ in self.ops:
            reg.prims(prims)
        V, T = triangulate([r for p in prims.values() for r in p.rings])
        cen = V[T].mean(1)
        masks = {}
        for k, p in prims.items():
            m = np.zeros(len(T), bool)
            for r in p.rings:
                lo, hi = r.min(0), r.max(0)
                idx = np.nonzero(((cen >= lo) & (cen <= hi)).all(1))[0]
                if len(idx):
                    m[idx] ^= Path(r).contains_points(cen[idx])
            masks[k] = m
        zs = np.array(sorted({z for _, a, b, _ in self.ops for z in (a, b)}))
        colours = []
        for *_, c in self.ops:
            if isinstance(c, tuple):
                c = c[1]
            if c is not None and c not in colours:
                colours.append(c)
        own = np.zeros((len(zs) - 1, len(T)), np.int8)
        for reg, z0, z1, c in self.ops:
            m = reg.eval(masks)
            paint = isinstance(c, tuple)
            if paint:
                c = c[1]
            code = 0 if c is None else colours.index(c) + 1
            for k in range(len(zs) - 1):
                if zs[k] >= z0 - 1e-6 and zs[k + 1] <= z1 + 1e-6:
                    own[k][m & (own[k] > 0) if paint else m] = code
        return Built(V, T, zs, own, colours)


class Built:
    def __init__(self, V, T, zs, own, colours):
        self.V, self.T, self.zs, self.own, self.colours = V, T, zs, own, colours
        t = T
        e = np.sort(np.r_[t[:, [0, 1]], t[:, [1, 2]], t[:, [2, 0]]], 1)
        # directed edge as seen from each (ccw) triangle
        d = np.r_[t[:, [0, 1]], t[:, [1, 2]], t[:, [2, 0]]]
        owner = np.tile(np.arange(len(t)), 3)
        order = np.lexsort((e[:, 1], e[:, 0]))
        e, d, owner = e[order], d[order], owner[order]
        same = (e[1:] == e[:-1]).all(1)
        first = np.nonzero(same)[0]
        self.iedge = d[first]                       # direction as in triangle A
        self.iA, self.iB = owner[first], owner[first + 1]
        single = np.ones(len(e), bool)
        single[first] = False
        single[first + 1] = False
        self.bedge, self.bA = d[single], owner[single]

    def mesh(self, colour):
        """Triangles (n,3,3) of one colour (or all colours when colour is None)."""
        V, T, zs, own = self.V, self.T, self.zs, self.own
        nk = len(zs) - 1
        if colour is None:
            solid = own > 0
        else:
            names = [colour] if isinstance(colour, str) else colour
            solid = np.isin(own, [self.colours.index(c) + 1 for c in names if c in self.colours])
        out = []
        P = lambda idx, z: np.c_[V[idx], np.full(len(idx), z)]
        for k in range(nk + 1):
            below = solid[k - 1] if k > 0 else np.zeros(len(T), bool)
            above = solid[k] if k < nk else np.zeros(len(T), bool)
            up, dn = np.nonzero(below & ~above)[0], np.nonzero(above & ~below)[0]
            if len(up):
                out.append(np.stack([P(T[up, 0], zs[k]), P(T[up, 1], zs[k]), P(T[up, 2], zs[k])], 1))
            if len(dn):
                out.append(np.stack([P(T[dn, 0], zs[k]), P(T[dn, 2], zs[k]), P(T[dn, 1], zs[k])], 1))
        for k in range(nk):
            s = solid[k]
            a, b = s[self.iA], s[self.iB]
            edges = np.r_[self.iedge[a & ~b], self.iedge[b & ~a][:, ::-1], self.bedge[s[self.bA]]]
            if len(edges):
                p0, p1 = edges[:, 0], edges[:, 1]
                z0, z1 = zs[k], zs[k + 1]
                out.append(np.stack([P(p0, z0), P(p1, z0), P(p1, z1)], 1))
                out.append(np.stack([P(p0, z0), P(p1, z1), P(p0, z1)], 1))
        return np.concatenate(out) if out else np.zeros((0, 3, 3))

    def occupied(self, reg_rings, z0, z1):
        """Volume of solid material inside a probe prism (for interference checks)."""
        cen = self.V[self.T].mean(1)
        a = self.V[self.T]
        u, v = a[:, 1] - a[:, 0], a[:, 2] - a[:, 0]
        area = 0.5 * np.abs(u[:, 0] * v[:, 1] - u[:, 1] * v[:, 0])
        m = Path(reg_rings).contains_points(cen)
        vol = 0.0
        for k in range(len(self.zs) - 1):
            h = min(self.zs[k + 1], z1) - max(self.zs[k], z0)
            if h > 1e-6:
                vol += h * area[m & (self.own[k] > 0)].sum()
        return vol


# ---------------------------------------------------------------- conforming Delaunay
def triangulate(rings):
    pts, index, segs = [], {}, []
    grid = {}

    def vid(p):
        key = (int(round(p[0] / Q)), int(round(p[1] / Q)))
        for dx in (0, -1, 1, -2, 2):
            for dy in (0, -1, 1, -2, 2):
                j = grid.get((key[0] + dx, key[1] + dy))
                if j is not None:
                    return j
        grid[key] = len(pts)
        pts.append((key[0] * Q, key[1] * Q))
        return len(pts) - 1

    for r in rings:
        ids = [vid(p) for p in r]
        for a, b in zip(ids, ids[1:] + ids[:1]):
            if a != b:
                segs.append((a, b))
    segs = list({tuple(sorted(s)) for s in segs})

    # split at crossings
    P = np.array(pts)
    S = np.array(segs)
    A, B = P[S[:, 0]], P[S[:, 1]]
    lo, hi = np.minimum(A, B), np.maximum(A, B)
    cuts = [[] for _ in segs]
    order = np.argsort(lo[:, 0])
    lox = lo[order, 0]
    for ii, i in enumerate(order):
        jmax = np.searchsorted(lox, hi[i, 0] + 0.02, 'right')
        J = order[ii + 1:jmax]
        if not len(J):
            continue
        J = J[(lo[J, 1] <= hi[i, 1] + 0.02) & (hi[J, 1] >= lo[i, 1] - 0.02)]
        if not len(J):
            continue
        r = B[i] - A[i]
        s = B[J] - A[J]
        den = r[0] * s[:, 1] - r[1] * s[:, 0]
        qp = A[J] - A[i]
        ok = np.abs(den) > 1e-9
        t = np.where(ok, (qp[:, 0] * s[:, 1] - qp[:, 1] * s[:, 0]) / np.where(ok, den, 1), -1)
        u = np.where(ok, (qp[:, 0] * r[1] - qp[:, 1] * r[0]) / np.where(ok, den, 1), -1)
        hit = ok & (t > 1e-6) & (t < 1 - 1e-6) & (u > 1e-6) & (u < 1 - 1e-6)
        for j, tt in zip(J[hit], t[hit]):
            v = vid(A[i] + tt * r)
            cuts[i].append(v)
            cuts[j].append(v)

    # split at vertices lying on a segment (T junctions / collinear overlaps)
    P = np.array(pts)
    tree = cKDTree(P)
    final = set()
    for i, (a, b) in enumerate(segs):
        pa, pb = P[a], P[b]
        ab = pb - pa
        L = np.hypot(*ab)
        near = tree.query_ball_point((pa + pb) / 2, L / 2 + 0.01)
        near = np.array([n for n in near if n != a and n != b], int)
        on = list(cuts[i])
        if len(near):
            t = (P[near] - pa) @ ab / (L * L)
            dist = np.abs((P[near, 0] - pa[0]) * ab[1] - (P[near, 1] - pa[1]) * ab[0]) / L
            on += list(near[(dist < 0.006) & (t > 0) & (t < 1)])
        on = sorted(set(on), key=lambda v: (P[v] - pa) @ ab)
        chain = [a] + on + [b]
        for u, v in zip(chain, chain[1:]):
            if u != v:
                final.add((min(u, v), max(u, v)))

    P = [tuple(p) for p in pts]
    mn, mx = np.min(P, 0) - 8, np.max(P, 0) + 8
    for p in ((mn[0], mn[1]), (mx[0], mn[1]), (mx[0], mx[1]), (mn[0], mx[1])):
        P.append(p)
    rng = np.random.default_rng(1)
    jit = [tuple(j) for j in rng.uniform(-2e-6, 2e-6, (len(P), 2))]
    segs = list(final)
    for it in range(60):
        A = np.array(P)
        tri = Delaunay(A + np.array(jit[:len(P)]))
        t = tri.simplices
        edges = set(map(tuple, np.sort(np.r_[t[:, [0, 1]], t[:, [1, 2]], t[:, [2, 0]]], 1).tolist()))
        missing = [s for s in segs if s not in edges]
        if not missing:
            break
        segs = [s for s in segs if s in edges]
        for a, b in missing:
            if np.hypot(*(A[a] - A[b])) < 0.03:
                continue
            m = len(P)
            P.append(tuple((A[a] + A[b]) / 2))
            jit.append(tuple(rng.uniform(-2e-6, 2e-6, 2)))
            segs += [(a, m), (b, m)]
    V = np.array(P)
    u, v = V[t[:, 1]] - V[t[:, 0]], V[t[:, 2]] - V[t[:, 0]]
    cw = (u[:, 0] * v[:, 1] - u[:, 1] * v[:, 0]) < 0
    t = t.copy()
    t[cw] = t[cw][:, [0, 2, 1]]
    return V, t


def watertight(tris):
    """(open edges, non-manifold edges) of a triangle soup."""
    v = np.round(tris.reshape(-1, 3) / 0.001).astype(np.int64)
    _, inv = np.unique(v, axis=0, return_inverse=True)
    f = inv.reshape(-1, 3)
    d = np.r_[f[:, [0, 1]], f[:, [1, 2]], f[:, [2, 0]]]
    d = d[d[:, 0] != d[:, 1]]
    key = np.sort(d, 1)
    sign = np.where(d[:, 0] < d[:, 1], 1, -1)
    u, inv2 = np.unique(key, axis=0, return_inverse=True)
    bal = np.bincount(inv2.ravel(), weights=sign)
    cnt = np.bincount(inv2.ravel())
    return int((bal != 0).sum()), int((cnt > 2).sum())
