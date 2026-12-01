"""KAMRA - original greybox kit + period props, built procedurally with bpy/bmesh.

Run inside Blender 5.3 (Scripting tab or MCP):
    exec(compile(open(P).read(), P, 'exec'), {'__name__': '__main__', '__file__': P})

Conventions (see Docs/assets/MODELS_MANIFEST.md):
  * metres, +Z up, -Y is the asset's front (FBX export axis_forward=-Y, axis_up=Z)
  * default pivot = bottom-left-back corner: geometry lives in x>=0, y<=0, z>=0
  * UV0 = world-scale box projection (1 UV unit = 1 m) so tiling materials line up;
    picture/plaque faces are fitted 0..1 so a texture can be dropped in
  * UCX_<Mesh>_NN convex collision objects share the mesh's origin
Everything here is original geometry made for KAMRA. No third-party data is used.
"""
import bpy, bmesh, math, os, random
from mathutils import Vector, Matrix

HERE = os.path.dirname(os.path.abspath(__file__))
REPO = os.path.abspath(os.path.join(HERE, '..', '..', '..'))
TEX_DIR = os.path.join(REPO, 'SourceAssets', 'Generated', 'Textures')

# ---------------------------------------------------------------- palette
def srgb(h):
    h = h.lstrip('#')
    c = [int(h[i:i + 2], 16) / 255.0 for i in (0, 2, 4)]
    return tuple(((x / 12.92) if x <= 0.04045 else ((x + 0.055) / 1.055) ** 2.4) for x in c)

# name: (hex, roughness, metallic, extra)
MATS = {
    'M_Wallpaper_Cream':     ('#E3D6B8', 0.85, 0.0, {'tex': 'T_Wallpaper_Pattern_1K.png'}),
    'M_Plaster_Cream':       ('#E6DABE', 0.90, 0.0, {}),
    'M_Carpet_Burgundy':     ('#6E1F2A', 0.95, 0.0, {'tex': 'T_Carpet_Geometric_1K.png'}),
    'M_Wood_Walnut':         ('#4A2E1F', 0.55, 0.0, {}),
    'M_Wood_WalnutDark':     ('#2E1B12', 0.50, 0.0, {}),
    'M_Brass':               ('#B08D45', 0.35, 1.0, {}),
    'M_Marble_Cream':        ('#DDD3C0', 0.20, 0.0, {}),
    'M_Fabric_Mustard':      ('#C9962B', 0.90, 0.0, {}),
    'M_Fabric_ForestGreen':  ('#2F4A35', 0.90, 0.0, {}),
    'M_Velvet_Burgundy':     ('#5E1A24', 0.80, 0.0, {}),
    'M_Fabric_Sage':         ('#8E9C7E', 0.90, 0.0, {}),
    'M_Linen_Ivory':         ('#EFE6D0', 0.90, 0.0, {}),
    'M_Lampshade_Ivory':     ('#E9DCC0', 0.80, 0.0, {'emit': 0.15}),
    'M_Paint_Cream':         ('#D9CDB0', 0.60, 0.0, {}),
    'M_Paint_Teal':          ('#3E6B68', 0.60, 0.0, {}),
    'M_Paint_Ochre':         ('#B5762A', 0.60, 0.0, {}),
    'M_Bakelite_Oxblood':    ('#4A1218', 0.25, 0.0, {}),
    'M_Plastic_Ivory':       ('#EFE6D0', 0.30, 0.0, {}),
    'M_Plastic_Black':       ('#151313', 0.30, 0.0, {}),
    'M_Rubber_Black':        ('#1A1A1A', 0.80, 0.0, {}),
    'M_Glass_Frosted':       ('#DDE6E8', 0.35, 0.0, {'alpha': 0.35}),
    'M_Emissive_Bulb':       ('#FFD9A0', 0.40, 0.0, {'emit': 6.0}),
    'M_Photo_Placeholder':   ('#8C7A62', 0.40, 0.0, {}),
    'M_Enamel_Burgundy':     ('#6E1F2A', 0.30, 0.0, {}),
    # batch 2 (vertical-slice extras)
    'M_Glass_Green':         ('#2F5A3A', 0.10, 0.0, {'alpha': 0.8}),
    'M_Leather_Oxblood':     ('#4A1218', 0.55, 0.0, {}),
    'M_Paper_Cream':         ('#E8DFC8', 0.90, 0.0, {}),
    'M_Snow':                ('#E9EEF2', 0.70, 0.0, {}),
    'M_Creature_Skin':       ('#3A3430', 0.60, 0.0, {}),
    'M_Creature_Bone':       ('#CFC4B0', 0.50, 0.0, {}),
}

def make_material(name):
    mat = bpy.data.materials.get(name)
    if mat:
        return mat
    hexc, rough, metal, extra = MATS[name]
    col = srgb(hexc)
    mat = bpy.data.materials.new(name)
    try:
        mat.use_nodes = True
    except Exception:
        pass
    nt = mat.node_tree
    bsdf = next(n for n in nt.nodes if n.type == 'BSDF_PRINCIPLED')
    bsdf.inputs['Base Color'].default_value = (*col, 1.0)
    bsdf.inputs['Roughness'].default_value = rough
    bsdf.inputs['Metallic'].default_value = metal
    mat.diffuse_color = (*col, 1.0)
    mat.roughness = rough
    mat.metallic = metal
    if 'emit' in extra:
        bsdf.inputs['Emission Color'].default_value = (*col, 1.0)
        bsdf.inputs['Emission Strength'].default_value = extra['emit']
    if 'alpha' in extra:
        bsdf.inputs['Alpha'].default_value = extra['alpha']
        try:
            mat.surface_render_method = 'BLENDED'
        except Exception:
            pass
    if 'tex' in extra:
        p = os.path.join(TEX_DIR, extra['tex'])
        if os.path.exists(p):
            img = bpy.data.images.load(p, check_existing=True)
            tn = nt.nodes.new('ShaderNodeTexImage')
            tn.image = img
            tn.location = (-400, 200)
            nt.links.new(tn.outputs['Color'], bsdf.inputs['Base Color'])
    return mat

# ---------------------------------------------------------------- textures (original patterns)
def save_png(name, rgb):
    import numpy as np
    h, w, _ = rgb.shape
    img = bpy.data.images.get(name) or bpy.data.images.new(name, w, h, alpha=False)
    if img.size[0] != w:
        img.scale(w, h)
    rgba = np.ones((h, w, 4), dtype=np.float32)
    rgba[..., :3] = np.clip(rgb, 0, 1)
    img.pixels.foreach_set(rgba.ravel())
    os.makedirs(TEX_DIR, exist_ok=True)
    img.filepath_raw = os.path.join(TEX_DIR, name + '.png')
    img.file_format = 'PNG'
    img.save()
    return img

def hexarr(h):
    import numpy as np
    h = h.lstrip('#')
    return np.array([int(h[i:i + 2], 16) / 255.0 for i in (0, 2, 4)], dtype=np.float32)

def make_textures(size=1024):
    """Two original seamless 1 m tiles: a geometric carpet and a striped wallpaper."""
    import numpy as np
    rng = np.random.default_rng(1974)
    v, u = np.mgrid[0:size, 0:size].astype(np.float32) / size
    # --- carpet: 4x4 cells of octagons with lozenges between them
    cells = 4
    x = (u * cells) % 1.0 - 0.5
    y = (v * cells) % 1.0 - 0.5
    ax, ay = np.abs(x), np.abs(y)
    octd = np.maximum(np.maximum(ax, ay), (ax + ay) / 1.38)   # octagon "radius"
    img = np.zeros((size, size, 3), np.float32)
    img[:] = hexarr('#6E1F2A')                                # burgundy field
    img[octd > 0.47] = hexarr('#2F4A35')                      # forest-green lozenges between octagons
    img[(octd > 0.40) & (octd <= 0.47)] = hexarr('#C9962B')   # mustard outline
    img[(octd > 0.30) & (octd <= 0.33)] = hexarr('#4A1218')   # oxblood inner ring
    dia = ax + ay
    img[dia < 0.10] = hexarr('#B5762A')                       # ochre centre diamond
    img[(dia >= 0.10) & (dia < 0.12)] = hexarr('#4A1218')
    # corner lozenge centre dots (cell corners)
    cx, cy = 0.5 - ax, 0.5 - ay
    img[(cx + cy) < 0.07] = hexarr('#C9962B')
    pile = rng.normal(1.0, 0.05, (size, size, 1)).astype(np.float32)
    img *= np.clip(pile, 0.85, 1.12)
    save_png('T_Carpet_Geometric_1K', img)
    # --- wallpaper: cream ground, paired ochre pinstripes every 25 cm, small diamond motif
    img = np.zeros((size, size, 3), np.float32)
    img[:] = hexarr('#E3D6B8')
    sx = (u * 4) % 1.0
    stripe = (np.abs(sx - 0.04) < 0.008) | (np.abs(sx - 0.08) < 0.008)
    img[stripe] = hexarr('#B5762A')
    band = (sx > 0.12) & (sx < 0.88)
    mx = (sx - 0.5) / 0.76 * 2.0                   # -1..1 across the band
    my = ((v * 8) % 1.0) - 0.5
    mot = (np.abs(mx) * 0.38 + np.abs(my)) < 0.12
    img[band & mot] = hexarr('#C9962B') * 0.95
    mot2 = (np.abs(mx) * 0.38 + np.abs(my)) < 0.05
    img[band & mot2] = hexarr('#6E1F2A')
    fade = rng.normal(1.0, 0.025, (size, size, 1)).astype(np.float32)
    img *= np.clip(fade, 0.92, 1.06)
    save_png('T_Wallpaper_Pattern_1K', img)

# ---------------------------------------------------------------- mesh builder
def Tr(x, y, z):
    return Matrix.Translation((x, y, z))

def Rx(d): return Matrix.Rotation(math.radians(d), 4, 'X')
def Ry(d): return Matrix.Rotation(math.radians(d), 4, 'Y')
def Rz(d): return Matrix.Rotation(math.radians(d), 4, 'Z')

def align_z(d):
    d = Vector(d).normalized()
    return Vector((0, 0, 1)).rotation_difference(d).to_matrix().to_4x4()


