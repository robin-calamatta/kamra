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
    # batch 3 (characters, evidence, hub, expedition kit, ending)
    'M_Fabric_Burgundy':     ('#5A1A22', 0.85, 0.0, {}),
    'M_Fabric_Black':        ('#1C1A1A', 0.85, 0.0, {}),
    'M_Porcelain':           ('#E4DED4', 0.30, 0.0, {}),
    'M_Skin_Shadow':         ('#2A231F', 0.70, 0.0, {}),
    'M_Skin_Human':          ('#C9A08A', 0.55, 0.0, {}),
    'M_Eye_White':           ('#E6E0D4', 0.25, 0.0, {}),
    'M_Lips':                ('#7A3B3A', 0.45, 0.0, {}),
    'M_Iron_Cast':           ('#2E2C2A', 0.60, 0.8, {}),
    'M_Cork':                ('#A07C52', 0.95, 0.0, {}),
    'M_Enamel_White':        ('#E6E2D8', 0.20, 0.0, {}),
    'M_Steel_Brushed':       ('#8C8E90', 0.35, 1.0, {}),
    'M_Mirror_Glass':        ('#C8CCCC', 0.05, 1.0, {}),
    'M_Stone_Grey':          ('#6E6A64', 0.85, 0.0, {}),
    'M_Paint_Olive':         ('#5E604A', 0.55, 0.2, {}),
    # winter garden (frozen conservatory)
    'M_PalmTrunk_Dead':      ('#5A5048', 0.90, 0.0, {}),
    'M_Frond_Dead':          ('#6B5A3A', 0.85, 0.0, {}),
    'M_Ice':                 ('#CFE3EA', 0.05, 0.0, {}),
    'M_Iron':                ('#2A2A2C', 0.45, 0.8, {}),
    # creatures 2 / flooded floors
    'M_Choir_Skin':          ('#B9AFA2', 0.60, 0.0, {}),
    'M_Drowned_Skin':        ('#8E9A94', 0.45, 0.0, {}),
    'M_Water_Dark':          ('#0E1A1C', 0.02, 0.0, {}),
    'M_Tile_Ceramic':        ('#C9CFC6', 0.15, 0.0, {}),
    # people (batch 9)
    'M_Gown_White':          ('#D8D2C4', 0.85, 0.0, {}),
    'M_Skin_Dead':           ('#9FA39A', 0.40, 0.0, {}),
    'M_Hair_Dark':           ('#1A1210', 0.60, 0.0, {}),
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


# ================================================================= BATCH 3: characters, evidence, hub, expedition kit, ending
FBK, FBU, PORC, SHAD = 'M_Fabric_Black', 'M_Fabric_Burgundy', 'M_Porcelain', 'M_Skin_Shadow'
SKN, EYE, LIP = 'M_Skin_Human', 'M_Eye_White', 'M_Lips'


def face_at(b, M, rx, ry, rz, skin, hair=None, hair_mat=None, lips=None, closed=False, brows=True, iris=None):
    """Human features on an ellipsoid head (radii rx, ry, rz) whose centre is M's origin; the face looks along -Y.
    Eyes (white, iris, upper lid), brows, nose, lips, ears; optional hair: 'short', 'bob', 'bun', 'long'."""
    hair_mat = hair_mat or 'M_Fabric_Black'
    lips = lips or LIP
    D = lambda x, y, z: Matrix.Diagonal(Vector((x, y, z, 1.0)))

    def surf(x, z, out=0.0):
        k = 1 - (x / rx) ** 2 - (z / rz) ** 2
        return -ry * math.sqrt(max(k, 0.03)) - out

    ez = 0.1 * rz
    for sx in (-1, 1):
        ex = sx * 0.36 * rx
        ey = surf(ex, ez, -0.035 * ry)
        if closed:
            b.sphere((0, 0, 0), 0.15 * ry, skin, 10, 6, M @ Tr(ex, ey - 0.01 * ry, ez) @ D(1.3, 0.55, 0.7))
        else:
            b.sphere((0, 0, 0), 0.14 * ry, EYE, 10, 6, M @ Tr(ex, ey, ez) @ D(1.3, 0.55, 0.8))
            if iris:
                b.sphere((0, 0, 0), 0.105 * ry, iris, 10, 6, M @ Tr(ex, ey - 0.055 * ry, ez) @ D(1.0, 0.4, 1.0))       # the iris
            b.sphere((0, 0, 0), 0.07 * ry if not iris else 0.05 * ry, 'M_Plastic_Black', 8, 5, M @ Tr(ex, ey - 0.07 * ry, ez) @ D(1.0, 0.45, 1.0))
            b.sphere((0, 0, 0), 0.155 * ry, skin, 10, 6, M @ Tr(ex, ey + 0.0 * ry, ez + 0.075 * rz) @ D(1.35, 0.6, 0.42))   # upper lid
        if brows:
            yb = surf(ex, ez + 0.24 * rz, 0.008 * ry)
            b.box((-0.17 * rx, -0.014 * ry, -0.022 * rz), (0.17 * rx, 0.014 * ry, 0.022 * rz), hair_mat,
                  M=M @ Tr(ex, yb, ez + 0.25 * rz) @ Ry(sx * -7))
    yn = surf(0, ez - 0.22 * rz)
    b.hull([(0, yn + 0.03 * ry, ez - 0.02 * rz), (0, yn - 0.2 * ry, ez - 0.44 * rz), (-0.13 * rx, yn - 0.02 * ry, ez - 0.48 * rz),
            (0.13 * rx, yn - 0.02 * ry, ez - 0.48 * rz), (0, yn + 0.03 * ry, ez - 0.5 * rz)], skin, M)             # nose
    for sx in (-1, 1):
        b.sphere((0, 0, 0), 0.035 * ry, 'M_Skin_Shadow', 6, 4, M @ Tr(sx * 0.055 * rx, yn - 0.1 * ry, ez - 0.49 * rz) @ D(1.2, 0.6, 0.6))   # nostrils
        b.sphere((0, 0, 0), 0.075 * ry, skin, 6, 4, M @ Tr(sx * 0.1 * rx, yn - 0.06 * ry, ez - 0.45 * rz) @ D(1.0, 0.8, 0.8))            # the wings of the nose
    ym = surf(0, ez - 0.7 * rz)
    b.sphere((0, 0, 0), 0.17 * rx, lips, 10, 6, M @ Tr(0, ym + 0.012 * ry, ez - 0.7 * rz) @ D(1.0, 0.32, 0.3))       # lips
    b.box((-0.15 * rx, -0.005 * ry, -0.006 * rz), (0.15 * rx, 0.005 * ry, 0.006 * rz), 'M_Plastic_Black',
          M=M @ Tr(0, ym - 0.04 * ry, ez - 0.7 * rz))                                                                # the line of the mouth
    for sx in (-1, 1):
        b.sphere((0, 0, 0), 0.2 * ry, skin, 8, 6, M @ Tr(sx * 0.96 * rx, 0.05 * ry, ez - 0.14 * rz) @ D(0.32, 0.6, 1.0))  # ears
    if hair:
        low = {'short': 0.5, 'bob': 0.85, 'bun': 0.62, 'long': 1.05}[hair]
        pts = []
        for i in range(20):
            for j in range(11):
                th, ph = 2 * math.pi * i / 20, math.pi * j / 10
                x, y, z = math.sin(ph) * math.cos(th) * rx * 1.08, math.sin(ph) * math.sin(th) * ry * 1.09, math.cos(ph) * rz * 1.07
                if z > ez + 0.3 * rz or (y > 0.1 * ry and z > ez - low * rz) or (abs(x) > 0.85 * rx and y > -0.35 * ry and z > ez - 0.1 * rz):
                    pts.append((x, y, z))
        b.hull(pts, hair_mat, M)
        if hair == 'bun':
            b.sphere((0, 0, 0), 0.42 * ry, hair_mat, 12, 7, M @ Tr(0, 0.85 * ry, ez + 0.55 * rz))
        if hair == 'long':
            b.hull([(x, y, z) for x in (-0.8 * rx, 0.8 * rx) for y in (0.35 * ry, 0.95 * ry) for z in (ez - 0.2 * rz, ez - 2.3 * rz)], hair_mat, M)
IRON, CORK, ENW, STEEL, STONE = 'M_Iron_Cast', 'M_Cork', 'M_Enamel_White', 'M_Steel_Brushed', 'M_Stone_Grey'
LIN, IVP, BLK = 'M_Linen_Ivory', 'M_Plastic_Ivory', 'M_Plastic_Black'


def slab_poly(b, pts, z0, z1, mat, fit=True, M=None):
    """Extrude an XY polygon between z0 and z1; faces UV-fitted 0..1 (for decals)."""
    M = M or Matrix()
    b.begin()
    bot = [tuple(M @ Vector((x, y, z0))) for x, y in pts]
    top = [tuple(M @ Vector((x, y, z1))) for x, y in pts]
    b.face(list(reversed(bot)))
    b.face(top)
    n = len(pts)
    for i in range(n):
        k = (i + 1) % n
        b.face([bot[i], bot[k], top[k], top[i]])
    return b.end(mat, fit=fit)


def se_ring(cx, cy, a, bb, z, n=28, p=2.6):
    out = []
    for j in range(n):
        t = 2 * math.pi * j / n
        c, s = math.cos(t), math.sin(t)
        out.append((cx + a * math.copysign(abs(c) ** (2 / p), c), cy + bb * math.copysign(abs(s) ** (2 / p), s), z))
    return out


def loft(b, rings, mat, cap0=None, cap1=None, smooth=True, M=None):
    M = M or Matrix()
    rings = [[tuple(M @ Vector(p)) for p in r] for r in rings]
    b.begin()
    n = len(rings[0])
    for i in range(len(rings) - 1):
        A, B = rings[i], rings[i + 1]
        for j in range(n):
            k = (j + 1) % n
            b.face([A[j], A[k], B[k], B[j]])
    for cap, R in ((cap0, rings[0]), (cap1, rings[-1])):
        if cap is not None:
            c = tuple(M @ Vector(cap))
            for j in range(n):
                b.face([c, R[(j + 1) % n], R[j]])
    return b.end(mat, smooth=smooth)


def box_hull_of(b_fn, M=Matrix()):
    pts = part_verts(b_fn, M)
    mn = [min(p[i] for p in pts) for i in range(3)]
    mx = [max(p[i] for p in pts) for i in range(3)]
    return (tuple(mn), tuple(mx))


# ---------------------------------------------------------------- humanoid characters (stylised, faceless, no likeness)
HUM = {
    'attendant': dict(leg=0.98, hipw=0.19, torso=0.60, sw=0.44, d=0.25, arm=0.72, neck=0.09, head_r=0.10, head_sz=1.25,
                      jacket=FBU, trousers=FBK, sleeve=FBU, skin=SKN, shoe=BLK, hem=0.20, buttons=True, cap=True,
                      shirt=False, hand_sz=1.6, hair='short', hair_mat='M_Wood_WalnutDark'),
    'hollow': dict(leg=1.04, hipw=0.16, torso=0.54, sw=0.36, d=0.20, arm=0.86, neck=0.17, head_r=0.085, head_sz=1.45,
                   jacket=FBK, trousers=FBK, sleeve=FBK, skin=PORC, shoe=BLK, hem=0.10, buttons=False, cap=False,
                   shirt=True, hand_sz=2.4, hair='short', lips='M_Enamel_Burgundy'),
}


def hum_leg(b, M, P):
    L, T = P['leg'], P['trousers']
    k = (0, -0.01, -0.48 * L)
    b.sphere((0, 0, 0), 0.07, T, 10, 6, M)
    ttube(b, (0, 0, 0), k, 0.075, 0.056, T, 10, M)
    b.sphere(k, 0.056, T, 10, 6, M)
    ttube(b, k, (0, 0, -L + 0.08), 0.055, 0.042, T, 10, M)
    b.box((-0.048, -0.21, -L), (0.048, 0.06, -L + 0.085), P['shoe'], bevel=0.025, segs=2, M=M)


def hum_torso(b, M, P):
    t, hw, sw, d, J = P['torso'], P['hipw'], P['sw'], P['d'], P['jacket']
    ell = lambda w, dd, z, n=12: [(w / 2 * math.cos(2 * math.pi * j / n), dd / 2 * math.sin(2 * math.pi * j / n), z) for j in range(n)]
    b.hull(ell(hw + 0.13, 0.21, -0.10) + ell(hw + 0.15, 0.22, 0.06), P['trousers'], M)
    b.hull(ell(hw + 0.17, d * 1.0, -P['hem']) + ell(hw + 0.12, d * 0.85, 0.14) + ell(sw * 0.95, d, 0.62 * t) +
           ell(sw, d * 0.85, t - 0.07) + ell(sw * 0.42, d * 0.5, t), J, M)
    b.cyl(0.062, t - 0.03, t + 0.03, J, 12, M)                                  # collar band
    if P['shirt']:
        b.box((-0.035, -d * 0.44 - 0.004, 0.62 * t), (0.035, -d * 0.44, t - 0.03), LIN, M=M)
        b.box((-0.04, -d * 0.42 - 0.02, t - 0.06), (0.04, -d * 0.42, t - 0.035), BLK, bevel=0.005, M=M)   # bow tie
    if P['buttons']:
        for z in (0.18, 0.31, 0.44):
            b.sphere((0, -d * 0.47, z * t / 0.6 * 0.9), 0.011, BR, 8, 5, M)
        b.box((0.07, -d * 0.47 - 0.006, 0.47 * t), (0.14, -d * 0.47, 0.51 * t), BR, M=M)   # blank brass name bar


def hum_head(b, M, P):
    S = P['skin']
    ttube(b, (0, 0, 0), (0, 0, P['neck'] + 0.04), 0.05, 0.045, S, 10, M)
    r, hc = P['head_r'], P['neck'] + P['head_r'] * 1.15
    b.sphere((0, 0, 0), r, S, 14, 9, M @ Tr(0, 0, hc) @ Matrix.Diagonal(Vector((0.86, 1, 1, 1))), sz=P['head_sz'])
    if P.get('face', True):
        face_at(b, M @ Tr(0, 0, hc), r * 0.86, r, r * P['head_sz'], S, hair=P.get('hair', 'short'), hair_mat=P.get('hair_mat', FBK),
                lips=P.get('lips', LIP))
    if P['cap']:                                                               # peaked staff cap: shadows the face
        top = hc + r * P['head_sz'] * 0.55
        b.cyl(r * 1.02, top - 0.03, top + 0.06, FBU, 16, M, r2=r * 1.12)
        b.cyl(r * 1.05, top - 0.035, top - 0.015, BR, 16, M)
        b.box((-r * 0.85, -r * 1.75, top - 0.035), (r * 0.85, -r * 0.6, top - 0.02), BLK, bevel=0.004, M=M @ Rx(-6))


def hum_arm(b, M, P):
    A, S = P['arm'], P['sleeve']
    e, w = (0, -0.03, -0.44 * A), (0, -0.07, -0.86 * A)
    b.sphere((0, 0, 0), 0.06, S, 10, 6, M)
    ttube(b, (0, 0, 0), e, 0.056, 0.046, S, 10, M)
    b.sphere(e, 0.046, S, 8, 6, M)
    ttube(b, e, w, 0.046, 0.038, S, 10, M)
    if P['shirt']:
        ttube(b, (0, -0.066, -0.84 * A), w, 0.041, 0.041, LIN, 10, M)
    hl = 0.045 * P['hand_sz']
    b.sphere((0, 0, 0), 0.045, P['skin'], 10, 6, M @ Tr(w[0], w[1], w[2] - hl * 0.85) @ Matrix.Diagonal(Vector((0.45, 1, 1, 1))), sz=P['hand_sz'])


def hum_pose(P, legs=True, head_M=None, arm_pitch=0):
    root = Vector((0, 0, P['leg']))
    out = [(hum_torso, Matrix.Translation(root))]
    out.append((hum_head, Matrix.Translation(root + Vector((0, 0, P['torso']))) @ (head_M or Rx(8))))
    for sx in (-1, 1):
        if legs:
            out.append((hum_leg, Matrix.Translation(root + Vector((sx * P['hipw'] / 2, 0, 0)))))
        out.append((hum_arm, Matrix.Translation(root + Vector((sx * (P['sw'] / 2 + 0.02), 0, P['torso'] - 0.07))) @ Ry(-sx * 3) @ Rx(arm_pitch)))
    return out


def character(name, P, pose, extra=None, notes='', use=''):
    b = MB()
    for fn, M in pose:
        fn(b, M, P)
    if extra:
        extra(b)
    H = max(v.co.z for v in b.bm.verts)
    finish(name, b, 'Characters', use, 'bottom centre (between the feet), front -Y',
           ucx_boxes=[((-0.26, -0.22, 0), (0.26, 0.18, H))], notes=notes)
    tag('Characters', 'box')


def character_parts(prefix, P, label):
    t = P['torso']
    specs = (('Torso', hum_torso, 'pelvis centre (root); hips at (+/-%.3f, 0, 0), shoulders at (+/-%.3f, 0, %.2f), neck base at (0, 0, %.2f)'
              % (P['hipw'] / 2, P['sw'] / 2 + 0.02, t - 0.07, t)),
             ('Head', hum_head, 'neck base; head extends along +Z'),
             ('Arm', hum_arm, 'shoulder; arm hangs along -Z (elbow at (0, -0.03, %.2f))' % (-0.44 * P['arm'])),
             ('Leg', hum_leg, 'hip; leg extends along -Z, sole at z = -%.2f (knee at %.2f)' % (P['leg'], -0.48 * P['leg'])))
    for nm, fn, piv in specs:
        b = MB()
        fn(b, Matrix(), P)
        pts = [tuple(v.co) for v in b.bm.verts]
        finish('%s_%s' % (prefix, nm), b, 'Characters', '%s part for procedural animation' % label, piv, ucx_hulls=[pts],
               notes='Use with the other %s_* parts; offsets match the combined placeholder.' % prefix)
        tag('Characters')


def build_characters():
    P = HUM['attendant']
    character('SM_Attendant', P, hum_pose(P, head_M=Rx(12)),
              use='Night clerk (static placeholder). Stands very still behind the desk or at corridor ends',
              notes='~1.98 m with cap. 1970s burgundy staff jacket with brass buttons and a blank brass name bar; peaked cap '
                    'brim shades a dark, featureless face. No likeness of any real person. Parts: SM_Attendant_*.')
    character_parts('SM_Attendant', P, 'Attendant')
    P = HUM['hollow']
    if False: character('SM_HollowGuest_A', P, hum_pose(P, head_M=Rx(18), arm_pitch=4),
              use='Former guest in 1970s evening suit (static placeholder)',
              notes='Porcelain-pale, faceless egg head on a long neck; narrow shoulders and arms that reach the knees. '
                    'Parts: SM_Hollow_Torso/Head/Arm/Leg (made from this guest).')
    PB = dict(P, jacket='M_Fabric_ForestGreen', sleeve=PORC, shirt=False, hem=0.05, head_r=0.08, head_sz=1.55, hair='bun', hair_mat='M_Wood_WalnutDark')
    def gown(b):
        z0 = PB['leg'] + 0.06
        b.lathe([(0, 0.0), (0.44, 0.0), (0.42, 0.06), (0.30, z0 * 0.45), (0.19, z0 * 0.85), (0.15, z0), (0, z0)],
                'M_Fabric_ForestGreen', 20, Matrix.Diagonal(Vector((1.0, 0.8, 1.0, 1.0))))
        b.cyl(0.05, z0 + PB['torso'] - 0.03, z0 + PB['torso'] - 0.01, BR, 12, Matrix())   # brass choker
    if False: character('SM_HollowGuest_B', PB, hum_pose(PB, legs=False, head_M=Ry(14) @ Rx(10)), extra=gown,
              use='Former guest in a 1970s evening gown (static placeholder)',
              notes='Floor-length forest-green gown, bare porcelain arms, head tilted to one side. Uses the same '
                    'SM_Hollow_* parts (legs hidden by the gown; recolour the torso to the gown slot).')
    character_parts('SM_Hollow', P, 'Hollow guest')


# ---------------------------------------------------------------- The Shear (original creature)
SH_ROOT = Vector((0, 0, 1.03))
SH_SPINE = [(0, 0, 0), (0, -0.20, 0.32), (0, -0.42, 0.52), (0, -0.56, 0.54)]
SH_RAD = [0.17, 0.18, 0.13]
SH_SHOULDER = (0.21, -0.42, 0.50)
SH_NECK = (0, -0.62, 0.50)
SH_HIP = 0.14
SH_UA = 0.60
SH_LEG = [(0, 0, 0), (0, -0.18, -0.45), (0, 0.22, -0.80), (0, -0.04, -0.96)]


def sh_body(b, M, P=None):
    b.sphere((0, 0, -0.02), 0.15, SKIN, 12, 7, M, sz=0.75)
    for i in range(3):
        p0, p1 = Vector(SH_SPINE[i]), Vector(SH_SPINE[i + 1])
        d = p1 - p0
        r = SH_RAD[i]
        b.sphere((0, 0, 0), r, SKIN, 14, 8, M @ Matrix.Translation((p0 + p1) / 2) @ align_z(d) @ Matrix.Diagonal(Vector((0.85, 1, 1, 1))),
                 sz=(d.length / 2 + 0.07) / r)
        n = Vector((0, d.z, -d.y)).normalized()
        for f in (0.15, 0.55, 0.9):
            p = p0.lerp(p1, f)
            ttube(b, p + n * r * 0.6, p + n * (r + 0.16 + 0.07 * (i == 1)), 0.03, 0.0, BONE, 6, M)
    for sx in (-1, 1):
        b.sphere((sx * SH_SHOULDER[0], SH_SHOULDER[1], SH_SHOULDER[2]), 0.075, BONE, 10, 6, M)
        b.sphere((sx * SH_HIP, 0, -0.03), 0.07, SKIN, 10, 6, M)
    ttube(b, SH_SPINE[-1], SH_NECK, 0.08, 0.06, SKIN, 10, M)


def sh_head(b, M, P=None):
    pts = []
    for y, w, h in ((0.0, 0.07, 0.07), (-0.12, 0.09, 0.08), (-0.26, 0.07, 0.06), (-0.38, 0.03, 0.03)):
        pts += [(sx * w, y, sz * h) for sx in (-1, 1) for sz in (-1, 0.6, 1)]
    b.hull(pts, SKIN, M)
    for sx in (-1, 1):                                                          # side plates (no eyes, no mouth)
        b.hull([(sx * 0.085, -0.04, -0.05), (sx * 0.1, -0.16, -0.06), (sx * 0.07, -0.34, -0.03),
                (sx * 0.07, -0.04, 0.0), (sx * 0.09, -0.16, 0.0), (sx * 0.05, -0.32, 0.0)], BONE, M)


def sh_arm_upper(b, M, P=None):
    b.sphere((0, 0, 0), 0.065, SKIN, 10, 6, M)
    ttube(b, (0, 0, 0), (0, 0, -SH_UA), 0.062, 0.045, SKIN, 10, M)
    b.sphere((0, 0, -SH_UA), 0.05, BONE, 10, 6, M)


def sh_blade(b, M, P=None):
    ttube(b, (0, 0, 0), (0, 0, -0.24), 0.045, 0.035, SKIN, 10, M)
    shape = [(0.035, -0.18), (-0.045, -0.18), (-0.05, -0.42), (-0.02, -0.85), (0.0, -1.08), (0.03, -0.7), (0.035, -0.4)]
    for s, ang in ((1, 7), (-1, -7)):
        R = Tr(0, 0, -0.26) @ Rx(ang) @ Tr(0, 0, 0.26)
        x0, x1 = (0.0, 0.012) if s > 0 else (-0.012, 0.0)
        b.hull([(x, y, z) for y, z in shape for x in (x0, x1)], BONE, M @ R)
    b.cyl(0.022, -0.02, 0.02, SKIN, 10, M @ Tr(0, 0, -0.26) @ Ry(90))          # pivot knuckle
    b.cyl(0.012, -0.024, 0.024, BONE, 8, M @ Tr(0, 0, -0.26) @ Ry(90))


def sh_leg(b, M, P=None):
    rr = [(0.08, 0.06), (0.055, 0.04), (0.04, 0.03)]
    for i in range(3):
        ttube(b, SH_LEG[i], SH_LEG[i + 1], rr[i][0], rr[i][1], SKIN, 10, M)
        b.sphere(SH_LEG[i + 1], rr[i][1] + 0.01, BONE if i < 2 else SKIN, 8, 6, M)
    f = Vector(SH_LEG[-1])
    for a in (-25, 0, 25):                                                     # three forward toe claws
        d = Rz(a).to_3x3() @ Vector((0, -1, -0.15))
        ttube(b, f, f + d * 0.14, 0.022, 0.0, BONE, 6, M)
    ttube(b, f, f + Vector((0, 0.08, -0.01)), 0.018, 0.0, BONE, 6, M)         # heel spur


def shear_pose():
    out = [(sh_body, Matrix.Translation(SH_ROOT))]
    out.append((sh_head, Matrix.Translation(SH_ROOT + Vector(SH_NECK)) @ Rx(15)))
    for sx in (-1, 1):
        out.append((sh_leg, Matrix.Translation(SH_ROOT + Vector((sx * SH_HIP, 0, -0.03))) @ Ry(-sx * 4)))
        sh = SH_ROOT + Vector((sx * SH_SHOULDER[0], SH_SHOULDER[1], SH_SHOULDER[2]))
        RA = Ry(-sx * 10) @ Rx(-20)
        out.append((sh_arm_upper, Matrix.Translation(sh) @ RA))
        el = sh + RA.to_3x3() @ Vector((0, 0, -SH_UA))
        out.append((sh_blade, Matrix.Translation(el) @ Ry(-sx * 6) @ Rx(-58)))
    return out


def build_shear():
    pose = shear_pose()
    b = MB()
    for fn, M in pose:
        fn(b, M)
    H = max(v.co.z for v in b.bm.verts)
    finish('SM_Shear_Placeholder', b, 'Characters', 'Hunched blade-armed creature (static placeholder)',
           'bottom centre (between the feet), front -Y',
           ucx_hulls=[part_verts(fn, M) for fn, M in pose],
           notes='~%.2f m to the top of the dorsal spines. Digitigrade legs, barrel body leaning forward, eyeless wedge head, '
                 'long arms whose forearms end in paired bone blades that close like shears. Original design.' % H)
    tag('Characters')
    parts = (('SM_Shear_Body', sh_body, 'pelvis centre (root); hips at (+/-%.2f, 0, -0.03), shoulders at (+/-%.2f, %.2f, %.2f), neck at (0, %.2f, %.2f)'
              % (SH_HIP, SH_SHOULDER[0], SH_SHOULDER[1], SH_SHOULDER[2], SH_NECK[1], SH_NECK[2])),
             ('SM_Shear_Head', sh_head, 'neck joint; head extends along -Y'),
             ('SM_Shear_ArmUpper', sh_arm_upper, 'shoulder; extends along -Z, elbow at (0, 0, -%.2f)' % SH_UA),
             ('SM_Shear_Blade', sh_blade, 'elbow; forearm and paired blades extend along -Z; blade hinge at (0, 0, -0.26) about local X'),
             ('SM_Shear_Leg', sh_leg, 'hip; three-segment digitigrade leg along -Z, sole at z = %.2f' % SH_LEG[-1][2]))
    for name, fn, piv in parts:
        b = MB()
        fn(b, Matrix())
        finish(name, b, 'Characters', 'Shear part for procedural animation', piv,
               ucx_hulls=[part_verts(fn, Matrix())], notes='Combined pose in the manifest conventions.')
        tag('Characters')


# ---------------------------------------------------------------- evidence pickups (bottom centre, lying flat)
def ev(name, b, use, box, notes=''):
    finish(name, b, 'Evidence', use, 'bottom centre (lying flat)', ucx_boxes=[box], notes=notes)
    tag('Evidence', 'box')


