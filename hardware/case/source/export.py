"""Write print files: per-colour STLs and PrusaSlicer multi-colour 3MFs."""
import os, shutil, struct, sys, zipfile
import numpy as np
from case import *
import engine

OUT = os.path.join(os.path.dirname(os.path.abspath(__file__)), 'output')
ORDER = ['body', 'white', 'accent', 'glitter']          # filament slot 1..4
BED = 90.0                                              # parts are centred here (fits a 180 mm bed)


def flip(tris, top):
    """Turn a part over (180 degrees about X) so the face at z=top lands on the bed."""
    t = tris.copy()
    t[..., 1] *= -1
    t[..., 2] = top - t[..., 2]
    return t


def place(groups):
    """Centre a set of colour meshes together on the bed, lowest point at z=0."""
    a = np.concatenate([v.reshape(-1, 3) for v in groups.values()])
    lo, hi = a.min(0), a.max(0)
    off = np.array([BED - (lo[0] + hi[0]) / 2, BED - (lo[1] + hi[1]) / 2, -lo[2]])
    return {k: v + off for k, v in groups.items()}, hi - lo


def write_stl(path, tris):
    n = np.cross(tris[:, 1] - tris[:, 0], tris[:, 2] - tris[:, 0])
    n /= np.maximum(np.linalg.norm(n, axis=1, keepdims=True), 1e-12)
    rec = np.zeros(len(tris), dtype=[('n', '<f4', 3), ('v', '<f4', (3, 3)), ('a', '<u2')])
    rec['n'], rec['v'] = n, tris
    with open(path, 'wb') as f:
        f.write(b'Repeat The Pattern'.ljust(80, b' ') + struct.pack('<I', len(tris)) + rec.tobytes())


def write_3mf(path, name, volumes):
    """volumes: list of (label, filament slot, triangles). One object, one part per colour."""
    verts, faces, ranges, nv, nf = [], [], [], 0, 0
    for label, slot, tris in volumes:
        v = np.round(tris.reshape(-1, 3), 4)
        u, inv = np.unique(v, axis=0, return_inverse=True)
        f = inv.reshape(-1, 3)
        f = f[(f[:, 0] != f[:, 1]) & (f[:, 1] != f[:, 2]) & (f[:, 0] != f[:, 2])]
        verts.append(u)
        faces.append(f + nv)
        ranges.append((label, slot, nf, nf + len(f) - 1))
        nv += len(u)
        nf += len(f)
    V, F = np.concatenate(verts), np.concatenate(faces)
    model = ('<?xml version="1.0" encoding="UTF-8"?>\n<model unit="millimeter" xml:lang="en-US" '
             'xmlns="http://schemas.microsoft.com/3dmanufacturing/core/2015/02" '
             'xmlns:slic3rpe="http://schemas.slic3r.org/3mf/2017/06">\n'
             '<metadata name="slic3rpe:Version3mf">1</metadata>\n<resources>\n<object id="1" type="model"><mesh><vertices>\n'
             + ''.join('<vertex x="%.4f" y="%.4f" z="%.4f"/>\n' % tuple(p) for p in V)
             + '</vertices><triangles>\n' + ''.join('<triangle v1="%d" v2="%d" v3="%d"/>\n' % tuple(t) for t in F)
             + '</triangles></mesh></object>\n</resources>\n<build><item objectid="1" printable="1"/></build>\n</model>\n')
    cfg = ['<?xml version="1.0" encoding="UTF-8"?>\n<config>\n <object id="1" instances_count="1">\n'
           f'  <metadata type="object" key="name" value="{name}"/>\n']
    for label, slot, a, b in ranges:
        cfg.append(f'  <volume firstid="{a}" lastid="{b}">\n'
                   f'   <metadata type="volume" key="name" value="{slot} {label}"/>\n'
                   '   <metadata type="volume" key="volume_type" value="ModelPart"/>\n'
                   '   <metadata type="volume" key="matrix" value="1 0 0 0 0 1 0 0 0 0 1 0 0 0 0 1"/>\n'
                   f'   <metadata type="volume" key="extruder" value="{slot}"/>\n  </volume>\n')
    cfg.append(' </object>\n</config>\n')
    with zipfile.ZipFile(path, 'w', zipfile.ZIP_DEFLATED) as z:
        z.writestr('[Content_Types].xml', '<?xml version="1.0" encoding="UTF-8"?>\n<Types xmlns="http://schemas.openxmlformats.org/package/2006/content-types">'
                   '<Default Extension="rels" ContentType="application/vnd.openxmlformats-package.relationships+xml"/>'
                   '<Default Extension="model" ContentType="application/vnd.ms-package.3dmanufacturing-3dmodel+xml"/></Types>')
        z.writestr('_rels/.rels', '<?xml version="1.0" encoding="UTF-8"?>\n<Relationships xmlns="http://schemas.openxmlformats.org/package/2006/relationships">'
                   '<Relationship Target="/3D/3dmodel.model" Id="rel0" Type="http://schemas.microsoft.com/3dmanufacturing/2013/01/3dmodel"/></Relationships>')
        z.writestr('3D/3dmodel.model', model)
        z.writestr('Metadata/Slic3r_PE_model.config', ''.join(cfg))