class MB:
    """Accumulates parts into one bmesh with material slots and box-projected UVs."""

    def __init__(self):
        self.bm = bmesh.new()
        self.uv = self.bm.loops.layers.uv.new('UVMap')
        self.mats = []
        self._before = None
        self._cache = None

    def mi(self, m):
        if m not in self.mats:
            self.mats.append(m)
        return self.mats.index(m)

    def begin(self):
        self._before = set(self.bm.faces)
        self._cache = {}

    def end(self, mat, smooth=False, fit=False, merge=False, axis=None):
        bm = self.bm
        new = [f for f in bm.faces if f not in self._before]
        if merge and new:
            vs = list({v for f in new for v in f.verts})
            bmesh.ops.remove_doubles(bm, verts=vs, dist=1e-5)
            new = [f for f in bm.faces if f not in self._before]
        if new:
            bmesh.ops.recalc_face_normals(bm, faces=new)
        idx = self.mi(mat)
        for f in new:
            f.material_index = idx
            f.normal_update()
            if axis is not None:          # smooth only faces roughly perpendicular to axis
                f.smooth = abs(f.normal.dot(Vector(axis))) < 0.7
            else:
                f.smooth = smooth
        self._uv(new, fit)
        self._before = None
        return new

    def _uv(self, faces, fit):
        for f in faces:
            n = f.normal
            a = max(range(3), key=lambda i: abs(n[i]))
            pts = []
            for l in f.loops:
                c = l.vert.co
                if a == 0:
                    uv = (c.y if n.x > 0 else -c.y, c.z)
                elif a == 1:
                    uv = (-c.x if n.y > 0 else c.x, c.z)
                else:
                    uv = (c.x, c.y if n.z > 0 else -c.y)
                pts.append(uv)
            if fit:
                us = [p[0] for p in pts]; vs = [p[1] for p in pts]
                du = (max(us) - min(us)) or 1.0; dv = (max(vs) - min(vs)) or 1.0
                pts = [((p[0] - min(us)) / du, (p[1] - min(vs)) / dv) for p in pts]
            for l, p in zip(f.loops, pts):
                l[self.uv].uv = p

    # -- primitives ------------------------------------------------------
    def box(self, a, b, mat, bevel=0.0, segs=1, M=None, smooth=False, fit=False):
        mn = Vector([min(a[i], b[i]) for i in range(3)])
        mx = Vector([max(a[i], b[i]) for i in range(3)])
        size = mx - mn
        cen = (mn + mx) / 2
        T = Matrix.Translation(cen) @ Matrix.Diagonal(Vector((size.x, size.y, size.z, 1.0)))
        if M is not None:
            T = M @ T
        self.begin()
        r = bmesh.ops.create_cube(self.bm, size=1.0, matrix=T)
        if bevel > 0:
            es = list({e for v in r['verts'] for e in v.link_edges})
            bmesh.ops.bevel(self.bm, geom=es, offset=bevel, segments=segs, profile=0.5,
                            affect='EDGES', clamp_overlap=True)
        return self.end(mat, smooth=smooth, fit=fit)

    def vert(self, co):
        key = tuple(round(c, 5) for c in co)
        v = self._cache.get(key)
        if v is None:
            v = self.bm.verts.new(co)
            self._cache[key] = v
        return v

    def face(self, pts):
        vs = []
        for p in pts:
            v = self.vert(p)
            if not vs or vs[-1] is not v:
                vs.append(v)
        if len(vs) > 1 and vs[0] is vs[-1]:
            vs.pop()
        if len(vs) >= 3 and len(set(vs)) == len(vs):
            try:
                return self.bm.faces.new(vs)
            except ValueError:
                return None

    def lathe(self, prof, mat, segs=16, M=None, smooth=True, closed=True):
        """Revolve (r, z) profile around local Z. Closed loop -> solid."""
        M = M or Matrix()
        self.begin()
        rings = []
        for r, z in prof:
            ring = []
            for j in range(segs):
                t = 2 * math.pi * j / segs
                ring.append(tuple(M @ Vector((r * math.cos(t), r * math.sin(t), z))))
            rings.append(ring)
        n = len(prof)
        rng_ = range(n) if closed else range(n - 1)
        for i in rng_:
            A, B = rings[i], rings[(i + 1) % n]
            for j in range(segs):
                k = (j + 1) % segs
                self.face([A[j], A[k], B[k], B[j]])
        new = self.end(mat, smooth=False)
        # smooth faces whose normal isn't parallel to the lathe axis (keeps caps crisp)
        ax = (M.to_3x3() @ Vector((0, 0, 1))).normalized()
        for f in new:
            f.smooth = smooth and abs(f.normal.dot(ax)) < 0.85
        return new

    def cyl(self, r, z0, z1, mat, segs=12, M=None, r2=None):
        r2 = r if r2 is None else r2
        return self.lathe([(0, z0), (r, z0), (r2, z1), (0, z1)], mat, segs, M)

    def tube(self, p0, p1, r, mat, segs=8):
        p0, p1 = Vector(p0), Vector(p1)
        d = p1 - p0
        M = Matrix.Translation(p0) @ align_z(d)
        return self.cyl(r, 0, d.length, mat, segs, M)

    def sphere(self, c, r, mat, u=10, v=6, M=None, sz=1.0):
        prof = [(0, -r * sz)]
        for i in range(1, v):
            a = -math.pi / 2 + math.pi * i / v
            prof.append((r * math.cos(a), r * math.sin(a) * sz))
        prof.append((0, r * sz))
        M = (M or Matrix()) @ Matrix.Translation(c)
        return self.lathe(prof, mat, u, M, closed=True)

    def prism_x(self, pts, x0, x1, mat, M=None):
        """Extrude a (y, z) polygon along X."""
        M = M or Matrix()
        self.begin()
        A = [tuple(M @ Vector((x0, y, z))) for y, z in pts]
        B = [tuple(M @ Vector((x1, y, z))) for y, z in pts]
        self.face(A)
        self.face(list(reversed(B)))
        n = len(pts)
        for i in range(n):
            k = (i + 1) % n
            self.face([A[i], B[i], B[k], A[k]])
        return self.end(mat)

    def hull(self, pts, mat, M=None):
        M = M or Matrix()
        self.begin()
        uniq = list({tuple(round(c, 5) for c in (M @ Vector(p))): None for p in pts})
        vs = [self.bm.verts.new(p) for p in uniq]
        r = bmesh.ops.convex_hull(self.bm, input=vs)
        rm = list({g for g in r.get('geom_interior', []) + r.get('geom_unused', []) if isinstance(g, bmesh.types.BMVert)})
        if rm:
            bmesh.ops.delete(self.bm, geom=rm, context='VERTS')
        return self.end(mat)

    def mirror_x(self):
        for v in self.bm.verts:
            v.co.x = -v.co.x
        bmesh.ops.reverse_faces(self.bm, faces=list(self.bm.faces), flip_multires=False)


# ---------------------------------------------------------------- scene objects
ASSETS = []   # dicts: name, category, use, pivot, obj, ucx, notes

def coll(name, parent=None):
    c = bpy.data.collections.get(name)
    if not c:
        c = bpy.data.collections.new(name)
        (parent or bpy.context.scene.collection).children.link(c)
    return c

def finish(name, b, category, use, pivot, ucx_boxes=(), ucx_hulls=(), notes=''):
    bm = b.bm
    ngons = [f for f in bm.faces if len(f.verts) > 4]
    if ngons:
        bmesh.ops.triangulate(bm, faces=ngons, quad_method='BEAUTY', ngon_method='BEAUTY')
    me = bpy.data.meshes.new(name)
    bm.to_mesh(me)
    bm.free()
    for m in b.mats:
        me.materials.append(make_material(m))
    root = coll('KAMRA_Assets')
    c = coll('A_' + name, coll('CAT_' + category, root))
    ob = bpy.data.objects.new(name, me)
    c.objects.link(ob)
    ucx = []
    hulls = [[(x, y, z) for x in (a[0], bb[0]) for y in (a[1], bb[1]) for z in (a[2], bb[2])]
             for a, bb in ucx_boxes] + [list(h) for h in ucx_hulls]
    for i, pts in enumerate(hulls):
        cb = MB()
        cb.hull(pts, 'M_Plaster_Cream')
        cme = bpy.data.meshes.new('UCX_%s_%02d' % (name, i))
        cb.bm.to_mesh(cme)
        cb.bm.free()
        co = bpy.data.objects.new(cme.name, cme)
        co.display_type = 'WIRE'
        co.hide_render = True
        c.objects.link(co)
        ucx.append(co)
    tris = sum(len(p.vertices) - 2 for p in me.polygons)
    dims = [max(v.co[i] for v in me.vertices) - min(v.co[i] for v in me.vertices) for i in range(3)]
    ob['kamra_category'] = category
    ob['kamra_use'] = use
    ob['kamra_pivot'] = pivot
    ob['kamra_notes'] = notes
    ob['kamra_tris'] = tris
    ASSETS.append(dict(name=name, category=category, use=use, pivot=pivot, obj=ob, ucx=ucx,
                       tris=tris, dims=dims, notes=notes, mats=list(b.mats)))
    return ob

# ================================================================= GREYBOX KIT
WALL_T = 0.2

def wall(name, W, H, openings, use, notes=''):
    """Clean wall slab with rectangular openings [(x0,x1,z0,z1)]; front face at y=-T."""
    T = WALL_T
    xs = sorted({0.0, W} | {o[0] for o in openings} | {o[1] for o in openings})
    zs = sorted({0.0, H} | {o[2] for o in openings} | {o[3] for o in openings})
    nx, nz = len(xs) - 1, len(zs) - 1

    def solid(i, k):
        if i < 0 or k < 0 or i >= nx or k >= nz:
            return False
        cx, cz = (xs[i] + xs[i + 1]) / 2, (zs[k] + zs[k + 1]) / 2
        return not any(o[0] < cx < o[1] and o[2] < cz < o[3] for o in openings)

    b = MB()
    b.begin()
    for i in range(nx):
        for k in range(nz):
            if not solid(i, k):
                continue
            x0, x1, z0, z1 = xs[i], xs[i + 1], zs[k], zs[k + 1]
            b.face([(x0, -T, z0), (x1, -T, z0), (x1, -T, z1), (x0, -T, z1)])
            b.face([(x0, 0, z0), (x0, 0, z1), (x1, 0, z1), (x1, 0, z0)])
            if not solid(i - 1, k): b.face([(x0, -T, z0), (x0, -T, z1), (x0, 0, z1), (x0, 0, z0)])
            if not solid(i + 1, k): b.face([(x1, -T, z0), (x1, 0, z0), (x1, 0, z1), (x1, -T, z1)])
            if not solid(i, k - 1): b.face([(x0, -T, z0), (x0, 0, z0), (x1, 0, z0), (x1, -T, z0)])
            if not solid(i, k + 1): b.face([(x0, -T, z1), (x1, -T, z1), (x1, 0, z1), (x0, 0, z1)])
    b.end('M_Wallpaper_Cream')
    boxes = []
    for i in range(nx):
        k = 0
        while k < nz:
            if solid(i, k):
                k0 = k
                while k < nz and solid(i, k):
                    k += 1
                boxes.append(((xs[i], -T, zs[k0]), (xs[i + 1], 0, zs[k])))
            else:
                k += 1
    return finish(name, b, 'Greybox', use, 'bottom-left-back corner (wall back plane at y=0, room face at y=-0.2)',
                  ucx_boxes=boxes, notes=notes)


def slab(name, W, D, top_at_zero, mat, use):
    b = MB()
    z0, z1 = (-0.1, 0.0) if top_at_zero else (0.0, 0.1)
    b.box((0, -D, z0), (W, 0, z1), mat)
    piv = 'top surface, left-back corner' if top_at_zero else 'bottom (visible) surface, left-back corner'
    return finish(name, b, 'Greybox', use, piv, ucx_boxes=[((0, -D, z0), (W, 0, z1))])


def door_frame(name, w, h, use):
    """Lining + architraves for a w x h opening; pivot = opening bottom-left on wall back plane."""
    T, L, A, P = WALL_T, 0.02, 0.08, 0.02
    m = 'M_Wood_Walnut'
    b = MB()
    b.box((0, -T, 0), (L, 0, h), m)
    b.box((w - L, -T, 0), (w, 0, h), m)
    b.box((L, -T, h - L), (w - L, 0, h), m)
    for y0, y1 in ((-T - P, -T), (0, P)):
        b.box((-A, y0, 0), (L, y1, h + A), m, bevel=0.004)
        b.box((w - L, y0, 0), (w + A, y1, h + A), m, bevel=0.004)
        b.box((L, y0, h - L), (w - L, y1, h + A), m, bevel=0.004)
    # door stop strip
    s0, s1 = -0.07, -0.055
    b.box((L, s0, 0), (L + 0.015, s1, h - L - 0.015), m)
    b.box((w - L - 0.015, s0, 0), (w - L, s1, h - L - 0.015), m)
    b.box((L, s0, h - L - 0.015), (w - L, s1, h - L), m)
    boxes = [((-A, -T - P, 0), (L, P, h + A)), ((w - L, -T - P, 0), (w + A, P, h + A)),
             ((L, -T - P, h - L), (w - L, P, h + A))]
    return finish(name, b, 'Greybox', use, 'opening bottom-left corner on wall back plane (y=0)',
                  ucx_boxes=boxes,
                  notes='Clear opening %.2f x %.2f m. Place the leaf at frame-local (0.0225, -0.07, 0).' % (w - 2 * L, h - L))


def door_leaf(name, w, h, t, use, glazed=False):
    b = MB()
    wd, br = 'M_Wood_Walnut', 'M_Brass'
    if not glazed:
        b.box((0, -t, 0), (w, 0, h), wd)
        for yy in ((-t - 0.008, -t), (0, 0.008)):
            b.box((0.15, yy[0], 1.25), (w - 0.15, yy[1], 2.0), wd, bevel=0.004)
            b.box((0.15, yy[0], 0.25), (w - 0.15, yy[1], 1.08), wd, bevel=0.004)
        b.box((0.05, -t - 0.002, 0.02), (w - 0.05, -t, 0.20), br)           # kick plate
        hx, hz = w - 0.09, 1.0
        for side in (-1, 1):
            y0 = -t if side < 0 else 0.0
            b.cyl(0.03, 0, 0.008, br, 16, Tr(hx, y0, hz) @ Rx(-90 * side))
            b.cyl(0.008, 0, 0.05, br, 8, Tr(hx, y0, hz) @ Rx(-90 * side))
            b.sphere((0, 0, 0.065), 0.026, br, 12, 8, Tr(hx, y0, hz) @ Rx(-90 * side))
        b.cyl(0.012, -0.004, t + 0.004, br, 12, Tr(w / 2, 0, 1.55) @ Rx(90))  # peephole
        notes = 'Panelled walnut leaf, brass knobs both sides, peephole, kick plate. Hinge on the left edge.'
    else:
        s, g = 0.14, 'M_Glass_Frosted'
        b.box((0, -t, 0), (s, 0, h), wd)
        b.box((w - s, -t, 0), (w, 0, h), wd)
        b.box((s, -t, 0), (w - s, 0, 0.40), wd)
        b.box((s, -t, h - 0.20), (w - s, 0, h), wd)
        b.box((s, -t * 0.6, 0.40), (w - s, -t * 0.4, h - 0.20), g)
        for side in (-1, 1):
            yy = (-t - 0.06) if side < 0 else 0.06
            b.tube((0.22, yy, 1.05), (w - 0.18, yy, 1.05), 0.016, br, 12)
            for xx in (0.26, w - 0.22):
                b.tube((xx, -t if side < 0 else 0, 1.05), (xx, yy, 1.05), 0.01, br, 8)
        b.box((s, -t - 0.002, 0.02), (w - s, -t, 0.38), br)
        notes = 'Entrance leaf with frosted glass and brass push bars. Hinge on the left edge.'
    return finish(name, b, 'Greybox', use, 'hinge axis: left-back edge, bottom', ucx_boxes=[((0, -t, 0), (w, 0, h))],
                  notes=notes)