def build_evidence():
    rnd = random.Random(1974)
    # torn ledger page
    W, H = 0.16, 0.22
    top = [(W / 2 - i * W / 12, H / 2 - rnd.uniform(0, 0.018)) for i in range(13)]
    pts = [(-W / 2, -H / 2), (W / 2, -H / 2)] + top
    b = MB(); slab_poly(b, pts, 0, 0.0015, PAP)
    for i in range(8):                                                           # ruled ink lines (ledger columns)
        y = -H / 2 + 0.02 + i * 0.022
        b.box((-W / 2 + 0.012, y, 0.0015), (W / 2 - 0.012, y + 0.0012, 0.0017), 'M_Paint_Ochre')
    ev('SM_Evidence_LedgerPage', b, 'Torn guest-ledger page (pickup, readable)', ((-W / 2, -H / 2, 0), (W / 2, H / 2, 0.003)),
       'Paper faces UV-fitted 0-1 for a handwriting decal; ruled lines are geometry.')
    # cassette
    b = MB()
    b.box((-0.05, -0.032, 0), (0.05, 0.032, 0.012), BLK, bevel=0.0015)
    b.box((-0.04, -0.012, 0.012), (0.04, 0.026, 0.0124), PAP, fit=True)
    for x in (-0.021, 0.021):
        b.cyl(0.009, 0.012, 0.0128, IVP, 12, Tr(x, 0.006, 0))
    b.box((-0.03, -0.032, 0.0), (0.03, -0.026, 0.0125), BLK)
    ev('SM_Evidence_Cassette', b, 'Unlabelled cassette tape (pickup; plays a recording)', ((-0.05, -0.032, 0), (0.05, 0.032, 0.013)),
       'Blank cream label, fitted UVs.')
    # staff badge
    b = MB()
    b.box((-0.038, -0.012, 0), (0.038, 0.012, 0.0025), BR, bevel=0.001)
    b.box((-0.033, -0.008, 0.0025), (0.033, 0.008, 0.0029), IVP, fit=True)
    ev('SM_Evidence_Badge', b, 'Blank staff name badge (pickup)', ((-0.038, -0.012, 0), (0.038, 0.012, 0.003)), 'Brass bar with a blank ivory insert (decal area).')
    # polaroid
    b = MB()
    b.box((-0.044, -0.0535, 0), (0.044, 0.0535, 0.0012), IVP)
    b.box((-0.0395, -0.03, 0.0012), (0.0395, 0.0495, 0.0015), 'M_Photo_Placeholder', fit=True)
    ev('SM_Evidence_Polaroid', b, 'Instant photo (pickup; swap the photo texture per clue)', ((-0.044, -0.054, 0), (0.044, 0.054, 0.002)),
       'Photo window UV 0-1 on M_Photo_Placeholder.')
    # room-service ticket
    W, H = 0.075, 0.15
    top = [(W / 2 - i * W / 10, H / 2 - (0.004 if i % 2 else 0)) for i in range(11)]
    b = MB(); slab_poly(b, [(-W / 2, -H / 2), (W / 2, -H / 2)] + top, 0, 0.0012, PAP)
    b.box((-W / 2, H / 2 - 0.03, 0.0012), (W / 2, H / 2 - 0.026, 0.0014), 'M_Enamel_Burgundy')
    ev('SM_Evidence_RoomServiceTicket', b, 'Room-service order ticket (pickup)', ((-W / 2, -H / 2, 0), (W / 2, H / 2, 0.002)),
       'Perforated top edge, burgundy header band; UV-fitted for a decal.')
    # child's drawing, folded once and lying half open
    b = MB()
    hw, hd, t = 0.075, 0.105, 0.0012
    off = Tr(0, hd / 2, 0)
    b.box((-hw, -hd, 0), (hw, 0, t), PAP, M=off, fit=True)
    b.box((-hw, -hd, 0), (hw, 0, t), PAP, M=off @ Tr(0, 0, t) @ Rx(-22), fit=True)
    for (x0, y0, x1, y1, m) in ((-0.05, -0.08, -0.01, -0.075, 'M_Paint_Teal'), (-0.03, -0.07, -0.025, -0.03, 'M_Paint_Ochre'),
                                (0.01, -0.06, 0.05, -0.055, 'M_Enamel_Burgundy'), (0.03, -0.05, 0.035, -0.02, 'M_Paint_Teal')):
        b.box((x0, y0, t), (x1, y1, t + 0.0003), m, M=off)
    ev('SM_Evidence_ChildDrawing', b, 'Folded child\'s drawing (pickup; unfolds in the inspect view)',
       ((-hw, -hd / 2, 0), (hw, hd / 2, 0.045)), 'Crayon strokes are abstract geometry; paper faces UV-fitted for the drawing texture.')
    # brass key tag, no number
    b = MB()
    oct_ = [(0.028 * math.cos(a), 0.017 * math.sin(a)) for a in [i * math.pi / 8 for i in range(16)]]
    slab_poly(b, oct_, 0, 0.003, BR, fit=False)
    prof = [(0.009 + 0.0016 * math.cos(a), 0.0016 + 0.0016 * math.sin(a)) for a in [i * math.pi / 4 for i in range(8)]]
    b.lathe(prof, BR, 12, Tr(-0.036, 0, 0))
    ev('SM_Evidence_KeyTag', b, 'Brass key tag with no number (pickup)', ((-0.047, -0.017, 0), (0.028, 0.017, 0.004)),
       'Oval tag with a split ring; face is blank.')


# ---------------------------------------------------------------- hub
def build_hub():
    # evidence board, back centre
    b = MB()
    W, H, D, f = 1.8, 1.2, 0.045, 0.07
    b.box((-W / 2 + f, -0.025, -H / 2 + f), (W / 2 - f, 0, H / 2 - f), CORK)
    for a, bb in (((-W / 2, -H / 2), (W / 2, -H / 2 + f)), ((-W / 2, H / 2 - f), (W / 2, H / 2)),
                  ((-W / 2, -H / 2 + f), (-W / 2 + f, H / 2 - f)), ((W / 2 - f, -H / 2 + f), (W / 2, H / 2 - f))):
        b.box((a[0], -D, a[1]), (bb[0], 0, bb[1]), WD, bevel=0.006)
    b.box((-W / 2 + 0.1, -0.1, -H / 2 - 0.03), (W / 2 - 0.1, 0, -H / 2), WD, bevel=0.004)   # chalk/pin ledge
    rnd = random.Random(12)
    for i in range(9):
        x, z = rnd.uniform(-0.75, 0.75), rnd.uniform(-0.45, 0.45)
        b.cyl(0.0015, 0, 0.012, STEEL, 6, Tr(x, -0.025, z) @ Rx(90))
        b.sphere((x, -0.04, z), 0.007, 'M_Enamel_Burgundy' if i % 2 else BR, 8, 5)
    finish('SM_EvidenceBoard', b, 'Hub', 'Hub evidence board: pin evidence and string between clues',
           'back centre (wall plane y=0, board centre at x=0, z=0)', ucx_boxes=[((-W / 2, -0.1, -H / 2 - 0.03), (W / 2, 0, H / 2))],
           notes='1.8 x 1.2 m cork in a walnut frame, small ledge and nine loose pins. Hang the centre ~1.5 m up. '
                 'Cork face is a flat plane at y=-0.025 for pinned decals.')
    tag('Hub', 'box')
    # elevator: infill for the 2 x 2.5 opening of SM_Wall_4x3_DoubleDoor with a 1.2 x 2.1 lift opening
    T, OW, OH = WALL_T, 2.0, 2.5
    lx0, lx1, lz1 = 0.4, 1.6, 2.1
    xs, zs = [0, lx0, lx1, OW], [0, lz1, OH]
    solid = lambda i, k: 0 <= i < 3 and 0 <= k < 2 and not (i == 1 and k == 0)
    b = MB(); b.begin()
    for i in range(3):
        for k in range(2):
            if not solid(i, k):
                continue
            x0, x1, z0, z1 = xs[i], xs[i + 1], zs[k], zs[k + 1]
            b.face([(x0, -T, z0), (x1, -T, z0), (x1, -T, z1), (x0, -T, z1)])
            b.face([(x0, 0, z0), (x0, 0, z1), (x1, 0, z1), (x1, 0, z0)])
            for cond, quad in ((not solid(i - 1, k), [(x0, -T, z0), (x0, -T, z1), (x0, 0, z1), (x0, 0, z0)]),
                               (not solid(i + 1, k), [(x1, -T, z0), (x1, 0, z0), (x1, 0, z1), (x1, -T, z1)]),
                               (not solid(i, k - 1), [(x0, -T, z0), (x0, 0, z0), (x1, 0, z0), (x1, -T, z0)]),
                               (not solid(i, k + 1), [(x0, -T, z1), (x1, -T, z1), (x1, 0, z1), (x0, 0, z1)])):
                if cond:
                    b.face(quad)
    b.end('M_Wallpaper_Cream')
    yf, A = -T, 0.1
    for a, bb in (((lx0 - A, 0), (lx0, lz1 + A)), ((lx1, 0), (lx1 + A, lz1 + A)), ((lx0, lz1), (lx1, lz1 + A))):
        b.box((a[0], yf - 0.02, a[1]), (bb[0], yf, bb[1]), BR, bevel=0.004)
    cx, cz, R = 1.0, 2.33, 0.15                                                   # floor-indicator dial
    semi = [(cx + R * math.cos(math.radians(a)), cz + R * math.sin(math.radians(a))) for a in range(0, 181, 15)]
    b.prism_x([(-x, z) for x, z in semi], yf - 0.012, yf, BR, M=Rz(90))
    semi2 = [(cx + (R - 0.02) * math.cos(math.radians(a)), cz + 0.01 + (R - 0.03) * math.sin(math.radians(a))) for a in range(0, 181, 15)]
    b.prism_x([(-x, z) for x, z in semi2], yf - 0.015, yf - 0.012, IVP, M=Rz(90))
    for i in range(7):
        a = math.radians(165 - i * 25)
        b.box((-0.003, -0.002, -0.012), (0.003, 0, 0.012), BLK,
              M=Tr(cx + (R - 0.05) * math.cos(a), yf - 0.015, cz + 0.01 + (R - 0.06) * math.sin(a)) @ Ry(90 - math.degrees(a)))
    b.box((-0.003, -0.003, 0), (0.003, 0, R - 0.06), BLK, M=Tr(cx, yf - 0.017, cz + 0.01) @ Ry(-40))       # needle stuck on a floor
    b.sphere((cx, yf - 0.018, cz + 0.01), 0.01, BR, 8, 5)
    b.box((lx1 + 0.16, yf - 0.012, 1.0), (lx1 + 0.26, yf, 1.25), BR, bevel=0.004)  # call-button plate
    for z in (1.07, 1.18):
        b.cyl(0.018, 0, 0.012, IVP, 12, Tr(lx1 + 0.21, yf - 0.012, z) @ Rx(90))
    finish('SM_ElevatorDoors', b, 'Hub', 'Lift front: fills the SM_Wall_4x3_DoubleDoor opening with a 1.2 x 2.1 m lift door, brass surround and floor dial',
           'opening bottom-left corner on wall back plane (y=0) - place at wall x=1.0 like SM_DoorFrame_2x2p5',
           ucx_boxes=[((0, -T, 0), (lx0, 0, OH)), ((lx0, -T, lz1), (lx1, 0, OH)), ((lx1, -T, 0), (OW, 0, OH))],
           notes='Doors: two SM_ElevatorDoor_Panel at local (0.4, 0.035, 0) and (1.0, 0.035, 0); they sit just behind the wall and '
                 'slide sideways 0.6 m each to open. Dial needle is part of this mesh.')
    tag('Hub', 'box')
    b = MB()
    w, h, t = 0.6, 2.1, 0.03
    b.box((0, -t, 0), (w, 0, h), BR)
    for z0, z1 in ((0.15, 0.95), (1.1, 1.95)):
        b.box((0.08, -t - 0.006, z0), (w - 0.08, -t, z1), BR, bevel=0.003)
        b.box((0.14, -t - 0.009, z0 + 0.06), (w - 0.14, -t - 0.006, z1 - 0.06), BR, bevel=0.002)
    finish('SM_ElevatorDoor_Panel', b, 'Hub', 'Sliding brass lift door panel (use two)', 'bottom-left-back corner',
           ucx_boxes=[((0, -t - 0.009, 0), (w, 0, h))], notes='0.6 x 2.1 x 0.03 m; slide along X to open.')
    tag('Hub', 'box')
    ATTACH['SM_ElevatorDoor_Panel'] = ('SM_ElevatorDoors', Tr(0.4, 0.035, 0))
    # lectern for the guest register
    b = MB()
    b.box((-0.27, -0.22, 0), (0.27, 0.22, 0.06), WDK, bevel=0.01)
    b.box((-0.15, -0.12, 0.06), (0.15, 0.12, 0.95), WD, bevel=0.01)
    b.box((-0.18, -0.15, 0.86), (0.18, 0.15, 0.95), WDK, bevel=0.008)
    top = Tr(0, 0, 1.0) @ Rx(15)
    b.box((-0.31, -0.24, -0.02), (0.31, 0.24, 0.02), WD, bevel=0.006, M=top)
    b.box((-0.29, -0.245, 0.02), (0.29, -0.225, 0.045), BR, M=top)               # brass book lip
    finish('SM_GuestRegister_Stand', b, 'Hub', 'Lectern for the guest register (hub save point / ledger)', 'bottom centre',
           ucx_boxes=[((-0.27, -0.22, 0), (0.27, 0.22, 0.95)), ((-0.31, -0.25, 0.92), (0.31, 0.25, 1.09))],
           notes='Top slopes 15 deg toward -Y; place SM_GuestRegister on it at local (0, 0, 1.02) rotated 15 deg about X.')
    tag('Hub', 'box')
    # large key with oversized tag
    b = MB()
    ring = [(0.016 + 0.003 * math.cos(a), 0.003 + 0.003 * math.sin(a)) for a in [i * math.pi / 4 for i in range(8)]]
    b.lathe(ring, BR, 14, Tr(-0.05, 0, 0))
    b.tube((-0.034, 0, 0.003), (0.05, 0, 0.003), 0.0035, BR, 8)
    b.box((0.03, -0.012, 0), (0.036, 0, 0.006), BR)
    b.box((0.042, -0.016, 0), (0.05, 0, 0.006), BR)
    b.box((-0.11, -0.003, 0), (-0.066, 0.003, 0.004), BR)                       # split ring link
    tag_pts = [(-0.24, -0.026), (-0.12, -0.026), (-0.105, 0), (-0.12, 0.026), (-0.24, 0.026), (-0.255, 0)]
    slab_poly(b, tag_pts, 0, 0.008, 'M_Enamel_Burgundy', fit=True)
    slab_poly(b, [(x * 1.0, y * 1.12) for x, y in tag_pts], 0, 0.006, BR, fit=False, M=Tr(-0.0, 0, 0))
    finish('SM_KeyRingLarge', b, 'Hub', 'Master key on an oversized enamel tag (hub key item)', 'bottom centre (lying flat)',
           ucx_boxes=[((-0.255, -0.03, 0), (0.07, 0.02, 0.009))], notes='Tag is blank and UV-fitted for a decal.')
    tag('Hub', 'box')


# ---------------------------------------------------------------- interiors: ballroom, kitchen, dining, library, study, bar, games, stair, service
OLV = 'M_Paint_Olive'
BOOK_MATS = ['M_Fabric_Burgundy', 'M_Fabric_ForestGreen', 'M_Fabric_Mustard', 'M_Paint_Ochre', LEA, WDK, 'M_Fabric_Sage', 'M_Paint_Teal', LIN]


def inr(name, b, use, boxes=(), pivot=FLOOR_PIVOT, notes='', hulls=(), large=False):
    finish(name, b, 'Interiors', use, pivot, ucx_boxes=list(boxes), ucx_hulls=list(hulls), notes=notes)
    tag('InteriorsLarge' if large else 'Interiors', 'box' if boxes and not hulls else 'hull')


def book_run(b, x0, x1, y_back, z, rnd, max_h):
    x = x0
    while x < x1 - 0.02:
        w = rnd.uniform(0.022, 0.05)
        if x + w > x1:
            break
        if rnd.random() < 0.06:                                    # occasional gap or leaning book
            x += w
            continue
        h = rnd.uniform(0.6, 1.0) * max_h
        d = rnd.uniform(0.2, 0.27)
        b.box((x, y_back - d, z), (x + w, y_back, z + h), rnd.choice(BOOK_MATS))
        x += w + 0.002


def mini_bottle(b, x, y, z, h, r, mat):
    b.lathe([(0, 0), (r, 0), (r, h * 0.62), (r * 0.42, h * 0.8), (r * 0.36, h), (0, h)], mat, 8, Tr(x, y, z))