def colour_meshes(b):
    out = {}
    for c in ORDER:
        t = b.mesh([c, 'lamp'] if c == 'white' else [c])
        if len(t):
            out[c] = t
    return out


def plate(th, groups, folder, stem, label):
    groups, size = place(groups)
    vols = [(th.colours[c][0], ORDER.index(c) + 1, groups[c]) for c in ORDER if c in groups]
    write_3mf(f'{folder}/{label}.3mf', label, vols)
    for name, slot, tris in vols:
        write_stl(f'{folder}/STL/{stem} - {slot} {name}.stl', tris)
        w = engine.watertight(tris)
        assert w == (0, 0), (th.key, stem, name, w)
    return size, [f'{s} {n}' for n, s, _ in vols]


def button_files(th, folder):
    """One single-colour file per button (top face down), plus the switch knob."""
    os.makedirs(folder + '/Buttons')
    for c in th.cap_colours():
        g, _ = place({c: flip(button_cap(th, c).mesh(c), 9.8)})
        assert engine.watertight(g[c]) == (0, 0), (th.key, c)
        write_stl(f'{folder}/Buttons/{BUTTON_COLOURS[c][0]} button.stl', g[c])
    g, _ = place({'k': slider().mesh('accent') - np.array([100 + MARGIN, SW_Y, 0.65])})
    assert engine.watertight(g['k']) == (0, 0)
    write_stl(f'{folder}/Buttons/switch knob.stl', g['k'])


if __name__ == '__main__':
    only = sys.argv[1:]                      # e.g. "5" exports just that design, leaving the rest
    if not only:
        shutil.rmtree(OUT, ignore_errors=True)
    for th in THEMES:
        if only and th.key[0] not in only:
            continue
        folder = f'{OUT}/{th.key[0]} {th.name}'
        shutil.rmtree(folder, ignore_errors=True)
        os.makedirs(folder + '/STL')
        fr = {c: flip(t, FACE_OUT) for c, t in colour_meshes(front_shell(th)).items()}
        print(th.name, 'front', *plate(th, fr, folder, 'front', 'front'))
        print(th.name, 'back', *plate(th, colour_meshes(back_shell(th)), folder, 'back', 'back'))
        button_files(th, folder)
    if only:
        sys.exit()
    # small coupon: one window, one button hole, one cap
    th = THEMES[0]
    folder = f'{OUT}/0 Test piece - print this first'
    os.makedirs(folder + '/STL')
    fr = {c: flip(t, FACE_OUT) for c, t in colour_meshes(front_shell(th, crop=(11.5, -1.0, 28.5, 30.5))).items()}
    print('test', *plate(th, fr, folder, 'test', 'test piece'))