def build_kit():
    wall('SM_Wall_4x3_Plain', 4, 3, [], 'Generic interior/exterior wall run')
    wall('SM_Wall_2x3_Plain', 2, 3, [], 'Half-length wall filler')
    wall('SM_Wall_4x3_Door', 4, 3, [(1.5, 2.5, 0, 2.2)], 'Corridor/guest-room wall with a 1 x 2.2 m door opening')
    wall('SM_Wall_4x3_DoubleDoor', 4, 3, [(1.0, 3.0, 0, 2.5)], 'Hotel entrance wall, 2 x 2.5 m opening')
    wall('SM_Wall_4x3_Window', 4, 3, [(1.0, 3.0, 1.0, 2.5)], 'Wall with a 2 x 1.5 m window, sill at 1 m')
    slab('SM_Floor_4x4', 4, 4, True, 'M_Carpet_Burgundy', 'Floor tile (lobby/room)')
    slab('SM_Floor_2x2', 2, 2, True, 'M_Carpet_Burgundy', 'Floor tile (corridor)')
    slab('SM_Ceiling_4x4', 4, 4, False, 'M_Plaster_Cream', 'Ceiling tile, place at z=3 m')
    b = MB()
    b.box((0, -WALL_T, 0), (WALL_T, 0, 3), 'M_Wallpaper_Cream')
    finish('SM_Wall_Corner', b, 'Greybox', 'Outer-corner filler where two walls meet', 'bottom-left-back corner',
           ucx_boxes=[((0, -WALL_T, 0), (WALL_T, 0, 3))])
    door_frame('SM_DoorFrame_1x2p2', 1.0, 2.2, 'Frame for SM_Wall_4x3_Door opening (place at wall x=1.5)')
    door_frame('SM_DoorFrame_2x2p5', 2.0, 2.5, 'Frame for SM_Wall_4x3_DoubleDoor opening (place at wall x=1.0)')
    door_leaf('SM_Door_Leaf', 0.955, 2.175, 0.045, 'Guest-room door leaf (animate yaw about pivot)')
    door_leaf('SM_Door_Leaf_Entrance', 0.975, 2.475, 0.055, 'Entrance double-door leaf (use two, mirror one)', glazed=True)
    # window frame for the 2 x 1.5 opening
    b = MB()
    wd, g = 'M_Wood_Walnut', 'M_Glass_Frosted'
    W, H, L = 2.0, 1.5, 0.03
    b.box((0, -WALL_T, 0), (L, 0, H), wd); b.box((W - L, -WALL_T, 0), (W, 0, H), wd)
    b.box((L, -WALL_T, 0), (W - L, 0, L), wd); b.box((L, -WALL_T, H - L), (W - L, 0, H), wd)
    y0, y1 = -0.13, -0.07
    b.box((W / 2 - 0.03, y0, L), (W / 2 + 0.03, y1, H - L), wd)
    b.box((L, y0, 1.0), (W - L, y1, 1.06), wd)
    b.box((L, -0.105, L), (W - L, -0.095, H - L), g)
    b.box((-0.06, -0.26, -0.03), (W + 0.06, -0.2, 0.0), wd, bevel=0.006)
    finish('SM_WindowFrame_2x1p5', b, 'Greybox', 'Frame, mullions, glass and sill for SM_Wall_4x3_Window (place at wall (1, 0, 1))',
           'opening bottom-left corner on wall back plane (y=0)', ucx_boxes=[((0, -WALL_T, 0), (W, 0, H))])
    # stair: 20 x (0.15 rise, 0.25 run) = 3 m over 5 m, 1.5 m wide, rising toward +Y (back)
    b = MB(); b.begin()
    n, R, G, Wd = 20, 0.15, 0.25, 1.5
    for i in range(n):
        ya, yb = -5 + i * G, -5 + (i + 1) * G
        zt, zp = (i + 1) * R, i * R
        b.face([(0, ya, zt), (Wd, ya, zt), (Wd, yb, zt), (0, yb, zt)])            # tread
        b.face([(0, ya, zp), (Wd, ya, zp), (Wd, ya, zt), (0, ya, zt)])            # riser
        b.face([(0, ya, 0), (0, yb, 0), (Wd, yb, 0), (Wd, ya, 0)])                # bottom
        b.face([(0, ya, 0), (0, ya, zp), (0, ya, zt), (0, yb, zt), (0, yb, 0)])   # left side
        b.face([(Wd, ya, 0), (Wd, yb, 0), (Wd, yb, zt), (Wd, ya, zt), (Wd, ya, zp)])
    b.face([(0, 0, 0), (Wd, 0, 0), (Wd, 0, 3), (0, 0, 3)])
    b.end('M_Wood_Walnut')
    finish('SM_Stair_1p5x5', b, 'Greybox', 'One-storey straight stair (3 m rise)', 'bottom-left-back corner (top landing edge at y=0)',
           ucx_hulls=[[(x, y, z) for x in (0, Wd) for (y, z) in ((-5, 0), (-5, 0.15), (-0.25, 3), (0, 3), (0, 0))]],
           notes='20 steps, 150 mm rise / 250 mm going. Collision is a smooth ramp.')
    # column
    b = MB()
    b.box((0, -0.5, 0), (0.5, 0, 0.15), 'M_Wood_WalnutDark', bevel=0.01)
    b.cyl(0.17, 0.15, 2.8, 'M_Marble_Cream', 20, Tr(0.25, -0.25, 0))
    for z in (0.15, 2.77):
        b.cyl(0.185, z, z + 0.03, 'M_Brass', 20, Tr(0.25, -0.25, 0))
    b.box((0, -0.5, 2.8), (0.5, 0, 3.0), 'M_Plaster_Cream', bevel=0.01)
    finish('SM_Column_Round', b, 'Greybox', 'Lobby column, marble shaft with brass rings', 'bottom-left-back corner of 0.5 m footprint',
           ucx_boxes=[((0, -0.5, 0), (0.5, 0, 3))])
    # trims (no collision)
    base = [(0, 0), (-0.02, 0), (-0.02, 0.11), (-0.012, 0.13), (-0.006, 0.15), (0, 0.15)]
    for L_, nm in ((4.0, 'SM_Trim_Baseboard_4m'), (1.5, 'SM_Trim_Baseboard_1p5m')):
        b = MB(); b.prism_x(base, 0, L_, 'M_Wood_WalnutDark')
        finish(nm, b, 'Greybox', 'Baseboard, place on wall room face', 'bottom-left-back (against wall)',
               notes='No collision (decorative trim).')
    crown = [(0, 0), (0, -0.14), (-0.02, -0.14), (-0.02, -0.12), (-0.05, -0.12), (-0.12, -0.05), (-0.12, -0.02), (-0.14, -0.02), (-0.14, 0)]
    b = MB(); b.prism_x(crown, 0, 4.0, 'M_Plaster_Cream')
    finish('SM_Trim_Crown_4m', b, 'Greybox', 'Crown moulding at wall/ceiling join', 'top-left-back (place at ceiling height)',
           notes='No collision (decorative trim).')


# ================================================================= PROPS
WD, WDK, BR = 'M_Wood_Walnut', 'M_Wood_WalnutDark', 'M_Brass'
FLOOR_PIVOT = 'bottom-left-back corner (back against wall at y=0)'


def reception_desk():
    b = MB()
    b.box((0, -0.80, 0.08), (3.0, -0.74, 1.05), WD)                       # front panel
    b.box((0, -0.80, 0.08), (0.06, 0, 1.05), WD)                          # end panels
    b.box((2.94, -0.80, 0.08), (3.0, 0, 1.05), WD)
    b.box((0.02, -0.78, 0), (2.98, -0.05, 0.08), WDK)                     # plinth
    b.box((0.02, -0.782, 0.0), (2.98, -0.78, 0.08), BR)                   # brass kick strip
    b.box((-0.03, -0.86, 1.05), (3.03, -0.50, 1.09), 'M_Marble_Cream', bevel=0.006)   # guest ledge
    b.box((-0.01, -0.815, 0.99), (3.01, -0.80, 1.03), BR)                 # brass band
    for i in range(1, 6):                                                 # brass pinstripes
        x = i * 0.5
        b.box((x - 0.01, -0.81, 0.12), (x + 0.01, -0.80, 0.97), BR)
    b.box((0.06, -0.74, 0.72), (2.94, 0, 0.75), WD)                       # staff work surface
    b.box((0.06, -0.74, 0.30), (2.94, -0.40, 0.32), WD)                   # under-shelf
    b.box((-0.03, -0.505, 1.05), (3.03, -0.50, 1.10), BR)                 # brass back lip of ledge
    finish('SM_ReceptionDesk', b, 'Furniture', 'Lobby reception counter (guests at -Y, staff side at +Y)', FLOOR_PIVOT,
           ucx_boxes=[((0, -0.86, 0), (3.0, -0.50, 1.10)), ((0, -0.5, 0), (0.06, 0, 1.05)),
                      ((2.94, -0.5, 0), (3.0, 0, 1.05)), ((0.06, -0.5, 0.72), (2.94, 0, 0.75))],
           notes='Hollow behind the counter so the player can walk round it.')


def key_cubby():
    b = MB()
    W, D, H, cols, rows, t = 1.5, 0.25, 1.2, 6, 5, 0.012
    b.box((0, -0.012, 0), (W, 0, H), WDK)
    b.box((0, -D, 0), (0.02, 0, H), WD); b.box((W - 0.02, -D, 0), (W, 0, H), WD)
    b.box((0, -D, 0), (W, 0, 0.02), WD); b.box((0, -D, H - 0.02), (W, 0, H), WD)
    b.box((-0.02, -D - 0.02, H), (W + 0.02, 0, H + 0.04), WDK, bevel=0.006)
    cw, ch = (W - 0.04) / cols, (H - 0.04) / rows
    for i in range(1, cols):
        x = 0.02 + i * cw
        b.box((x - t / 2, -D + 0.005, 0.02), (x + t / 2, -0.012, H - 0.02), WD)
    for j in range(1, rows):
        z = 0.02 + j * ch
        b.box((0.02, -D + 0.005, z - t / 2), (W - 0.02, -0.012, z + t / 2), WD)
    rnd = random.Random(312)
    for j in range(rows):
        for i in range(cols):
            cx, zb = 0.02 + (i + 0.5) * cw, 0.02 + j * ch
            b.box((cx - 0.035, -0.0145, zb + 0.015), (cx + 0.035, -0.012, zb + 0.045), BR)
            if rnd.random() < 0.6 and not (j == rows - 1 and i == 2):   # one empty hook is Room 312's
                zt = zb + ch - 0.03
                b.tube((cx, -0.012, zt), (cx, -0.035, zt), 0.003, BR, 6)
                b.cyl(0.0025, zt - 0.06, zt - 0.005, BR, 6, Tr(cx, -0.03, 0))
                b.box((-0.017, -0.004, -0.017), (0.017, 0.004, 0.017), 'M_Enamel_Burgundy',
                      M=Tr(cx, -0.03, zt - 0.085) @ Ry(45))
    finish('SM_KeyCubbyWall', b, 'Furniture', 'Wall-mounted pigeonhole key rack behind reception (mount ~1.0 m up)',
           'bottom-left-back corner', ucx_boxes=[((0, -D - 0.02, 0), (W, 0, H + 0.04))],
           notes='6 x 5 cells with brass number plates and diamond key fobs; the top-row third hook is left empty.')


def desk_bell():
    b = MB()
    b.lathe([(0, 0), (0.05, 0), (0.05, 0.012), (0.046, 0.016), (0, 0.016)], WD, 24)
    prof = [(0, 0.016), (0.046, 0.016)]
    for i in range(1, 8):
        a = math.pi / 2 * i / 8
        prof.append((0.046 * math.cos(a), 0.016 + 0.042 * math.sin(a)))
    prof.append((0, 0.058))
    b.lathe(prof, BR, 24)
    b.cyl(0.005, 0.055, 0.072, BR, 8)
    b.sphere((0, 0, 0.078), 0.009, BR, 10, 6)
    finish('SM_DeskBell', b, 'Props', 'Reception counter bell', 'bottom centre', ucx_boxes=[((-0.05, -0.05, 0), (0.05, 0.05, 0.088))])