def build_interiors():
    rnd = random.Random(1972)
    # --- library
    b = MB()
    W, D, H = 1.0, 0.35, 2.4
    b.box((0, -D, 0), (0.03, 0, H), WD); b.box((W - 0.03, -D, 0), (W, 0, H), WD)
    b.box((0, -0.015, 0), (W, 0, H), WDK)
    b.box((-0.02, -D - 0.03, H - 0.06), (W + 0.02, 0, H), WDK, bevel=0.008)
    b.box((0, -D - 0.01, 0), (W, -D + 0.02, 0.1), WDK)
    zs = [0.1, 0.5, 0.88, 1.26, 1.64, 2.02]
    for i, z in enumerate(zs):
        b.box((0.03, -D, z), (W - 0.03, -0.015, z + 0.025), WD)
        top = zs[i + 1] if i + 1 < len(zs) else H - 0.06
        book_run(b, 0.04, W - 0.04, -0.02, z + 0.025, rnd, min(0.3, top - z - 0.06))
    inr('SM_Bookshelf_Tall', b, 'Library bookcase with baked-in book spines', [((0, -D, 0), (W, 0, H))],
        notes='1.0 x 0.35 x 2.4 m, six shelves of random-width books in the palette colours (no titles or text).')
    b = MB()
    Wl, top, foot = 0.45, (0.0, 2.45), (-0.9, 0.0)
    for x in (0.0, Wl):
        ttube(b, (x, foot[0], 0.05), (x, top[0] - 0.04, top[1]), 0.022, 0.02, WD, 8)
        b.cyl(0.045, -0.015, 0.015, 'M_Rubber_Black', 12, Tr(x, foot[0], 0.045) @ Ry(90))
        b.tube((x, -0.04, top[1]), (x, 0.0, top[1] + 0.06), 0.012, BR, 6)
        b.tube((x, 0.0, top[1] + 0.06), (x, 0.03, top[1] - 0.02), 0.012, BR, 6)
    for i in range(1, 9):
        f = i / 9
        y = foot[0] + (top[0] - 0.04 - foot[0]) * f
        z = 0.05 + (top[1] - 0.05) * f
        b.box((0, y - 0.03, z - 0.012), (Wl, y + 0.03, z + 0.012), WD)
    inr('SM_Bookshelf_Ladder', b, 'Rolling library ladder leaning on SM_Bookshelf_Tall', [], pivot='bottom-left at the wheels; top hooks at y=0 (hang on the shelf face)',
        hulls=[[(x, y, z) for x in (0, Wl) for (y, z) in ((foot[0] - 0.05, 0), (foot[0] + 0.05, 0), (0.03, top[1] + 0.06), (-0.06, top[1]))]],
        notes='0.45 m wide, 2.5 m tall, eight treads, brass top hooks, rubber wheels. Place with y=0 on the bookcase front.')
    # --- stone fireplace (mountain-lodge style)
    b = MB()
    W, D = 2.4, 0.5
    for x0, x1 in ((0, 0.55), (W - 0.55, W)):
        z = 0.0
        k = 0
        while z < 1.25:
            hh = 0.22 + 0.06 * rnd.random()
            j = 0.03 * rnd.random()
            b.box((x0 + j * (k % 2), -D + j, z), (x1 - j * ((k + 1) % 2), 0, min(1.25, z + hh)), STONE, bevel=0.02)
            z += hh + 0.008
            k += 1
    b.box((0.55, -D + 0.04, 0.95), (W - 0.55, 0, 1.25), STONE, bevel=0.02)           # lintel
    b.box((0.55, -0.12, 0.0), (W - 0.55, 0, 0.95), IRON)                             # firebox back
    b.box((0.55, -D, 0.0), (W - 0.55, -0.12, 0.04), IRON)
    b.box((-0.1, -D - 0.08, 1.25), (W + 0.1, 0, 1.33), WDK, bevel=0.01)              # walnut mantel
    b.box((-0.3, -D - 0.6, 0), (W + 0.3, -D + 0.02, 0.1), STONE, bevel=0.015)        # hearth
    for x in (0.85, W - 0.85):
        b.box((x - 0.02, -0.42, 0.04), (x + 0.02, -0.12, 0.08), IRON)
        b.tube((x, -0.42, 0.08), (x, -0.42, 0.24), 0.02, IRON, 6)
    for i, (y, z) in enumerate(((-0.3, 0.14), (-0.22, 0.14), (-0.26, 0.22))):
        b.cyl(0.055, 0.75, W - 0.75, WDK, 8, Tr(0, y, z) @ Ry(90))
    inr('SM_Fireplace_Stone', b, 'Stacked-stone lodge fireplace with walnut mantel, back against a wall', [((-0.3, -D - 0.6, 0), (W + 0.3, 0, 0.1)),
        ((0, -D, 0), (0.55, 0, 1.33)), ((W - 0.55, -D, 0), (W, 0, 1.33)), ((0.55, -D, 0.95), (W - 0.55, 0, 1.33))],
        notes='2.4 m wide, mantel at 1.33 m, hearth 0.6 m deep. Iron firebox with dogs and three logs; add a fire light/VFX in UE.')
    # --- wingback reading chair and round side table
    b = MB()
    F = 'M_Fabric_ForestGreen'
    b.box((0.08, -0.78, 0.12), (0.77, -0.12, 0.42), F, bevel=0.03, segs=2)
    b.box((0.1, -0.76, 0.42), (0.75, -0.16, 0.5), F, bevel=0.04, segs=2)
    b.hull([(x, y, z) for x in (0.1, 0.75) for (y, z) in ((-0.2, 0.42), (-0.06, 0.42), (-0.06, 1.12), (-0.16, 1.1))], F)
    for sx, x in ((-1, 0.0), (1, 0.85)):
        xi = x + (0.1 if sx < 0 else -0.1)
        b.hull([(xx, y, z) for xx in (x, xi) for (y, z) in ((-0.8, 0.12), (-0.1, 0.12), (-0.08, 1.05), (-0.4, 0.95), (-0.8, 0.62))], F)
        b.cyl(0.06, -0.82, -0.3, F, 10, Tr((x + xi) / 2, 0, 0.64) @ Rx(-90))
    for x in (0.06, 0.79):
        for y in (-0.76, -0.08):
            b.cyl(0.025, 0, 0.12, WD, 8, Tr(x, y, 0), r2=0.03)
    inr('SM_ReadingChair_Wingback', b, 'Wingback reading chair (library/study)', [((0, -0.85, 0), (0.85, 0, 0.5)), ((0, -0.2, 0.5), (0.85, 0, 1.12))],
        notes='Forest-green fabric, walnut feet. High wings hide a seated figure from the side.')
    b = MB()
    b.lathe([(0, 0), (0.2, 0), (0.2, 0.025), (0.06, 0.05), (0.035, 0.12), (0.03, 0.5), (0.06, 0.56), (0, 0.56)], WD, 16)
    b.cyl(0.26, 0.56, 0.6, WD, 24)
    inr('SM_SideTable_Round', b, 'Round pedestal side table (0.52 m, 0.6 m high)', [], pivot='bottom centre',
        hulls=[[(0.26 * math.cos(a), 0.26 * math.sin(a), z) for a in [i * math.pi / 4 for i in range(8)] for z in (0, 0.6)]])
    # --- dining
    b = MB()
    W, D, H = 3.2, 1.0, 0.76
    b.box((0, -D, H - 0.04), (W, 0, H), WD, bevel=0.008)
    b.box((0.08, -D + 0.08, H - 0.14), (W - 0.08, -0.08, H - 0.04), WD)
    for x in (0.1, W / 2 - 0.04, W - 0.18):
        for y in (-D + 0.1, -0.18):
            b.cyl(0.04, 0, H - 0.14, WD, 10, Tr(x + 0.04, y + 0.04, 0), r2=0.035)
    inr('SM_DiningTable_Long', b, 'Long walnut dining table, seats ten (four a side, one at each end)', [((0, -D, 0), (W, 0, H))],
        notes='3.2 x 1.0 m; six turned legs. Chairs at 0.6 m spacing.')
    b = MB()
    W, D = 0.48, 0.5
    for x in (0.02, W - 0.05):
        b.box((x, -D + 0.02, 0), (x + 0.03, -D + 0.05, 0.46), WD)
        b.box((x, -0.05, 0), (x + 0.03, -0.02, 1.0), WD)
    b.box((0.0, -D, 0.43), (W, 0, 0.47), WD, bevel=0.005)
    b.box((0.02, -D + 0.02, 0.47), (W - 0.02, -0.03, 0.51), 'M_Fabric_Burgundy', bevel=0.015, segs=2)
    b.box((0.05, -0.06, 0.58), (W - 0.05, -0.02, 0.94), 'M_Fabric_Burgundy', bevel=0.012, segs=2)
    b.box((0.02, -0.05, 0.94), (W - 0.02, -0.02, 1.0), WD, bevel=0.005)
    inr('SM_DiningChair', b, 'Dining chair, walnut with burgundy upholstery', [((0, -D, 0), (W, 0, 0.51)), ((0, -0.06, 0.51), (W, 0, 1.0))])
    # --- kitchen
    b = MB()
    W, D, H = 1.8, 0.9, 0.9
    b.box((0, -D, 0.1), (W, 0, H), STEEL)
    for x in (0.05, W - 0.05):
        for y in (-D + 0.05, -0.05):
            b.cyl(0.03, 0, 0.1, STEEL, 8, Tr(x, y, 0))
    b.box((0, -0.06, H), (W, 0, H + 0.35), STEEL)                                    # backsplash
    for i in range(3):
        for j in range(2):
            cx, cy = 0.3 + i * 0.6, -0.62 + j * 0.32
            b.box((cx - 0.13, cy - 0.13, H), (cx + 0.13, cy + 0.13, H + 0.012), IRON)
            b.cyl(0.07, H + 0.012, H + 0.03, IRON, 10, Tr(cx, cy, 0))
    for x0 in (0.05, W / 2 + 0.025):
        b.box((x0, -D - 0.01, 0.18), (x0 + W / 2 - 0.075, -D, 0.62), STEEL, bevel=0.004)
        b.tube((x0 + 0.06, -D - 0.05, 0.58), (x0 + W / 2 - 0.135, -D - 0.05, 0.58), 0.012, STEEL, 8)
        b.box((x0 + 0.08, -D - 0.012, 0.3), (x0 + W / 2 - 0.155, -D - 0.01, 0.48), 'M_Glass_Frosted')
    for i in range(6):
        b.cyl(0.02, 0, 0.03, BLK, 10, Tr(0.25 + i * 0.26, -D, 0.75) @ Rx(90))
    b.hull([(x, y, z) for x in (-0.05, W + 0.05) for (y, z) in ((-D - 0.1, 1.95), (0, 1.95), (0, 2.5), (-0.35, 2.5), (-D - 0.1, 2.05))], STEEL)
    b.box((W / 2 - 0.25, -0.45, 2.5), (W / 2 + 0.25, -0.05, 3.0), STEEL)
    inr('SM_KitchenRange', b, '1970s commercial steel range (six burners, twin ovens) with extraction hood', [((0, -D - 0.06, 0), (W, 0, H + 0.35)),
        ((-0.05, -D - 0.1, 1.95), (W + 0.05, 0, 3.0))], notes='1.8 m wide; hood 1.95-2.5 m with duct to 3.0 m (ceiling). Knobs are black, no branding.')
    b = MB()
    W, D, H = 2.0, 0.65, 0.92
    b.box((0, -D + 0.06, 0), (W, 0, 0.1), BLK)
    b.box((0, -D + 0.02, 0.1), (W, 0, H - 0.04), STEEL)
    b.box((-0.01, -D - 0.01, H - 0.04), (W + 0.01, 0, H), STEEL, bevel=0.004)
    b.box((0, -0.03, H), (W, 0, H + 0.15), STEEL)
    for i in range(4):
        x0 = 0.03 + i * 0.4925
        b.box((x0, -D + 0.012, 0.14), (x0 + 0.47, -D + 0.02, H - 0.08), STEEL, bevel=0.003)
        b.tube((x0 + 0.38, -D, H - 0.2), (x0 + 0.38, -D, H - 0.32), 0.008, STEEL, 6)
    inr('SM_KitchenCounter_2m', b, 'Steel base-cabinet counter run, 2 m', [((0, -D, 0), (W, 0, H + 0.15))], notes='Tiles every 2 m; upstand at the back.')
    b = MB()
    W, D, H = 2.4, 1.0, 0.92
    b.box((0, -D, H - 0.04), (W, 0, H), STEEL, bevel=0.004)
    b.box((W - 0.8, -D + 0.05, H), (W - 0.05, -0.05, H + 0.06), WD)                  # butcher block
    b.box((0.05, -D + 0.05, 0.18), (W - 0.05, -0.05, 0.2), STEEL)
    for x in (0.05, W - 0.05):
        for y in (-D + 0.05, -0.05):
            b.tube((x, y, 0), (x, y, H - 0.04), 0.022, STEEL, 8)
    inr('SM_KitchenIsland', b, 'Steel prep island with an undershelf and a walnut butcher block', [((0, -D, 0), (W, 0, H + 0.06))],
        notes='Open underneath (crouch cover between the legs).')
    b = MB()
    w, h, t = 0.955, 2.175, 0.1
    b.box((0, -t, 0), (w, 0, h), STEEL)
    b.box((0.05, -t - 0.004, 0.05), (w - 0.05, -t, h - 0.05), STEEL, bevel=0.003)
    for z in (0.35, h - 0.35):
        b.box((-0.02, -t - 0.03, z - 0.06), (0.22, -t, z + 0.06), STEEL, bevel=0.005)
        b.cyl(0.025, z - 0.1, z + 0.1, STEEL, 10, Tr(-0.01, -t - 0.02, 0))
    b.box((w - 0.16, -t - 0.06, 0.95), (w - 0.06, -t, 1.15), STEEL, bevel=0.01)
    b.tube((w - 0.11, -t - 0.06, 1.05), (w - 0.38, -t - 0.08, 1.05), 0.018, STEEL, 8)
    b.box((0.25, -t - 0.006, 1.45), (0.7, -t - 0.004, 1.65), 'M_Glass_Frosted')
    inr('SM_WalkInFridgeDoor', b, 'Insulated walk-in cold-room door leaf with lever latch and strap hinges', [((0, -t, 0), (w, 0, h))],
        pivot='hinge axis: left-back edge, bottom (like SM_Door_Leaf)', notes='Fits SM_DoorFrame_1x2p2 / SM_Wall_4x3_Door; 0.1 m thick, so it fills more of the reveal.')
    b = MB()
    for sx in (-1, 1):
        for sy in (-1, 1):
            b.tube((sx * 0.5, sy * 0.18, 0), (sx * 0.55, sy * 0.22, -0.9), 0.008, IRON, 6)
    loft(b, [se_ring(0, 0, 0.62, 0.26, -0.9, 24, 2.0), se_ring(0, 0, 0.62, 0.26, -0.93, 24, 2.0),
             se_ring(0, 0, 0.58, 0.22, -0.93, 24, 2.0), se_ring(0, 0, 0.58, 0.22, -0.9, 24, 2.0)], IRON, smooth=False)
    b.cyl(0.06, -0.01, 0, IRON, 8)
    for i, a in enumerate(range(0, 360, 36)):
        x, y = 0.6 * math.cos(math.radians(a)), 0.24 * math.sin(math.radians(a))
        b.tube((x, y, -0.93), (x, y, -1.0), 0.005, IRON, 6)
        r = 0.08 + 0.03 * (i % 3)
        b.lathe([(0, -0.1 - r * 0.9), (r, -0.1 - r * 0.9), (r, -0.1), (r * 1.05, -0.1), (0, -0.1)], STEEL, 12, Tr(x, y, -0.9))
        b.tube((x, y, -1.0), (x + 0.02, y, -1.0), 0.006, BLK, 6)
    inr('SM_PotRack', b, 'Hanging iron pot rack with ten steel pans', [], pivot='top centre (ceiling mount)',
        hulls=[[(x, y, z) for x in (-0.65, 0.65) for y in (-0.3, 0.3) for z in (0, -1.3)]],
        notes='Hangs 0.9 m below the ceiling on four rods; pots swing nicely as physics props if split later.')
    b = MB()
    W, D, H = 1.5, 0.65, 0.92
    b.box((0, -D, H - 0.04), (W, 0, H), STEEL)
    for x0 in (0.08, 0.78):
        b.box((x0, -D + 0.08, H - 0.32), (x0 + 0.64, -0.08, H - 0.3), STEEL)
        for a, c in (((x0, -D + 0.08), (x0 + 0.64, -D + 0.1)), ((x0, -0.1), (x0 + 0.64, -0.08)),
                     ((x0, -D + 0.08), (x0 + 0.02, -0.08)), ((x0 + 0.62, -D + 0.08), (x0 + 0.64, -0.08))):
            b.box((a[0], a[1], H - 0.32), (c[0], c[1], H), STEEL)
    for x in (0.04, W - 0.04):
        for y in (-D + 0.04, -0.04):
            b.tube((x, y, 0), (x, y, H - 0.04), 0.02, STEEL, 8)
    b.box((0, -0.04, H), (W, 0, H + 0.3), STEEL)
    b.tube((W / 2, -0.02, H + 0.12), (W / 2, -0.02, H + 0.45), 0.015, STEEL, 8)
    b.tube((W / 2, -0.02, H + 0.45), (W / 2, -0.32, H + 0.4), 0.014, STEEL, 8)
    inr('SM_Sink_Steel', b, 'Double-bowl commercial steel sink on legs with a swan-neck tap', [((0, -D, 0), (W, 0, H + 0.3))],
        notes='Bowls are open boxes 0.3 m deep (collision solid).')
    # --- bar
    b = MB()
    W, D, H = 4.0, 0.7, 1.1
    b.box((0, -D + 0.05, 0), (W, -D + 0.12, H - 0.06), WD)
    for i in range(1, 8):
        b.box((i * 0.5 - 0.01, -D + 0.04, 0.12), (i * 0.5 + 0.01, -D + 0.05, H - 0.12), BR)
    b.box((-0.03, -D - 0.06, H - 0.05), (W + 0.03, -0.25, H), 'M_Marble_Cream', bevel=0.006)
    b.cyl(0.04, -0.02, W + 0.02, LEA, 10, Tr(0, -D - 0.04, H - 0.07) @ Ry(90))      # padded arm rest
    b.tube((0.05, -D - 0.2, 0.2), (W - 0.05, -D - 0.2, 0.2), 0.025, BR, 10)          # foot rail
    for x in (0.3, 1.3, 2.3, 3.3):
        b.tube((x, -D + 0.05, 0.2), (x, -D - 0.2, 0.2), 0.012, BR, 6)
    b.box((0, -D + 0.12, 0.75), (W, -0.25, 0.78), WD)
    b.box((0, -0.35, 0.3), (W, -0.25, 0.32), WD)
    for x0, x1 in ((0, 0.06), (W - 0.06, W)):
        b.box((x0, -D + 0.05, 0), (x1, -0.25, H - 0.05), WD)
    inr('SM_BarCounter_4m', b, 'Lounge bar counter, 4 m: walnut front with brass strips, marble top, leather arm rest, brass foot rail',
        [((0, -D - 0.06, 0), (W, -D + 0.12, H)), ((0, -D - 0.06, H - 0.06), (W, -0.25, H))],
        notes='Guests at -Y; open service side behind with two shelves. Pair with SM_BarBackShelf 1.2 m behind.')
    b = MB()
    W, D, H = 3.0, 0.4, 2.4
    b.box((0, -0.5, 0), (W, 0, 0.9), WDK)
    b.box((-0.02, -0.52, 0.9), (W + 0.02, 0, 0.94), 'M_Marble_Cream', bevel=0.004)
    for i in range(4):
        b.box((0.08 + i * 0.73, -0.505, 0.1), (0.73 + i * 0.73, -0.5, 0.8), WD, bevel=0.003)
    b.box((0, -0.02, 0.94), (W, 0, H), WDK)
    b.box((0.08, -0.025, 1.0), (W - 0.08, -0.02, H - 0.1), 'M_Mirror_Glass', fit=True)
    for x0, x1 in ((0, 0.06), (W - 0.06, W)):
        b.box((x0, -D, 0.94), (x1, 0, H), WD)
    b.box((-0.03, -D - 0.03, H - 0.08), (W + 0.03, 0, H), WD, bevel=0.006)
    GM = ['M_Glass_Green', 'M_Glass_Frosted', 'M_Paint_Ochre', 'M_Enamel_Burgundy', 'M_Glass_Green', 'M_Paint_Ochre']
    for z in (0.94, 1.42, 1.86):
        if z > 1:
            b.box((0.06, -D + 0.05, z - 0.012), (W - 0.06, -0.02, z), 'M_Glass_Frosted')
        x = 0.12
        while x < W - 0.12:
            h = rnd.uniform(0.24, 0.33)
            mini_bottle(b, x, -0.2 + rnd.uniform(-0.05, 0.05), z, h, rnd.uniform(0.03, 0.042), rnd.choice(GM))
            x += rnd.uniform(0.1, 0.16)
    inr('SM_BarBackShelf', b, 'Back bar: cabinet base, mirror panel and two glass shelves of unlabelled bottles', [((0, -0.52, 0), (W, 0, 0.94)), ((0, -D - 0.03, 0.94), (W, 0, H))],
        notes='3 x 2.4 m. Mirror is an M_Mirror_Glass plane (UV 0-1). Bottles are baked in, no labels.')
    b = MB()
    b.lathe([(0, 0), (0.22, 0), (0.2, 0.025), (0.05, 0.04), (0, 0.04)], BR, 18)
    b.cyl(0.03, 0.04, 0.7, STEEL, 10)
    b.lathe([(0.16, 0.28), (0.18, 0.29), (0.16, 0.3), (0.14, 0.29)], BR, 18)
    b.lathe([(0, 0.7), (0.2, 0.7), (0.21, 0.74), (0.19, 0.78), (0, 0.79)], LEA, 20)
    inr('SM_BarStool', b, 'Bar stool, leather seat on a brass base', [], pivot='bottom centre',
        hulls=[[(0.21 * math.cos(a), 0.21 * math.sin(a), z) for a in [i * math.pi / 4 for i in range(8)] for z in (0, 0.79)]])
    # --- games room
    b = MB()
    W, D, H = 2.7, 1.5, 0.8
    b.box((0, -D, H - 0.2), (W, 0, H - 0.05), WD, bevel=0.01)
    b.box((0.14, -D + 0.14, H - 0.05), (W - 0.14, -0.14, H - 0.04), 'M_Fabric_ForestGreen')
    for a, c in (((0.08, -D + 0.08), (W - 0.08, -D + 0.14)), ((0.08, -0.14), (W - 0.08, -0.08)),
                 ((0.08, -D + 0.08), (0.14, -0.08)), ((W - 0.14, -D + 0.08), (W - 0.08, -0.08))):
        b.box((a[0], a[1], H - 0.05), (c[0], c[1], H), 'M_Fabric_ForestGreen', bevel=0.006)
    b.box((0, -D, H - 0.05), (W, -D + 0.08, H), WD); b.box((0, -0.08, H - 0.05), (W, 0, H), WD)
    b.box((0, -D, H - 0.05), (0.08, 0, H), WD); b.box((W - 0.08, -D, H - 0.05), (W, 0, H), WD)
    for x in (0.12, W / 2, W - 0.12):
        for y in (-D + 0.12, -0.12):
            b.cyl(0.045, H - 0.06, H + 0.001, BLK, 10, Tr(x, y, 0))
    for x in (0.25, W / 2, W - 0.25):
        for y in (-D + 0.2, -0.2):
            b.lathe([(0, 0), (0.07, 0), (0.06, 0.06), (0.05, 0.3), (0.075, 0.42), (0.06, H - 0.2), (0, H - 0.2)], WD, 10, Tr(x, y, 0))
    for i, (x, y, m) in enumerate(((0.8, -0.7, IVP), (1.9, -0.6, 'M_Enamel_Burgundy'), (2.0, -0.85, 'M_Paint_Ochre'))):
        b.sphere((x, y, H - 0.04 + 0.026), 0.026, m, 10, 6)
    inr('SM_BilliardTable', b, 'Billiard table, walnut with green cloth and three balls', [((0, -D, 0), (W, 0, H))],
        notes='2.7 x 1.5 m, bed at 0.76 m; six pockets. Cue rack not included.')
    b = MB()
    W, H = 0.9, 0.75
    b.box((0, -W, H - 0.04), (W, 0, H), WD, bevel=0.006)
    b.box((0.06, -W + 0.06, H), (W - 0.06, -0.06, H + 0.004), 'M_Fabric_ForestGreen')
    for x in (0.04, W - 0.08):
        for y in (-W + 0.04, -0.08):
            b.box((x, y, 0), (x + 0.04, y + 0.04, H - 0.04), WD)
    inr('SM_CardTable', b, 'Square card table with green baize top', [((0, -W, 0), (W, 0, H))])
    # --- grand stair (two straight flights with a landing), rising toward +Y
    b = MB()
    W, R, G, n, LND = 3.0, 0.15, 0.30, 10, 1.5
    y0 = -(2 * n * G + LND)
    def flight(ys, zs):
        for i in range(n):
            ya, yb, zt = ys + i * G, ys + (i + 1) * G, zs + (i + 1) * R
            b.box((0, ya, 0), (W, yb, zt), 'M_Marble_Cream')
            b.box((0.4, ya - 0.012, zt - R), (W - 0.4, ya, zt), 'M_Carpet_Burgundy')
            b.box((0.4, ya - 0.012, zt), (W - 0.4, yb, zt + 0.01), 'M_Carpet_Burgundy')
    flight(y0, 0.0)
    yl = y0 + n * G
    b.box((0, yl, 0), (W, yl + LND, n * R), 'M_Marble_Cream')
    b.box((0.4, yl, n * R), (W - 0.4, yl + LND, n * R + 0.01), 'M_Carpet_Burgundy')
    flight(yl + LND, n * R)
    for x in (0.1, W - 0.1):
        pts = [(y0, 0.0), (yl, n * R), (yl + LND, n * R), (0.0, 2 * n * R)]
        for (ya, za), (yb, zb) in zip(pts[:-1], pts[1:]):
            L = math.hypot(yb - ya, zb - za)
            k = max(1, int(L / 0.32))
            for j in range(k):
                yy = ya + (yb - ya) * (j + 0.5) / k
                zz = za + (zb - za) * (j + 0.5) / k + R
                b.cyl(0.012, zz, zz + 0.88, BR, 8, Tr(x, yy, 0))
            b.tube((x, ya, za + R + 0.9), (x, yb, zb + R + 0.9), 0.028, BR, 10)
        for (yy, zz) in pts:
            b.box((x - 0.07, yy - 0.07 if yy < -0.01 else -0.14, zz), (x + 0.07, (yy + 0.07) if yy < -0.01 else 0.0, zz + R + 1.05), WD, bevel=0.01)
            b.sphere((x, (yy if yy < -0.01 else -0.07), zz + R + 1.1), 0.05, BR, 10, 6)
    ramp = lambda ya, za, yb, zb: [(x, y, z) for x in (0, W) for (y, z) in ((ya, 0), (ya, za + 0.01), (yb, zb), (yb, 0))]
    inr('SM_GrandStair_Flight', b, 'Grand stair: two 10-step marble flights with a mid landing, carpet runner and brass balustrades',
        [((0, yl, 0), (W, yl + LND, n * R))], pivot='bottom-left-back corner (top landing edge at y=0, z=3.0)',
        hulls=[ramp(y0, 0.0, yl, n * R), ramp(yl + LND, n * R, 0.0, 2 * n * R)], large=True,
        notes='3 m wide, 3 m rise, 7.5 m run (150 mm rise / 300 mm going). Collision is two ramps and the landing. '
              'Walnut newel posts with brass caps; continue with SM_Balustrade_2m on the gallery.')
    b = MB()
    L = 2.0
    b.box((0, -0.1, 0), (L, 0, 0.08), WD, bevel=0.006)
    b.box((0, -0.11, 0.92), (L, 0.01, 0.99), WD, bevel=0.012)
    k = 16
    for j in range(k):
        x = (j + 0.5) * L / k
        b.lathe([(0, 0.08), (0.018, 0.08), (0.025, 0.2), (0.012, 0.35), (0.012, 0.75), (0.02, 0.85), (0.015, 0.92), (0, 0.92)], BR, 8, Tr(x, -0.05, 0))
    inr('SM_Balustrade_2m', b, 'Gallery balustrade, 2 m: walnut rails with turned brass balusters', [((0, -0.11, 0), (L, 0.01, 0.99))],
        pivot='bottom-left-back (back face at y=0)', notes='Tiles every 2 m; 0.99 m high.')
    # --- ballroom stage
    b = MB()
    W, D, H = 6.0, 3.0, 0.6
    b.box((0, -D, H - 0.05), (W, 0, H), WD)
    b.box((0, -D, 0), (W, 0, H - 0.05), 'M_Velvet_Burgundy')
    b.box((-0.01, -D - 0.01, H - 0.05), (W + 0.01, -D + 0.02, H), BR)
    b.box((W / 2 - 1.0, -D - 0.4, 0), (W / 2 + 1.0, -D, 0.3), WD, bevel=0.006)
    b.box((W / 2 - 1.0, -D - 0.405, 0.28), (W / 2 + 1.0, -D - 0.39, 0.3), BR)
    for x in (0.15, W - 0.15):
        b.cyl(0.08, H, H + 0.05, BR, 12, Tr(x, -D + 0.15, 0))
    inr('SM_BallroomStage', b, 'Ballroom bandstand stage, 6 x 3 m, 0.6 m high with a low front step', [((0, -D, 0), (W, 0, H)), ((W / 2 - 1.0, -D - 0.4, 0), (W / 2 + 1.0, -D, 0.3))],
        large=True, notes='Walnut boards, burgundy velvet skirt, brass nosing; 2 m wide step at the front centre.')
    # --- large chandelier (top centre)
    b = MB()
    b.cyl(0.2, -0.08, 0, BR, 16)
    b.cyl(0.02, -0.55, -0.08, BR, 8)
    b.lathe([(0, -0.55), (0.06, -0.55), (0.09, -0.7), (0.05, -0.85), (0.12, -1.05), (0.1, -1.25), (0.05, -1.4), (0, -1.48)], BR, 16)
    for R, z, k in ((0.85, -1.2, 12), (0.58, -0.98, 8), (0.34, -0.78, 6)):
        b.lathe([(R + 0.015 * math.cos(a), z + 0.015 * math.sin(a)) for a in [i * math.pi / 3 for i in range(6)]], BR, 32)
        for j in range(k):
            a = 2 * math.pi * (j + 0.5) / k
            p = Vector((R * math.cos(a), R * math.sin(a), z))
            b.tube((0.08 * math.cos(a), 0.08 * math.sin(a), z + 0.05), tuple(p), 0.008, BR, 6)
            b.cyl(0.03, z, z + 0.03, BR, 8, Tr(p.x, p.y, 0))
            b.cyl(0.012, z + 0.03, z + 0.1, IVP, 6, Tr(p.x, p.y, 0))
            b.sphere((p.x, p.y, z + 0.12), 0.018, 'M_Emissive_Bulb', 6, 4)
        for j in range(k * 2):
            a = 2 * math.pi * j / (k * 2)
            c = Vector((R * math.cos(a), R * math.sin(a), z - 0.07))
            b.hull([tuple(c + Vector(d)) for d in ((0, 0, 0.04), (0, 0, -0.05), (0.012, 0, 0), (-0.012, 0, 0), (0, 0.012, 0), (0, -0.012, 0))], 'M_Glass_Frosted')
    b.hull([(0, 0, -1.48), (0, 0, -1.62), (0.03, 0, -1.53), (-0.03, 0, -1.53), (0, 0.03, -1.53), (0, -0.03, -1.53)], 'M_Glass_Frosted')
    inr('SM_Chandelier_Large', b, 'Ballroom chandelier, 1.8 m: three brass tiers, 26 candle bulbs and glass drops', [], pivot='top centre (ceiling mount)',
        hulls=[[(0.9 * math.cos(a), 0.9 * math.sin(a), z) for a in [i * math.pi / 4 for i in range(8)] for z in (-0.7, -1.3)] + [(0, 0, 0), (0, 0, -1.62)]],
        notes='1.8 m across, 1.62 m drop. Keep its light dim and flickering in UE.')
    # --- study / office
    b = MB()
    W, D, H = 2.0, 0.95, 0.78
    b.box((-0.02, -D - 0.02, H - 0.04), (W + 0.02, 0.02, H), WD, bevel=0.008)
    b.box((0.12, -D + 0.1, H - 0.001), (W - 0.12, -0.1, H + 0.003), LEA)
    for x0 in (0.0, W - 0.5):
        b.box((x0, -D, 0.05), (x0 + 0.5, 0, H - 0.04), WD)
        b.box((x0 + 0.02, -D + 0.02, 0), (x0 + 0.48, -0.02, 0.05), WDK)
        for z0, z1 in ((0.08, 0.32), (0.35, 0.52), (0.55, 0.72)):
            b.box((x0 + 0.03, -0.0, z0), (x0 + 0.47, 0.01, z1), WDK, bevel=0.003)
            b.box((x0 + 0.21, 0.01, (z0 + z1) / 2 - 0.008), (x0 + 0.29, 0.022, (z0 + z1) / 2 + 0.008), BR)
    b.box((0.5, -D + 0.02, 0.25), (W - 0.5, -D + 0.05, H - 0.04), WD)
    b.box((0.5, -0.12, H - 0.14), (W - 0.5, 0, H - 0.04), WD)
    inr('SM_ManagerDesk', b, 'Manager\'s large walnut desk with leather top; drawers face the manager (+Y)', [((0, -D, 0), (W, 0.02, H))],
        notes='2.0 x 0.95 m; visitors see the modesty panel at -Y. Leather inset is a decal surface.')
    b = MB()
    W, D, H = 0.47, 0.65, 1.32
    b.box((0, -D, 0), (W, 0, H), OLV, bevel=0.006)
    for i in range(4):
        z0 = 0.04 + i * 0.32
        b.box((0.02, -D - 0.01, z0), (W - 0.02, -D, z0 + 0.3), OLV, bevel=0.004)
        b.box((W / 2 - 0.07, -D - 0.035, z0 + 0.17), (W / 2 + 0.07, -D - 0.01, z0 + 0.2), STEEL, bevel=0.004)
        b.box((W / 2 - 0.05, -D - 0.012, z0 + 0.22), (W / 2 + 0.05, -D - 0.01, z0 + 0.26), STEEL)
    inr('SM_FilingCabinet', b, 'Four-drawer olive steel filing cabinet', [((0, -D - 0.035, 0), (W, 0, H))],
        notes='Blank label holders. Drawers are baked in.')
    b = MB()
    sl = (0.11 - 0.03) / 0.29
    b.hull([(x, y, z) for x in (-0.2, 0.2) for (y, z) in ((-0.19, 0.0), (-0.19, 0.03), (0.1, 0.11), (0.19, 0.11), (0.19, 0.0))], 'M_Paint_Ochre')
    for r, (n, y) in enumerate(((11, -0.16), (11, -0.125), (10, -0.09), (9, -0.055))):
        for i in range(n):
            x = (i - (n - 1) / 2) * 0.031 + r * 0.006
            zb = 0.03 + sl * (y + 0.19)
            b.cyl(0.0085, zb, zb + 0.022, BLK, 6, Tr(x, y, 0))
    b.box((-0.09, -0.2, 0.012), (0.09, -0.17, 0.03), BLK, bevel=0.004)
    b.box((-0.24, 0.08, 0.11), (0.24, 0.17, 0.14), STEEL, bevel=0.004)
    b.cyl(0.026, -0.23, 0.23, BLK, 12, Tr(0, 0.13, 0.165) @ Ry(90))
    for x in (-0.24, 0.24):
        b.cyl(0.018, -0.01, 0.01, BLK, 10, Tr(x, 0.13, 0.165) @ Ry(90))
    b.box((-0.18, 0.15, 0.17), (0.18, 0.16, 0.26), STEEL, M=None)
    b.tube((-0.24, 0.1, 0.17), (-0.3, 0.02, 0.2), 0.005, STEEL, 6)
    inr('SM_Typewriter', b, 'Period office typewriter (generic, unbranded; olive-ochre body)', [((-0.3, -0.2, 0), (0.25, 0.19, 0.26))],
        pivot='bottom centre', notes='Generic 1970s office machine, not modelled on any real brand or film prop. Platen at the back takes a paper sheet decal.')
    b = MB()
    W, H, Dp = 0.5, 0.5, 0.18
    b.box((-W / 2, 0, -H / 2), (W / 2, Dp, H / 2), IRON)
    b.box((-W / 2 - 0.03, -0.01, -H / 2 - 0.03), (W / 2 + 0.03, 0.0, H / 2 + 0.03), IRON, bevel=0.004)
    b.box((-W / 2 + 0.03, -0.04, -H / 2 + 0.03), (W / 2 - 0.03, -0.01, H / 2 - 0.03), IRON, bevel=0.008)
    b.lathe([(0, 0), (0.06, 0), (0.065, 0.012), (0.05, 0.03), (0, 0.032)], STEEL, 24, Tr(-0.05, -0.04, 0.05) @ Rx(90))
    b.tube((0.12, -0.04, -0.06), (0.12, -0.09, -0.06), 0.012, STEEL, 8)
    b.tube((0.12, -0.09, -0.06), (0.12, -0.09, -0.16), 0.012, STEEL, 8)
    for z in (-0.16, 0.16):
        b.cyl(0.015, -0.03, 0.03, STEEL, 8, Tr(-W / 2 + 0.03, -0.04, z) @ Rx(0))
    inr('SM_Safe_Wall', b, 'Wall safe: iron door with combination dial and handle, body set into the wall',
        [((-W / 2 - 0.03, -0.09, -H / 2 - 0.03), (W / 2 + 0.03, Dp, H / 2 + 0.03))],
        pivot='centre of the wall face (y=0 is the wall surface; body extends 0.18 m into the wall, +Y)',
        notes='Cut a 0.5 x 0.5 m hole in the wall or hide it behind SM_PictureFrame. Dial and handle are baked in.')
    b = MB()
    W, D, H = 0.9, 0.5, 1.9
    b.box((0, -D, 0.1), (W, 0, H), OLV)
    b.box((0.02, -D + 0.02, 0), (W - 0.02, -0.02, 0.1), BLK)
    for i in range(3):
        x0 = 0.015 + i * 0.29
        b.box((x0, -D - 0.008, 0.12), (x0 + 0.28, -D, H - 0.02), OLV, bevel=0.003)
        for k in range(6):
            z = H - 0.2 - k * 0.03
            b.box((x0 + 0.08, -D - 0.011, z), (x0 + 0.2, -D - 0.008, z + 0.012), BLK)
        for k in range(6):
            z = 0.25 + k * 0.03
            b.box((x0 + 0.08, -D - 0.011, z), (x0 + 0.2, -D - 0.008, z + 0.012), BLK)
        b.box((x0 + 0.22, -D - 0.03, 1.0), (x0 + 0.25, -D - 0.008, 1.12), STEEL, bevel=0.004)
        b.box((x0 + 0.09, -D - 0.01, H - 0.32), (x0 + 0.19, -D - 0.008, H - 0.27), BR)
    inr('SM_Locker_Staff', b, 'Bank of three olive staff lockers with vents and blank brass number plates', [((0, -D - 0.03, 0), (W, 0, H))],
        notes='Doors are baked in; a hiding spot would need a split door later.')
    # --- laundry
    b = MB()
    W, D = 1.6, 0.7
    b.box((0.1, -D + 0.1, 0), (W - 0.1, -0.1, 0.75), STEEL, bevel=0.01)
    b.box((0.05, -D + 0.05, 0.75), (W - 0.05, -0.15, 0.85), STEEL, bevel=0.01)
    b.box((0.08, -D + 0.08, 0.85), (W - 0.08, -0.2, 0.9), LIN, bevel=0.02, segs=2)
    b.hull([(x, y, z) for x in (0.08, W - 0.08) for (y, z) in ((-0.2, 0.97), (-D + 0.1, 1.08), (-D + 0.1, 1.0), (-0.12, 0.95), (-0.05, 1.12))], STEEL)
    b.box((0.15, -0.15, 0.85), (W - 0.15, -0.0, 1.15), STEEL)
    b.tube((0.3, -D - 0.05, 1.05), (W - 0.3, -D - 0.05, 1.05), 0.016, BLK, 8)
    for x in (0.3, W - 0.3):
        b.tube((x, -D + 0.1, 1.05), (x, -D - 0.05, 1.05), 0.014, STEEL, 6)
    for x in (0.6, 1.0):
        b.box((x - 0.06, -D - 0.12, 0.02), (x + 0.06, -D + 0.1, 0.05), IRON)
    inr('SM_Ironing_Press', b, 'Laundry steam press: padded buck, steel head and foot pedals', [((0.05, -D - 0.12, 0), (W - 0.05, 0, 1.15))],
        notes='1.6 x 0.7 m; head shown closed over the buck.')
    b = MB()
    W, D, H = 1.0, 1.0, 1.5
    b.box((0, -D, 0.08), (W, 0, H), STEEL, bevel=0.01)
    b.box((0.04, -D + 0.04, 0), (W - 0.04, -0.04, 0.08), BLK)
    cz = 0.72
    b.lathe([(0.27, 0), (0.33, 0), (0.33, 0.04), (0.3, 0.07), (0.27, 0.06)], STEEL, 32, Tr(W / 2, -D, cz) @ Rx(90))
    b.cyl(0.275, 0.03, 0.045, 'M_Glass_Frosted', 32, Tr(W / 2, -D, cz) @ Rx(90))
    b.box((W / 2 + 0.3, -D - 0.08, cz - 0.04), (W / 2 + 0.36, -D - 0.02, cz + 0.04), BLK, bevel=0.006)
    b.box((0.05, -D - 0.02, 1.25), (W - 0.05, -D, 1.45), OLV, bevel=0.004)
    for i, x in enumerate((0.2, 0.4, 0.6, 0.8)):
        b.cyl(0.035, 0, 0.025, BLK if i % 2 else IVP, 12, Tr(x, -D - 0.02, 1.35) @ Rx(90))
    inr('SM_WashingMachine_Industrial', b, 'Industrial front-loading washer with a porthole door and dial panel', [((0, -D - 0.08, 0), (W, 0, H))],
        notes='1.0 x 1.0 x 1.5 m. Porthole glass is frosted (a dark drum shape could be added behind it).')