def rotary_phone():
    b = MB()
    body = [(-0.12, 0.0), (0.12, 0.0), (0.12, 0.02), (0.08, 0.09), (-0.03, 0.09), (-0.12, 0.02)]
    b.prism_x(body, -0.11, 0.11, 'M_Bakelite_Oxblood')
    C = Vector((0, -0.075, 0.055)) + Vector((0, -0.07, 0.09)).normalized() * 0.001
    M = Tr(*C) @ align_z((0, -0.07, 0.09))
    b.cyl(0.048, 0, 0.004, 'M_Plastic_Ivory', 24, M)
    for k in range(10):
        a = math.radians(60 + k * 27)
        b.cyl(0.0075, 0.004, 0.008, 'M_Plastic_Black', 8, M @ Tr(0.034 * math.cos(a), 0.034 * math.sin(a), 0))
    b.cyl(0.017, 0.004, 0.009, BR, 16, M)
    b.box((0.028, -0.004, 0.004), (0.046, 0.004, 0.012), BR, M=M @ Rz(-20))
    for x in (-0.075, 0.075):
        b.box((x - 0.012, 0.0, 0.09), (x + 0.012, 0.05, 0.115), 'M_Bakelite_Oxblood', bevel=0.004)
    b.box((-0.09, 0.012, 0.115), (0.09, 0.040, 0.135), 'M_Bakelite_Oxblood', bevel=0.006)
    for x in (-0.1, 0.1):
        b.cyl(0.028, 0.10, 0.135, 'M_Bakelite_Oxblood', 16, Tr(x, 0.026, 0), r2=0.024)
    pts = [(-0.125, 0.026, 0.11), (-0.15, 0.03, 0.07), (-0.14, 0.06, 0.03), (-0.11, 0.08, 0.02)]
    for p0, p1 in zip(pts, pts[1:]):
        b.tube(p0, p1, 0.004, 'M_Plastic_Black', 6)
    finish('SM_RotaryPhone', b, 'Props', 'Reception / guest-room desk phone (original design)', 'bottom centre',
           ucx_boxes=[((-0.11, -0.12, 0), (0.11, 0.12, 0.14))])


def luggage_cart():
    b = MB()
    L, Wd = 1.1, 0.6
    b.box((0.02, -Wd + 0.02, 0.18), (L - 0.02, -0.02, 0.23), WDK)
    b.box((0.04, -Wd + 0.04, 0.23), (L - 0.04, -0.04, 0.24), 'M_Carpet_Burgundy')
    c = [(0.01, -0.01), (L - 0.01, -0.01), (L - 0.01, -Wd + 0.01), (0.01, -Wd + 0.01)]
    for p0, p1 in zip(c, c[1:] + c[:1]):
        b.tube((p0[0], p0[1], 0.21), (p1[0], p1[1], 0.21), 0.012, BR, 8)
    for x in (0.03, L - 0.03):
        arc = []
        for i in range(7):
            a = math.pi * i / 6
            arc.append((x, -Wd / 2 + (Wd / 2 - 0.05) * math.cos(a), 1.6 + 0.25 * math.sin(a)))
        b.tube((x, -0.05, 0.21), arc[0], 0.016, BR, 10)
        b.tube((x, -Wd + 0.05, 0.21), arc[-1], 0.016, BR, 10)
        for p0, p1 in zip(arc, arc[1:]):
            b.tube(p0, p1, 0.016, BR, 10)
        b.tube((x, -0.05, 0.9), (x, -Wd + 0.05, 0.9), 0.01, BR, 8)
    b.tube((0.03, -Wd / 2, 1.85), (L - 0.03, -Wd / 2, 1.85), 0.016, BR, 10)
    for x in (0.12, L - 0.12):
        for y in (-0.06, -Wd + 0.06):
            b.box((x - 0.03, y - 0.03, 0.12), (x + 0.03, y + 0.03, 0.18), 'M_Rubber_Black')
            b.cyl(0.07, -0.02, 0.02, 'M_Rubber_Black', 16, Tr(x, y, 0.07) @ Rx(90))
            b.cyl(0.03, -0.022, 0.022, BR, 12, Tr(x, y, 0.07) @ Rx(90))
    finish('SM_LuggageCart', b, 'Furniture', 'Bell-desk luggage cart / pushable cover', FLOOR_PIVOT,
           ucx_boxes=[((0, -Wd, 0), (L, 0, 0.25)), ((0, -Wd, 0.25), (0.06, 0, 1.87)), ((L - 0.06, -Wd, 0.25), (L, 0, 1.87))])


def armchair():
    b = MB()
    F = 'M_Fabric_Mustard'
    for x in (0.04, 0.78):
        for y in (-0.81, -0.07):
            b.box((x, y, 0), (x + 0.04, y + 0.04, 0.12), WDK)
    b.box((0.0, -0.85, 0.12), (0.86, 0.0, 0.18), WD, bevel=0.01)
    b.box((0.10, -0.80, 0.18), (0.76, -0.10, 0.32), F, bevel=0.02, segs=2)
    b.box((0.11, -0.84, 0.32), (0.75, -0.18, 0.45), F, bevel=0.04, segs=3, smooth=True)
    b.box((0.0, -0.85, 0.18), (0.12, 0.0, 0.62), F, bevel=0.04, segs=3, smooth=True)
    b.box((0.74, -0.85, 0.18), (0.86, 0.0, 0.62), F, bevel=0.04, segs=3, smooth=True)
    b.box((0.10, -0.12, 0.18), (0.76, 0.0, 0.90), F, bevel=0.04, segs=3, smooth=True)
    b.box((0.13, -0.10, 0.0), (0.73, 0.0, 0.42), F, bevel=0.035, segs=3, smooth=True,
          M=Tr(0, -0.13, 0.44) @ Rx(-10))
    finish('SM_Armchair', b, 'Furniture', 'Lobby lounge armchair (mustard upholstery, walnut base)', FLOOR_PIVOT,
           ucx_boxes=[((0, -0.85, 0), (0.86, 0, 0.46)), ((0, -0.15, 0.46), (0.86, 0, 0.9))])


def wall_sconce():
    b = MB()
    b.lathe([(0, 0), (0.06, 0), (0.06, 0.01), (0.045, 0.016), (0, 0.016)], BR, 20, Rx(90))
    b.tube((0, -0.012, 0), (0, -0.1, -0.01), 0.008, BR, 8)
    b.tube((0, -0.1, -0.01), (0, -0.15, 0.05), 0.008, BR, 8)
    b.lathe([(0, 0), (0.018, 0), (0.032, 0.02), (0.028, 0.022), (0, 0.006)], BR, 16, Tr(0, -0.15, 0.05))
    b.cyl(0.011, 0.066, 0.14, 'M_Plastic_Ivory', 12, Tr(0, -0.15, 0))
    b.sphere((0, 0, 0.152), 0.014, 'M_Emissive_Bulb', 10, 6, Tr(0, -0.15, 0), sz=1.4)
    b.lathe([(0.10, 0.07), (0.07, 0.23), (0.066, 0.23), (0.096, 0.07)], 'M_Lampshade_Ivory', 24, Tr(0, -0.15, 0))
    for a in (0, 120, 240):
        t = math.radians(a)
        b.tube((0, -0.15, 0.13), (0.068 * math.cos(t), -0.15 + 0.068 * math.sin(t), 0.225), 0.002, BR, 4)
    finish('SM_WallSconce', b, 'Lighting', 'Corridor/lobby wall light (add a warm point light in UE ~(0,-15,15) cm)',
           'back centre of wall plate (wall plane y=0)', ucx_boxes=[((-0.1, -0.25, -0.03), (0.1, 0, 0.24))])


def chandelier():
    b = MB()
    b.lathe([(0, 0), (0.09, 0), (0.09, -0.012), (0.06, -0.05), (0.015, -0.06), (0, -0.06)], BR, 20)
    b.cyl(0.012, -0.55, -0.06, BR, 10)
    b.sphere((0, 0, -0.30), 0.03, BR, 12, 8)
    b.lathe([(0, -0.55), (0.03, -0.55), (0.07, -0.62), (0.09, -0.70), (0.07, -0.78), (0.03, -0.85),
             (0.015, -0.90), (0, -0.92)], BR, 20)
    b.sphere((0, 0, -0.96), 0.032, 'M_Glass_Frosted', 12, 8, sz=1.5)
    for k in range(8):
        a = 2 * math.pi * k / 8
        ca, sa = math.cos(a), math.sin(a)
        P = lambda r, z: (r * ca, r * sa, z)
        b.tube(P(0.07, -0.72), P(0.25, -0.75), 0.008, BR, 8)
        b.tube(P(0.25, -0.75), P(0.38, -0.72), 0.008, BR, 8)
        b.tube(P(0.38, -0.72), P(0.40, -0.63), 0.008, BR, 8)
        T = Tr(*P(0.40, -0.63))
        b.lathe([(0, 0), (0.02, 0), (0.042, 0.012), (0.038, 0.016), (0, 0.006)], BR, 16, T)
        b.cyl(0.012, 0.01, 0.10, 'M_Plastic_Ivory', 10, T)
        b.sphere((0, 0, 0.115), 0.014, 'M_Emissive_Bulb', 8, 6, T, sz=1.5)
        for off in (-0.2, 0.2):
            q = Vector((math.cos(a + off) * 0.43, math.sin(a + off) * 0.43, -0.70))
            b.hull([q + Vector(d) for d in ((0.012, 0, 0), (-0.012, 0, 0), (0, 0.012, 0), (0, -0.012, 0),
                                           (0, 0, 0.03), (0, 0, -0.04))], 'M_Glass_Frosted')
    finish('SM_Chandelier', b, 'Lighting', 'Lobby chandelier, 8 candle arms with glass drops', 'top centre (ceiling mount, hangs down -Z)',
           ucx_boxes=[((-0.45, -0.45, -1.0), (0.45, 0.45, 0))],
           notes='Diameter 0.9 m, drop 1.0 m. Add a warm point light at the body in UE.')


def guest_bed():
    b = MB()
    b.box((0, -0.06, 0), (1.5, 0, 1.15), WD, bevel=0.008)
    for i in range(6):
        x0 = 0.09 + i * 0.22
        b.box((x0, -0.11, 0.62), (x0 + 0.215, -0.06, 1.08), 'M_Velvet_Burgundy', bevel=0.02, segs=2, smooth=True)
    b.box((0, -2.1, 0), (1.5, -2.05, 0.55), WD, bevel=0.008)
    b.box((0.0, -2.05, 0.28), (0.04, -0.06, 0.42), WD)
    b.box((1.46, -2.05, 0.28), (1.5, -0.06, 0.42), WD)
    b.box((0.04, -2.05, 0.38), (1.46, -0.06, 0.42), WDK)
    b.box((0.05, -2.04, 0.42), (1.45, -0.10, 0.62), 'M_Linen_Ivory', bevel=0.04, segs=2, smooth=True)
    b.box((0.02, -2.06, 0.40), (1.48, -0.72, 0.645), 'M_Fabric_ForestGreen', bevel=0.03, segs=2, smooth=True)
    b.box((0.02, -0.80, 0.60), (1.48, -0.66, 0.66), 'M_Linen_Ivory', bevel=0.02, segs=2, smooth=True)
    for x0 in (0.12, 0.80):
        b.box((x0, -0.50, 0.61), (x0 + 0.58, -0.14, 0.75), 'M_Linen_Ivory', bevel=0.05, segs=3, smooth=True)
    finish('SM_GuestBed', b, 'Furniture', 'Guest-room double bed; 0.28 m clearance underneath for an under-bed hide',
           'bottom-left-back corner (headboard at y=0)',
           ucx_boxes=[((0, -0.11, 0), (1.5, 0, 1.15)), ((0, -2.1, 0), (1.5, -2.05, 0.55)),
                      ((0, -2.05, 0.28), (1.5, -0.11, 0.66))])


def nightstand():
    b = MB()
    b.box((0, -0.4, 0.08), (0.02, 0, 0.53), WD); b.box((0.48, -0.4, 0.08), (0.5, 0, 0.53), WD)
    b.box((0.02, -0.02, 0.08), (0.48, 0, 0.53), WD)
    b.box((-0.01, -0.41, 0.53), (0.51, 0, 0.56), WD, bevel=0.005)
    b.box((0.02, -0.4, 0.08), (0.48, -0.02, 0.10), WD)
    b.box((0.02, -0.4, 0.30), (0.48, -0.02, 0.32), WD)
    b.box((0.025, -0.405, 0.335), (0.475, -0.385, 0.52), WDK, bevel=0.004)
    b.box((0.03, -0.37, 0), (0.47, -0.03, 0.08), WDK)
    b.tube((0.2, -0.425, 0.43), (0.3, -0.425, 0.43), 0.006, BR, 8)
    for x in (0.2, 0.3):
        b.tube((x, -0.405, 0.43), (x, -0.425, 0.43), 0.005, BR, 6)
    finish('SM_Nightstand', b, 'Furniture', 'Guest-room bedside table (drawer + open shelf)', FLOOR_PIVOT,
           ucx_boxes=[((0, -0.41, 0), (0.5, 0, 0.56))])


WR_W, WR_D, WR_H = 1.3, 0.75, 2.22

def wardrobe():
    b = MB()
    W, D = WR_W, WR_D
    b.box((0, -D, 0), (0.025, 0, 2.17), WD); b.box((W - 0.025, -D, 0), (W, 0, 2.17), WD)
    b.box((0.025, -0.02, 0.1), (W - 0.025, 0, 2.17), WDK)
    b.box((-0.02, -D - 0.045, 2.17), (W + 0.02, 0, WR_H), WD, bevel=0.008)
    b.box((0.025, -D, 0.08), (W - 0.025, -0.02, 0.10), WD)
    b.box((0.025, -D + 0.01, 0), (W - 0.025, -0.03, 0.08), WDK)
    b.tube((0.03, -0.4, 1.85), (W - 0.03, -0.4, 1.85), 0.012, BR, 10)
    for x in (0.4, 0.55, 0.9):                                   # three bare hangers
        b.tube((x, -0.4, 1.86), (x, -0.4, 1.80), 0.003, BR, 6)
        b.tube((x, -0.6, 1.62), (x, -0.4, 1.80), 0.006, WD, 6)
        b.tube((x, -0.2, 1.62), (x, -0.4, 1.80), 0.006, WD, 6)
        b.tube((x, -0.6, 1.62), (x, -0.2, 1.62), 0.006, WD, 6)
    finish('SM_Wardrobe', b, 'Furniture', 'Guest-room wardrobe - player hiding spot (doors are separate meshes)', FLOOR_PIVOT,
           ucx_boxes=[((0, -D, 0), (0.025, 0, 2.17)), ((W - 0.025, -D, 0), (W, 0, 2.17)), ((0.025, -0.02, 0), (W - 0.025, 0, 2.17)),
                      ((-0.02, -D - 0.045, 2.17), (W + 0.02, 0, WR_H)), ((0.025, -D, 0), (W - 0.025, -0.02, 0.10))],
           notes='Interior 1.25 w x 0.73 d x 2.07 h m fits the template capsule (r 0.34, h 1.92). Doors: place at (0,-0.75,0.1) and (1.3,-0.75,0.1).')


def wardrobe_door(right):
    b = MB()
    w, h, t = 0.649, 2.07, 0.025
    b.box((0, -t, 0), (0.08, 0, h), WD); b.box((w - 0.08, -t, 0), (w, 0, h), WD)
    b.box((0.08, -t, 0), (w - 0.08, 0, 0.12), WD)
    b.box((0.08, -t, 0.95), (w - 0.08, 0, 1.05), WD)
    b.box((0.08, -t, h - 0.12), (w - 0.08, 0, h), WD)
    b.box((0.08, -0.018, 0.12), (w - 0.08, -0.007, 0.95), WDK)
    n = 15
    for i in range(n):
        z = 1.05 + (i + 0.5) * (h - 0.12 - 1.05) / n
        b.box((-0.244, -0.004, -0.024), (0.244, 0.004, 0.024), WD, M=Tr(w / 2, -t / 2, z) @ Rx(-40))
    b.sphere((0, 0, 0), 0.018, BR, 12, 8, Tr(w - 0.06, -t - 0.03, 1.0))
    b.tube((w - 0.06, -t, 1.0), (w - 0.06, -t - 0.02, 1.0), 0.006, BR, 8)
    if right:
        b.mirror_x()
    nm = 'SM_Wardrobe_Door_R' if right else 'SM_Wardrobe_Door_L'
    ex = (-w, 0) if right else (0, w)
    finish(nm, b, 'Furniture', 'Wardrobe %s door with louvred upper panel (player can peek out)' % ('right' if right else 'left'),
           'hinge axis (%s-back edge, bottom)' % ('right' if right else 'left'),
           ucx_boxes=[((ex[0], -t, 0), (ex[1], 0, h))])


def crib():
    b = MB()
    P = 'M_Paint_Cream'
    L, Wd = 1.3, 0.7
    for x in (0, L - 0.05):
        for y in (-Wd, -0.05):
            b.box((x, y, 0), (x + 0.05, y + 0.05, 1.0), P, bevel=0.005)
            b.sphere((0, 0, 0), 0.032, P, 12, 8, Tr(x + 0.025, y + 0.025, 1.03))
    for x in (0.005, L - 0.045):
        b.box((x, -Wd + 0.05, 0.30), (x + 0.04, -0.05, 0.98), P, bevel=0.004)
    for y0 in (-Wd + 0.005, -0.045):
        for z0 in (0.30, 0.92):
            b.box((0.05, y0, z0), (L - 0.05, y0 + 0.04, z0 + 0.04), P, bevel=0.004)
        nsp = 13
        for i in range(nsp):
            x = 0.05 + (i + 0.5) * (L - 0.1) / nsp
            b.cyl(0.012, 0.34, 0.92, P, 6, Tr(x, y0 + 0.02, 0))
    b.box((0.05, -Wd + 0.05, 0.34), (L - 0.05, -0.05, 0.46), 'M_Linen_Ivory', bevel=0.03, segs=2, smooth=True)
    b.box((0.30, -Wd + 0.06, 0.44), (L - 0.06, -0.06, 0.49), 'M_Fabric_Sage', bevel=0.02, segs=2, smooth=True)
    b.box((0.08, -0.5, 0.46), (0.30, -0.2, 0.53), 'M_Linen_Ivory', bevel=0.03, segs=2, smooth=True)
    finish('SM_Crib', b, 'Furniture', 'Room 312 nursery cot (cream-painted, spindle sides)', FLOOR_PIVOT,
           ucx_boxes=[((0, -Wd, 0), (L, 0, 1.06))])


def toy_shelf():
    b = MB()
    P, W, D, H = 'M_Paint_Teal', 1.0, 0.3, 1.1
    b.box((0, -D, 0), (0.02, 0, H), P); b.box((W - 0.02, -D, 0), (W, 0, H), P)
    b.box((0.02, -0.012, 0.0), (W - 0.02, 0, H), 'M_Paint_Cream')
    for z in (0.04, 0.40, 0.75):
        b.box((0.02, -D, z - 0.02), (W - 0.02, -0.012, z), P)
    b.box((-0.01, -D - 0.01, H - 0.02), (W + 0.01, 0, H + 0.01), P, bevel=0.005)
    b.box((0.02, -D, 0.0), (W - 0.02, -D + 0.02, 0.04), P)
    z = 0.04
    b.cyl(0.08, z, z + 0.10, 'M_Enamel_Burgundy', 16, Tr(0.18, -0.15, 0))
    for zz in (z + 0.005, z + 0.085):
        b.cyl(0.083, zz, zz + 0.012, 'M_Paint_Cream', 16, Tr(0.18, -0.15, 0))
    for k, m in enumerate(('M_Paint_Ochre', 'M_Fabric_ForestGreen', 'M_Enamel_Burgundy')):
        b.box((-0.03, -0.03, 0), (0.03, 0.03, 0.06), m, bevel=0.003, M=Tr(0.5, -0.15, z + k * 0.06) @ Rz(k * 17))
    b.sphere((0, 0, 0), 0.07, 'M_Fabric_Mustard', 16, 10, Tr(0.8, -0.15, z + 0.07))
    z = 0.40
    b.lathe([(0, 0), (0.02, 0.02), (0.06, 0.06), (0.055, 0.075), (0.008, 0.08), (0.008, 0.11), (0, 0.11)],
            'M_Paint_Ochre', 16, Tr(0.18, -0.15, z))
    for k in range(4):
        b.box((-0.025, -0.025, 0), (0.025, 0.025, 0.05), ('M_Enamel_Burgundy', 'M_Paint_Cream', 'M_Paint_Teal', 'M_Paint_Ochre')[k],
              bevel=0.003, M=Tr(0.38 + k * 0.06, -0.15, z) @ Rz(k * 9 - 12))
    b.box((0.72, -0.21, z), (0.88, -0.09, z + 0.10), 'M_Paint_Cream')
    b.prism_x([(-0.22, z + 0.10), (-0.08, z + 0.10), (-0.15, z + 0.17)], 0.71, 0.89, 'M_Fabric_ForestGreen')
    b.box((0.79, -0.212, z), (0.82, -0.21, z + 0.05), 'M_Wood_WalnutDark')
    z = 0.75
    b.box((0.14, -0.21, z), (0.32, -0.09, z + 0.08), WD, bevel=0.004)
    b.box((0.14, -0.21, z + 0.08), (0.32, -0.09, z + 0.095), WDK, bevel=0.003)
    b.tube((0.32, -0.15, z + 0.04), (0.35, -0.15, z + 0.04), 0.004, BR, 6)
    b.box((0.47, -0.2, z), (0.59, -0.08, z + 0.12), 'M_Enamel_Burgundy', bevel=0.003)
    b.box((0.47, -0.2, z + 0.12), (0.59, -0.08, z + 0.13), 'M_Fabric_Mustard',
          M=Tr(0, -0.2, z + 0.12) @ Rx(-70) @ Tr(0, 0.2, -z - 0.12))
    for k, m in enumerate(('M_Fabric_ForestGreen', 'M_Paint_Ochre', 'M_Velvet_Burgundy')):
        b.box((0.72 + k * 0.035, -0.25, z), (0.75 + k * 0.035, -0.04, z + 0.24 - k * 0.02), m)
    finish('SM_ToyShelf', b, 'Furniture', 'Room 312 toy shelf with static toys', FLOOR_PIVOT,
           ucx_boxes=[((0, -D - 0.01, 0), (W, 0, H + 0.01))],
           notes='Toys are baked in as dressing; collectible toys are separate SM_Toy_* meshes.')


def toys():
    b = MB()
    b.lathe([(0, 0), (0.02, 0.02), (0.06, 0.06), (0.055, 0.075), (0.008, 0.08), (0.008, 0.11), (0, 0.11)], 'M_Paint_Ochre', 20)
    b.lathe([(0.0605, 0.055), (0.0605, 0.065), (0.058, 0.07), (0.058, 0.05)], 'M_Enamel_Burgundy', 20)
    finish('SM_Toy_SpinningTop', b, 'Props', 'Room 312 collectible: wooden spinning top', 'bottom centre',
           ucx_boxes=[((-0.06, -0.06, 0), (0.06, 0.06, 0.11))])
    b = MB()
    b.box((-0.03, -0.03, 0), (0.03, 0.03, 0.06), 'M_Paint_Cream', bevel=0.003)
    for (a, c), m in zip((((-0.031, -0.018, 0.012), (-0.03, 0.018, 0.048)), ((0.03, -0.018, 0.012), (0.031, 0.018, 0.048)),
                          ((-0.018, -0.031, 0.012), (0.018, -0.03, 0.048)), ((-0.018, 0.03, 0.012), (0.018, 0.031, 0.048))),
                         ('M_Enamel_Burgundy', 'M_Fabric_ForestGreen', 'M_Paint_Ochre', 'M_Paint_Teal')):
        b.box(a, c, m)
    finish('SM_Toy_Block', b, 'Props', 'Room 312 collectible: painted toy block (blank inset faces for decals)', 'bottom centre',
           ucx_boxes=[((-0.03, -0.03, 0), (0.03, 0.03, 0.06))])
    b = MB()
    b.box((-0.09, -0.06, 0), (0.09, 0.06, 0.08), WD, bevel=0.004)
    b.box((-0.09, -0.06, 0.08), (0.09, 0.06, 0.095), WDK, bevel=0.003)
    b.box((-0.05, -0.0605, 0.025), (0.05, -0.06, 0.06), BR)
    b.tube((0.09, 0, 0.04), (0.11, 0, 0.04), 0.004, BR, 6)
    b.tube((0.11, 0, 0.04), (0.11, 0, 0.07), 0.003, BR, 6)
    finish('SM_Toy_MusicBox', b, 'Props', 'Room 312 collectible: small wind-up music box', 'bottom centre',
           ucx_boxes=[((-0.09, -0.06, 0), (0.115, 0.06, 0.095))])