# ---------------------------------------------------------------- expedition kit (bottom-left-back unless stated)
def ex(name, b, use, boxes, pivot=FLOOR_PIVOT, notes='', hulls=()):
    finish(name, b, 'Expedition', use, pivot, ucx_boxes=boxes, ucx_hulls=hulls, notes=notes)
    tag('Expedition', 'box' if boxes and not hulls else 'hull')


def build_expedition():
    # clawfoot bathtub
    b = MB()
    cx, cy = 0.85, -0.375
    rings = [se_ring(cx, cy, 0.70, 0.30, 0.20), se_ring(cx, cy, 0.79, 0.345, 0.36), se_ring(cx, cy, 0.84, 0.37, 0.60),
             se_ring(cx, cy, 0.85, 0.375, 0.625), se_ring(cx, cy, 0.82, 0.35, 0.645), se_ring(cx, cy, 0.79, 0.32, 0.625),
             se_ring(cx, cy, 0.74, 0.28, 0.36), se_ring(cx, cy, 0.64, 0.20, 0.27)]
    loft(b, rings, ENW, cap0=(cx, cy, 0.20), cap1=(cx, cy, 0.27))
    for sx in (-1, 1):
        for sy in (-1, 1):
            x, y = cx + sx * 0.55, cy + sy * 0.19
            ttube(b, (x + sx * 0.03, y + sy * 0.02, 0.07), (x, y, 0.24), 0.035, 0.06, BR, 10)
            b.sphere((x + sx * 0.035, y + sy * 0.025, 0.045), 0.045, BR, 10, 6)
    b.tube((0.12, cy, 0.62), (0.12, cy, 0.78), 0.016, BR, 10)
    b.tube((0.12, cy, 0.78), (0.24, cy, 0.76), 0.014, BR, 10)
    for dy in (-0.08, 0.08):
        b.cyl(0.02, 0.645, 0.70, BR, 8, Tr(0.12, cy + dy, 0))
    ex('SM_Bathtub', b, 'Clawfoot bathtub (guest bathrooms; hiding/look-in spot)', [((0, -0.75, 0), (1.7, 0, 0.65))],
       notes='1.7 x 0.75 m, rim at 0.645 m, hollow inside (collision is a solid box). Brass claw feet and mixer tap at the -X end.')
    # pedestal sink
    b = MB()
    cx, cy = 0.28, -0.24
    b.lathe([(0, 0), (0.13, 0), (0.12, 0.03), (0.075, 0.12), (0.07, 0.55), (0.11, 0.72), (0, 0.72)], ENW, 18, Tr(cx, cy, 0))
    loft(b, [se_ring(cx, cy, 0.25, 0.19, 0.70, 24, 2.4), se_ring(cx, cy, 0.28, 0.22, 0.85, 24, 2.4), se_ring(cx, cy, 0.28, 0.22, 0.87, 24, 2.4),
             se_ring(cx, cy, 0.25, 0.19, 0.87, 24, 2.4), se_ring(cx, cy, 0.19, 0.13, 0.78, 24, 2.4)], ENW, cap0=(cx, cy, 0.70), cap1=(cx, cy, 0.78))
    b.box((0.03, -0.06, 0.85), (0.53, -0.0, 0.92), ENW, bevel=0.01)              # splash back
    for dx in (-0.09, 0.09):
        b.cyl(0.018, 0.87, 0.93, BR, 10, Tr(cx + dx, -0.06, 0))
        b.cyl(0.026, 0.93, 0.945, BR, 10, Tr(cx + dx, -0.06, 0))
    b.tube((cx, -0.05, 0.89), (cx, -0.12, 0.90), 0.01, BR, 8)
    ex('SM_Sink_Pedestal', b, 'Pedestal wash basin (guest bathroom)', [((0.0, -0.46, 0), (0.56, 0, 0.93))],
       notes='Basin rim at 0.87 m; hollow bowl. Two brass taps and a spout. Hang a SM_Mirror_Wall above it.')
    # linen cart
    b = MB()
    W, D, H = 0.9, 0.55, 0.95
    for x in (0.03, W - 0.03):
        for y in (-0.03, -D + 0.03):
            b.tube((x, y, 0.1), (x, y, H), 0.012, STEEL, 8)
            b.cyl(0.045, -0.012, 0.012, 'M_Rubber_Black', 12, Tr(x, y, 0.045) @ Ry(90))
    for z in (0.12, H):
        for (a, c) in (((0.03, -0.03), (W - 0.03, -0.03)), ((0.03, -D + 0.03), (W - 0.03, -D + 0.03)),
                       ((0.03, -0.03), (0.03, -D + 0.03)), ((W - 0.03, -0.03), (W - 0.03, -D + 0.03))):
            b.tube((a[0], a[1], z), (c[0], c[1], z), 0.011, STEEL, 8)
    b.box((0.05, -D + 0.05, 0.15), (W - 0.05, -0.05, H - 0.02), 'M_Fabric_Sage', bevel=0.02)
    for i, (x, z) in enumerate(((0.2, H - 0.02), (0.45, H - 0.01), (0.68, H - 0.03))):
        b.box((x - 0.11, -D + 0.12, z), (x + 0.11, -0.12, z + 0.06 + 0.02 * i), LIN, bevel=0.015)
    ex('SM_LinenCart', b, 'Housekeeping linen cart (corridor cover / obstacle; push-able)', [((0, -D, 0), (W, 0, H + 0.1))],
       notes='Steel frame, sage canvas bag, folded linen on top, rubber castors.')
    # tall linen shelf
    b = MB()
    W, D, H = 1.0, 0.45, 2.1
    b.box((0, -D, 0), (0.025, 0, H), WD); b.box((W - 0.025, -D, 0), (W, 0, H), WD)
    b.box((0, -0.012, 0), (W, 0, H), WDK)
    rnd = random.Random(5)
    for i, z in enumerate((0.0, 0.45, 0.85, 1.25, 1.65, 2.07)):
        b.box((0.025, -D, z), (W - 0.025, 0, z + 0.03), WD)
        if z < 2.0:
            x = 0.05
            while x < W - 0.25:
                w = rnd.uniform(0.18, 0.28)
                b.box((x, -D + 0.05, z + 0.03), (x + w, -0.04, z + 0.03 + rnd.uniform(0.12, 0.26)), LIN if rnd.random() < 0.8 else 'M_Fabric_Sage', bevel=0.012)
                x += w + 0.03
    ex('SM_LinenShelf', b, 'Tall walnut linen shelving with folded stacks', [((0, -D, 0), (W, 0, H + 0.03))])
    # ballroom chair
    b = MB()
    W, D = 0.42, 0.45
    for x in (0.03, W - 0.03):
        b.tube((x, -D + 0.04, 0), (x, -D + 0.04, 0.45), 0.012, BR, 8)
        b.tube((x, -0.03, 0), (x, -0.02, 0.92), 0.012, BR, 8)
        for z in (0.62, 0.76, 0.90):
            pass
    for z in (0.15, 0.62, 0.76, 0.90):
        b.tube((0.03, -0.025 if z > 0.5 else -0.03, z), (W - 0.03, -0.025 if z > 0.5 else -0.03, z), 0.009, BR, 8)
    b.tube((0.03, -D + 0.04, 0.15), (W - 0.03, -D + 0.04, 0.15), 0.008, BR, 8)
    b.box((0.01, -D, 0.43), (W - 0.01, -0.01, 0.50), 'M_Velvet_Burgundy', bevel=0.02, segs=2)
    ex('SM_BallroomChair', b, 'Gilt ballroom chair with burgundy velvet seat', [((0, -D, 0), (W, 0, 0.5)), ((0, -0.05, 0.5), (W, 0, 0.92))],
       notes='Stack or set around SM_BallroomTable_Round.')
    # round ballroom table with cloth
    b = MB()
    R = 0.75
    prof = [(0, 0.76), (R, 0.76), (R + 0.02, 0.745), (R + 0.03, 0.70), (R + 0.05, 0.30), (R + 0.08, 0.01), (R + 0.06, 0.0), (0, 0.0)]
    b.lathe(prof, LIN, 32, Tr(R + 0.08, -(R + 0.08), 0))
    b.cyl(0.07, 0.76, 0.84, 'M_Glass_Frosted', 12, Tr(R + 0.08, -(R + 0.08), 0), r2=0.05)
    b.cyl(0.02, 0.84, 0.90, BR, 8, Tr(R + 0.08, -(R + 0.08), 0))
    ex('SM_BallroomTable_Round', b, 'Round ballroom table with a floor-length cloth and a centre candle glass',
       [((0, -1.66, 0), (1.66, 0, 0.77))], notes='1.5 m top at 0.76 m; footprint 1.66 m square (bottom-left-back of bounds).')
    # upright piano
    b = MB()
    W = 1.5
    b.box((0, -0.42, 0.06), (W, 0, 1.25), WDK, bevel=0.008)
    b.box((-0.01, -0.44, 1.24), (W + 0.01, 0.01, 1.28), WDK, bevel=0.006)
    b.box((0.06, -0.62, 0.66), (W - 0.06, -0.42, 0.72), WDK)
    b.box((0.08, -0.60, 0.72), (W - 0.08, -0.43, 0.745), IVP)
    keys_x0, kw = 0.08, (W - 0.16) / 36
    for i in range(36):
        if i % 7 in (0, 1, 3, 4, 5):
            x = keys_x0 + (i + 0.7) * kw
            b.box((x, -0.52, 0.745), (x + kw * 0.55, -0.43, 0.765), BLK)
    b.box((0.06, -0.48, 0.76), (W - 0.06, -0.42, 0.95), WDK, M=None)
    b.box((0.0, -0.62, 0.66), (0.06, -0.42, 0.80), WD); b.box((W - 0.06, -0.62, 0.66), (W, -0.42, 0.80), WD)
    for x in (0.03, W - 0.09):
        b.box((x, -0.60, 0), (x + 0.06, -0.42, 0.66), WD)
    b.box((0.25, -0.43, 0.95), (W - 0.25, -0.40, 1.15), WD, bevel=0.004)          # music desk panel
    for x in (0.68, 0.80):
        b.box((x, -0.50, 0.04), (x + 0.03, -0.42, 0.06), BR)
    b.box((0.02, -0.44, 0), (W - 0.02, -0.02, 0.06), WDK)
    ex('SM_PianoUpright', b, 'Upright piano (ballroom / lounge; may play itself)', [((0, -0.62, 0), (W, 0, 1.28))],
       notes='Keyboard at 0.745 m; keys are blocks (36 white span, black keys raised).')
    # large iron boiler
    b = MB()
    yc, zc, Rb = -0.8, 1.0, 0.7
    b.cyl(Rb, 0.35, 2.45, IRON, 24, Tr(0, yc, zc) @ Ry(90))
    for x in (0.35, 2.45):
        b.sphere((0, 0, 0), Rb, IRON, 24, 8, Tr(x, yc, zc) @ Ry(90 if x > 1 else -90), sz=0.25)
    for x in (0.6, 1.1, 1.6, 2.1):
        b.cyl(Rb + 0.02, x, x + 0.04, IRON, 24, Tr(0, yc, zc) @ Ry(90))
    for x in (0.7, 2.1):
        b.box((x - 0.12, yc - 0.6, 0), (x + 0.12, yc + 0.6, zc - 0.45), STONE, bevel=0.02)
    b.box((0.0, yc - 0.45, 0.25), (0.25, yc + 0.45, 1.35), IRON, bevel=0.02)       # firebox front
    b.box((-0.02, yc - 0.22, 0.45), (0.0, yc + 0.22, 0.85), IRON, bevel=0.01)       # fire door
    b.tube((-0.06, yc - 0.12, 0.65), (-0.06, yc + 0.12, 0.65), 0.012, BR, 8)
    b.tube((-0.02, yc - 0.12, 0.65), (-0.06, yc - 0.12, 0.65), 0.01, BR, 6); b.tube((-0.02, yc + 0.12, 0.65), (-0.06, yc + 0.12, 0.65), 0.01, BR, 6)
    for dy in (-0.25, 0.25):
        b.cyl(0.08, -0.04, 0.0, BR, 16, Tr(0.0, yc + dy, 1.15) @ Ry(90))
        b.cyl(0.065, -0.045, -0.04, IVP, 16, Tr(0.0, yc + dy, 1.15) @ Ry(90))
    b.cyl(0.16, zc + Rb - 0.05, 2.35, IRON, 16, Tr(2.0, yc, 0))                   # flue
    b.cyl(0.19, 2.3, 2.38, IRON, 16, Tr(2.0, yc, 0))
    b.cyl(0.07, zc + Rb - 0.05, 2.0, IRON, 12, Tr(1.0, yc, 0))                      # steam riser
    b.cyl(0.11, 1.75, 1.8, IRON, 12, Tr(1.0, yc, 0))
    b.lathe([(0.10, -0.01), (0.12, 0), (0.10, 0.01), (0.08, 0)], 'M_Enamel_Burgundy', 16, Tr(1.0, yc, 1.88))   # valve wheel
    b.cyl(0.012, 1.8, 1.88, IRON, 6, Tr(1.0, yc, 0))
    ex('SM_Boiler', b, 'Large riveted-iron boiler for the basement boiler room', [((0, -1.6, 0), (2.62, 0, 1.75)), ((1.82, -0.99, 1.7), (2.2, -0.61, 2.38))],
       notes='2.6 x 1.6 m on stone saddles; flue to 2.38 m. Firebox door at the -X end (good for an orange emissive glow in UE).')
    # pipe run
    b = MB()
    L = 4.0
    for (y, z, r) in ((-0.12, 0.12, 0.05), (-0.11, 0.32, 0.035)):
        b.cyl(r, 0, L, IRON, 12, Tr(0, y, z) @ Ry(90))
        for x in (0.0, 2.0, 4.0):
            b.cyl(r + 0.02, max(0, x - 0.02), min(L, x + 0.02), IRON, 12, Tr(0, y, z) @ Ry(90))
    for x in (0.5, 1.5, 2.5, 3.5):
        b.box((x - 0.04, -0.012, 0.0), (x + 0.04, 0, 0.44), IRON)
        for (y, z, r) in ((-0.12, 0.12, 0.05), (-0.11, 0.32, 0.035)):
            b.box((x - 0.015, y - r - 0.01, z - 0.012), (x + 0.015, -0.012, z + 0.012), IRON)
    b.cyl(0.012, 0.36, 0.48, IRON, 8, Tr(3.0, -0.11, 0))
    b.lathe([(0.07, -0.008), (0.08, 0), (0.07, 0.008), (0.06, 0)], 'M_Enamel_Burgundy', 16, Tr(3.0, -0.11, 0.48))
    ex('SM_PipeRun_4m', b, 'Wall pipe run, 4 m, two pipes with flanges, brackets and a valve', [((0, -0.18, 0), (L, 0, 0.44))],
       pivot='bottom-left-back (back on the wall plane y=0); mount at any height', notes='Tiles end to end every 4 m (flanges at the ends).')
    # room-service cart with tray
    b = MB()
    W, D, H = 0.9, 0.5, 0.82
    for x in (0.04, W - 0.04):
        for y in (-0.04, -D + 0.04):
            b.tube((x, y, 0.08), (x, y, H - 0.02), 0.011, STEEL, 8)
            b.cyl(0.04, -0.01, 0.01, 'M_Rubber_Black', 12, Tr(x, y, 0.04) @ Ry(90))
    b.box((0.02, -D + 0.02, 0.25), (W - 0.02, -0.02, 0.27), STEEL)
    b.box((0, -D, H - 0.02), (W, 0, H), LIN)
    b.box((0, -D - 0.005, H - 0.22), (W, -D, H), LIN); b.box((0, 0, H - 0.22), (W, 0.005, H), LIN)
    b.box((-0.005, -D, H - 0.22), (0, 0, H), LIN); b.box((W, -D, H - 0.22), (W + 0.005, 0, H), LIN)
    b.cyl(0.15, H, H + 0.012, IVP, 20, Tr(0.32, -0.25, 0))
    prof = [(0, 0), (0.135, 0)] + [(0.135 * math.cos(a), 0.11 * math.sin(a)) for a in [i * math.pi / 2 / 6 for i in range(1, 6)]] + [(0, 0.11)]
    b.lathe(prof, BR, 20, Tr(0.32, -0.25, H + 0.012))
    b.sphere((0.32, -0.25, H + 0.13), 0.015, BR, 8, 5)
    b.cyl(0.035, H, H + 0.09, 'M_Glass_Frosted', 10, Tr(0.7, -0.15, 0))
    b.cyl(0.11, H, H + 0.01, IVP, 16, Tr(0.68, -0.34, 0))
    b.box((0.55, -0.45, H), (0.62, -0.44, H + 0.004), STEEL)
    ex('SM_ServiceCart_Tray', b, 'Room-service trolley with a brass cloche, plates and a glass', [((-0.005, -D - 0.005, 0), (W + 0.005, 0.005, H + 0.15))],
       notes='Linen skirt on the top tier. The cloche can hide a pickup.')
    # tailor's mannequin
    b = MB()
    for a in (270, 30, 150):
        d = Vector((math.cos(math.radians(a)), math.sin(math.radians(a)), 0))
        ttube(b, (0, 0, 0.12), tuple(d * 0.28 + Vector((0, 0, 0.016))), 0.018, 0.014, WD, 8)
        b.sphere(tuple(d * 0.28 + Vector((0, 0, 0.016))), 0.016, BR, 8, 5)
    b.cyl(0.03, 0.08, 0.16, WD, 10)
    b.cyl(0.012, 0.16, 0.95, BR, 10)
    secs = [(0.15, 0.11, 0.92), (0.18, 0.13, 1.0), (0.17, 0.12, 1.10), (0.135, 0.10, 1.20), (0.17, 0.125, 1.33), (0.18, 0.11, 1.43),
            (0.16, 0.085, 1.49), (0.07, 0.06, 1.53), (0.05, 0.05, 1.58)]
    loft(b, [se_ring(0, 0, a, d_, z, 20, 2.2) for a, d_, z in secs], LIN, cap0=(0, 0, 0.92), cap1=(0, 0, 1.58))
    b.sphere((0, 0, 1.61), 0.035, WD, 10, 6)
    ex('SM_Mannequin_Stand', b, 'Tailor\'s dress form on a tripod (no head or face)', [], pivot='bottom centre',
       hulls=[[(0.28 * math.cos(math.radians(a)), 0.28 * math.sin(math.radians(a)), z) for a in range(0, 360, 60) for z in (0, 0.02)] + [(0, 0, 0.95)],
              [(x * 0.18, y * 0.13, z) for x in (-1, 1) for y in (-1, 1) for z in (0.92, 1.6)]],
       notes='Linen-covered form, walnut finial, brass pole. Reads as a figure in the dark.')
    # old suitcase standing on its long edge
    b = MB()
    W, D, H = 0.7, 0.2, 0.46
    b.box((0, -D, 0), (W, 0, H), LEA, bevel=0.02, segs=2)
    for x in (0.0, W - 0.04):
        for z in (0.0, H - 0.04):
            b.box((x - 0.004, -D - 0.004, max(0.0, z - 0.004)), (x + 0.044, 0.004, z + 0.044), BR, bevel=0.006)
    for x in (0.16, W - 0.2):
        b.box((x, -D - 0.006, 0.03), (x + 0.04, 0.006, H - 0.03), WDK)
        b.box((x - 0.005, -D - 0.008, H * 0.55), (x + 0.045, -D - 0.004, H * 0.55 + 0.05), BR)
    b.tube((W / 2 - 0.1, -D / 2, H), (W / 2 - 0.08, -D / 2, H + 0.05), 0.011, WDK, 8)
    b.tube((W / 2 - 0.08, -D / 2, H + 0.05), (W / 2 + 0.08, -D / 2, H + 0.05), 0.011, WDK, 8)
    b.tube((W / 2 + 0.08, -D / 2, H + 0.05), (W / 2 + 0.1, -D / 2, H), 0.011, WDK, 8)
    ex('SM_Suitcase_Old', b, 'Battered 1960s leather suitcase (dressing / lost-luggage room)', [((0, -D, 0), (W, 0, H + 0.06))])
    # oval rug (no collision)
    b = MB()
    ring0 = se_ring(1.2, -0.8, 1.2, 0.8, 0.0, 40, 2.0)
    ring1 = se_ring(1.2, -0.8, 1.2, 0.8, 0.012, 40, 2.0)
    loft(b, [ring0, ring1], 'M_Carpet_Burgundy', cap0=(1.2, -0.8, 0.0), cap1=(1.2, -0.8, 0.012), smooth=False)
    loft(b, [se_ring(1.2, -0.8, 1.15, 0.75, 0.012, 40, 2.0), se_ring(1.2, -0.8, 1.10, 0.70, 0.012, 40, 2.0),
             se_ring(1.2, -0.8, 1.10, 0.70, 0.014, 40, 2.0), se_ring(1.2, -0.8, 1.15, 0.75, 0.014, 40, 2.0)], 'M_Fabric_Mustard', smooth=False)
    ex('SM_Rug_Oval', b, 'Oval rug, 2.4 x 1.6 m, burgundy pattern with a mustard border', [],
       notes='No collision (walk-over decal-like mesh). Uses the carpet texture at world scale.')
    # tall closed velvet curtains
    b = MB(); b.begin()
    W, H, n = 2.4, 3.0, 64
    fr, bk = [], []
    for i in range(n + 1):
        x = W * i / n
        fold = 0.045 * math.sin(2 * math.pi * x / 0.2) + (0.03 if abs(x - W / 2) < 0.12 else 0)
        fr.append((x, -0.10 - fold))
        bk.append((x, -0.085 - fold))
    z0, z1 = 0.02, H - 0.06
    for i in range(n):
        b.face([(fr[i][0], fr[i][1], z0), (fr[i + 1][0], fr[i + 1][1], z0), (fr[i + 1][0], fr[i + 1][1], z1), (fr[i][0], fr[i][1], z1)])
        b.face([(bk[i][0], bk[i][1], z0), (bk[i][0], bk[i][1], z1), (bk[i + 1][0], bk[i + 1][1], z1), (bk[i + 1][0], bk[i + 1][1], z0)])
        b.face([(fr[i][0], fr[i][1], z0), (bk[i][0], bk[i][1], z0), (bk[i + 1][0], bk[i + 1][1], z0), (fr[i + 1][0], fr[i + 1][1], z0)])
        b.face([(fr[i][0], fr[i][1], z1), (fr[i + 1][0], fr[i + 1][1], z1), (bk[i + 1][0], bk[i + 1][1], z1), (bk[i][0], bk[i][1], z1)])
    for p, q in ((fr[0], bk[0]), (fr[-1], bk[-1])):
        b.face([(p[0], p[1], z0), (p[0], p[1], z1), (q[0], q[1], z1), (q[0], q[1], z0)])
    b.end('M_Velvet_Burgundy', smooth=True)
    b.tube((-0.08, -0.09, H - 0.03), (W + 0.08, -0.09, H - 0.03), 0.018, BR, 10)
    for x in (-0.1, W + 0.1):
        b.sphere((x, -0.09, H - 0.03), 0.035, BR, 10, 6)
    for x in (0.05, W - 0.05):
        b.box((x - 0.015, -0.09, H - 0.045), (x + 0.015, 0, H - 0.015), BR)
    ex('SM_Curtain_Tall', b, 'Closed velvet drapes on a brass rod, 2.4 x 3 m (cover SM_Wall_4x3_Window or a blank wall)',
       [((0, -0.16, 0), (W, -0.03, H))], notes='Back on the wall plane; deeper centre fold where the two drapes meet. Slight gap at the floor.')
    # single bed
    b = MB()
    W, L = 1.0, 2.05
    b.box((0, -L, 0.2), (W, -0.05, 0.33), WD, bevel=0.006)
    for x in (0.02, W - 0.07):
        for y in (-L + 0.02, -0.12):
            b.box((x, y, 0), (x + 0.05, y + 0.05, 0.2), WD)
    b.box((0, -0.05, 0), (W, 0, 1.05), WD, bevel=0.006)
    b.box((-0.02, -0.07, 1.02), (W + 0.02, 0.02, 1.07), WDK, bevel=0.006)
    b.box((0, -L - 0.04, 0), (W, -L, 0.7), WD, bevel=0.006)
    b.box((0.03, -L + 0.02, 0.33), (W - 0.03, -0.07, 0.53), LIN, bevel=0.03, segs=2)
    b.box((0.0, -L + 0.0, 0.42), (W, -0.6, 0.56), 'M_Fabric_ForestGreen', bevel=0.02, segs=2)
    b.box((0.12, -0.5, 0.53), (W - 0.12, -0.1, 0.65), LIN, bevel=0.05, segs=2)
    ex('SM_Bed_Single', b, 'Single guest/staff bed (1.0 x 2.05 m)', [((0, -L - 0.04, 0), (W, 0, 0.6)), ((0, -0.07, 0.6), (W, 0.02, 1.07))],
       notes='Under-bed clearance 0.2 m (too low to hide; use SM_GuestBed for hiding).')
    # writing desk
    b = MB()
    W, D, H = 1.2, 0.6, 0.76
    b.box((-0.01, -D - 0.01, H - 0.03), (W + 0.01, 0.01, H), WD, bevel=0.006)
    b.box((0.1, -D + 0.08, H - 0.002), (W - 0.1, -0.08, H + 0.002), LEA)
    for x in (0.02, W - 0.06):
        for y in (-D + 0.02, -0.06):
            b.box((x, y, 0), (x + 0.04, y + 0.04, H - 0.03), WD)
    b.box((0.02, -D + 0.02, H - 0.15), (W - 0.02, -0.02, H - 0.03), WD)
    b.box((W - 0.42, -D + 0.02, 0.12), (W - 0.02, -0.02, H - 0.15), WD)
    for i, (z0, z1) in enumerate(((0.14, 0.33), (0.35, 0.47), (0.49, 0.6))):
        b.box((W - 0.40, -D + 0.012, z0), (W - 0.04, -D + 0.02, z1), WDK, bevel=0.003)
        b.box((W - 0.25, -D + 0.0, (z0 + z1) / 2 - 0.008), (W - 0.19, -D + 0.012, (z0 + z1) / 2 + 0.008), BR)
    b.box((0.25, -D + 0.012, H - 0.13), (W - 0.45, -D + 0.02, H - 0.05), WDK, bevel=0.003)
    b.box((0.5, -D, H - 0.098), (0.56, -D + 0.012, H - 0.082), BR)
    ex('SM_Desk_Writing', b, 'Walnut writing desk with drawers and leather inset', [((0, -D, 0), (W, 0, H))],
       notes='Drawers are part of the mesh (not separate); inset is a decal surface for notes.')
    # desk chair
    b = MB()
    W, D = 0.46, 0.48
    for x in (0.02, W - 0.05):
        b.box((x, -D + 0.02, 0), (x + 0.03, -D + 0.05, 0.45), WD)
        b.box((x, -0.05, 0), (x + 0.03, -0.02, 0.9), WD)
    b.box((0.0, -D, 0.42), (W, -0.0, 0.46), WD, bevel=0.005)
    b.box((0.02, -D + 0.02, 0.46), (W - 0.02, -0.03, 0.5), 'M_Fabric_Mustard', bevel=0.015, segs=2)
    b.box((0.02, -0.05, 0.78), (W - 0.02, -0.02, 0.9), WD, bevel=0.005)
    for x in (0.14, 0.215, 0.29):
        b.box((x, -0.045, 0.5), (x + 0.03, -0.025, 0.78), WD)
    ex('SM_Chair_Desk', b, 'Walnut desk chair with mustard seat pad', [((0, -D, 0), (W, 0, 0.5)), ((0, -0.05, 0.5), (W, 0, 0.9))])
    # floor lamp
    b = MB()
    b.lathe([(0, 0), (0.17, 0), (0.17, 0.02), (0.12, 0.05), (0.04, 0.06), (0, 0.06)], BR, 20)
    b.cyl(0.012, 0.06, 1.42, BR, 10)
    for z in (0.5, 1.0):
        b.cyl(0.02, z, z + 0.03, BR, 10)
    b.lathe([(0.2, 1.28), (0.15, 1.6), (0.146, 1.6), (0.196, 1.28)], 'M_Lampshade_Ivory', 24)
    b.sphere((0, 0, 1.44), 0.035, 'M_Emissive_Bulb', 10, 6)
    for a in (0, 180):
        ttube(b, (0, 0, 1.38), (0.17 * math.cos(math.radians(a)), 0.17 * math.sin(math.radians(a)), 1.4), 0.004, 0.004, BR, 6)
    ex('SM_Lamp_Floor', b, 'Floor lamp with an ivory drum shade (dim warm practical light)', [], pivot='bottom centre',
       hulls=[[(0.17 * math.cos(a), 0.17 * math.sin(a), z) for a in [i * math.pi / 4 for i in range(8)] for z in (0, 0.06)] + [(0, 0, 1.3)],
              [(0.2 * math.cos(a), 0.2 * math.sin(a), z) for a in [i * math.pi / 4 for i in range(8)] for z in (1.28, 1.6)]],
       notes='Add a dim warm point light at (0, 0, 1.44). Keep it low; darkness is the point.')
    # wall mirror frame (glass is a material slot)
    b = MB()
    S = Matrix.Diagonal(Vector((1.0, 1.0, 1.45, 1.0))) @ Rx(90)
    b.lathe([(0.24, 0), (0.3, 0), (0.305, 0.02), (0.29, 0.035), (0.26, 0.04), (0.245, 0.025)], WD, 40, S)
    b.lathe([(0.243, 0.025), (0.25, 0.03), (0.243, 0.035), (0.237, 0.03)], BR, 40, S)
    b.cyl(0.25, 0.0, 0.006, WDK, 40, S)
    b.begin()
    b.face([tuple(S @ Vector((0.246 * math.cos(2 * math.pi * j / 40), 0.246 * math.sin(2 * math.pi * j / 40), 0.018))) for j in range(40)])
    b.end('M_Mirror_Glass', fit=True)
    finish('SM_Mirror_Wall', b, 'Expedition', 'Oval walnut wall mirror; glass is a separate M_Mirror_Glass slot (planar reflection / scare swap)',
           'back centre (wall plane y=0, mirror centre at x=0, z=0)', ucx_boxes=[((-0.305, -0.04, -0.44), (0.305, 0, 0.44))],
           notes='0.61 x 0.88 m. Mirror face is one plane, UV 0-1, facing -Y.')
    tag('Expedition', 'box')


# ---------------------------------------------------------------- ending set
def build_ending():
    b = MB()
    W, T, H, st = 6.0, 0.3, 4.5, 0.45
    ox0, ox1, oz0, oz1 = 2.0, 4.0, st, st + 2.5
    xs, zs = [0, ox0, ox1, W], [0, oz0, oz1, H]
    solid = lambda i, k: 0 <= i < 3 and 0 <= k < 3 and not (i == 1 and k == 1)
    for mat, zr in ((STONE, (0, 1)), ('M_Plaster_Cream', (1, 3))):
        b.begin()
        for i in range(3):
            for k in range(*zr):
                if not solid(i, k):
                    continue
                x0, x1, z0, z1 = xs[i], xs[i + 1], zs[k], zs[k + 1]
                b.face([(x0, -T, z0), (x1, -T, z0), (x1, -T, z1), (x0, -T, z1)])
                b.face([(x0, 0, z0), (x0, 0, z1), (x1, 0, z1), (x1, 0, z0)])
                for cond, quad in ((i == 0 or not solid(i - 1, k), [(x0, -T, z0), (x0, -T, z1), (x0, 0, z1), (x0, 0, z0)]),
                                   (i == 2 or not solid(i + 1, k), [(x1, -T, z0), (x1, 0, z0), (x1, 0, z1), (x1, -T, z1)]),
                                   (not solid(i, k + 1) and k + 1 < 3, [(x0, -T, z1), (x1, -T, z1), (x1, 0, z1), (x0, 0, z1)]),
                                   (k == 2, [(x0, -T, z1), (x1, -T, z1), (x1, 0, z1), (x0, 0, z1)]),
                                   (k > 0 and not solid(i, k - 1), [(x0, -T, z0), (x0, 0, z0), (x1, 0, z0), (x1, -T, z0)])):
                    if cond:
                        b.face(quad)
        b.end(mat)
    for (x0, x1) in ((0, ox0), (ox1, W)):                                          # stone plinth band
        b.box((x0, -T - 0.04, oz0), (x1, -T, 0.75), STONE, bevel=0.01)
    b.box((-0.05, -T - 0.08, H - 0.25), (W + 0.05, -T, H), WDK, bevel=0.01)          # eaves fascia
    for (a, c) in (((ox0 - 0.15, oz0), (ox0, oz1 + 0.15)), ((ox1, oz0), (ox1 + 0.15, oz1 + 0.15)), ((ox0, oz1), (ox1, oz1 + 0.15))):
        b.box((a[0], -T - 0.05, a[1]), (c[0], -T, c[1]), WDK, bevel=0.006)
    lw, lt = 0.975, 0.055                                                         # two closed glazed leaves
    for x in (ox0 + 0.02, ox0 + 0.02 + lw + 0.01):
        y0 = -0.16
        b.box((x, y0 - lt, oz0), (x + 0.14, y0, oz1 - 0.02), WD)
        b.box((x + lw - 0.14, y0 - lt, oz0), (x + lw, y0, oz1 - 0.02), WD)
        b.box((x + 0.14, y0 - lt, oz0), (x + lw - 0.14, y0, oz0 + 0.4), WD)
        b.box((x + 0.14, y0 - lt, oz1 - 0.22), (x + lw - 0.14, y0, oz1 - 0.02), WD)
        b.box((x + 0.14, y0 - lt * 0.6, oz0 + 0.4), (x + lw - 0.14, y0 - lt * 0.4, oz1 - 0.22), 'M_Glass_Frosted')
        b.tube((x + 0.22, y0 - lt - 0.06, oz0 + 1.05), (x + lw - 0.18, y0 - lt - 0.06, oz0 + 1.05), 0.016, BR, 10)
    b.box((ox0, -0.16, oz0 - 0.002), (ox1, 0, oz0), STONE)
    for i, (y0, y1) in enumerate(((-T - 1.0, -T), (-T - 1.35, -T - 1.0), (-T - 1.7, -T - 1.35))):   # three stone steps
        b.box((1.5, y0, 0), (4.5, y1, st - 0.15 * i), STONE, bevel=0.01)
        b.box((1.55 + (0.2 if i else 0), y0 + 0.03, st - 0.15 * i), (1.9, y1 - 0.02, st - 0.15 * i + 0.05), SNOW, bevel=0.02)
        b.box((4.1, y0 + 0.03, st - 0.15 * i), (4.45 - (0.2 if i else 0), y1 - 0.02, st - 0.15 * i + 0.06), SNOW, bevel=0.02)
    for x in (1.55, 4.3):                                                         # lantern sconces flanking the door
        b.box((x, -T - 0.02, 2.0), (x + 0.15, -T, 2.3), BR)
        b.box((x + 0.02, -T - 0.2, 1.95), (x + 0.13, -T - 0.05, 2.25), 'M_Glass_Frosted')
        b.sphere((x + 0.075, -T - 0.125, 2.08), 0.03, 'M_Emissive_Bulb', 8, 5)
        b.box((x, -T - 0.22, 2.25), (x + 0.15, -T - 0.03, 2.29), BR)
    PL = 9.0                                                                      # snowy ground and trodden path
    b.box((0, -T - PL, -0.1), (W, -T - 1.7, 0.0), SNOW)
    b.box((2.35, -T - PL, 0.0), (3.65, -T - 1.7, 0.012), STONE)
    for side, (x0, x1) in ((-1, (0.0, 2.25)), (1, (3.75, W))):
        rings = []
        for j in range(7):
            y = -T - 1.75 - (PL - 1.75) * j / 6
            hh = 0.28 + 0.12 * math.sin(j * 1.3 + side)
            prof = [(x0, 0.0), (x0, hh * 0.85), ((x0 + x1) / 2, hh), (x1, hh * 0.6), (x1, 0.0)]
            rings.append([(x, y, z) for x, z in prof])
        b.begin()
        for j in range(6):
            A, B = rings[j], rings[j + 1]
            for k in range(4):
                b.face([A[k], A[k + 1], B[k + 1], B[k]])
        b.face(rings[0]); b.face(list(reversed(rings[-1])))
        b.end(SNOW, smooth=True)
    boxes = [((0, -T, 0), (ox0, 0, H)), ((ox0, -T, oz1), (ox1, 0, H)), ((ox1, -T, 0), (W, 0, H)), ((ox0, -0.24, 0), (ox1, 0, oz1)),
             ((0, -T - PL, -0.1), (W, -T, 0.0))] + \
            [((1.5, y0, 0), (4.5, y1, st - 0.15 * i)) for i, (y0, y1) in enumerate(((-T - 1.0, -T), (-T - 1.35, -T - 1.0), (-T - 1.7, -T - 1.35)))]
    finish('SM_FrontDoors_Exterior_Dawn', b, 'Exterior', 'Ending set: the hotel entrance seen from outside at dawn, with steps and a snowy path',
           'bottom-left-back of the facade (facade back plane y=0, path ground z=0); the path runs toward -Y',
           ucx_boxes=boxes, notes='6 m facade, 2 x 2.5 m doorway at 0.45 m up three stone steps, closed glazed doors, two lanterns, '
                                  '9 m of snow-covered ground with a trodden stone path between low banks. Dawn is lighting, not geometry. '
                                  'SM_EntranceCanopy fits over the door (place at x=1, y=-0.3).')
    tag('Ending', 'box')


def build_batch3():
    build_characters()
    build_shear()
    build_evidence()
    build_hub()
    build_interiors()
    build_expedition()
    build_ending()


# ================================================================= WINTER GARDEN (frozen conservatory)
PALM, FROND, ICE, WI, GLF = 'M_PalmTrunk_Dead', 'M_Frond_Dead', 'M_Ice', 'M_Iron', 'M_Glass_Frosted'


def circ(r, n=12, ph=0.0):
    return [(r * math.cos(2 * math.pi * j / n + ph), r * math.sin(2 * math.pi * j / n + ph)) for j in range(n)]


def bez(p0, p1, p2, n=8):
    p0, p1, p2 = Vector(p0), Vector(p1), Vector(p2)
    return [tuple((1 - t) ** 2 * p0 + 2 * (1 - t) * t * p1 + t * t * p2) for t in (i / n for i in range(n + 1))]


def spine_frames(pts):
    """(pos, tangent, side, up) per point; the side vector is parallel-transported so sections don't flip."""
    pts = [Vector(p) for p in pts]
    n = len(pts)
    out, side = [], None
    for i in range(n):
        t = (pts[min(i + 1, n - 1)] - pts[max(i - 1, 0)]).normalized()
        if side is None:
            ref = Vector((0, 0, 1)) if abs(t.z) < 0.9 else Vector((1, 0, 0))
            side = t.cross(ref).normalized()
        else:
            side = (side - t * side.dot(t)).normalized()
        out.append((pts[i], t, side, side.cross(t).normalized()))
    return out


def sweep(b, pts, prof, mat, cap=True, smooth=True):
    """Loft a cross-section along a polyline. prof(i, n) -> [(side, up)] offsets."""
    fr = spine_frames(pts)
    n = len(fr)
    rings = [[tuple(p + s * a + u * c) for a, c in prof(i, n)] for i, (p, t, s, u) in enumerate(fr)]
    return loft(b, rings, mat, cap0=tuple(fr[0][0]) if cap else None, cap1=tuple(fr[-1][0]) if cap else None, smooth=smooth)


def flat_bar(w, h):
    return lambda i, n: [(-w, -h), (w, -h), (w, h), (-w, h)]


def torus(b, M, R, r, mat, nu=12, nv=4):
    b.begin()
    P = [[tuple(M @ Vector(((R + r * math.cos(v)) * math.cos(u), (R + r * math.cos(v)) * math.sin(u), r * math.sin(v))))
          for v in (2 * math.pi * j / nv for j in range(nv))] for u in (2 * math.pi * i / nu for i in range(nu))]
    for i in range(nu):
        for j in range(nv):
            b.face([P[i][j], P[(i + 1) % nu][j], P[(i + 1) % nu][(j + 1) % nv], P[i][(j + 1) % nv]])
    return b.end(mat, smooth=True)


def cons(name, b, use, pivot, boxes=(), hulls=(), notes='', large=False, floor=True, cat='Conservatory', grid=None):
    if floor:                                         # snap millimetre dips (bar corners, root ring) onto z = 0
        for v in b.bm.verts:
            if -0.02 < v.co.z < 0:
                v.co.z = 0.0
    finish(name, b, cat, use, pivot, ucx_boxes=list(boxes), ucx_hulls=list(hulls), notes=notes)
    tag(grid or ('ConservatoryLarge' if large else 'Conservatory'), 'box' if boxes and not hulls else 'hull')