def picture_frame():
    b = MB()
    W, H, d, f = 0.42, 0.32, 0.025, 0.035
    for a, c in (((-W / 2, -d, -H / 2), (W / 2, 0, -H / 2 + f)), ((-W / 2, -d, H / 2 - f), (W / 2, 0, H / 2)),
                 ((-W / 2, -d, -H / 2 + f), (-W / 2 + f, 0, H / 2 - f)), ((W / 2 - f, -d, -H / 2 + f), (W / 2, 0, H / 2 - f))):
        b.box(a, c, WDK, bevel=0.004)
    i = 0.004
    for a, c in (((-W / 2 + f, -0.016, -H / 2 + f), (W / 2 - f, -0.012, -H / 2 + f + i)),
                 ((-W / 2 + f, -0.016, H / 2 - f - i), (W / 2 - f, -0.012, H / 2 - f)),
                 ((-W / 2 + f, -0.016, -H / 2 + f), (-W / 2 + f + i, -0.012, H / 2 - f)),
                 ((W / 2 - f - i, -0.016, -H / 2 + f), (W / 2 - f, -0.012, H / 2 - f))):
        b.box(a, c, BR)
    b.box((-W / 2 + f, -0.010, -H / 2 + f), (W / 2 - f, 0, H / 2 - f), 'M_Linen_Ivory')
    b.begin()
    pw, ph = 0.13, 0.095
    b.face([(-pw, -0.0105, -ph), (pw, -0.0105, -ph), (pw, -0.0105, ph), (-pw, -0.0105, ph)])
    b.end('M_Photo_Placeholder', fit=True)
    finish('SM_PictureFrame', b, 'Props', 'Framed photograph (Room 312 clue: the 1974 lobby photo). Photo face UVs are 0-1.',
           'back centre (wall plane y=0)', ucx_boxes=[((-W / 2, -d, -H / 2), (W / 2, 0, H / 2))],
           notes='Photo window 0.26 x 0.19 m, material slot M_Photo_Placeholder, UV fitted 0-1 for a photo texture.')


SEG = 'abcdefg'
DIGITS = {'0': 'abcdef', '1': 'bc', '2': 'abged', '3': 'abgcd'}

def digit(b, ch, cx, cz, w=0.018, h=0.034, s=0.004, y0=-0.0085, y1=-0.0068):
    """Original segmented numeral built from raised bars."""
    for sg in DIGITS[ch]:
        if sg in 'adg':
            z = cz - h / 2 + {'a': h - s, 'd': 0, 'g': h / 2 - s / 2}[sg]
            b.box((cx - w / 2, y0, z), (cx + w / 2, y1, z + s), BR)
        else:
            x = cx - w / 2 if sg in 'ef' else cx + w / 2 - s
            if ch == '1':
                x = cx - s / 2          # centre the stroke so "1" doesn't drift right
            z0 = cz if sg in 'bf' else cz - h / 2
            b.box((x, y0, z0), (x + s, y1, z0 + h / 2), BR)


def plaque(num):
    b = MB()
    b.box((-0.08, -0.006, -0.035), (0.08, 0, 0.035), BR, bevel=0.002)
    b.begin()
    b.face([(-0.07, -0.0068, -0.025), (0.07, -0.0068, -0.025), (0.07, -0.0068, 0.025), (-0.07, -0.0068, 0.025)])
    b.end('M_Enamel_Burgundy', fit=True)
    if num:
        for k, ch in enumerate(num):
            digit(b, ch, (k - 1) * 0.027, 0.0)
    nm = 'SM_RoomNumberPlaque_' + (num or 'Blank')
    finish(nm, b, 'Props', 'Brass room-number plaque%s' % (' ' + num if num else ' (blank enamel face, UV 0-1 for a decal)'),
           'back centre (wall plane y=0)', ucx_boxes=[((-0.08, -0.009, -0.035), (0.08, 0, 0.035))],
           notes='Raised brass numerals of an original segmented design.' if num else '')


def room_key():
    b = MB()
    b.lathe([(0.008, -0.0015), (0.015, -0.0015), (0.015, 0.0015), (0.008, 0.0015)], BR, 16, Tr(-0.04, 0, 0.0035))
    b.box((-0.026, -0.0025, 0.002), (0.03, 0.0025, 0.005), BR)
    b.box((0.012, -0.009, 0.002), (0.018, -0.0025, 0.005), BR)
    b.box((0.022, -0.007, 0.002), (0.028, -0.0025, 0.005), BR)
    b.lathe([(0.004, -0.0012), (0.007, -0.0012), (0.007, 0.0012), (0.004, 0.0012)], BR, 12, Tr(-0.058, 0, 0.0035))
    b.box((-0.024, -0.024, 0), (0.024, 0.024, 0.008), 'M_Enamel_Burgundy', bevel=0.002, M=Tr(-0.092, 0, 0.0) @ Rz(45))
    finish('SM_RoomKey', b, 'Props', 'Brass room key with diamond fob (pickup)', 'bottom centre of key bow',
           ucx_boxes=[((-0.13, -0.035, 0), (0.03, 0.035, 0.008))])


def build_props():
    reception_desk(); key_cubby(); desk_bell(); rotary_phone(); luggage_cart(); armchair()
    wall_sconce(); chandelier(); guest_bed(); nightstand(); wardrobe(); wardrobe_door(False); wardrobe_door(True)
    crib(); toy_shelf(); toys(); picture_frame()
    for n in ('310', '311', '312', ''):
        plaque(n)
    room_key()


# ================================================================= scene assembly
# ================================================================= VERTICAL-SLICE EXTRAS (batch 2)
GLG, LEA, PAP, SNOW = 'M_Glass_Green', 'M_Leather_Oxblood', 'M_Paper_Cream', 'M_Snow'
SKIN, BONE, TEAL = 'M_Creature_Skin', 'M_Creature_Bone', 'M_Paint_Teal'


def ttube(b, p0, p1, r0, r1, mat, segs=8, M=None):
    """Tapered tube/cone from p0 (radius r0) to p1 (radius r1), optionally transformed by M."""
    p0, p1 = Vector(p0), Vector(p1)
    d = p1 - p0
    T = Matrix.Translation(p0) @ align_z(d)
    if M is not None:
        T = M @ T
    return b.cyl(r0, 0, d.length, mat, segs, T, r2=r1)


def tag(grid, kind='hull'):
    ASSETS[-1]['grid'] = grid
    ASSETS[-1]['ucx_kind'] = kind


def glass_bottle():
    b = MB()
    prof = [(0, 0.0), (0.030, 0.0), (0.035, 0.004), (0.036, 0.012), (0.036, 0.175), (0.033, 0.195),
            (0.024, 0.215), (0.016, 0.232), (0.0125, 0.245), (0.0125, 0.266), (0.0145, 0.269),
            (0.0145, 0.280), (0, 0.280)]
    b.lathe(prof, GLG, 20)
    ring = lambda r, z: [(r * math.cos(i * math.pi / 4), r * math.sin(i * math.pi / 4), z) for i in range(8)]
    finish('SM_GlassBottle', b, 'Props', 'Throwable distraction: pick up, throw, shatters on impact (VFX/SFX in UE)',
           'bottom centre', ucx_hulls=[ring(0.036, 0) + ring(0.036, 0.175) + ring(0.0145, 0.28)],
           notes='0.28 m tall, plain unlabelled green glass. Simulate physics; mass ~0.4 kg.')
    tag('ExtrasSmall')


def shell_x(b, cy, cz, ro, ri, a0, a1, n, x0, x1, mat):
    """Arched shell (partial tube) running along X: arc a0..a1 (degrees) in the YZ plane."""
    b.begin()
    P = lambda x, r, a: (x, cy + r * math.cos(a), cz + r * math.sin(a))
    angs = [math.radians(a0 + (a1 - a0) * i / n) for i in range(n + 1)]
    for i in range(n):
        A, B = angs[i], angs[i + 1]
        b.face([P(x0, ro, A), P(x1, ro, A), P(x1, ro, B), P(x0, ro, B)])
        b.face([P(x0, ri, B), P(x1, ri, B), P(x1, ri, A), P(x0, ri, A)])
        b.face([P(x0, ro, B), P(x0, ri, B), P(x0, ri, A), P(x0, ro, A)])
        b.face([P(x1, ro, A), P(x1, ri, A), P(x1, ri, B), P(x1, ro, B)])
    for A in (angs[0], angs[-1]):
        b.face([P(x0, ro, A), P(x0, ri, A), P(x1, ri, A), P(x1, ro, A)])
    return b.end(mat, axis=(1, 0, 0))


def bankers_lamp():
    b = MB()
    b.box((-0.09, -0.07, 0), (0.09, 0.07, 0.02), BR, bevel=0.008, segs=2)
    b.lathe([(0, 0.02), (0.045, 0.02), (0.04, 0.03), (0.02, 0.042), (0, 0.042)], BR, 16, Tr(0, 0.03, 0))
    b.cyl(0.009, 0.04, 0.30, BR, 10, Tr(0, 0.03, 0))
    b.sphere((0, 0.03, 0.30), 0.013, BR, 10, 6)
    b.tube((0, 0.03, 0.30), (0, -0.035, 0.335), 0.008, BR, 8)
    b.sphere((0, -0.04, 0.34), 0.016, BR, 10, 6)
    cy, cz = -0.04, 0.34
    shell_x(b, cy, cz, 0.075, 0.071, -15, 195, 16, -0.13, 0.13, GLG)            # green glass shade
    shell_x(b, cy, cz, 0.071, 0.068, -15, 195, 16, -0.128, 0.128, 'M_Lampshade_Ivory')  # opal lining
    for s in (-1, 1):                                                            # brass end caps
        x0, x1 = (0.13, 0.136) if s > 0 else (-0.136, -0.13)
        shell_x(b, cy, cz, 0.079, 0.066, -18, 198, 16, x0, x1, BR)
    for x in (-0.05, 0.05):
        b.sphere((x, cy, cz - 0.005), 0.022, 'M_Emissive_Bulb', 10, 6)
    b.cyl(0.0018, cz - 0.10, cz - 0.05, BR, 6, Tr(0.035, cy - 0.02, 0))          # pull chain
    b.sphere((0.035, cy - 0.02, cz - 0.105), 0.006, BR, 8, 5)
    finish('SM_BankersLamp', b, 'Lighting', 'Reception-desk banker\'s lamp; title-screen key light (add a warm spot/point light in UE)',
           'bottom centre', ucx_boxes=[((-0.09, -0.07, 0), (0.09, 0.07, 0.31)), ((-0.136, -0.12, 0.31), (0.136, 0.04, 0.42))],
           notes='Brass base and stem, green glass shade with opal lining, two emissive bulbs. Light origin ~(0, -0.04, 0.33).')
    tag('ExtrasSmall', 'box')


def guest_register():
    b = MB()
    W, D, t, tilt = 0.245, 0.33, 0.004, 4.0
    top = [(0.008, 0.0), (0.235, 0.0), (0.235, 0.012), (0.16, 0.017), (0.08, 0.021), (0.03, 0.023), (0.008, 0.015)]
    for s in (-1, 1):
        M = Ry(-s * tilt)
        b.box((0 if s > 0 else -W, -D / 2, 0), (W if s > 0 else 0, D / 2, t), LEA, bevel=0.0015, M=M)
        pts = [(-s * x, t + z) for x, z in top]
        b.prism_x(pts, -D / 2 + 0.008, D / 2 - 0.008, PAP, M=M @ Rz(90))
    b.cyl(0.012, -D / 2, D / 2, LEA, 12, Tr(0, 0, 0.012) @ Rx(-90))                # rounded spine under the gutter
    b.box((-0.004, -D / 2 - 0.03, 0.006), (0.004, D / 2 - 0.04, 0.0075 + t + 0.012), 'M_Velvet_Burgundy')  # ribbon
    tilt_z = lambda x: x * math.sin(math.radians(tilt))
    pz = lambda x: t + 0.021 - (x - 0.08) * 0.05 + tilt_z(x) + 0.0045
    b.tube((0.07, -0.09, pz(0.07)), (0.19, 0.03, pz(0.19)), 0.0045, 'M_Plastic_Black', 10)   # pen
    b.cyl(0.0048, 0, 0.012, BR, 10, Tr(0.07, -0.09, pz(0.07)) @ align_z((0.12, 0.12, pz(0.19) - pz(0.07))))
    finish('SM_GuestRegister', b, 'Props', 'Open leather guest register on the reception counter (interactable: read entries)',
           'bottom centre (spine at x=0)', ucx_boxes=[((-0.26, -0.17, 0), (0.26, 0.17, 0.045))],
           notes='0.49 x 0.33 m open spread, oxblood leather covers, cream pages, burgundy ribbon and a pen. '
                 'Page tops use world-scale UVs; overlay handwriting as a decal.')
    tag('ExtrasSmall', 'box')