# ---------------------------------------------------------------- dead palms
def dead_palm(name, H, lean, seed, n_fronds, stubs, broken_frac, use, notes):
    rnd = random.Random(seed)
    b = MB()
    N = int(H / 0.16)
    lx, ly = lean
    sp = [(lx * (i / N) ** 1.7 + 0.05 * (i / N) ** 2 * math.sin(7 * i / N + seed),
           ly * (i / N) ** 1.7 + 0.04 * (i / N) ** 2 * math.cos(5 * i / N + seed), H * i / N) for i in range(N + 1)]
    noise = [[rnd.uniform(-1, 1) for _ in range(12)] for _ in range(N + 1)]

    def trunk_r(i):
        t = i / N
        r = 0.23 + (0.15 - 0.23) * t
        if t < 0.08:
            r *= 1 + ((0.08 - t) / 0.08) ** 2 * 0.7                 # root flare
        return r * (1.07 if i % 2 else 0.97)                         # old leaf-base rings

    def tprof(i, n):
        r = trunk_r(i)
        return [(r * (1 + 0.035 * noise[i][j]) * c, r * (1 + 0.035 * noise[i][j]) * s) for j, (c, s) in enumerate(circ(1.0, 12))]
    sweep(b, sp, tprof, PALM)
    fr = spine_frames(sp)
    top = Vector(sp[-1])
    b.sphere(tuple(top + Vector((0, 0, 0.06))), 0.19, PALM, 10, 6, sz=1.35)
    # peeling bark strips curling off the trunk
    for k in range(rnd.randint(11, 15)):
        i = rnd.randint(2, N - 4)
        p, t, s, u = fr[i]
        a = rnd.uniform(0, 2 * math.pi)
        rad = s * math.cos(a) + u * math.sin(a)
        L = rnd.uniform(0.14, 0.32)
        base = p + rad * trunk_r(i) * 0.98
        pts = [tuple(base - t * L * f + rad * (0.012 + 0.09 * f * f)) for f in (0, 0.25, 0.5, 0.75, 1.0)]
        w0 = rnd.uniform(0.02, 0.04)
        sweep(b, pts, lambda i2, n2, w0=w0: [(-w0 * (1 - 0.6 * i2 / (n2 - 1)), -0.003), (w0 * (1 - 0.6 * i2 / (n2 - 1)), -0.003),
                                             (w0 * (1 - 0.6 * i2 / (n2 - 1)), 0.003), (-w0 * (1 - 0.6 * i2 / (n2 - 1)), 0.003)], PALM, smooth=False)
    # snapped old leaf stalks pointing up
    for k in range(stubs):
        a = rnd.uniform(0, 2 * math.pi)
        d = Vector((0.55 * math.cos(a), 0.55 * math.sin(a), 1.0)).normalized()
        p0 = top + Vector((0, 0, 0.1))
        ttube(b, tuple(p0), tuple(p0 + d * rnd.uniform(0.35, 0.8)), 0.03, 0.012, FROND, 6)
    # dead fronds: short rise, then hanging limp against the trunk
    for k in range(n_fronds):
        a = 2 * math.pi * k / n_fronds + rnd.uniform(-0.25, 0.25)
        d = Vector((math.cos(a), math.sin(a), 0))
        L = rnd.uniform(1.6, 2.6)
        snapped = rnd.random() < broken_frac
        if snapped:
            L *= rnd.uniform(0.45, 0.7)
        e0 = math.radians(rnd.uniform(15, 45))
        e1 = math.radians(rnd.uniform(-89, -76))
        knee = rnd.uniform(0.18, 0.32)
        steps = 14
        p = top + d * 0.12 + Vector((0, 0, rnd.uniform(-0.12, 0.12)))
        pts = [tuple(p)]
        for i in range(steps):
            f = min(1.0, ((i + 0.5) / steps) / knee)
            e = e0 + (e1 - e0) * (f ** (0.25 if snapped else 0.7))
            sw = 0.25 * math.sin(i * 0.7 + k)                        # slight sideways sway
            dd = d * math.cos(e) + Vector((0, 0, math.sin(e))) + Vector((-d.y, d.x, 0)) * sw * 0.15
            p = p + dd.normalized() * (L / steps)
            pts.append(tuple(p))
        wid = [rnd.uniform(0.55, 1.1) for _ in range(steps + 1)]

        def fprof(i, n, wid=wid):
            t = i / (n - 1)
            w = 0.022 if t < 0.22 else 0.2 * (1 - (t - 0.22) / 0.78) ** 0.6 * wid[i] + 0.008
            return [(-w, -0.35 * w), (0, 0.012), (w, -0.35 * w), (0, -0.0024)]
        sweep(b, pts, fprof, FROND)
    hulls = []
    for i0, i1 in ((0, N // 3), (N // 3, 2 * N // 3), (2 * N // 3, N)):
        hp = []
        for i in (i0, i1):
            p, t, s, u = fr[i]
            r = trunk_r(i) * (1.3 if i == 0 else 1.0)
            hp += [tuple(p + (s * c + u * sn) * r) for c, sn in circ(1.0, 8)]
        hulls.append(hp)
    cons(name, b, use, 'bottom centre (root)', hulls=hulls, notes=notes)


# ---------------------------------------------------------------- planter, fountain, bench, figure
def planter_stone():
    rnd = random.Random(1888)
    b = MB()
    b.box((-0.4, -0.4, 0), (0.4, 0.4, 0.12), STONE, bevel=0.012)
    b.lathe([(0, 0.12), (0.30, 0.12), (0.30, 0.18), (0.22, 0.24), (0.14, 0.30), (0.12, 0.40), (0.16, 0.44), (0.17, 0.47), (0, 0.47)], STONE, 24)
    n = 48
    prof = [(0.46, 0.17), (0.52, 0.27), (0.60, 0.35), (0.70, 0.41), (0.82, 0.45), (0.95, 0.48), (1.04, 0.50),
            (1.08, 0.54), (1.16, 0.55), (1.20, 0.53), (1.20, 0.47), (1.10, 0.46), (1.06, 0.45)]
    rings = []
    for z, r in prof:
        g = max(0.0, (0.80 - z) / 0.34) if r > 0.46 or z < 1.0 else 0.0
        rings.append([(r * (1 + 0.06 * g * abs(math.cos(6 * 2 * math.pi * j / n))) * rnd.uniform(0.993, 1.007) * math.cos(2 * math.pi * j / n),
                       r * (1 + 0.06 * g * abs(math.cos(6 * 2 * math.pi * j / n))) * rnd.uniform(0.993, 1.007) * math.sin(2 * math.pi * j / n), z)
                      for j in range(n)])
    loft(b, rings, STONE, cap0=(0, 0, 0.46), cap1=(0, 0, 1.06), smooth=True)
    b.lathe([(0, 1.06), (0.452, 1.06), (0.44, 1.09), (0.3, 1.115), (0, 1.125)], SNOW, 24)   # frozen soil under snow
    cons('SM_Planter_Stone', b, 'Round stone urn planter for the Winter Garden (frozen soil, nothing alive)', 'bottom centre',
         boxes=[((-0.4, -0.4, 0), (0.4, 0.4, 0.12))],
         hulls=[[(r * c, r * s, z) for (r, z) in ((0.3, 0.12), (0.55, 1.2)) for c, s in circ(1.0, 8)]],
         notes='1.2 m tall, 1.1 m across the rim, gadrooned bowl on a square plinth; snow-crusted soil cap.')


def ice_curtain(b, R, z0, z1, n, rnd, full=0.25, th=0.018, bow=0.07):
    """Water frozen while spilling over a bowl rim: scalloped sheet plus drips, from z0 down toward z1."""
    H = z0 - z1
    K = 5
    Ls = [H if rnd.random() < full else rnd.uniform(0.12, 0.75) * H for _ in range(n)]
    Ls = [Ls[j] if Ls[j] >= H else (Ls[j - 1] + 2 * Ls[j] + Ls[(j + 1) % n]) / 4 for j in range(n)]
    Ls = [min(L, H) for L in Ls]
    O, I = [], []
    for j in range(n):
        c, s = math.cos(2 * math.pi * j / n), math.sin(2 * math.pi * j / n)
        oj, ij = [], []
        for k in range(K + 1):
            dd = Ls[j] * k / K
            r = R + 0.01 + bow * (dd / H) ** 0.6
            oj.append((c * (r + th), s * (r + th), z0 - dd))
            ij.append((c * (r - th), s * (r - th), z0 - dd))
        O.append(oj); I.append(ij)
    b.begin()
    for j in range(n):
        q = (j + 1) % n
        for k in range(K):
            b.face([O[j][k], O[q][k], O[q][k + 1], O[j][k + 1]])
            b.face([I[j][k + 1], I[q][k + 1], I[q][k], I[j][k]])
        b.face([O[j][K], O[q][K], I[q][K], I[j][K]])
        b.face([I[j][0], I[q][0], O[q][0], O[j][0]])
    b.end(ICE, smooth=True)
    for j in range(n):
        if rnd.random() < 0.45 and Ls[j] < H * 0.9:
            x, y, z = O[j][K]
            f = (R + 0.01 + bow * (Ls[j] / H) ** 0.6) / math.hypot(x, y)
            l = min(rnd.uniform(0.05, 0.2), H - Ls[j] - 0.01)
            ttube(b, (x * f, y * f, z + 0.01), (x * f, y * f, z - l), 0.02, 0.002, ICE, 6)


def fountain_frozen():
    rnd = random.Random(1907)
    b = MB()
    b.lathe([(0, 0), (1.50, 0), (1.53, 0.05), (1.49, 0.09), (1.47, 0.42), (1.52, 0.46), (1.53, 0.55), (1.38, 0.55),
             (1.36, 0.50), (1.36, 0.12), (0, 0.12)], STONE, 32)
    b.cyl(1.365, 0.11, 0.38, ICE, 32)                                                   # basin frozen solid
    for k in range(6):                                                                  # heaved ice plates
        a = rnd.uniform(0, 2 * math.pi); r = rnd.uniform(0.5, 1.15)
        w, h = rnd.uniform(0.1, 0.22), rnd.uniform(0.05, 0.14)
        M = Tr(r * math.cos(a), r * math.sin(a), 0.38) @ Rz(math.degrees(a) + rnd.uniform(60, 120)) @ Rx(rnd.uniform(20, 50))
        b.hull([(x, y, z) for x in (-w, w) for y in (-0.015, 0.015) for z in (-0.03, h)], ICE, M)
    b.lathe([(0, 0.37), (0.34, 0.37), (0.34, 0.46), (0.26, 0.52), (0.17, 0.62), (0.15, 0.85), (0.19, 0.95), (0.24, 1.0), (0, 1.0)], STONE, 20)
    b.lathe([(0, 0.98), (0.2, 0.98), (0.5, 1.06), (0.78, 1.22), (0.88, 1.30), (0.89, 1.37), (0.82, 1.37), (0.80, 1.32), (0, 1.32)], STONE, 32)
    b.cyl(0.81, 1.31, 1.35, ICE, 32)
    ice_curtain(b, 0.885, 1.33, 0.38, 24, rnd, full=0.22)
    b.lathe([(0, 1.34), (0.16, 1.34), (0.12, 1.42), (0.09, 1.6), (0.12, 1.68), (0.15, 1.72), (0, 1.72)], STONE, 16)
    b.lathe([(0, 1.70), (0.1, 1.70), (0.3, 1.78), (0.44, 1.88), (0.46, 1.94), (0.41, 1.94), (0.40, 1.91), (0, 1.91)], STONE, 24)
    b.cyl(0.41, 1.90, 1.93, ICE, 24)
    ice_curtain(b, 0.455, 1.91, 1.35, 20, rnd, full=0.3, bow=0.05)
    b.lathe([(0, 1.92), (0.07, 1.92), (0.05, 2.05), (0.08, 2.12), (0.05, 2.2), (0.03, 2.24), (0, 2.24)], STONE, 12)
    # the jet, frozen mid-air: a lumpy spout and arcs falling back into the top bowl
    jet = [(0.0, 0.0, 2.2 + 0.42 * i / 8) for i in range(9)]
    jn = [rnd.uniform(0.85, 1.2) for _ in jet]
    sweep(b, jet, lambda i, n: circ(0.045 * jn[i] * (1 - 0.45 * i / (n - 1)), 8), ICE)
    for k in range(5):
        a = 2 * math.pi * k / 5 + rnd.uniform(-0.2, 0.2)
        pts = []
        for i in range(11):
            u = i / 10
            rho = 0.4 * u
            pts.append((rho * math.cos(a), rho * math.sin(a), 2.55 + 0.15 * u - 0.75 * u * u + 0.01 * math.sin(9 * u + k)))
        sweep(b, pts, lambda i, n: circ(0.03 * (1 - 0.5 * i / (n - 1)) * rnd.uniform(0.8, 1.2), 6), ICE)
        b.sphere((0.4 * math.cos(a), 0.4 * math.sin(a), 1.95), 0.035, ICE, 8, 4, sz=0.6)
    cons('SM_Fountain_Frozen', b, 'Three-tier Winter Garden fountain, frozen mid-flow (centrepiece)', 'bottom centre',
         hulls=[[(1.53 * c, 1.53 * s, z) for z in (0, 0.55) for c, s in circ(1.0, 8)],
                [(r * c, r * s, z) for r, z in ((0.34, 0.37), (0.97, 1.37), (0.5, 1.95)) for c, s in circ(1.0, 8)] + [(0, 0, 2.62)]],
         notes='3.06 m basin, tiers at 1.37 m and 1.94 m. Every bowl is frozen solid; ice curtains hang from both rims '
               '(some reach the tier below) and the jet is frozen in five arcs. Stone is M_Stone_Grey, all ice is M_Ice.')


def bench_iron():
    b = MB()
    W = 1.6
    back = [(0.0, -0.12, 0.44), (0.0, -0.09, 0.70), (0.0, -0.03, 0.92)]

    def back_at(t):
        return Vector(bez(*back, n=1000)[int(round(t * 1000))])
    frames = [0.015, W / 2, W - 0.015]
    for xf in frames:
        X = lambda pts: [(xf, y, z) for _, y, z in pts]
        sweep(b, X(bez((0, -0.60, 0.05), (0, -0.52, 0.22), (0, -0.56, 0.44), 8)), flat_bar(0.015, 0.011), WI)
        torus(b, Tr(xf, -0.63, 0.05) @ Ry(90), 0.035, 0.009, WI, 10, 4)                        # foot scroll
        sweep(b, X(bez((0, -0.03, 0.0), (0, -0.1, 0.22), (0, -0.12, 0.44), 8)), flat_bar(0.015, 0.011), WI)
        sweep(b, X(bez(*back, n=8)), flat_bar(0.015, 0.011), WI)
        sweep(b, [(xf, -0.6, 0.42), (xf, -0.1, 0.42)], flat_bar(0.012, 0.015), WI)
        if xf != W / 2:
            sweep(b, X(bez((0, -0.105, 0.66), (0, -0.35, 0.74), (0, -0.6, 0.64), 8)), flat_bar(0.014, 0.011), WI)
            torus(b, Tr(xf, -0.6, 0.6) @ Ry(90), 0.04, 0.009, WI, 10, 4)                        # arm scroll
            sweep(b, [(xf, -0.6, 0.56), (xf, -0.58, 0.44)], flat_bar(0.01, 0.01), WI)
    for y in [-0.56 + 0.084 * i for i in range(6)]:                                            # seat straps
        b.box((0.0, y - 0.025, 0.435), (W, y + 0.025, 0.447), WI)
    for t in (0.12, 0.6, 0.84):
        p = back_at(t)
        sweep(b, [(0.0, p.y, p.z), (W, p.y, p.z)], flat_bar(0.01, 0.01), WI)
    top = [(W * i / 12, back_at(1.0).y, back_at(1.0).z + 0.03 * math.sin(math.pi * i / 12)) for i in range(13)]
    sweep(b, top, flat_bar(0.012, 0.012), WI)
    x = 0.1
    while x < W - 0.05:
        if all(abs(x - f) > 0.05 for f in frames):
            sweep(b, [(x, back_at(t).y, back_at(t).z) for t in (0.12, 0.28, 0.44, 0.6)], flat_bar(0.006, 0.006), WI, smooth=False)
        x += 0.1
    pa, pb = back_at(0.6), back_at(0.84)
    R = (pb - pa).length / 2 - 0.012
    c0 = back_at(0.72)
    tng = (pb - pa).normalized()
    nrm = Vector((1, 0, 0)).cross(tng)
    x = 0.04 + R
    while x < W - 0.04 - R:
        if all(abs(x - f) > R + 0.015 for f in frames):
            torus(b, Tr(x, c0.y, c0.z) @ align_z(nrm), R, 0.006, WI, 12, 4)
        x += 2 * R + 0.012
    cons('SM_Bench_Iron', b, 'Wrought-iron garden bench (Winter Garden seating, hiding spot is behind it, not under)', FLOOR_PIVOT,
         boxes=[((0, -0.68, 0), (W, 0, 0.45)), ((0, -0.14, 0.45), (W, 0, 0.97))],
         notes='1.6 m wide, seat 0.45 m, back 0.95 m. Flat-bar frames with scrolled feet and arms, strap seat, spindle-and-ring back.')


def garden_figure():
    rnd = random.Random(1923)
    b = MB()
    b.box((-0.28, -0.28, 0), (0.28, 0.28, 0.14), STONE, bevel=0.02)
    lv = [(0.14, 0.30, 0.25), (0.40, 0.27, 0.22), (0.75, 0.22, 0.17), (1.00, 0.18, 0.135), (1.12, 0.185, 0.135),
          (1.30, 0.21, 0.14), (1.42, 0.225, 0.13), (1.48, 0.20, 0.12), (1.52, 0.12, 0.09), (1.55, 0.065, 0.06)]
    n = 24
    rings = []
    for z, a, bb in lv:
        fold = max(0.0, (0.9 - z) / 0.76)
        ring = []
        for j, (x, y, zz) in enumerate(se_ring(0, 0, a, bb, z, n, 2.4)):
            k = (1 + 0.05 * fold * math.sin(7 * 2 * math.pi * j / n + 0.6)) * rnd.uniform(0.985, 1.015)
            ring.append((x * k, y * k, zz))
        rings.append(ring)
    loft(b, rings, STONE, cap0=(0, 0, 0.14), cap1=(0, 0, 1.56), smooth=True)
    b.cyl(0.055, 1.5, 1.64, STONE, 10)
    b.sphere((0, 0, 0.115), 0.1, STONE, 12, 8, Tr(0, 0, 1.6) @ Rx(14), sz=1.22)                # smooth, featureless head, bowed
    for sx in (-1, 1):
        sh, el, wr = (sx * 0.2, 0.0, 1.42), (sx * 0.21, -0.05, 1.13), (sx * 0.05, -0.19, 1.03)
        b.sphere(sh, 0.06, STONE, 10, 6)
        ttube(b, sh, el, 0.055, 0.05, STONE, 10)
        ttube(b, el, wr, 0.05, 0.064, STONE, 10)
    b.sphere((0, -0.2, 1.03), 0.058, STONE, 10, 6, sz=0.8)                                      # clasped hands
    cons('SM_GardenFigure', b, 'Weathered stone figure of a waiting guest in a long coat, head bowed (Winter Garden)', 'bottom centre (plinth)',
         boxes=[((-0.28, -0.28, 0), (0.28, 0.28, 0.14))],
         hulls=[[(r * c, r * s, z) for r, z in ((0.3, 0.14), (0.25, 1.45)) for c, s in circ(1.0, 8)] + [(0, -0.05, 1.84)]],
         notes='1.84 m with its 14 cm plinth. Faceless, plain coat, hands clasped; original, no religious or classical motif.')


# ---------------------------------------------------------------- glazed bays, roof rib, icicles
CB_W, CB_SPRING, CB_RC = 4.0, 7.5, 2.5
CB_PHI = math.atan2(6, 8)                    # eaves curve turns 36.87 deg to meet the 16 m roof rib tangentially
CB_S1 = CB_SPRING + CB_RC * CB_PHI           # length of the bay's side profile


def cb_pt(s):
    if s <= CB_SPRING:
        return Vector((0.0, s)), Vector((0.0, 1.0))
    f = min(s - CB_SPRING, CB_RC * CB_PHI) / CB_RC
    return Vector((-CB_RC + CB_RC * math.cos(f), CB_SPRING + CB_RC * math.sin(f))), Vector((-math.sin(f), math.cos(f)))


def cbW(x, s, off):
    """Bay surface point: x across the bay, s along the side profile, off inward (toward the room, -Y)."""
    p, t = cb_pt(s)
    q = p + Vector((-t.y, t.x)) * off
    return (x, q.x, q.y)


def cb_samples(s0, s1, step=0.2):
    out = [s0]
    if s1 > CB_SPRING:
        a = max(s0, CB_SPRING)
        if a > s0:
            out.append(a)
        k = max(1, int(math.ceil((s1 - a) / step)))
        out += [a + (s1 - a) * i / k for i in range(1, k + 1)]
    else:
        out.append(s1)
    return out


def cb_bar_s(b, xc, w, s0, s1, o0, o1, mat=WI):
    ss = cb_samples(s0, s1)
    rings = [[cbW(xc - w, s, o0), cbW(xc + w, s, o0), cbW(xc + w, s, o1), cbW(xc - w, s, o1)] for s in ss]
    loft(b, rings, mat, cap0=cbW(xc, ss[0], (o0 + o1) / 2), cap1=cbW(xc, ss[-1], (o0 + o1) / 2), smooth=False)


def cb_bar_x(b, x0, x1, s, h, o0, o1, mat=WI):
    b.hull([cbW(x, min(max(s + ds, 0.0), CB_S1), o) for x in (x0, x1) for ds in (-h, h) for o in (o0, o1)], mat)


def cb_pane(b, x0, x1, s0, s1, o0=0.041, o1=0.049):
    ss = cb_samples(s0, s1)
    F = [(cbW(x0, s, o0), cbW(x1, s, o0)) for s in ss]
    B = [(cbW(x0, s, o1), cbW(x1, s, o1)) for s in ss]
    b.begin()
    for i in range(len(ss) - 1):
        b.face([F[i][0], F[i][1], F[i + 1][1], F[i + 1][0]])
        b.face([B[i][0], B[i + 1][0], B[i + 1][1], B[i][1]])
        b.face([F[i][0], F[i + 1][0], B[i + 1][0], B[i][0]])
        b.face([F[i][1], B[i][1], B[i + 1][1], F[i + 1][1]])
    b.face([F[0][0], B[0][0], B[0][1], F[0][1]])
    b.face([F[-1][0], F[-1][1], B[-1][1], B[-1][0]])
    b.end(GLF)


def cb_tri(b, xs, o0=0.041, o1=0.049):
    A = [cbW(x, s, o0) for x, s in xs]
    B = [cbW(x, s, o1) for x, s in xs]
    b.begin()
    b.face(A); b.face(list(reversed(B)))
    for i in range(3):
        k = (i + 1) % 3
        b.face([A[i], A[k], B[k], B[i]])
    b.end(GLF)


def cb_shards(b, x0, x1, s0, s1, rnd):
    """Jagged glass left in the frame of a smashed pane."""
    cx, cs = (x0 + x1) / 2, (s0 + s1) / 2
    for (ax, a_s), (bx, b_s) in (((x0, s0), (x1, s0)), ((x1, s0), (x1, s1)), ((x1, s1), (x0, s1)), ((x0, s1), (x0, s0))):
        cuts = [0.0] + sorted(rnd.uniform(0.05, 0.95) for _ in range(rnd.randint(2, 4))) + [1.0]
        for t0, t1 in zip(cuts, cuts[1:]):
            if rnd.random() < 0.3 or t1 - t0 < 0.08:
                continue
            p0 = (ax + (bx - ax) * t0, a_s + (b_s - a_s) * t0)
            p1 = (ax + (bx - ax) * t1, a_s + (b_s - a_s) * t1)
            tm = rnd.uniform(0.3, 0.7)
            m = (ax + (bx - ax) * (t0 + (t1 - t0) * tm), a_s + (b_s - a_s) * (t0 + (t1 - t0) * tm))
            f = rnd.uniform(0.12, 0.42)
            apex = (m[0] + (cx - m[0]) * f, m[1] + (cs - m[1]) * f)
            cb_tri(b, [p0, p1, apex])


def conservatory_bay(name, broken=(), seed=1851):
    rnd = random.Random(seed)
    b = MB()
    W = CB_W
    b.box((0, -0.2, 0), (W, 0, 0.56), STONE)                                         # dwarf wall
    b.box((0, -0.24, 0.56), (W, 0, 0.6), STONE, bevel=0.008)                         # sill
    xb = [0.03, 1.0, 2.0, 3.0, W - 0.03]
    sb = [0.6 + (CB_SPRING - 0.6) * i / 6 for i in range(7)] + [CB_SPRING + CB_RC * CB_PHI * i / 2 for i in (1, 2)]
    for xc in (0.03, W - 0.03):                                                       # half posts (two make one at bay joints)
        cb_bar_s(b, xc, 0.03, 0.0, CB_S1, 0.0, 0.14)
        cb_bar_x(b, max(0.0, xc - 0.045), min(W, xc + 0.045), CB_SPRING, 0.07, 0.0, 0.17)   # capital at the springing
    for xc in (1.0, 2.0, 3.0):
        cb_bar_s(b, xc, 0.018, 0.6, CB_S1, 0.0, 0.09)
    for i, s in enumerate(sb):
        if i == len(sb) - 1:
            cb_bar_x(b, 0.0, W, CB_S1 - 0.06, 0.06, 0.0, 0.16)                       # gutter / eaves plate
        else:
            cb_bar_x(b, 0.06, W - 0.06, s, 0.03 if i == 0 else 0.018, 0.0, 0.09)
    for ci in range(4):
        for ri in range(len(sb) - 1):
            if (ci, ri) in broken:
                cb_shards(b, xb[ci], xb[ci + 1], sb[ri], sb[ri + 1], rnd)
            else:
                cb_pane(b, xb[ci], xb[ci + 1], sb[ri], sb[ri + 1])
    if broken:
        low = [c for c in broken if c[1] == 0]
        for ci, ri in low:                                                            # snow blown in through the low hole
            xm = (xb[ci] + xb[ci + 1]) / 2
            b.lathe([(0, 0), (0.6, 0), (0.45, 0.05), (0.2, 0.09), (0, 0.1)], SNOW, 16,
                    Tr(xm, -0.75, 0) @ Matrix.Diagonal(Vector((1.3, 0.85, 1.0, 1.0))))
            b.lathe([(0, 0), (0.5, 0), (0.3, 0.035), (0, 0.05)], SNOW, 12,
                    Tr(xm, -0.12, 0.6) @ Matrix.Diagonal(Vector((0.9, 0.22, 1.0, 1.0))))
        for k in range(7):                                                            # glass on the floor inside
            tri = [(rnd.uniform(-0.12, 0.12), rnd.uniform(-0.1, 0.1)) for _ in range(3)]
            slab_poly(b, tri, 0.0, 0.005, GLF, fit=False,
                      M=Tr(rnd.uniform(0.9, 2.2), rnd.uniform(-1.2, -0.35), 0.0) @ Rz(rnd.uniform(0, 360)))
    curve = [cbW(x, s, o) for x in (0, W) for s in cb_samples(CB_SPRING, CB_S1, 0.5) for o in (0, 0.14)]
    return b, [((0, -0.24, 0), (W, 0, 0.6)), ((0, -0.14, 0.6), (W, 0, CB_SPRING))], [curve]


def build_bays():
    note = ('4 m wide x 9 m tall. Stone dwarf wall to 0.6 m, glazing to 7.5 m, then an eaves curve (r 2.5 m) that ends at '
            '(y -0.5, z 9.0) tangent to SM_GlassRoof_Truss. Outside face on y=0; four columns of panes on thin iron bars; '
            'half posts at x=0 and x=4 so neighbouring bays share a full post.')
    b, bx, hl = conservatory_bay('SM_Conservatory_Bay_4m')
    cons('SM_Conservatory_Bay_4m', b, 'Winter Garden glazed wall bay (repeat every 4 m)', FLOOR_PIVOT, boxes=bx, hulls=hl,
         notes=note, large=True)
    b, bx, hl = conservatory_bay('SM_Conservatory_Bay_Broken', broken={(1, 0), (2, 3)}, seed=1852)
    cons('SM_Conservatory_Bay_Broken', b, 'Same bay with two panes smashed out, glass on the floor and snow blowing in', FLOOR_PIVOT,
         boxes=bx, hulls=hl, large=True,
         notes='Broken panes: column 2 lowest row (0.6-1.75 m, too small to climb through) and column 3 fourth row. '
               'Jagged shards stay in both frames; seven shards and a snow drift lie inside (to y -1.3). Collision is unchanged.')


def roof_rib():
    b = MB()
    cy, cz = -8.0, -6.0                                   # outer flange: r 10 m, springing at (0,0,0) and (0,-16,0), rise 4 m

    def P(r, t):                                          # t 0..1 along the arch; each radius is trimmed at z = 0
        a0 = math.asin(-cz / r)
        a = a0 + (math.pi - 2 * a0) * t
        return Vector((0.0, cy + r * math.cos(a), cz + r * math.sin(a)))

    def flange(ro, ri, w=0.04, n=48):
        rings = [[tuple(P(ro, i / n) + Vector((-w, 0, 0))), tuple(P(ro, i / n) + Vector((w, 0, 0))),
                  tuple(P(ri, i / n) + Vector((w, 0, 0))), tuple(P(ri, i / n) + Vector((-w, 0, 0)))] for i in range(n + 1)]
        loft(b, rings, WI, cap0=tuple((P(ro, 0) + P(ri, 0)) / 2), cap1=tuple((P(ro, 1) + P(ri, 1)) / 2), smooth=False)
    flange(10.0, 9.95)
    flange(9.65, 9.6)
    N = 36
    for k in range(N):                                    # zig-zag lattice web
        p0 = P(9.95 if k % 2 == 0 else 9.65, k / N)
        p1 = P(9.65 if k % 2 == 0 else 9.95, (k + 1) / N)
        d = p1 - p0
        perp = Vector((0, -d.z, d.y)).normalized() * 0.012
        b.hull([tuple(p + Vector((x, 0, 0)) + perp * s) for p in (p0, p1) for x in (-0.012, 0.012) for s in (-1, 1)], WI)
    for y0, y1 in ((0.0, -0.53), (-16.0, -15.47)):        # shoes
        b.box((-0.08, min(y0, y1), 0.0), (0.08, max(y0, y1), 0.03), WI)
    torus(b, Tr(0, cy, cz + 9.8) @ Ry(90), 0.11, 0.018, WI, 12, 4)                       # crown rosette
    b.sphere((0, 0, 0), 0.035, WI, 8, 4, Tr(0, cy, cz + 9.8) @ Ry(90))
    cons('SM_GlassRoof_Truss', b, 'Curved iron roof rib spanning the Winter Garden (one per bay joint)', 'outer springing point (0,0,0); spans to (0,-16,0)',
         notes='Segmental lattice rib: outer flange r 10 m (glass line), inner flange r 9.6 m, rise 4 m, 8 cm thick, centred on x = 0. '
               'Place at bay-local (0, -0.5, 9.0) on every bay joint; the opposite bay row is rotated 180 deg with its back line 17 m away. '
               'Overhead only, no collision.', large=True)


def icicles_row():
    rnd = random.Random(1966)
    b = MB()
    b.box((0, -0.035, -0.025), (2.0, 0.035, 0.0), ICE, bevel=0.01)
    x = 0.04
    while x < 1.94:
        L = rnd.uniform(0.06, 0.28) if rnd.random() < 0.7 else rnd.uniform(0.35, 0.75)
        r = 0.008 + 0.035 * L
        prof = [(0, 0), (r, 0), (r * 0.82, -0.28 * L), (r * 0.9, -0.42 * L), (r * 0.55, -0.68 * L), (r * 0.28, -0.88 * L), (0, -L)]
        b.lathe(prof, ICE, 6, Tr(x, rnd.uniform(-0.015, 0.015), -0.01) @ Rx(rnd.uniform(-4, 4)) @ Ry(rnd.uniform(-4, 4)))
        x += rnd.uniform(0.035, 0.09)
    cons('SM_Icicles_Row', b, 'Two metres of icicles to hang under beams, transoms and the bay gutters', 'top-left, centred in depth (x 0-2 m, y = 0, hangs to -Z)',
         notes='Lengths 6-75 cm; tile end to end (vary yaw 180 deg to hide repeats). No collision.', floor=False)


def build_conservatory():
    dead_palm('SM_DeadPalm_A', 5.6, (0.35, 0.15), 11, 13, 4, 0.15, 'Tall dead palm for the Winter Garden beds',
              '5.6 m trunk with peeling strips and leaf-base rings; 13 brown fronds hang limp against the trunk; 4 snapped stalks.')
    dead_palm('SM_DeadPalm_B', 4.3, (-0.6, -0.25), 29, 8, 7, 0.5, 'Shorter, leaning dead palm (more fronds snapped)',
              '4.3 m, leans 0.65 m; 8 fronds (half snapped short) and 7 bare stalks.')
    planter_stone()
    fountain_frozen()
    bench_iron()
    garden_figure()
    icicles_row()
    build_bays()
    roof_rib()


# ================================================================= CREATURES 2 + FLOODED FLOORS
CHS, DRS, WAT, TILE = 'M_Choir_Skin', 'M_Drowned_Skin', 'M_Water_Dark', 'M_Tile_Ceramic'


def cr2(name, b, use, pivot, boxes=(), hulls=(), notes='', kit=False, floor=True):
    cons(name, b, use, pivot, boxes, hulls, notes, floor=floor, cat='Creatures2',
         grid='Creatures2Kit' if kit else 'Creatures2')


def choir():
    """Original creature: a column of fused, eyeless heads on three long, thin legs."""
    rnd = random.Random(1979)
    b = MB()
    hip = Vector((0, 0, 1.2))
    for k in range(3):
        a = math.radians(90 + 120 * k)
        d = Vector((math.cos(a), math.sin(a), 0))
        knee = hip + d * 0.22 + Vector((0, 0, -0.5))
        foot = d * 0.38 + Vector((0, 0, 0.02))
        ttube(b, tuple(hip), tuple(knee), 0.04, 0.026, CHS, 8)
        b.sphere(tuple(knee), 0.03, CHS, 8, 5)
        ttube(b, tuple(knee), tuple(foot), 0.026, 0.012, CHS, 8)
        b.sphere(tuple(foot), 0.02, CHS, 6, 4)
    core = [(0.02 * math.sin(i * 1.3), 0.015 * math.cos(i * 0.9), 1.1 + 1.12 * i / 12) for i in range(13)]
    sweep(b, core, lambda i, n: circ(0.085 + 0.02 * math.sin(i * 1.7), 10), CHS)
    heads = [(1.30, -10), (1.50, 35), (1.68, -45), (1.86, 20), (2.03, -25), (2.19, 50), (2.30, 0)]
    for i, (z, yaw) in enumerate(heads):
        r = 0.105 - 0.004 * i
        M = Tr(0.03 * math.sin(i * 2.1), 0.02 * math.cos(i * 1.4), z) @ Rz(yaw) @ Rx(rnd.uniform(-12, 6)) @ Tr(0, -0.05, 0)
        b.sphere((0, 0, 0), r, CHS, 14, 9, M @ Matrix.Diagonal(Vector((0.82, 0.95, 1.0, 1.0))), sz=1.22)    # every one of them asleep
        face_at(b, M, r * 0.82, r * 0.95, r * 1.22, CHS, hair=None, closed=True, brows=True, lips='M_Skin_Shadow')
        b.hull([(x * 0.6, y, z0) for x, y, z0 in se_ring(0, -r * 0.45, r * 0.75, r * 0.35, -r * 1.2, 10)] + [(0, 0, -r * 0.3)], CHS, M)  # jaw
        b.sphere((0, 0, 0), 0.03, SHAD, 10, 5, M @ Tr(0, -r * 0.84, -r * 0.62) @ Matrix.Diagonal(Vector((1.3, 0.6, 1.0, 1.0))), sz=0.55)  # parted mouth
    cr2('SM_Choir', b, 'Original creature: tall column of fused, eyeless heads on three thin legs', 'bottom centre (between the feet), front -Y',
        hulls=[[(0.4 * c, 0.4 * s, 0) for c, s in circ(1.0, 8)] + [(0.18 * c, 0.18 * s, z) for z in (1.2, 2.45) for c, s in circ(1.0, 8)]],
        notes='Seven smooth heads face different ways, each with a slightly parted dark mouth (M_Skin_Shadow) and no eyes. '
              'Unsettling, not gory: no wounds or exposed anatomy. Static placeholder, no skeleton.')


def drowned():
    rnd = random.Random(1983)
    b = MB()
    spine = bez((0, 0.08, 0.52), (0, 0.05, 0.95), (0, -0.25, 1.2), 10)
    sweep(b, spine, lambda i, n: [(rx * 1.15, ry) for rx, ry in circ(0.2 + 0.08 * math.sin(math.pi * i / (n - 1)) - 0.06 * i / (n - 1), 14)], DRS)
    b.sphere((0, 0.1, 0.5), 0.2, DRS, 12, 6, sz=0.8)                                      # bloated hips
    hc = Vector((0, -0.4, 1.3))
    b.sphere((0, 0, 0), 0.115, DRS, 14, 8, Tr(*hc) @ Rx(28), sz=1.2)
    face_at(b, Tr(*hc) @ Rx(28), 0.115, 0.115, 0.138, DRS, hair=None, lips='M_Skin_Shadow')
    for sx in (-1, 1):
        sh, el, wr = (sx * 0.24, -0.2, 1.15), (sx * 0.32, -0.42, 0.72), (sx * 0.22, -0.62, 0.06)
        b.sphere(sh, 0.085, DRS, 10, 6)
        ttube(b, sh, el, 0.08, 0.065, DRS, 10)
        b.sphere(el, 0.066, DRS, 10, 6)
        ttube(b, el, wr, 0.065, 0.05, DRS, 10)
        b.sphere((0, 0, 0), 0.06, DRS, 10, 6, Tr(sx * 0.22, -0.68, 0.033) @ Matrix.Diagonal(Vector((0.9, 1.4, 0.55, 1.0))))   # hand flat on the floor
        hp, kn, an = (sx * 0.15, 0.08, 0.5), (sx * 0.27, -0.3, 0.56), (sx * 0.2, 0.05, 0.08)
        ttube(b, hp, kn, 0.11, 0.08, DRS, 10)
        b.sphere(kn, 0.08, DRS, 10, 6)
        ttube(b, kn, an, 0.08, 0.055, DRS, 10)
        b.box((sx * 0.2 - 0.05, -0.12, 0), (sx * 0.2 + 0.05, 0.1, 0.07), DRS, bevel=0.03, segs=2)
    # long wet hair hanging forward over the face (no face is modelled)
    for k in range(26):
        u = rnd.uniform(-1, 1)
        back = rnd.uniform(0, 1)
        p0 = hc + Vector((u * 0.09, 0.05 + 0.06 * back, 0.11 - 0.03 * abs(u)))
        p1 = hc + Vector((u * 0.12, -0.1, 0.06))
        p2 = Vector((hc.x + u * 0.13 + rnd.uniform(-0.02, 0.02), -0.56 - 0.03 * rnd.random(), rnd.uniform(0.82, 1.05)))
        w = rnd.uniform(0.012, 0.022)
        sweep(b, bez(tuple(p0), tuple(p1), tuple(p2), 8),
              lambda i, n, w=w: [(-w * (1 - 0.6 * i / (n - 1)), 0), (0, 0.004), (w * (1 - 0.6 * i / (n - 1)), 0), (0, -0.004)], FBK)
    cr2('SM_Drowned', b, 'Waterlogged former guest, bloated and pale, crouched on all fours (flooded floors)', 'bottom centre, front -Y',
        boxes=[((-0.4, -0.75, 0), (0.4, 0.3, 1.45))],
        notes='About 1.45 m crouched. Head hangs forward and long wet hair (M_Fabric_Black) covers where the face would be; '
              'no face is modelled. Static placeholder, no skeleton.')
    # hand and forearm reaching up out of the water
    b = MB()
    ttube(b, (0, 0.02, -0.38), (0, 0, 0.2), 0.05, 0.042, DRS, 12)
    b.sphere((0, -0.005, 0.2), 0.043, DRS, 10, 6)
    b.hull([(x, y, z) for x in (-0.045, 0.045) for y in (-0.03, 0.015) for z in (0.2, 0.3)], DRS)
    for i, x in enumerate((-0.034, -0.012, 0.011, 0.033)):
        L = (0.045, 0.05, 0.048, 0.038)[i]
        k1 = Vector((x * 1.66, -0.03, 0.3 + L))
        k2 = k1 + Vector((x * 0.55, -0.035, L * 0.8))
        ttube(b, (x, -0.008, 0.29), tuple(k1), 0.012, 0.011, DRS, 6)
        b.sphere(tuple(k1), 0.011, DRS, 6, 4)
        ttube(b, tuple(k1), tuple(k2), 0.011, 0.008, DRS, 6)
        b.sphere(tuple(k2), 0.008, DRS, 6, 4)
    ttube(b, (-0.04, -0.01, 0.23), (-0.085, -0.04, 0.29), 0.014, 0.011, DRS, 6)
    ttube(b, (-0.085, -0.04, 0.29), (-0.1, -0.06, 0.34), 0.011, 0.008, DRS, 6)
    cr2('SM_Drowned_Hand', b, 'Bloated hand and forearm reaching up out of flood water', 'waterline (z = 0); 0.38 m of forearm is below',
        hulls=[[(x, y, z) for x in (-0.11, 0.11) for y in (-0.1, 0.06) for z in (-0.38, 0.45)]],
        notes='Fingers spread and slightly curled. Set the actor z to the water surface.', floor=False)


def familiar():
    """An ordinary adult in a dark winter coat and scarf - meant to read as the player."""
    P = dict(leg=0.9, hipw=0.18, torso=0.6, sw=0.42, d=0.25, arm=0.72, neck=0.08, head_r=0.1, head_sz=1.22,
             jacket=FBK, trousers=FBK, sleeve=FBK, skin=SKN, shoe=BLK, hem=0.48, buttons=False, cap=False,
             shirt=False, hand_sz=1.4, hair='short', hair_mat='M_Wood_WalnutDark')
    b = MB()
    for fn, M in hum_pose(P, head_M=Rx(2)):
        fn(b, M, P)
    nz = P['leg'] + P['torso']
    torus(b, Tr(0, 0, nz + 0.03) @ Matrix.Diagonal(Vector((1.0, 0.9, 1.0, 1.0))), 0.075, 0.035, FBU, 14, 6)   # scarf wrap
    sweep(b, bez((0.05, -0.1, nz + 0.01), (0.07, -0.16, nz - 0.1), (0.08, -0.15, nz - 0.4), 6), flat_bar(0.045, 0.012), FBU)
    sweep(b, bez((-0.03, -0.1, nz), (-0.02, -0.15, nz - 0.08), (-0.01, -0.14, nz - 0.3), 6), flat_bar(0.04, 0.012), FBU)
    H = max(v.co.z for v in b.bm.verts)
    cr2('SM_Familiar', b, 'Plain silhouette of an ordinary adult in a dark winter coat and scarf (reads as "you")',
        'bottom centre (between the feet), front -Y', boxes=[((-0.26, -0.22, 0), (0.26, 0.18, H))],
        notes='Knee-length coat, burgundy scarf, no face or features (M_Skin_Shadow head and hands). Same build as the other characters.')


def water_surface():
    b = MB()
    b.begin()
    n = 8
    for i in range(n):
        for j in range(n):
            x0, x1, y0, y1 = 4 * i / n, 4 * (i + 1) / n, -4 * j / n, -4 * (j + 1) / n
            b.face([(x0, y1, 0), (x1, y1, 0), (x1, y0, 0), (x0, y0, 0)])
    b.end(WAT)
    for f in b.bm.faces:
        if f.normal.z < 0:
            f.normal_flip()
    cr2('SM_WaterSurface_4m', b, 'Flat 4 x 4 m water plane for flooded rooms (top at z = 0)', 'bottom-left-back corner, surface at z = 0',
        notes='8 x 8 quads so UE can add vertex ripples; single-sided, faces +Z. World-scale UVs (1 tile = 1 m). No collision.', kit=True, floor=False)


def debris_chair(b, M):
    for x in (0.03, 0.39):
        for y in (-0.04, -0.4):
            b.box((x - 0.02, y - 0.02, 0), (x + 0.02, y + 0.02, 0.45), WD, M=M)
    b.box((0, -0.44, 0.45), (0.42, 0, 0.49), WD, M=M)
    for x in (0.03, 0.39):
        b.box((x - 0.02, -0.04, 0.49), (x + 0.02, 0.0, 0.92), WD, M=M)
    b.box((0.0, -0.04, 0.78), (0.42, 0.0, 0.9), WD, M=M)
    b.box((0.0, -0.035, 0.6), (0.42, -0.005, 0.66), WD, M=M)


def debris_suitcase(b, M, lid=0):
    b.box((0, -0.2, 0), (0.66, 0, 0.1), LEA, bevel=0.02, M=M)
    b.box((0, -0.2, 0.1), (0.66, 0, 0.2), LEA, bevel=0.02, M=M @ Tr(0, 0, 0.1) @ Rx(-lid) @ Tr(0, 0, -0.1))
    b.box((0.28, -0.215, 0.05), (0.38, -0.2, 0.08), BR, M=M)


def debris_papers(b, rnd, n, cx, cy, spread):
    for k in range(n):
        w, h = rnd.uniform(0.15, 0.22), rnd.uniform(0.2, 0.3)
        M = Tr(cx + rnd.uniform(-spread, spread), cy + rnd.uniform(-spread, spread), rnd.uniform(0.0, 0.004)) @ Rz(rnd.uniform(0, 360)) @ Rx(rnd.uniform(-3, 3))
        slab_poly(b, [(-w / 2, -h / 2), (w / 2, -h / 2), (w / 2, h / 2), (-w / 2, h / 2)], -0.001, 0.001, PAP, fit=True, M=M)


def floating_debris():
    rnd = random.Random(1990)
    b = MB()
    debris_chair(b, Tr(0.0, 0.0, -0.17) @ Ry(-82) @ Rz(10) @ Tr(0, 0.22, 0))              # chair on its side, half sunk
    debris_papers(b, rnd, 4, 0.5, -0.5, 0.35)
    cr2('SM_FloatingDebris_A', b, 'Floating debris: walnut side chair on its side, half sunk, with loose papers', 'waterline (z = 0) at the chair',
        boxes=[((-0.92, -0.3, -0.36), (0.25, 0.3, 0.36))], notes='Put the actor z on the water surface; parts below z = 0 are underwater.',
        kit=True, floor=False)
    b = MB()
    debris_suitcase(b, Tr(-0.33, 0.1, -0.12) @ Rz(12) @ Rx(6), lid=55)
    debris_papers(b, rnd, 6, 0.0, -0.45, 0.4)
    cr2('SM_FloatingDebris_B', b, 'Floating debris: open leather suitcase awash, papers drifting out', 'waterline (z = 0), suitcase centre',
        boxes=[((-0.4, -0.2, -0.12), (0.35, 0.25, 0.15))], notes='Lid hangs open 55 degrees; papers are UV-fitted 0-1 for decals.',
        kit=True, floor=False)
    b = MB()
    debris_papers(b, rnd, 9, 0.0, 0.0, 0.55)
    b.box((-0.12, -0.08, -0.02), (0.12, 0.08, 0.025), FBU, bevel=0.005, M=Rz(25))                    # swollen book
    b.box((-0.115, -0.075, -0.021), (0.115, 0.075, 0.024), PAP, M=Rz(25) @ Tr(0.006, 0, 0))
    b.lathe([(0, -0.03), (0.2, -0.03), (0.22, 0.0), (0.17, 0.04), (0, 0.05)], FBK, 12,
            Tr(0.45, 0.3, 0) @ Matrix.Diagonal(Vector((1.0, 0.8, 1.0, 1.0))))                     # sodden cushion
    b.box((-0.05, -0.13, -0.03), (0.05, 0.13, 0.04), BLK, bevel=0.02, M=Tr(-0.45, 0.35, 0) @ Rz(-40))   # a shoe
    cr2('SM_FloatingDebris_C', b, 'Floating debris: drifting papers, a swollen book, a cushion and a shoe', 'waterline (z = 0), cluster centre',
        notes='About 1.4 m across, mostly flat; no collision.', kit=True, floor=False)


def bathroom_tiles_wall():
    rnd = random.Random(1961)
    b = MB()
    W, H, T, S, G, R = 4.0, 3.0, WALL_T, 0.2, 0.004, 0.006
    b.box((0, -T + 0.002, 0), (W, 0, H), STONE)                                          # grout / backing
    for i in range(int(round(W / S))):
        for k in range(int(round(H / S))):
            if rnd.random() < 0.025 and k < 12:
                continue                                                                 # fallen tiles
            x0, x1, z0, z1 = i * S + G, (i + 1) * S - G, k * S + G, (k + 1) * S - G
            yb, yf = -T + 0.002, -T - R
            b.begin()
            b.face([(x0, yf, z0), (x1, yf, z0), (x1, yf, z1), (x0, yf, z1)])
            b.face([(x0, yb, z0), (x0, yf, z0), (x0, yf, z1), (x0, yb, z1)])
            b.face([(x1, yb, z0), (x1, yb, z1), (x1, yf, z1), (x1, yf, z0)])
            b.face([(x0, yb, z0), (x1, yb, z0), (x1, yf, z0), (x0, yf, z0)])
            b.face([(x0, yb, z1), (x0, yf, z1), (x1, yf, z1), (x1, yb, z1)])
            b.end(TEAL if k == 7 else TILE)                                              # dado band at 1.4-1.6 m
    cr2('SM_Bathroom_Tiles_Wall', b, 'Flooded-bathroom wall, 4 x 3 m, 20 cm ceramic tiles with a teal dado band', FLOOR_PIVOT,
        boxes=[((0, -T, 0), (W, 0, H))], kit=True,
        notes='Kit wall: back on y = 0, tile face at y = -0.206. A few tiles have fallen off below 2.4 m, showing the grout backing. '
              'New slot M_Tile_Ceramic (#C9CFC6, roughness 0.15).')


def build_creatures2():
    choir()
    drowned()
    water_surface()
    floating_debris()
    bathroom_tiles_wall()


# ================================================================= CREATURES 3 (Robin's story: the Bellwether)
# All original figures built from primitives; faceless (M_Skin_Shadow), unsettling by proportion, never gory.

def cr3(name, b, use, pivot, boxes=(), hulls=(), notes=''):
    cons(name, b, use, pivot, boxes, hulls, notes, floor=True, cat='Creatures3', grid='Creatures3')


def bellman():
    """The Bellman: an impossibly tall bell captain. Arms too long, neck bent wrong, cap low, a service bell in one hand."""
    P = dict(leg=1.28, hipw=0.17, torso=0.78, sw=0.36, d=0.22, arm=1.18, neck=0.24, head_r=0.095, head_sz=1.3,
             jacket=FBU, trousers=FBK, sleeve=FBU, skin=SKN, shoe=BLK, hem=0.16, buttons=True, cap=True,
             shirt=False, hand_sz=2.3, hair='short')
    b = MB()
    for fn, M in hum_pose(P, head_M=Rx(34) @ Ry(17)):          # the neck bends forward and to one side
        fn(b, M, P)
    # the bell, held in the right hand at knee height
    root = P['leg']
    hx = P['sw'] / 2 + 0.02
    hz = root + P['torso'] - 0.07 - 0.86 * P['arm'] - 0.045 * P['hand_sz'] * 1.7
    b.cyl(0.07, hz - 0.03, hz - 0.012, BR, 16, Tr(hx, -0.08, 0))
    b.sphere((hx, -0.08, hz - 0.012), 0.062, BR, 14, 7, sz=1.0)
    b.sphere((hx, -0.08, hz + 0.055), 0.012, BR, 8, 5)
    H = max(v.co.z for v in b.bm.verts)
    cr3('SM_Bellman', b, 'The Bellman: an impossibly tall bell captain (stalker in the hotel)', 'bottom centre (between the feet), front -Y',
        boxes=[((-0.3, -0.3, 0), (0.3, 0.2, H))],
        notes='About %.2f m. Burgundy bell captain jacket with brass buttons and blank name bar, peaked cap shading a featureless face. '
              'Arms reach below the knee; the neck bends forward and to the side. Holds a brass service bell.' % H)


def waitress():
    """The Waitress: always seen from behind - black uniform, white apron, long dark hair down her back."""
    rnd = random.Random(1955)
    P = dict(leg=0.86, hipw=0.15, torso=0.52, sw=0.34, d=0.2, arm=0.7, neck=0.09, head_r=0.088, head_sz=1.2,
             jacket=FBK, trousers=FBK, sleeve=FBK, skin=SKN, shoe=BLK, hem=0.52, buttons=False, cap=False,
             shirt=False, hand_sz=1.3, hair='bob')
    b = MB()
    for fn, M in hum_pose(P, head_M=Rx(-4) @ Ry(-9)):
        fn(b, M, P)
    root = P['leg']
    # white apron over the skirt, tied at the back
    b.box((-0.15, -0.135, root - 0.48), (0.15, -0.115, root + 0.02), LIN, bevel=0.01)
    b.box((-0.2, -0.13, root + 0.02), (0.2, 0.11, root + 0.05), LIN, bevel=0.01)
    sweep(b, bez((0.0, 0.12, root + 0.035), (0.05, 0.16, root - 0.02), (0.07, 0.15, root - 0.22), 6), flat_bar(0.05, 0.008), LIN)
    sweep(b, bez((0.0, 0.12, root + 0.035), (-0.05, 0.16, root - 0.02), (-0.08, 0.15, root - 0.2), 6), flat_bar(0.05, 0.008), LIN)
    # long hair, falling down the back
    hc = Vector((0, 0, root + P['torso'] + P['neck'] + P['head_r'] * 1.15))
    for k in range(30):
        u = rnd.uniform(-1, 1)
        p0 = hc + Vector((u * 0.08, 0.02 + rnd.uniform(0, 0.05), 0.1 - 0.04 * abs(u)))
        p1 = hc + Vector((u * 0.1, 0.1, -0.05))
        p2 = Vector((u * 0.12 + rnd.uniform(-0.02, 0.02), 0.13 + rnd.uniform(0, 0.03), hc.z - rnd.uniform(0.45, 0.62)))
        w = rnd.uniform(0.012, 0.02)
        sweep(b, bez(tuple(p0), tuple(p1), tuple(p2), 8),
              lambda i, n, w=w: [(-w * (1 - 0.5 * i / (n - 1)), 0), (0, 0.004), (w * (1 - 0.5 * i / (n - 1)), 0), (0, -0.004)], FBK)
    H = max(v.co.z for v in b.bm.verts)
    cr3('SM_Waitress', b, 'The Waitress: a female apparition, usually seen from behind', 'bottom centre (between the feet), front -Y',
        boxes=[((-0.25, -0.2, 0), (0.25, 0.22, H))],
        notes='1970s dining room uniform: black dress to the calf, white apron tied at the back, long dark hair. Head tilted slightly. '
              'Featureless face (M_Skin_Shadow). Place her facing away from the player.')


def crawler():
    """A Crawler: a pale, thin figure on all fours, still wearing old leather restraints."""
    b = MB()
    spine = bez((0, 0.32, 0.6), (0, 0.0, 0.66), (0, -0.34, 0.56), 10)
    sweep(b, spine, lambda i, n: [(rx * 1.05, ry) for rx, ry in circ(0.1 + 0.03 * math.sin(math.pi * i / (n - 1)), 12)], CHS)
    hc = Vector((0, -0.48, 0.46))
    b.sphere((0, 0, 0), 0.1, CHS, 14, 8, Tr(*hc) @ Rx(40), sz=1.25)                    # head hanging low
    face_at(b, Tr(*hc) @ Rx(40), 0.1, 0.1, 0.125, CHS, hair=None, lips='M_Skin_Shadow', brows=False)
    ttube(b, (0, -0.34, 0.56), tuple(hc + Vector((0, 0.03, 0.06))), 0.045, 0.04, CHS, 10)
    for sx in (-1, 1):
        sh, el, wr = (sx * 0.15, -0.3, 0.6), (sx * 0.28, -0.36, 0.32), (sx * 0.2, -0.52, 0.03)
        b.sphere(sh, 0.05, CHS, 10, 6)
        ttube(b, sh, el, 0.045, 0.035, CHS, 10)
        b.sphere(el, 0.036, CHS, 8, 5)
        ttube(b, el, wr, 0.035, 0.028, CHS, 10)
        b.sphere((0, 0, 0), 0.04, CHS, 10, 6, Tr(sx * 0.2, -0.58, 0.02) @ Matrix.Diagonal(Vector((0.8, 1.6, 0.45, 1.0))))   # long flat hands
        torus(b, Tr(*wr) @ Tr(0, 0.04, 0.05), 0.04, 0.012, LEA, 12, 4)                    # wrist cuff
        hp, kn, an = (sx * 0.12, 0.32, 0.58), (sx * 0.26, 0.08, 0.2), (sx * 0.18, 0.46, 0.06)
        ttube(b, hp, kn, 0.06, 0.045, CHS, 10)
        b.sphere(kn, 0.046, CHS, 8, 5)
        ttube(b, kn, an, 0.045, 0.03, CHS, 10)
        b.box((sx * 0.18 - 0.03, 0.42, 0), (sx * 0.18 + 0.03, 0.6, 0.05), CHS, bevel=0.02, segs=2)
    for y, r in ((-0.15, 0.135), (0.12, 0.14)):                                             # restraint straps round the body
        torus(b, Tr(0, y, 0.64) @ Rx(90), r, 0.014, LEA, 16, 4)
        b.box((-0.025, y - 0.01, 0.765), (0.025, y + 0.01, 0.79), BR)                         # buckle
    cr3('SM_Crawler', b, 'A Crawler: pale, thin humanoid on all fours (the labyrinth and the basement)', 'bottom centre, front -Y',
        boxes=[((-0.35, -0.7, 0), (0.35, 0.65, 0.85))],
        notes='About 0.85 m high, 1.35 m long. Head hangs low and has no face. Old leather restraint straps with brass buckles '
              'round the chest and wrists. Unsettling, not gory.')


def groundskeeper():
    """The Groundskeeper: very large, in a long hooded winter coat, carrying a lantern."""
    P = dict(leg=1.12, hipw=0.34, torso=0.9, sw=0.74, d=0.44, arm=1.02, neck=0.08, head_r=0.13, head_sz=1.2,
             jacket=OLV, trousers=FBK, sleeve=OLV, skin=SKN, shoe=BLK, hem=0.95, buttons=False, cap=False,
             shirt=False, hand_sz=2.0, hair=None)
    b = MB()
    for fn, M in hum_pose(P, head_M=Rx(16)):
        fn(b, M, P)
    root = P['leg']
    top = root + P['torso']
    # the hood: a deep cowl over the head
    hood = Vector((0, 0.03, top + P['neck'] + 0.17))
    b.sphere((0, 0, 0), 0.215, OLV, 16, 9, Tr(*hood) @ Rx(16) @ Matrix.Diagonal(Vector((0.92, 1.08, 1.12, 1.0))), sz=1.0)
    torus(b, Tr(hood.x, hood.y - 0.2, hood.z - 0.02) @ Rx(80), 0.15, 0.035, OLV, 16, 5)          # the cowl's rim round the dark face
    b.hull([(x * 0.38, y * 0.26, top + 0.02) for x, y in circ(1.0, 12)] + [(x * 0.22, y * 0.2 + 0.03, top + 0.2) for x, y in circ(1.0, 12)], OLV)   # shoulders of the hood
    # the lantern in the left hand
    lx = -(P['sw'] / 2 + 0.02)
    lz = root + P['torso'] - 0.07 - 0.86 * P['arm'] - 0.2
    b.box((lx - 0.08, -0.16, lz - 0.2), (lx + 0.08, -0.0, lz - 0.18), IRON)
    b.box((lx - 0.08, -0.16, lz + 0.06), (lx + 0.08, -0.0, lz + 0.08), IRON)
    for dx in (-0.075, 0.075):
        for dy in (-0.155, -0.005):
            b.box((lx + dx - 0.006, dy - 0.006, lz - 0.18), (lx + dx + 0.006, dy + 0.006, lz + 0.06), IRON)
    b.cyl(0.05, lz - 0.17, lz + 0.03, 'M_Emissive_Bulb', 10, Tr(lx, -0.08, 0))
    torus(b, Tr(lx, -0.08, lz + 0.13) @ Rx(90), 0.05, 0.006, IRON, 12, 4)
    H = max(v.co.z for v in b.bm.verts)
    cr3('SM_Groundskeeper', b, 'The Groundskeeper: very large hooded figure in a long winter coat (the labyrinth)', 'bottom centre (between the feet), front -Y',
        boxes=[((-0.55, -0.45, 0), (0.55, 0.35, H))],
        notes='About %.2f m. Long olive work coat to the shins, deep hood (no face), heavy boots, an iron lantern '
              'with a glowing core (M_Emissive_Bulb) in the left hand.' % H)


def charlotte():
    """Charlotte: a child of six in a red hooded winter coat, the hood up; her face is never seen."""
    P = dict(leg=0.46, hipw=0.12, torso=0.36, sw=0.25, d=0.17, arm=0.4, neck=0.04, head_r=0.085, head_sz=1.15,
             jacket=FBU, trousers=FBK, sleeve=FBU, skin=SKN, shoe=BLK, hem=0.28, buttons=True, cap=False,
             shirt=False, hand_sz=1.2, hair=None)
    b = MB()
    for fn, M in hum_pose(P, head_M=Rx(-6)):
        fn(b, M, P)
    top = P['leg'] + P['torso']
    hcz = top + P['neck'] + P['head_r'] * 1.15
    b.sphere((0, 0.015, hcz + 0.01), 0.125, FBU, 16, 9, Matrix.Diagonal(Vector((0.95, 1.05, 1.1, 1.0))), sz=1.0)   # the hood
    torus(b, Tr(0, -0.06, hcz) @ Rx(90), 0.095, 0.018, LIN, 16, 5)                                             # fur trim round the face
    for sx in (-1, 1):                                                                                       # mittens
        b.sphere((sx * (P['sw'] / 2 + 0.02), -0.03, P['leg'] + P['torso'] - 0.07 - 0.86 * P['arm'] - 0.04), 0.035, LIN, 8, 5)
    H = max(v.co.z for v in b.bm.verts)
    cr3('SM_Charlotte', b, 'Charlotte: a six-year-old in a red hooded winter coat (the snow, the endings)', 'bottom centre (between the feet), front -Y',
        boxes=[((-0.18, -0.15, 0), (0.18, 0.15, H))],
        notes='About %.2f m. Burgundy-red duffle coat with the hood up, cream fur trim and mittens. The face is a hollow of shadow.' % H)



# ================================================================= BATCH 9: people (detailed, smoothed, original)
# A parametric human: the trunk, limbs and head are lofted from anatomical cross-sections (women and men are built
# differently), then subdivided once so the forms read as bodies, not capsules. Clothes are lofted over the body.
# Faces are generic and deliberately unsettling - no likeness of any real person, actor or character.
GOWN_W, SKIN_DEAD, HAIR_D = 'M_Gown_White', 'M_Skin_Dead', 'M_Hair_Dark'


def _ring(cx, cy, z, w, df, db, n=16, wave=0.0, waves=0, phase=0.0):
    """An ellipse-ish section: half-width w, front depth df (towards -Y), back depth db. Optional folds (wave)."""
    out = []
    for j in range(n):
        t = 2 * math.pi * j / n
        c, s = math.cos(t), math.sin(t)
        k = 1.0 + (wave * math.sin(waves * t + phase) if waves else 0.0)
        y = (-df if s < 0 else db) * abs(s) ** 0.9 * (1 if s >= 0 else 1)
        out.append((cx + w * c * k, cy + y * k * (1 if s >= 0 else 1) * (1 if s >= 0 else 1) * (1 if True else 1), z))
    return out


def _loft_sections(b, secs, mat, n=16, cap=True, M=None):
    """secs: [(cx, cy, z, w, df, db)] bottom to top -> a closed loft."""
    rings = [_ring(*s, n=n) for s in secs]
    return loft(b, rings, mat, cap0=(secs[0][0], secs[0][1], secs[0][2]) if cap else None,
                cap1=(secs[-1][0], secs[-1][1], secs[-1][2]) if cap else None, M=M)


def _limb(b, pts, radii, mat, n=12):
    """A tapered limb along a polyline with per-point radii (slightly flattened front-to-back)."""
    radii = list(radii)
    return sweep(b, pts, lambda i, k: [(radii[i] * c, radii[i] * 0.88 * s) for c, s in circ(1.0, n)], mat)


BODY = {
    #        z-frac of height: crotch, hip, hip2, waist, ribs, underbust, bust, chest-top, shoulder, neck
    'f': dict(H=1.66, secs=[(0.47, .135, .055, .065), (0.52, .175, .065, .085), (0.57, .165, .06, .075), (0.62, .125, .055, .06),
                            (0.67, .135, .06, .06), (0.705, .14, .07, .06), (0.735, .15, .1, .06), (0.77, .155, .075, .06),
                            (0.81, .175, .05, .055), (0.845, .055, .04, .04)],
              hipx=.085, sh=0.81, arm=.30, fore=.24, legr=(.085, .07, .048, .052, .03), hand=1.0),
    'm': dict(H=1.80, secs=[(0.47, .145, .06, .07), (0.52, .17, .07, .08), (0.57, .165, .07, .075), (0.62, .155, .07, .07),
                            (0.67, .165, .08, .07), (0.71, .18, .09, .075), (0.75, .19, .09, .075), (0.79, .2, .08, .075),
                            (0.82, .215, .055, .06), (0.855, .065, .045, .045)],
              hipx=.09, sh=0.82, arm=.31, fore=.26, legr=(.09, .075, .052, .058, .034), hand=1.1),
    'c': dict(H=1.12, secs=[(0.42, .1, .045, .05), (0.47, .12, .05, .06), (0.53, .115, .05, .055), (0.6, .11, .055, .055),
                            (0.66, .115, .055, .05), (0.7, .12, .055, .05), (0.73, .12, .055, .05), (0.76, .12, .05, .05),
                            (0.79, .135, .04, .045), (0.82, .045, .035, .035)],
              hipx=.06, sh=0.79, arm=.17, fore=.15, legr=(.06, .05, .036, .04, .024), hand=0.75),
}


def person(spec):
    """Build a person into a new MB and return it. spec keys:
    sex 'f'/'m'/'c', height, skin, top (torso material), legs (trouser/stocking material), shoes, sleeves ('long'/'short'/'none'),
    skirt (None or (material, hem z-frac, flare, folds)), coat (None or (material, hem z-frac)), hair (style, material),
    face ('calm'/'hollow'/'smile'/'drowned'/'shut'/'none'), head_tilt (deg), lean (deg), fingers (length factor),
    arms ('down'/'forward'/'clasped'), apron, collar, cap, tie, scarf."""
    S = BODY[spec.get('sex', 'f')]
    H = spec.get('height', S['H'])
    k = H / S['H'] * (S['H'] / 1.0)   # metres per unit height-fraction
    skin = spec.get('skin', SKN)
    top = spec.get('top', FBK)
    legs_mat = spec.get('legs', FBK)
    b = MB()
    secs = [(0.0, 0.0, z * H, w * H / S['H'] * (S['H'] / 1.7), df * H / 1.7, db * H / 1.7) for z, w, df, db in S['secs']]
    widen = spec.get('widen', 1.0)
    secs = [(x, y, z, w * widen, df, db) for x, y, z, w, df, db in secs]
    # ---- trunk (the top section is the neck base)
    _loft_sections(b, secs, top, n=18)
    z_crotch, z_sh, z_neck = secs[0][2], S['sh'] * H, secs[-1][2]
    # ---- neck and head
    neck_top = z_neck + 0.08 * H / 1.7 * spec.get('neck', 1.0)
    _limb(b, [(0, 0.008, z_neck - 0.04), (0, 0.0, neck_top)], [0.062 * H / 1.7, 0.054 * H / 1.7], skin)
    hr = 0.106 * H / 1.7 * (1.15 if spec.get('sex') == 'c' else 1.0)
    tilt = spec.get('head_tilt', 0.0)
    HM = Tr(0, 0, neck_top) @ Ry(tilt) @ Rx(spec.get('head_nod', 6)) @ Tr(0, -0.01, hr * 1.05)
    head = [(0, 0.0, -1.0, .38, .48, .45), (0, 0.0, -0.82, .62, .66, .62), (0, 0.0, -0.55, .82, .85, .8), (0, 0.0, -0.2, .9, .96, .95),
            (0, 0.0, 0.15, .92, .98, 1.0), (0, 0.0, 0.5, .86, .9, .97), (0, 0.0, 0.8, .66, .7, .78), (0, 0.0, 0.97, .3, .35, .4)]
    _loft_sections(b, [(x, y, z * hr * 1.18, w * hr * 0.86, df * hr, db * hr) for x, y, z, w, df, db in head], skin, n=16, M=HM)
    face = spec.get('face', 'calm')
    if face != 'none':
        FM = HM @ Tr(0, 0, 0.02 * hr)
        face_at(b, FM, hr * 0.8, hr * 0.98, hr * 1.12, skin, hair=None, lips=spec.get('lips', LIP), closed=face in ('shut', 'drowned'),
                iris=spec.get('iris', 'M_Wood_Walnut'))
        if spec.get('old'):
            for k in range(3):   # the lines of a long life
                line = [tuple(FM @ Vector(q)) for q in bez((-0.45 * hr, -0.92 * hr, (0.55 + 0.1 * k) * hr), (0, -0.99 * hr, (0.6 + 0.1 * k) * hr), (0.45 * hr, -0.92 * hr, (0.55 + 0.1 * k) * hr), 8)]
                sweep(b, line, flat_bar(0.0016, 0.0016), 'M_Skin_Shadow')
        if face in ('hollow', 'smile', 'drowned'):
            # the sockets: sunken, dark, too deep
            for sx in (-1, 1):
                b.sphere((0, 0, 0), 0.2 * hr, SHAD, 10, 6, FM @ Tr(sx * 0.29 * hr, -0.86 * hr, 0.1 * hr) @ Matrix.Diagonal(Vector((1.2, 0.5, 1.0, 1.0))))
        if spec.get('mouth_open'):
            # the mouth hangs open, much too far: a dark hollow, and the jaw dropped with it
            b.sphere((0, 0, 0), 0.22 * hr, SHAD, 12, 8, FM @ Tr(0, -0.9 * hr, -0.78 * hr) @ Matrix.Diagonal(Vector((0.8, 0.45, 1.6, 1.0))))
            b.sphere((0, 0, 0), 0.3 * hr, skin, 10, 6, FM @ Tr(0, -0.62 * hr, -1.25 * hr) @ Matrix.Diagonal(Vector((1.2, 0.8, 0.55, 1.0))))
        if face == 'smile':
            # a mouth that goes on too far, with teeth
            sweep(b, bez((-0.55 * hr, -0.78 * hr, -0.52 * hr), (0, -1.0 * hr, -0.78 * hr), (0.55 * hr, -0.78 * hr, -0.52 * hr), 10),
                  flat_bar(0.012 * hr / 0.1, 0.004), SHAD)
            for i in range(9):
                u = -0.4 + 0.1 * i
                b.box((u * hr - 0.004, -0.95 * hr - 0.004, -0.73 * hr), (u * hr + 0.004, -0.95 * hr + 0.004, -0.66 * hr), ENW, M=FM)
        if face == 'drowned':
            for sx in (-1, 1):    # dark veins under the skin, around the eyes
                sweep(b, bez((sx * 0.2 * hr, -0.9 * hr, 0.0), (sx * 0.4 * hr, -0.86 * hr, -0.25 * hr), (sx * 0.5 * hr, -0.7 * hr, -0.5 * hr), 5),
                      flat_bar(0.002, 0.002), 'M_Drowned_Skin')
    # ---- hair
    hs, hm = spec.get('hair', ('short', HAIR_D))
    rnd = random.Random(sum(ord(c) * (i + 1) for i, c in enumerate(spec.get('name', 'x'))))
    if hs in ('short', 'bob', 'bun', 'long', 'wet', 'white'):
        cap_low = {'short': 0.35, 'bob': 0.75, 'bun': 0.5, 'long': 0.6, 'wet': 0.6, 'white': 0.3}[hs]
        pts = []
        for i in range(22):
            for j in range(12):
                th, ph = 2 * math.pi * i / 22, math.pi * j / 11
                x, y, z = math.sin(ph) * math.cos(th) * hr * 0.92, math.sin(ph) * math.sin(th) * hr * 1.06, math.cos(ph) * hr * 1.2
                if z > 0.42 * hr or (y > 0.1 * hr and z > -cap_low * hr) or (abs(x) > 0.78 * hr and y > -0.4 * hr and z > 0.05 * hr):
                    pts.append((x, y, z + 0.02 * hr))
        b.hull(pts, hm, HM)
        if hs == 'bun':
            b.sphere((0, 0, 0), 0.42 * hr, hm, 12, 7, HM @ Tr(0, 0.85 * hr, 0.55 * hr))
        if hs in ('long', 'wet'):
            n = 46 if hs == 'long' else 84
            for s in range(n):
                u = rnd.uniform(-1, 1)
                front = hs == 'wet' and s % 2 == 0           # wet hair: half the strands hang over the face
                p0 = Vector((u * 0.85 * hr, (-0.6 if front else 0.4) * hr, 0.7 * hr))
                p1 = Vector((u * 1.0 * hr, (-1.05 if front else 1.0) * hr, 0.0))
                drop = rnd.uniform(1.9, 3.2) * hr if hs == 'long' else rnd.uniform(3.0, 4.8) * hr   # wet hair hangs to the chest
                p2 = Vector((u * 1.1 * hr + rnd.uniform(-0.02, 0.02), (-0.95 if front else 1.15) * hr + rnd.uniform(-0.01, 0.03), -drop))
                # hair hangs with gravity, whatever the head is doing
                w0 = HM @ p0
                w1 = HM @ p1
                out = (w1 - w0)
                out.z = 0.0
                w2 = w0 + out * 1.2 + Vector((0, 0, -drop))
                w1b = w0 + out * 1.0 + Vector((0, 0, -drop * 0.25))
                pts3 = [tuple(v) for v in bez(tuple(w0), tuple(w1b), tuple(w2), 8)]
                w = rnd.uniform(0.010, 0.017)
                sweep(b, pts3, lambda i, nn, w=w: [(-w * (1 - 0.6 * i / (nn - 1)), 0), (0, 0.004), (w * (1 - 0.6 * i / (nn - 1)), 0), (0, -0.004)], hm)
    # ---- legs (hidden under long skirts, but always built)
    r = [x * H / 1.7 for x in S['legr']]
    for sx in (-1, 1):
        hx = sx * S['hipx'] * H / 1.7
        knee = (hx * 0.92, -0.012, z_crotch * 0.5)
        _limb(b, [(hx, 0.0, z_crotch + 0.03), (hx * 0.96, -0.004, z_crotch * 0.78), knee, (hx * 0.9, 0.006, z_crotch * 0.26), (hx * 0.88, 0.0, 0.07)],
              [r[0], r[1], r[2], r[3], r[4]], legs_mat)
        shoe = spec.get('shoes', BLK)
        b.hull([(hx + dx, dy, dz) for dx in (-0.04 * H / 1.7, 0.04 * H / 1.7) for dy in (-0.2 * H / 1.7, 0.05) for dz in (0.0, 0.07)] +
               [(hx, -0.21 * H / 1.7, 0.03), (hx, 0.06, 0.09)], shoe)
    # ---- arms and hands
    sleeves = spec.get('sleeves', 'long')
    arm_mat = spec.get('sleeve_mat', top)
    pose = spec.get('arms', 'down')
    fingers = spec.get('fingers', 1.0)
    for sx in (-1, 1):
        sh = (sx * (secs[-2][3] - 0.03 * H / 1.7), 0.005, z_sh - 0.045 * H / 1.7)
        a, f = S['arm'] * H / S['H'] * S['H'] / 1.7 * 1.0, S['fore'] * H / 1.7
        if pose == 'raised':
            # the hands come up, claws spread, as if to take hold of your face
            elbow = (sh[0] * 1.35, -0.12, sh[2] + a * 0.05)
            wrist = (sh[0] * 0.85, -0.3, sh[2] + a * 0.35)
        elif pose == 'reach':
            elbow = (sh[0] * 0.95, -0.22, sh[2] - a * 0.35)
            wrist = (sh[0] * 0.75, -0.22 - f * 0.95, elbow[2] - f * 0.1)
        elif pose == 'forward':
            elbow = (sh[0] * 1.02, -0.12, sh[2] - a * 0.85)
            wrist = (sh[0] * 0.95, -0.12 - f * 0.9, elbow[2] - f * 0.25)
        elif pose == 'clasped':
            elbow = (sh[0] * 1.05, -0.04, sh[2] - a * 0.95)
            wrist = (sx * 0.03, -0.14, elbow[2] - f * 0.55)
        else:
            elbow = (sh[0] * 1.06, 0.01, sh[2] - a)
            wrist = (sh[0] * 1.08, -0.02, elbow[2] - f)
        ar = 0.042 * H / 1.7
        upper_mat = arm_mat if sleeves in ('long', 'short') else skin
        fore_mat = arm_mat if sleeves == 'long' else skin
        _limb(b, [(sh[0] * 0.82, sh[1], sh[2] + 0.02), sh, elbow], [ar * 1.5, ar * 1.3, ar * 0.95], upper_mat)   # the shoulder grows out of the trunk
        b.sphere(elbow, ar * 0.95, fore_mat, 8, 6)
        _limb(b, [elbow, wrist], [ar * 0.9, ar * 0.62], fore_mat)
        # the hand: palm and five fingers (long, if they are wrong)
        d = (Vector(wrist) - Vector(elbow)).normalized()
        side = Vector((sx, 0, 0))
        palm_c = Vector(wrist) + d * 0.045 * H / 1.7 * S['hand']
        hs_ = S['hand'] * H / 1.7
        b.sphere(tuple(palm_c), 0.033 * hs_, skin, 10, 6, Matrix.Translation(palm_c) @ align_z(d) @ Matrix.Diagonal(Vector((1.0, 0.45, 1.25, 1.0))) @ Matrix.Translation(-palm_c))
        for fi in range(4):
            base = palm_c + d * 0.034 * hs_ + side * (fi - 1.5) * 0.0135 * hs_
            L = (0.075 - 0.01 * abs(fi - 1.2)) * hs_ * fingers
            mid = base + d * L * 0.55 + Vector((0, -0.012, 0)) * hs_
            tip = base + d * L + Vector((0, -0.02, 0)) * hs_
            if pose == 'raised':
                spread = (fi - 1.5) * 0.012 * hs_
                mid = mid + side * spread
                tip = tip + side * spread * 2.2 + Vector((0, -0.03, 0)) * hs_
            mid = mid - side * 0.006 * hs_
            tip = tip - side * 0.012 * hs_ + Vector((0, 0.01, 0)) * hs_   # curled in towards the body
            _limb(b, [tuple(base), tuple(mid), tuple(tip)], [0.0072 * hs_, 0.0064 * hs_, 0.0052 * hs_], skin, n=6)
        tb = palm_c + side * -0.025 * hs_ * sx * -1 + Vector((0, -0.02, 0)) * hs_
        _limb(b, [tuple(tb), tuple(tb + d * 0.035 * hs_ + Vector((0, -0.02, 0)) * hs_)], [0.009 * hs_, 0.007 * hs_], skin, n=6)
    # ---- clothes over the body
    sk = spec.get('skirt')
    if sk:
        mat, hem, flare, folds = sk
        zw = secs[3][2]
        rings = []
        steps = 8
        for i in range(steps + 1):
            t = i / steps
            z = zw + (hem * H - zw) * t
            w = secs[3][3] * 1.05 + (flare * H / 1.7) * t ** 1.4 + (0.05 if t > 0.1 else 0) * (secs[1][3])
            rings.append(_ring(0, 0.01, z, w, w * 0.72, w * 0.8, n=24, wave=0.06 * t, waves=folds, phase=0.3))
        loft(b, rings[::-1], mat, cap0=None, cap1=None)
    coat = spec.get('coat')
    if coat:
        mat, hem = coat
        rings = []
        z_hip = secs[1][2]
        hip_w, hip_f, hip_b = secs[1][3], secs[1][4], secs[1][5]
        for i in range(6):                                   # from the hem up to the hips: a gentle flare, a few folds
            t = i / 5
            z = hem * H + (z_hip - hem * H) * t
            fl = 1.0 + 0.22 * (1 - t)
            rings.append(_ring(0, 0.0, z, hip_w * 1.12 * fl + 0.02, hip_f * 1.2 * fl + 0.025, hip_b * 1.2 * fl + 0.025, n=22, wave=0.035 * (1 - t), waves=7))
        for q in secs[2:-2]:                                 # then over the body, a little loose
            rings.append(_ring(0, 0.0, q[2], q[3] * 1.1 + 0.018, q[4] * 1.15 + 0.022, q[5] * 1.12 + 0.02, n=22))
        q = secs[-2]                                         # sloping shoulders into a turned-up collar
        rings.append(_ring(0, 0.0, q[2] - 0.01, q[3] * 1.04 + 0.012, q[4] * 1.2 + 0.02, q[5] * 1.15 + 0.02, n=22))
        rings.append(_ring(0, 0.0, q[2] + 0.025, q[3] * 0.62, q[4] * 1.1 + 0.015, q[5] * 1.1 + 0.015, n=22))
        rings.append(_ring(0, 0.005, z_neck + 0.02, 0.075 * H / 1.7, 0.07 * H / 1.7, 0.07 * H / 1.7, n=22))
        rings.append(_ring(0, 0.005, z_neck + 0.07, 0.07 * H / 1.7, 0.065 * H / 1.7, 0.068 * H / 1.7, n=22))
        loft(b, rings, mat, cap0=None, cap1=None)
    if spec.get('apron'):
        b.box((-0.14 * H / 1.7, -secs[2][4] - 0.03, secs[3][2] - 0.5 * H / 1.7), (0.14 * H / 1.7, -secs[2][4] - 0.012, secs[3][2] + 0.01), LIN, bevel=0.01)
    if spec.get('collar'):
        b.box((-0.06, -secs[-2][4] - 0.01, z_neck - 0.05), (0.06, -secs[-2][4] + 0.01, z_neck), spec['collar'], bevel=0.01)
    if spec.get('tie'):
        b.box((-0.035, -secs[-3][4] - 0.012, z_neck - 0.06), (0.035, -secs[-3][4], z_neck - 0.035), BLK, bevel=0.005)
        b.box((-0.04, -secs[-3][4] - 0.008, secs[5][2]), (0.04, -secs[-3][4] + 0.002, z_neck - 0.05), LIN)   # shirt front
    if spec.get('scarf'):
        torus(b, Tr(0, 0, z_neck + 0.02) @ Matrix.Diagonal(Vector((1.0, 0.9, 1.0, 1.0))), 0.07 * H / 1.7, 0.03, spec['scarf'], 14, 6)
    if spec.get('cap'):
        top_z = (HM @ Vector((0, 0, hr * 1.1))).z
        b.cyl(hr * 0.98, top_z - 0.04, top_z + 0.05, spec['cap'], 16, Tr(0, 0.0, 0), r2=hr * 1.05)
        b.box((-hr * 0.8, -hr * 1.6, top_z - 0.045), (hr * 0.8, -hr * 0.6, top_z - 0.03), BLK, bevel=0.004, M=Rx(-6))
    # ---- whole-body lean
    lean = spec.get('lean', 0.0)
    if lean:
        R = Rx(lean)
        for v in b.bm.verts:
            v.co = R @ v.co
    return b


def finish_person(name, b, use, notes, smooth=1, cat='Creatures3'):
    for v in b.bm.verts:
        if -0.02 < v.co.z < 0:
            v.co.z = 0.0
    H = max(v.co.z for v in b.bm.verts)
    ob = finish(name, b, cat, use, 'bottom centre (between the feet), front -Y', ucx_boxes=[((-0.25, -0.22, 0), (0.25, 0.2, H))], notes=notes)
    tag(cat, 'box')
    if smooth:
        mod = ob.modifiers.new('Smooth', 'SUBSURF')
        mod.levels = smooth
        mod.render_levels = smooth
        dg = bpy.context.evaluated_depsgraph_get()
        me = bpy.data.meshes.new_from_object(ob.evaluated_get(dg))
        ob.modifiers.clear()
        old = ob.data
        ob.data = me
        me.name = name
        bpy.data.meshes.remove(old)
        for p in me.polygons:
            p.use_smooth = True
        a = ASSETS[-1]
        a['tris'] = sum(len(p.vertices) - 2 for p in me.polygons)
        ob['kamra_tris'] = a['tris']
    return ob


def fp_arm(name, holds_torch):
    """First-person arm: the player's own sleeve (a grey wool overcoat), shirt cuff and leather glove. Origin at the
    shoulder end; the arm points along -Y (front). Left arm holds a 1970s chrome torch; right hand is open, cupped."""
    b = MB()
    L = 0.36
    COAT, GLOVE, CUFF = 'M_Fabric_Black', 'M_Leather_Oxblood', LIN
    _limb(b, [(0, 0, 0), (0, -L * 0.5, -0.01), (0, -L, 0.0)], [0.062, 0.055, 0.05], 'M_Paint_Olive' if False else COAT, n=14)
    torus(b, Tr(0, -L, 0) @ Rx(90), 0.05, 0.012, COAT, 14, 5)                     # turned-back sleeve
    _limb(b, [(0, -L + 0.005, 0), (0, -L - 0.025, 0)], [0.04, 0.04], CUFF, n=12)  # shirt cuff
    # gloved hand: palm, then fingers
    pc = Vector((0, -L - 0.08, 0.0))
    b.sphere(tuple(pc), 0.045, GLOVE, 12, 7, Matrix.Translation(pc) @ Matrix.Diagonal(Vector((0.95, 1.2, 0.55, 1.0))) @ Matrix.Translation(-pc))
    if holds_torch:
        # the torch: chromed barrel, flared head, black switch; fingers wrapped round it
        b.cyl(0.021, 0.0, 0.22, STEEL, 16, Tr(0.0, -L - 0.03, 0.0) @ Rx(-90) @ Tr(0, 0, -0.06))
        b.cyl(0.024, 0.0, 0.05, STEEL, 16, Tr(0.0, -L - 0.03, 0.0) @ Rx(-90) @ Tr(0, 0, 0.16), r2=0.036)
        b.cyl(0.033, 0.0, 0.004, 'M_Glass_Frosted', 16, Tr(0.0, -L - 0.03, 0.0) @ Rx(-90) @ Tr(0, 0, 0.21))
        b.box((-0.008, -L - 0.07, 0.019), (0.008, -L - 0.05, 0.027), BLK, bevel=0.003)
        for i in range(4):
            torus(b, Tr(0, -L - 0.055 - i * 0.02, 0.0) @ Rx(90), 0.027, 0.0085, GLOVE, 12, 5)
    else:
        for i in range(4):
            x = (i - 1.5) * 0.019
            base = pc + Vector((x, -0.045, 0.0))
            _limb(b, [tuple(base), tuple(base + Vector((0, -0.035, 0.012))), tuple(base + Vector((0, -0.055, 0.035)))], [0.0095, 0.009, 0.0075], GLOVE, n=8)
        tb = pc + Vector((-0.045, -0.01, 0.005))
        _limb(b, [tuple(tb), tuple(tb + Vector((-0.012, -0.03, 0.02)))], [0.011, 0.009], GLOVE, n=8)
    ob = finish(name, b, 'Creatures3', 'First-person arm (%s)' % ('left, holding the torch' if holds_torch else 'right, open hand'),
                'shoulder end; arm points along -Y', ucx_boxes=[((-0.06, -0.6, -0.06), (0.06, 0.0, 0.06))],
                notes='Grey wool overcoat sleeve, shirt cuff, oxblood leather glove. Attached to the camera, never seen in the world.')
    tag('Creatures3', 'box')
    mod = ob.modifiers.new('Smooth', 'SUBSURF')
    mod.levels = 1
    dg = bpy.context.evaluated_depsgraph_get()
    me = bpy.data.meshes.new_from_object(ob.evaluated_get(dg))
    ob.modifiers.clear()
    old = ob.data
    ob.data = me
    me.name = name
    bpy.data.meshes.remove(old)
    for p in me.polygons:
        p.use_smooth = True


PEOPLE = [
    # name, spec, use, notes, category, has a raised-hands twin
    ('SM_BathGhost', dict(name='agnes', sex='f', height=1.96, skin=SKIN_DEAD, top=GOWN_W, legs=SKIN_DEAD, shoes=SKIN_DEAD,
        sleeves='none', skirt=(GOWN_W, 0.14, 0.05, 11), hair=('wet', HAIR_D), face='drowned', mouth_open=True, neck=1.9, head_tilt=-38, head_nod=22,
        lean=-7, fingers=1.9, arms='reach', lips='M_Drowned_Skin', iris='M_Paint_Teal'),
        'Agnes Kell, Room 313: a drowned woman in a soaked white slip, neck too long and bent, mouth hanging open, reaching',
        'Female ghost, ~1.96 m. Water-grey skin, slip clinging, black hair plastered over the face, broken neck, very long fingers.', 'Creatures3', True),
    ('SM_BathGhost_B', dict(name='agnes2', sex='f', height=2.05, skin=SKIN_DEAD, top=GOWN_W, legs=SKIN_DEAD, shoes=SKIN_DEAD,
        sleeves='none', skirt=(GOWN_W, 0.12, 0.04, 9), hair=('wet', HAIR_D), face='drowned', mouth_open=True, neck=2.2, head_tilt=44, head_nod=-10,
        lean=5, fingers=2.1, arms='down', lips='M_Drowned_Skin', iris='M_Paint_Teal'),
        'Agnes Kell, Room 313 (second form): taller, head fallen sideways on a long neck, arms hanging to the knees',
        'Female ghost, ~2.05 m. The head lolls on a neck far too long; the fingers hang past the knees.', 'Creatures3', True),
    ('SM_Waitress', dict(name='waitress', sex='f', height=1.68, skin='M_Choir_Skin', top=FBK, legs=FBK, sleeves='long',
        skirt=(FBK, 0.24, 0.05, 7), apron=True, collar=LIN, hair=('long', HAIR_D), face='smile', head_tilt=11, fingers=1.25),
        'The Waitress: a female apparition in a 1950s black waitress uniform and white apron',
        'Long dark hair, a smile that does not stop where a smile should.', 'Creatures3', True),
    ('SM_Res_Evelyn', dict(name='evelyn', sex='f', height=1.66, skin='M_Porcelain', top='M_Fabric_Sage', legs=SKN,
        sleeves='long', skirt=('M_Fabric_Sage', 0.3, 0.05, 6), collar=LIN, hair=('long', 'M_Wood_Walnut'), face='calm', head_tilt=6, arms='clasped',
        iris='M_Fabric_ForestGreen'),
        'Evelyn: a woman in a sage cardigan dress, long auburn hair, hands folded', 'Skin slot M_Porcelain (living / ghost swap).', 'Creatures3', False),
    ('SM_Res_Harrow', dict(name='harrow', sex='m', height=1.76, skin='M_Porcelain', top=FBK, legs=FBK, sleeves='long',
        tie=True, hair=('white', 'M_Linen_Ivory'), face='hollow', head_nod=12, lean=3, old=True, iris='M_Stone_Grey'),
        'Mr. Harrow: an old gentleman in a 1950s dinner suit, white hair, eyes too deep', 'Skin slot M_Porcelain (living / ghost swap).', 'Creatures3', False),
    ('SM_Res_Arthur', dict(name='arthur', sex='m', height=1.8, skin='M_Porcelain', top='M_Fabric_ForestGreen', legs='M_Fabric_Black',
        sleeves='long', coat=('M_Fabric_ForestGreen', 0.36), cap='M_Fabric_Black', hair=('short', 'M_Wood_WalnutDark'), face='calm', widen=1.06),
        'Arthur Bell: a big tired man in a work coat and cap', 'Skin slot M_Porcelain (living / ghost swap).', 'Creatures3', False),
    ('SM_HollowGuest_A', dict(name='hollowA', sex='m', height=1.9, skin=PORC, top=FBK, legs=FBK, sleeves='long', tie=True,
        hair=('short', FBK), face='smile', head_tilt=-8, head_nod=14, fingers=1.6, lean=4, iris='M_Plastic_Black'),
        'Former guest of the Winter Ball in a dinner suit (porcelain)', 'Elongated, porcelain, sunken eyes and a wide toothed smile.', 'Characters', True),
    ('SM_HollowGuest_B', dict(name='hollowB', sex='f', height=1.78, skin=PORC, top='M_Fabric_ForestGreen', legs=PORC, sleeves='none',
        skirt=('M_Fabric_ForestGreen', 0.0, 0.16, 10), hair=('bun', 'M_Wood_WalnutDark'), face='hollow', head_tilt=16, fingers=1.5),
        'Former guest of the Winter Ball in an evening gown (porcelain)', 'Forest-green ball gown, bare porcelain arms, head tilted, eyes too deep.', 'Characters', True),
    ('SM_Charlotte', dict(name='charlotte', sex='c', height=1.12, skin=SKN, top=FBU, legs='M_Fabric_Black', sleeves='long',
        coat=(FBU, 0.22), hair=('bob', 'M_Wood_Walnut'), face='shut', head_nod=-4, scarf=LIN, shoes=BLK),
        'Charlotte: a six-year-old girl in a red winter coat, eyes closed', 'Red duffle coat, cream scarf, eyes shut as if counting.', 'Creatures3', True),
    ('SM_Familiar', dict(name='daniel', sex='m', height=1.8, skin=SKN, top='M_Fabric_Black', legs=FBK, sleeves='long',
        coat=('M_Paint_Olive', 0.3), scarf=FBU, hair=('short', 'M_Wood_WalnutDark'), face='calm'),
        'Daniel Mercer: a man of about forty in a grey wool overcoat and burgundy scarf (the reflection, the Familiar)',
        'Grey overcoat to the knee, burgundy scarf, dark hair. Reads as "you".', 'Creatures2', True),
]


def daniel_head():
    """Daniel's head and neck only, for the animated reflection (attached to the body's head bone). Pivot: the base of the neck."""
    spec = dict(PEOPLE[-1][1])
    b = person(spec)
    S = BODY['m']
    H = spec['height']
    z_neck = S['secs'][-1][0] * H
    cut = z_neck - 0.02
    gone = [v for v in b.bm.verts if v.co.z < cut]
    bmesh.ops.delete(b.bm, geom=gone, context='VERTS')
    for v in b.bm.verts:
        v.co.z -= z_neck
    ob = finish('SM_Daniel_Head', b, 'Creatures2', 'Daniel\'s head for the mirror (on the animated body)', 'base of the neck; face -Y',
                ucx_boxes=[((-0.12, -0.14, 0), (0.12, 0.14, 0.32))], notes='Head, hair, scarf top and collar only.')
    tag('Creatures2', 'box')


def build_people():
    fp_arm('SM_FP_Arm_Torch', True)
    fp_arm('SM_FP_Arm_Hand', False)
    for name, spec, use, notes, cat, raise_twin in PEOPLE:
        finish_person(name, person(spec), use, notes, cat=cat)
        if raise_twin:
            up = dict(spec, arms='raised', mouth_open=True, fingers=spec.get('fingers', 1.0) * 1.25, name=spec['name'] + '_up')
            finish_person(name + '_Raised', person(up), use + ' (startled: hands raised, reaching for you)', notes, cat=cat)
    daniel_head()

def build_creatures3():
    bellman()
    crawler()
    groundskeeper()
    build_people()   # the Waitress, Charlotte, the bath ghost, the residents, the hollow guests, Daniel, your arms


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
             'Creature': (-75, 50, 3.0, 0.8, 12),
             'Characters': (-100, 50, 3.0, 0.5, 9), 'Evidence': (-120, 50, 0.3, 0.1, 1.0),
             'Hub': (-140, 50, 3.0, 0.6, 7), 'Expedition': (-170, 50, 3.2, 0.6, 12), 'Ending': (-200, 50, 10, 1.0, 20),
             'Interiors': (-240, 50, 3.6, 0.6, 16), 'InteriorsLarge': (-290, 50, 9.0, 1.0, 20),
             'Conservatory': (-330, 50, 6.0, 1.0, 24), 'ConservatoryLarge': (-370, 50, 20.0, 2.0, 40),
             'Creatures2': (-420, 50, 3.0, 0.8, 12), 'Creatures2Kit': (-450, 50, 5.0, 1.0, 14),
             'Creatures3': (-480, 50, 3.0, 0.8, 12)})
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
    build_batch3()
    build_conservatory()
    build_creatures2()
    build_creatures3()
    layout()
    return ASSETS


if __name__ == '__main__':
    res = build_all()
    for a in res:
        print('%-28s %-9s tris=%5d ucx=%d dims=%s' % (a['name'], a['category'], a['tris'], len(a['ucx']),
                                                     'x'.join('%.2f' % d for d in a['dims'])))