def wall_clock():
    b = MB()
    F = Rx(90)   # local +Z -> world -Y (out of the wall)
    rim = [(0.135, 0), (0.175, 0), (0.178, 0.02), (0.172, 0.045), (0.16, 0.055), (0.148, 0.05), (0.142, 0.035), (0.135, 0.032)]
    b.lathe(rim, WD, 40, F)
    b.cyl(0.142, 0.0, 0.03, 'M_Plastic_Ivory', 40, F)
    for i in range(60):
        a = i * 6
        big = i % 5 == 0
        quarter = i % 15 == 0
        w, l, r = (0.007, 0.024, 0.114) if big else (0.0018, 0.008, 0.122)
        if quarter:
            w = 0.011
        m = BR if quarter else 'M_Plastic_Black'
        ar = math.radians(a)
        b.box((-w / 2, -0.002, -l / 2), (w / 2, 0, l / 2), m, M=Tr(r * math.sin(ar), -0.03, r * math.cos(ar)) @ Ry(a))
    b.cyl(0.008, 0.039, 0.044, BR, 16, F)                                        # centre cap (in front of the hands)
    finish('SM_WallClock', b, 'Props', 'Lobby/corridor wall clock, 1970s walnut rim. Hands are separate meshes.',
           'back centre (wall plane y=0, clock centre at x=0, z=0)',
           ucx_boxes=[((-0.178, -0.055, -0.178), (0.178, 0, 0.178))],
           notes='0.36 m diameter. Hang so the centre is ~2.1 m up. Hands go at the clock origin with no offset.')
    tag('ExtrasSmall', 'box')
    for name, L, w, tail, d0, d1 in (('SM_WallClock_HandHour', 0.075, 0.012, 0.016, 0.032, 0.0345),
                                     ('SM_WallClock_HandMinute', 0.112, 0.009, 0.022, 0.035, 0.0375)):
        b = MB()
        shape = [(-w / 2, -tail), (w / 2, -tail), (w * 0.7, 0), (w * 0.35, L * 0.85), (0, L), (-w * 0.35, L * 0.85), (-w * 0.7, 0)]
        b.hull([(x, -d, z) for x, z in shape for d in (d0, d1)], 'M_Plastic_Black')
        b.cyl(0.008, d0, d1, 'M_Plastic_Black', 12, F)
        finish(name, b, 'Props', 'Clock hand (animate roll about the dial axis, local Y)',
               'clock centre (same origin as SM_WallClock); points to 12 at rest',
               notes='Positive rotation about Blender +Y turns it clockwise seen from the front; check the sign once in UE. No collision.')
        tag('ExtrasSmall')
    ATTACH['SM_WallClock_HandHour'] = ('SM_WallClock', Ry(96))     # display pose: 3:12
    ATTACH['SM_WallClock_HandMinute'] = ('SM_WallClock', Ry(72))


# --- Room 312 second exit: teal panelled wall + flush secret door
SD_W, SD_H, SD_T, SD_GAP = 0.8, 2.0, 0.04, 0.003
SD_X = 1.6                                    # door hinge x inside the wall piece
PANEL_Z = (0.25, 1.85)


def moulding(b, x0, x1, z0, z1, yf, mat, w=0.025, d=0.008):
    for a, bb in (((x0, z0), (x1, z0 + w)), ((x0, z1 - w), (x1, z1)), ((x0, z0 + w), (x0 + w, z1 - w)), ((x1 - w, z0 + w), (x1, z1 - w))):
        b.box((a[0], yf - d, a[1]), (bb[0], yf, bb[1]), mat, bevel=0.002)


def teal_panel_wall():
    T, W, H = WALL_T, 4.0, 3.0
    ox0, ox1, oz1 = SD_X - SD_GAP, SD_X + SD_W + SD_GAP, SD_H + SD_GAP
    xs, zs = [0.0, ox0, ox1, W], [0.0, oz1, H]
    solid = lambda i, k: 0 <= i < 3 and 0 <= k < 2 and not (i == 1 and k == 0)
    b = MB()
    for pass_ in ('front', 'rest'):
        b.begin()
        for i in range(3):
            for k in range(2):
                if not solid(i, k):
                    continue
                x0, x1, z0, z1 = xs[i], xs[i + 1], zs[k], zs[k + 1]
                if pass_ == 'front':
                    b.face([(x0, -T, z0), (x1, -T, z0), (x1, -T, z1), (x0, -T, z1)])
                    continue
                b.face([(x0, 0, z0), (x0, 0, z1), (x1, 0, z1), (x1, 0, z0)])
                if not solid(i - 1, k): b.face([(x0, -T, z0), (x0, -T, z1), (x0, 0, z1), (x0, 0, z0)])
                if not solid(i + 1, k): b.face([(x1, -T, z0), (x1, 0, z0), (x1, 0, z1), (x1, -T, z1)])
                if not solid(i, k - 1): b.face([(x0, -T, z0), (x0, 0, z0), (x1, 0, z0), (x1, -T, z0)])
                if not solid(i, k + 1): b.face([(x0, -T, z1), (x1, -T, z1), (x1, 0, z1), (x0, 0, z1)])
        b.end(TEAL if pass_ == 'front' else 'M_Plaster_Cream')
    yf = -T
    moulding(b, 0.2, ox0 - 0.1, PANEL_Z[0], PANEL_Z[1], yf, TEAL)              # left bay
    moulding(b, ox1 + 0.1, W - 0.2, PANEL_Z[0], PANEL_Z[1], yf, TEAL)          # right bay
    moulding(b, 0.2, W - 0.2, 2.15, 2.8, yf, TEAL)                             # frieze above the door line
    for x0, x1 in ((0, ox0), (ox1, W)):                                        # painted skirting, split at the door
        b.box((x0, yf - 0.015, 0), (x1, yf, 0.12), TEAL)
        b.box((x0, yf - 0.018, 0.11), (x1, yf, 0.125), TEAL)
    finish('SM_Wall_4x3_TealPanel', b, 'Greybox', 'Room 312 nursery wall with panel mouldings hiding the secret door seam',
           'bottom-left-back corner (wall back plane at y=0, room face at y=-0.2)',
           ucx_boxes=[((0, -T, 0), (ox0, 0, H)), ((ox0, -T, oz1), (ox1, 0, H)), ((ox1, -T, 0), (W, 0, H))],
           notes='Opening %.3f x %.3f m at x=%.3f filled by SM_Nursery_SecretDoor (place it at wall-local (%.1f, -0.16, 0)); '
                 'the 3 mm seam lines up with the gaps between moulded panels. Has its own painted skirting, so no SM_Trim_Baseboard here. '
                 'Back face is plaster (the hidden passage side).' % (ox1 - ox0, oz1, ox0, SD_X))
    tag('Extras', 'box')


def secret_door():
    W, H, t = SD_W, SD_H, SD_T
    b = MB()
    b.box((0, -t + 0.003, 0), (W, 0, H), WD)                                   # raw timber core (back + edges)
    b.box((0, -t, 0), (W, -t + 0.003, H), TEAL)                                 # painted room face
    moulding(b, 0.1, W - 0.1, PANEL_Z[0], PANEL_Z[1], -t, TEAL)
    b.box((0, -t - 0.015, 0), (W, -t, 0.12), TEAL)                             # skirting segment
    b.box((0, -t - 0.018, 0.11), (W, -t, 0.125), TEAL)
    b.cyl(0.035, 0, 0.004, BR, 16, Tr(W - 0.1, 0, 1.0) @ Rx(-90))              # back-side ring pull
    b.lathe([(0.025, 0.012), (0.03, 0.017), (0.025, 0.022), (0.02, 0.017)], BR, 16, Tr(W - 0.1, 0, 1.0) @ Rx(-90))
    b.tube((W - 0.1, 0, 1.0), (W - 0.1, 0.017, 1.0), 0.004, BR, 6)
    finish('SM_Nursery_SecretDoor', b, 'Greybox', 'Room 312 "second exit": flush hidden door that appears in the teal panelled wall',
           'hinge axis: left-back edge, bottom (like SM_Door_Leaf)', ucx_boxes=[((0, -t, 0), (W, 0, H))],
           notes='0.8 x 2.0 x 0.04 m. No hardware on the room side; a brass ring pull on the passage side. '
                 'Opens away from the nursery (+Y) about its pivot.')
    tag('Extras', 'box')
    ATTACH['SM_Nursery_SecretDoor'] = ('SM_Wall_4x3_TealPanel', Tr(SD_X, -0.16, 0) @ Rz(22))   # display: ajar


def entrance_canopy():
    b = MB()
    W, D, z0, z1 = 4.0, 3.0, 2.85, 3.05
    b.box((0, -D, z0), (W, 0, z1), WDK, bevel=0.01)                           # canopy body
    b.box((0.1, -D + 0.1, z0 - 0.008), (W - 0.1, -0.1, z0), 'M_Plaster_Cream') # soffit
    b.box((-0.004, -D - 0.004, 2.93), (W + 0.004, 0, 2.965), BR)              # brass fascia band
    b.box((0.12, -D + 0.12, z1), (W - 0.12, 0, z1 + 0.08), WDK, bevel=0.01)   # stepped top
    b.box((0.22, -D + 0.22, z1 + 0.08), (W - 0.22, -0.04, z1 + 0.22), SNOW, bevel=0.06, segs=3)   # snow cap
    for x in (0.9, 2.0, 3.1):                                                  # soffit downlights
        for y in (-0.9, -2.1):
            b.cyl(0.085, z0 - 0.014, z0 - 0.008, BR, 16, Tr(x, y, 0))
            b.cyl(0.065, z0 - 0.016, z0 - 0.014, 'M_Emissive_Bulb', 16, Tr(x, y, 0))
    PX = (0.3, W - 0.3)
    py = -D + 0.3
    for x in PX:                                                               # posts
        b.box((x - 0.16, py - 0.16, 0), (x + 0.16, py + 0.16, 0.30), 'M_Marble_Cream', bevel=0.012, segs=2)
        b.cyl(0.075, 0.30, 0.36, BR, 16, Tr(x, py, 0))
        b.cyl(0.05, 0.36, z0 - 0.12, BR, 16, Tr(x, py, 0))
        for zz in (0.9, 1.9):
            b.cyl(0.058, zz, zz + 0.025, BR, 16, Tr(x, py, 0))
        b.cyl(0.05, z0 - 0.12, z0, BR, 16, Tr(x, py, 0), r2=0.09)
        b.tube((x, 0, 4.25), (x, -D + 0.25, z1 + 0.05), 0.016, BR, 8)            # tie rods to the facade
        b.box((x - 0.07, -0.015, 4.15), (x + 0.07, 0, 4.35), BR)                # wall plates
    finish('SM_EntranceCanopy', b, 'Exterior', 'Hotel entrance canopy on two brass posts (exterior arrival view)',
           'bottom-left-back corner (back against the facade at y=0, ground z=0)',
           ucx_boxes=[((0, -D, z0), (W, 0, z1 + 0.22))] + [((x - 0.16, py - 0.16, 0), (x + 0.16, py + 0.16, z0)) for x in PX],
           notes='4 x 3 m, underside at 2.85 m. Centre it on SM_Wall_4x3_DoubleDoor (same 4 m width). Six emissive soffit downlights, '
                 'snow cap on top, tie rods anchor to the facade at 4.25 m. No signage or lettering.')
    tag('Extras', 'box')


def snow_drift(name, L, Wd, Hh, seed, use):
    b = MB()
    rnd = random.Random(seed)
    harm = [(rnd.uniform(0.04, 0.09), rnd.uniform(0, 2 * math.pi), k) for k in (2, 3, 5)]
    edge = lambda t: 1 + sum(a * math.cos(k * t + p) for a, p, k in harm)
    ns, rings = 32, [0.0, 0.18, 0.36, 0.52, 0.66, 0.78, 0.88, 0.95, 1.0]
    crest = L * 0.12                                    # crest shifted toward +X (leeward side is steeper)
    b.begin()
    grid = []
    for s in rings:
        row = []
        for j in range(ns):
            t = 2 * math.pi * j / ns
            e = edge(t)
            x = crest * (1 - s) + s * (L / 2) * math.cos(t) * e
            y = s * (Wd / 2) * math.sin(t) * e
            if s >= 1.0:
                z = -0.04
            else:
                prof = (1 - s ** 2) ** (1.6 if math.cos(t) < 0 else 1.1)
                z = Hh * prof * (1 + 0.06 * s * math.sin(3 * t + seed)) + rnd.uniform(-0.008, 0.008) * s
            row.append((x, y, z))
        grid.append(row)
    for i in range(len(rings) - 1):
        for j in range(ns):
            k = (j + 1) % ns
            b.face([grid[i][j], grid[i + 1][j], grid[i + 1][k], grid[i][k]])
    b.end(SNOW, smooth=True, merge=True)
    pts = [grid[i][j] for i in (2, 5, 8) for j in range(0, ns, 2)] + [grid[0][0]]
    finish(name, b, 'Exterior', use, 'bottom centre (ground z=0; rim sinks 4 cm below)', ucx_hulls=[pts],
           notes='%.1f x %.1f x %.2f m wind-sculpted mound, open underneath. Convex collision; rotate/scale freely.' % (L, Wd, Hh))
    tag('Extras')


# --- Stiltwalker: original greybox creature. Four stilt legs, hunched narrow torso, faceless head, two claw arms.
ST_PELVIS = Vector((0, 0, 1.80))
ST_HIP = 0.07                                    # hip socket offset (x and y) from the pelvis
ST_KNEE_OUT, ST_KNEE_UP, ST_FOOT_R = 0.45, 0.45, 0.95
ST_LU = math.hypot(ST_KNEE_OUT, ST_KNEE_UP)
_knee_r = ST_HIP * math.sqrt(2) + ST_KNEE_OUT
_knee_z = ST_PELVIS.z - 0.02 + ST_KNEE_UP
ST_LL = math.hypot(ST_FOOT_R - _knee_r, _knee_z)
ST_SPINE = [(0, 0, 0), (0, 0.02, 0.22), (0, -0.08, 0.45), (0, -0.24, 0.60), (0, -0.40, 0.62)]
ST_RAD = [0.11, 0.115, 0.095, 0.075]
ST_SHOULDER = (0.11, -0.30, 0.56)
ST_NECK = (0, -0.47, 0.60)
ST_ARM = [(0, 0, 0), (0, -0.05, -0.62), (0, -0.32, -1.08), (0, -0.52, -1.30)]
ST_ARM_R = [(0.030, 0.024), (0.024, 0.018), (0.018, 0.012)]


def st_torso(b, M):
    b.sphere((0, 0, 0), 0.09, BONE, 12, 6, M, sz=0.7)                          # pelvic plate
    for i in range(4):
        p0, p1 = Vector(ST_SPINE[i]), Vector(ST_SPINE[i + 1])
        d = p1 - p0
        r = ST_RAD[i]
        S = Matrix.Diagonal(Vector((0.72, 1.0, 1.0, 1.0)))
        b.sphere((0, 0, 0), r, SKIN, 12, 8, M @ Matrix.Translation((p0 + p1) / 2) @ align_z(d) @ S,
                 sz=(d.length / 2 + 0.05) / r)
        for f in (0.2, 0.7):                                                   # dorsal bone spines
            p = p0.lerp(p1, f)
            n = Vector((0, d.z, -d.y)).normalized()
            ttube(b, p + n * r * 0.55, p + n * (r + 0.07 + 0.03 * i), 0.018, 0.0, BONE, 6, M)
    for sx in (-1, 1):
        b.sphere((sx * ST_SHOULDER[0], ST_SHOULDER[1], ST_SHOULDER[2]), 0.045, BONE, 10, 6, M)
        for sy in (-1, 1):
            b.sphere((sx * ST_HIP, sy * ST_HIP, -0.02), 0.04, BONE, 8, 5, M)
    ttube(b, ST_SPINE[-1], ST_NECK, 0.05, 0.035, SKIN, 8, M)


def st_head(b, M):
    L, r = 0.36, 0.07
    S = Matrix.Diagonal(Vector((0.8, 1.0, 1.0, 1.0)))
    b.sphere((0, 0, 0), r, SKIN, 14, 8, M @ Tr(0, -L / 2, 0) @ Rx(90) @ S, sz=(L / 2) / r)
    ttube(b, (0, -0.05, 0.05), (0, -0.30, 0.035), 0.016, 0.004, BONE, 6, M)    # crest ridge, no face


def st_leg_upper(b, M):
    D = M @ Rx(180)
    L = ST_LU
    b.sphere((0, 0, 0), 0.05, BONE, 10, 6, M)
    b.cyl(0.042, 0, L * 0.5, SKIN, 8, D, r2=0.03)
    b.cyl(0.03, L * 0.5, L, SKIN, 8, D, r2=0.036)
    b.sphere((0, 0, -L), 0.045, BONE, 10, 6, M)
    ttube(b, (0, 0, -L * 0.75), (0, 0.07, -L - 0.06), 0.012, 0.0, BONE, 6, M)  # knee spur


def st_leg_lower(b, M):
    D = M @ Rx(180)
    L, j1, j2 = ST_LL, 0.35, ST_LL - 0.30
    b.cyl(0.033, 0, j1, SKIN, 8, D, r2=0.026)
    b.sphere((0, 0, -j1), 0.031, BONE, 8, 5, M)
    b.cyl(0.026, j1, j2, SKIN, 8, D, r2=0.016)
    b.sphere((0, 0, -j2), 0.021, BONE, 8, 5, M)
    b.cyl(0.019, j2, L, BONE, 8, D, r2=0.0)                                     # spike tip


def st_claw(b, M):
    b.sphere((0, 0, 0), 0.035, BONE, 10, 6, M)
    for i in range(3):
        ttube(b, ST_ARM[i], ST_ARM[i + 1], ST_ARM_R[i][0], ST_ARM_R[i][1], SKIN, 8, M)
        b.sphere(ST_ARM[i + 1], ST_ARM_R[i][1] + 0.008, BONE, 8, 5, M)
    tip = Vector(ST_ARM[-1])
    for ang in (-32, 0, 32):                                                   # three hooked talons
        d = (Rz(ang).to_3x3() @ Vector((0, -0.7, -0.55))).normalized()
        p1 = tip + d * 0.13
        p2 = p1 + Vector((0, 0.03, -0.09))
        ttube(b, tip, p1, 0.011, 0.007, BONE, 6, M)
        ttube(b, p1, p2, 0.007, 0.0, BONE, 6, M)


def st_pose():
    """Returns [(part_fn, world matrix)] for the combined standing placeholder."""
    out = [(st_torso, Matrix.Translation(ST_PELVIS))]
    out.append((st_head, Matrix.Translation(ST_PELVIS + Vector(ST_NECK)) @ Rx(35)))
    for sx in (-1, 1):
        for sy in (-1, 1):
            hip = ST_PELVIS + Vector((sx * ST_HIP, sy * ST_HIP, -0.02))
            outv = Vector((sx, sy, 0)).normalized()
            knee = hip + outv * ST_KNEE_OUT + Vector((0, 0, ST_KNEE_UP))
            foot = outv * ST_FOOT_R
            out.append((st_leg_upper, Matrix.Translation(hip) @ align_z(knee - hip) @ Rx(180)))
            out.append((st_leg_lower, Matrix.Translation(knee) @ align_z(foot - knee) @ Rx(180)))
        sh = ST_PELVIS + Vector((sx * ST_SHOULDER[0], ST_SHOULDER[1], ST_SHOULDER[2]))
        out.append((st_claw, Matrix.Translation(sh) @ Ry(-sx * 14) @ Rx(8)))
    return out


def part_verts(fn, M):
    t = MB()
    fn(t, M)
    pts = [tuple(v.co) for v in t.bm.verts]
    t.bm.free()
    return pts


def stiltwalker():
    pose = st_pose()
    b = MB()
    for fn, M in pose:
        fn(b, M)
    hulls = [part_verts(fn, M) for fn, M in pose if fn is not st_head]
    finish('SM_Stiltwalker_Placeholder', b, 'Creature',
           'Static greybox Stiltwalker in its standing pose (silhouette, scale and blockout reference)',
           'bottom centre (between the four spike tips), front -Y',
           ucx_hulls=hulls,
           notes='~2.6 m tall, 1.9 m leg span. Four stilt legs (hip -> high knee -> spike tip), hunched narrow torso, '
                 'small faceless elongated head, two three-segment arms ending in three hooked talons. '
                 'Assembled from the SM_Stilt_* parts; see the manifest for the joint offsets.')
    tag('Creature')
    parts = (('SM_Stilt_Torso', st_torso, 'pelvis centre (root; leg sockets at (+/-%.2f, +/-%.2f, -0.02), shoulders at (+/-%.2f, %.2f, %.2f), '
              'neck at (0, %.2f, %.2f))' % (ST_HIP, ST_HIP, ST_SHOULDER[0], ST_SHOULDER[1], ST_SHOULDER[2], ST_NECK[1], ST_NECK[2]),
              'Torso root. Upright, front -Y.'),
             ('SM_Stilt_Head', st_head, 'neck joint; head extends along -Y', 'Faceless head. Combined pose pitches it down 35 deg.'),
             ('SM_Stilt_LegUpper', st_leg_upper, 'hip joint; segment extends along -Z, knee at (0, 0, -%.3f)' % ST_LU,
              'Use 4x. Combined pose: hip -> knee rises 0.45 m while splaying 0.45 m out.'),
             ('SM_Stilt_LegLower', st_leg_lower, 'knee joint; segment extends along -Z, spike tip at (0, 0, -%.3f)' % ST_LL,
              'Use 4x. Includes two knuckle joints and the bone spike tip (foot contact point).'),
             ('SM_Stilt_Claw', st_claw, 'shoulder joint; arm hangs along -Z, curling toward -Y',
              'Use 2x (mirror not needed). Joints at %s; three hooked talons at the end.' % ', '.join('(0, %.2f, %.2f)' % (p[1], p[2]) for p in ST_ARM[1:])))
    for name, fn, piv, notes in parts:
        b = MB()
        fn(b, Matrix())
        hull = part_verts(fn, Matrix())
        finish(name, b, 'Creature', 'Stiltwalker part for procedural animation', piv, ucx_hulls=[hull], notes=notes)
        tag('Creature')


def build_extras():
    glass_bottle()
    bankers_lamp()
    guest_register()
    wall_clock()
    teal_panel_wall()
    secret_door()
    entrance_canopy()
    snow_drift('SM_SnowDrift_A', 2.8, 1.5, 0.55, 7, 'Low snow drift against walls, posts and the canopy')
    snow_drift('SM_SnowDrift_B', 1.7, 1.1, 0.32, 19, 'Small snow drift / scatter mound')
    stiltwalker()


def clear_scene():
    for ob in list(bpy.data.objects):
        bpy.data.objects.remove(ob, do_unlink=True)
    for c in list(bpy.data.collections):
        bpy.data.collections.remove(c)
    for blk in (bpy.data.meshes, bpy.data.materials, bpy.data.lights, bpy.data.cameras):
        for x in list(blk):
            if x.users == 0:
                blk.remove(x)
    bpy.context.scene.unit_settings.system = 'METRIC'
    bpy.context.scene.unit_settings.scale_length = 1.0


# category -> (origin x, origin y, row pitch, gap, wrap width)  -- display layout only; export resets to identity
GRID = {'Greybox': (0, 30, 7.0, 1.0, 20), 'Furniture': (0, 0, 3.2, 0.8, 12),
        'Props': (0, -12, 0.6, 0.25, 1.8), 'Lighting': (3, -12, 1.6, 0.5, 3)}

GRID.update({'ExtrasSmall': (-25, 50, 0.7, 0.25, 2.2), 'Extras': (-50, 50, 4.5, 0.8, 14),
             'Creature': (-75, 50, 3.0, 0.8, 12)})
ATTACH = {}   # name -> (parent name, matrix relative to parent): display placement for attached parts

def layout():
    cur = {k: [0.0, 0] for k in GRID}
    for a in ASSETS:
        ob = a['obj']
        cat = a.get('grid', a['category'])
        if ob.name.startswith('SM_Wardrobe_Door') or a['name'] in ATTACH:
            continue
        ox, oy, pitch, gap, wrap = GRID[cat]
        vs = ob.data.vertices
        xs = [v.co.x for v in vs]; ys = [v.co.y for v in vs]; zs = [v.co.z for v in vs]
        w = max(xs) - min(xs)
        if cur[cat][0] > 0 and cur[cat][0] + w > wrap:
            cur[cat] = [0.0, cur[cat][1] + 1]
        x = ox + cur[cat][0] - min(xs)
        y = oy - cur[cat][1] * pitch - max(ys)
        cur[cat][0] += w + gap
        a['layout'] = Matrix.Translation((x, y, -min(zs)))
    wr = next(a for a in ASSETS if a['name'] == 'SM_Wardrobe')['layout']
    for a in ASSETS:
        if a['name'] == 'SM_Wardrobe_Door_L':
            a['layout'] = wr @ Tr(0, -WR_D, 0.1) @ Rz(-100)
        elif a['name'] == 'SM_Wardrobe_Door_R':
            a['layout'] = wr @ Tr(WR_W, -WR_D, 0.1) @ Rz(100)
    names = {a['name']: a for a in ASSETS}
    for a in ASSETS:
        if a['name'] in ATTACH:
            p, m = ATTACH[a['name']]
            a['layout'] = names[p]['layout'] @ m
    for a in ASSETS:
        for o in [a['obj']] + a['ucx']:
            o.matrix_world = a['layout']


def build_all():
    clear_scene()
    make_textures()
    ASSETS.clear()
    build_kit()
    build_props()
    build_extras()
    layout()
    return ASSETS


if __name__ == '__main__':
    res = build_all()
    for a in res:
        print('%-28s %-9s tris=%5d ucx=%d dims=%s' % (a['name'], a['category'], a['tris'], len(a['ucx']),
                                                     'x'.join('%.2f' % d for d in a['dims'])))
