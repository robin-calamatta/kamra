"""KAMRA - rebuild, assemble preview vignettes, export FBX, render previews, write manifest, save .blend.

Run inside Blender 5.3:
    exec(compile(open(P).read(), P, 'exec'), {'__name__': '__main__', '__file__': P})
Set STEPS below (or pass G['STEPS'] in the exec globals) to run parts only.
"""
import bpy, math, os, sys, datetime
from mathutils import Matrix, Vector

HERE = os.path.dirname(os.path.abspath(__file__))
REPO = os.path.abspath(os.path.join(HERE, '..', '..', '..'))
MODELS = os.path.join(REPO, 'SourceAssets', 'Generated', 'Models')
PREVIEWS = os.path.join(REPO, 'Docs', 'assets', 'previews')
MANIFEST = os.path.join(REPO, 'Docs', 'assets', 'MODELS_MANIFEST.md')
BLEND = os.path.join(HERE, 'KAMRA_Assets.blend')

_g = {'__name__': 'kamra_build', '__file__': os.path.join(HERE, 'kamra_build.py')}
exec(compile(open(_g['__file__'], encoding='utf-8').read(), _g['__file__'], 'exec'), _g)
Tr, Rz = _g['Tr'], _g['Rz']

STEPS = globals().get('STEPS', ['build', 'vignettes', 'export', 'previews', 'manifest', 'save'])
sc = bpy.context.scene


def by_name():
    return {a['name']: a for a in _g['ASSETS']}


# ---------------------------------------------------------------- vignettes (linked duplicates, not exported)
def vcoll(name):
    c = bpy.data.collections.get(name)
    if c:
        for o in list(c.objects):
            bpy.data.objects.remove(o, do_unlink=True)
    else:
        c = bpy.data.collections.new(name)
        sc.collection.children.link(c)
    return c


def add_light(c, name, kind, energy, M, color, size=0.1, spot=None):
    ld = bpy.data.lights.new(name, kind)
    ld.energy, ld.color = energy, color
    if kind == 'AREA':
        ld.size = size
    elif kind in ('POINT', 'SPOT'):
        ld.shadow_soft_size = size
    o = bpy.data.objects.new(name, ld)
    o.matrix_world = M
    c.objects.link(o)
    return o


def add_cam(c, name, loc, rot_deg, lens=20):
    cd = bpy.data.cameras.new(name)
    cd.lens = lens
    o = bpy.data.objects.new(name, cd)
    o.location = loc
    o.rotation_euler = [math.radians(a) for a in rot_deg]
    c.objects.link(o)
    return o


def build_vignettes():
    A = by_name()

    def make(c, O):
        def inst(name, M=Matrix()):
            src = A[name]['obj']
            o = bpy.data.objects.new(name + '.v', src.data)
            o.matrix_world = O @ M
            c.objects.link(o)
            return o
        return inst

    WARM, COLD = (1.0, 0.72, 0.45), (0.55, 0.68, 1.0)
    cams = {}

    # --- corridor with three doors (310-312), window to the blizzard at the end
    c = vcoll('VIG_Corridor'); O = Tr(100, 0, 0); inst = make(c, O)
    for x in range(0, 12, 2):
        inst('SM_Floor_2x2', Tr(x, -0.2, 0))
    for k, x in enumerate((0, 4, 8)):
        inst('SM_Wall_4x3_Door', Tr(x, 0, 0))
        inst('SM_DoorFrame_1x2p2', Tr(x + 1.5, 0, 0))
        inst('SM_Door_Leaf', Tr(x + 1.5225, -0.07, 0) @ Rz(-28 if k == 2 else 0))
        inst('SM_RoomNumberPlaque_31%d' % k, Tr(x + 2.85, -0.2, 1.55))
        inst('SM_Trim_Baseboard_1p5m', Tr(x, -0.2, 0)); inst('SM_Trim_Baseboard_1p5m', Tr(x + 2.5, -0.2, 0))
        inst('SM_Trim_Crown_4m', Tr(x, -0.2, 3.0))
        inst('SM_Wall_4x3_Plain', Tr(x + 4, -2.4, 0) @ Rz(180))
        inst('SM_Trim_Baseboard_4m', Tr(x + 4, -2.2, 0) @ Rz(180))
        inst('SM_Trim_Crown_4m', Tr(x + 4, -2.2, 3.0) @ Rz(180))
        inst('SM_Ceiling_4x4', Tr(x, 0, 3.0))
    inst('SM_Wall_4x3_Window', Tr(12.2, 0.8, 0) @ Rz(-90))
    inst('SM_WindowFrame_2x1p5', Tr(12.2, -0.2, 1.0) @ Rz(-90))
    for x in (4.0, 8.0):
        inst('SM_WallSconce', Tr(x, -0.2, 1.85))
        add_light(c, 'L_Sconce', 'POINT', 18, O @ Tr(x, -0.36, 2.0), WARM, 0.06)
    for x in (2.0, 6.0, 10.0):
        inst('SM_WallSconce', Tr(x, -2.2, 1.85) @ Rz(180))
        add_light(c, 'L_Sconce', 'POINT', 18, O @ Tr(x, -2.04, 2.0), WARM, 0.06)
    add_light(c, 'L_Blizzard', 'AREA', 120, O @ Tr(13.0, -1.2, 1.8) @ _g['Ry'](-90), COLD, 2.5)
    cams['corridor'] = add_cam(c, 'CAM_Corridor', O @ Vector((0.5, -1.25, 1.62)), (88, 0, -90), 22)

    # --- lobby / reception
    c = vcoll('VIG_Lobby'); O = Tr(130, 0, 0); inst = make(c, O)
    for x in (0, 4):
        for y in (-0.2, -4.2):
            inst('SM_Floor_4x4', Tr(x, y, 0))
            inst('SM_Ceiling_4x4', Tr(x, y, 3.0))
        inst('SM_Wall_4x3_Plain', Tr(x, 0, 0))
        inst('SM_Trim_Baseboard_4m', Tr(x, -0.2, 0)); inst('SM_Trim_Crown_4m', Tr(x, -0.2, 3.0))
    inst('SM_Wall_4x3_Plain', Tr(-0.2, -4.2, 0) @ Rz(90))
    inst('SM_Wall_4x3_Window', Tr(-0.2, -8.2, 0) @ Rz(90))
    inst('SM_WindowFrame_2x1p5', Tr(-0.2, -7.2, 1.0) @ Rz(90))
    inst('SM_Wall_4x3_Plain', Tr(8.2, -0.2, 0) @ Rz(-90))
    inst('SM_Wall_4x3_DoubleDoor', Tr(8.2, -4.2, 0) @ Rz(-90))
    F = Tr(8.2, -5.2, 0) @ Rz(-90)
    inst('SM_DoorFrame_2x2p5', F)
    inst('SM_Door_Leaf_Entrance', F @ Tr(0.0225, -0.07, 0))
    inst('SM_Door_Leaf_Entrance', F @ Tr(1.9775, -0.125, 0) @ Rz(180))
    inst('SM_ReceptionDesk', Tr(2.5, -1.4, 0))
    inst('SM_KeyCubbyWall', Tr(3.25, -0.2, 1.0))
    inst('SM_DeskBell', Tr(3.6, -2.08, 1.09))
    inst('SM_RotaryPhone', Tr(4.7, -2.06, 1.09) @ Rz(12))
    inst('SM_Column_Round', Tr(6.0, -3.0, 0))
    inst('SM_Chandelier', Tr(4.0, -4.6, 3.0))
    inst('SM_Armchair', Tr(0.45, -6.6, 0) @ Rz(90))
    inst('SM_Armchair', Tr(0.45, -5.4, 0) @ Rz(90))
    inst('SM_LuggageCart', Tr(6.3, -7.6, 0) @ Rz(15))
    inst('SM_WallSconce', Tr(1.2, -0.2, 1.95)); inst('SM_WallSconce', Tr(6.2, -0.2, 1.95))
    inst('SM_PictureFrame', Tr(7.1, -0.2, 1.55))
    add_light(c, 'L_Chandelier', 'POINT', 160, O @ Tr(4.0, -4.6, 2.2), WARM, 0.25)
    for x in (1.2, 6.2):
        add_light(c, 'L_Sconce', 'POINT', 25, O @ Tr(x, -0.36, 2.1), WARM, 0.06)
    add_light(c, 'L_Window', 'AREA', 150, O @ Tr(-1.0, -6.2, 1.8) @ _g['Ry'](90), COLD, 2.5)
    add_light(c, 'L_Entrance', 'AREA', 150, O @ Tr(9.2, -6.2, 1.5) @ _g['Ry'](-90), COLD, 2.5)
    cams['lobby'] = add_cam(c, 'CAM_Lobby', O @ Vector((2.6, -8.0, 1.65)), (86, 0, -14), 18)

    # --- Room 312 nursery
    c = vcoll('VIG_Nursery'); O = Tr(160, 0, 0); inst = make(c, O)
    inst('SM_Floor_4x4', Tr(0, -0.2, 0)); inst('SM_Ceiling_4x4', Tr(0, -0.2, 3.0))
    inst('SM_Wall_4x3_Plain', Tr(0, 0, 0))
    inst('SM_Wall_4x3_Plain', Tr(-0.2, -4.2, 0) @ Rz(90))
    inst('SM_Wall_4x3_Door', Tr(4.2, -0.2, 0) @ Rz(-90))
    F = Tr(4.2, -1.7, 0) @ Rz(-90)
    inst('SM_DoorFrame_1x2p2', F)
    inst('SM_Door_Leaf', F @ Tr(0.0225, -0.07, 0) @ Rz(-12))
    inst('SM_Trim_Baseboard_4m', Tr(0, -0.2, 0)); inst('SM_Trim_Crown_4m', Tr(0, -0.2, 3.0))
    inst('SM_Trim_Baseboard_4m', Tr(0.0, -4.2, 0) @ Rz(90)); inst('SM_Trim_Crown_4m', Tr(0.0, -4.2, 3.0) @ Rz(90))
    inst('SM_Crib', Tr(0.5, -0.2, 0))
    inst('SM_ToyShelf', Tr(0.0, -3.1, 0) @ Rz(90))
    inst('SM_PictureFrame', Tr(2.75, -0.2, 1.6))
    inst('SM_WallSconce', Tr(3.5, -0.2, 1.85))
    inst('SM_Toy_SpinningTop', Tr(1.9, -2.4, 0) @ _g['Rx'](70) @ Tr(0, 0, 0.0))
    inst('SM_Toy_Block', Tr(2.3, -2.0, 0) @ Rz(25))
    inst('SM_Toy_MusicBox', Tr(1.2, -2.6, 0) @ Rz(-30))
    inst('SM_RoomKey', Tr(2.6, -2.9, 0) @ Rz(40))
    add_light(c, 'L_Sconce', 'POINT', 14, O @ Tr(3.5, -0.36, 2.0), WARM, 0.06)
    add_light(c, 'L_Moon', 'AREA', 60, O @ Tr(2.0, -5.0, 2.6) @ _g['Rx'](70), COLD, 3.0)
    cams['nursery'] = add_cam(c, 'CAM_Nursery', O @ Vector((3.6, -4.1, 1.6)), (82, 0, 38), 18)
    return cams


# ---------------------------------------------------------------- export
def export_fbx(only=None):
    """only: optional set of asset names to (re)export; every asset still gets its 'file' path for the manifest."""
    vl = bpy.context.view_layer
    vl.update()
    out = []
    for a in _g['ASSETS']:
        a['file'] = os.path.relpath(os.path.join(MODELS, a['category'], a['name'] + '.fbx'), REPO).replace('\\', '/')
        if only is not None and a['name'] not in only:
            continue
        objs = [a['obj']] + a['ucx']
        saved = [o.matrix_world.copy() for o in objs]
        for o in sc.objects:
            if o and o.select_get():
                o.select_set(False)
        for o in objs:
            o.matrix_world = Matrix()
            o.select_set(True)
        vl.objects.active = a['obj']
        d = os.path.join(MODELS, a['category'])
        os.makedirs(d, exist_ok=True)
        p = os.path.join(d, a['name'] + '.fbx')
        bpy.ops.export_scene.fbx(filepath=p, use_selection=True, object_types={'MESH'},
                                 apply_unit_scale=True, apply_scale_options='FBX_SCALE_UNITS', global_scale=1.0,
                                 axis_forward='-Y', axis_up='Z', bake_space_transform=False,
                                 mesh_smooth_type='FACE', use_mesh_modifiers=True, use_triangles=False,
                                 add_leaf_bones=False, bake_anim=False, use_custom_props=False,
                                 path_mode='STRIP', embed_textures=False, use_tspace=True)
        for o, m in zip(objs, saved):
            o.matrix_world = m
        a['file'] = os.path.relpath(p, REPO).replace('\\', '/')
        out.append(p)
    for o in sc.objects:
        if o and o.select_get():
            o.select_set(False)
    return out


# ---------------------------------------------------------------- previews
def set_engine():
    for e in ('BLENDER_EEVEE', 'BLENDER_EEVEE_NEXT', 'BLENDER_WORKBENCH'):
        try:
            sc.render.engine = e
            return e
        except TypeError:
            continue


def render(name, cam, show, res=(1280, 720), samples=48):
    """show: collection names visible for this render."""
    r = sc.render
    r.resolution_x, r.resolution_y, r.resolution_percentage = res[0], res[1], 100
    r.image_settings.file_format = 'PNG'
    r.image_settings.color_mode = 'RGB'
    r.image_settings.color_depth = '8'
    r.image_settings.compression = 90
    try:
        sc.eevee.taa_render_samples = samples
    except Exception:
        pass
    for c in sc.collection.children:
        c.hide_render = c.name not in show
    sc.camera = cam
    os.makedirs(PREVIEWS, exist_ok=True)
    r.filepath = os.path.join(PREVIEWS, name + '.png')
    bpy.ops.render.render(write_still=True)
    for c in sc.collection.children:
        c.hide_render = False
    return r.filepath


def sheet_camera(cats, d=(0.35, -1.0, 0.55), lens=40):
    objs = [a['obj'] for a in _g['ASSETS'] if a.get('grid', a['category']) in cats]
    objs += [a['obj'] for a in _g['ASSETS'] if a['name'] in _g['ATTACH'] and _g['ATTACH'][a['name']][0] in {o.name for o in objs}]
    pts = []
    for o in objs:
        pts += [o.matrix_world @ Vector(c) for c in o.bound_box]
    c = bpy.data.collections.get('PreviewRig')
    cam = bpy.data.objects.get('CAM_Sheet')
    if not cam:
        cam = bpy.data.objects.new('CAM_Sheet', bpy.data.cameras.new('CAM_Sheet'))
        c.objects.link(cam)
    cam.data.lens = lens
    dv = Vector(d).normalized()
    cam.rotation_euler = (-dv).to_track_quat('-Z', 'Y').to_euler()
    sc.render.resolution_x, sc.render.resolution_y = 1280, 720
    bpy.context.view_layer.update()
    flat = [x for p in pts for x in p]
    co, _ = cam.camera_fit_coords(bpy.context.evaluated_depsgraph_get(), flat)
    cam.location = Vector(co) + dv * (Vector(co) - sum(pts, Vector()) / len(pts)).length * 0.08
    return cam


def world(color, strength=1.0):
    w = sc.world
    bg = next(n for n in w.node_tree.nodes if n.type == 'BACKGROUND')
    bg.inputs[0].default_value = (*color, 1)
    bg.inputs[1].default_value = strength


def ensure_rig():
    rig = bpy.data.collections.get('PreviewRig')
    if not rig:
        rig = bpy.data.collections.new('PreviewRig')
        sc.collection.children.link(rig)
    if not any(o.type == 'LIGHT' for o in rig.objects):
        for name, e, rot, col in (('Key_Sun', 3.0, (50, 0, -35), (1.0, 0.93, 0.82)),
                                  ('Fill_Sun', 0.8, (60, 0, 140), (0.75, 0.82, 1.0))):
            ld = bpy.data.lights.new(name, 'SUN'); ld.energy = e; ld.color = col; ld.angle = math.radians(8)
            o = bpy.data.objects.new(name, ld); o.rotation_euler = [math.radians(a) for a in rot]
            rig.objects.link(o)
    if not sc.world:
        sc.world = bpy.data.worlds.new('World')
    try:
        sc.world.use_nodes = True
    except Exception:
        pass
    return rig


SHEETS = [('preview_greybox_kit', ['Greybox'], None), ('preview_furniture', ['Furniture'], None),
          ('preview_props', ['Props'], None), ('preview_lighting', ['Lighting'], None),
          ('preview_extras_props', ['ExtrasSmall'], (0.3, -1.0, 0.45)), ('preview_extras_kit', ['Extras'], (0.45, -1.0, 0.5)),
          ('preview_stiltwalker', ['Creature'], (0.25, -1.0, 0.3)),
          ('preview_characters', ['Characters'], (0.25, -1.0, 0.25)), ('preview_evidence', ['Evidence'], (0.2, -0.6, 1.0)),
          ('preview_hub', ['Hub'], (0.3, -1.0, 0.35)), ('preview_expedition', ['Expedition'], (0.4, -1.0, 0.6)),
          ('preview_ending_dawn', ['Ending'], (0.35, -1.0, 0.45)),
          ('preview_interiors', ['Interiors'], (0.4, -1.0, 0.6)), ('preview_interiors_large', ['InteriorsLarge'], (0.6, -1.0, 0.5)),
          ('preview_conservatory', ['Conservatory'], (0.35, -1.0, 0.35)),
          ('preview_conservatory_large', ['ConservatoryLarge'], (-0.5, -1.0, 0.35)),
          ('preview_creatures2', ['Creatures2'], (0.3, -1.0, 0.25)), ('preview_flooded', ['Creatures2Kit'], (0.35, -1.0, 0.6))]


def render_previews(cams, only=None, vignettes=True):
    set_engine()
    ensure_rig()
    world((0.05, 0.055, 0.065), 1.0)
    for name, cats, d in SHEETS:
        if only is not None and name not in only:
            continue
        cam = sheet_camera(cats, d) if d else sheet_camera(cats)
        render(name, cam, {'KAMRA_Assets', 'PreviewRig'})
    if not vignettes:
        return
    world((0.004, 0.005, 0.008), 1.0)
    for key, col in (('corridor', 'VIG_Corridor'), ('lobby', 'VIG_Lobby'), ('nursery', 'VIG_Nursery')):
        render('preview_vignette_' + key, cams[key], {col}, samples=64)


# ---------------------------------------------------------------- manifest
def write_manifest():
    rows = []
    for a in _g['ASSETS']:
        w, d, h = a['dims']
        ucx = len(a['ucx'])
        kind = a.get('ucx_kind', 'box')
        col = ('%d UCX %s%s' % (ucx, kind, ('es' if kind == 'box' else 's') if ucx > 1 else '')) if ucx else 'none (decorative)'
        if a['name'] == 'SM_Stair_1p5x5':
            col = '1 UCX ramp'
        use = a['use'] + ('. ' + a['notes'] if a['notes'] else '')
        rows.append('| `%s` | `%s` | %.2f × %.2f × %.2f | %d | %s | %s | %s | %s |' % (
            a['name'], a.get('file', ''), w, d, h, a['tris'], col, a['pivot'], use.replace('|', '/'),
            'original, made in Blender for KAMRA'))
    mats = sorted({m for a in _g['ASSETS'] for m in a['mats']})
    M = _g['MATS']
    mrows = ['| `%s` | %s | %.2f | %.0f | %s |' % (m, M[m][0], M[m][1], M[m][2],
             ', '.join('%s=%s' % kv for kv in M[m][3].items()) or '-') for m in mats]
    total = sum(a['tris'] for a in _g['ASSETS'])
    text = MANIFEST_TEMPLATE.format(date=datetime.date.today().isoformat(), count=len(rows), total=total,
                                    rows='\n'.join(rows), mats='\n'.join(mrows))
    os.makedirs(os.path.dirname(MANIFEST), exist_ok=True)
    with open(MANIFEST, 'w', encoding='utf-8', newline='\n') as f:
        f.write(text)
    return MANIFEST


MANIFEST_TEMPLATE = """# KAMRA — Generated models manifest

Generated {date} by `SourceAssets/Generated/Blender/kamra_export.py` (do not hand-edit the tables; re-run the script).
**Provenance:** every model and texture below is original work, modelled procedurally in Blender 5.3 (bpy/bmesh) for KAMRA.
No third-party models, textures, scans, AI generators or asset libraries were used. No logos or text from real brands.

{count} meshes, {total} triangles in total.

## Conventions

- **Units/axes:** metres in Blender, exported to FBX with `axis_forward=-Y`, `axis_up=Z`, `apply_scale_options=FBX_SCALE_UNITS`
  (1 m → 100 UU). Each asset's front faces **-Y**. Transforms are identity at export (nothing to apply).
- **Pivots:** the kit and floor furniture use the **bottom-left-back corner** (geometry in x ≥ 0, y ≤ 0, z ≥ 0), so pieces snap
  to a 50 cm grid with their back on a wall line. Exceptions are listed per row (hinge axes for doors, top centre for the
  chandelier, back centre for wall-hung items, bottom centre for tabletop pickups).
- **Walls:** 0.2 m thick; the wall's back face sits on the grid line (y = 0), the room face is at y = -0.2.
- **UV0:** world-scale box projection, 1 UV unit = 1 m, so tiling materials match across pieces. The photo window
  (`M_Photo_Placeholder`) and the blank plaque face are fitted 0–1 for a texture/decal. Let UE generate lightmap UVs (UV1).
- **Collision:** `UCX_<Mesh>_NN` convex hulls are inside each FBX — tick *Import Collision* (the default auto-detects UCX).
  Trims have no collision. Hollow pieces (wardrobe, reception desk, door walls) use several boxes so the player can enter or pass.
- **Smoothing:** face smoothing groups (`mesh_smooth_type=FACE`); round parts are smooth, everything else hard-edged.
- **Materials:** simple Principled BSDF placeholders named for UE slots (see below). Rebuild them as UE material
  instances; only base colour/roughness/metallic are meaningful.
- **Wardrobe:** carcass and the two doors are separate meshes so the doors can be animated. Interior 1.25 × 0.73 × 2.07 m
  fits the First Person template capsule (radius 0.34 m, height 1.92 m). The doors have louvred upper panels to peek through.
- **Door leaves:** place a leaf at frame-local `(0.0225, -0.07, 0)`; hinge is the leaf's pivot. Entrance pair: second leaf at
  `(1.9775, -0.125, 0)` rotated 180° about Z.
- **Room 312 second exit:** `SM_Nursery_SecretDoor` goes at `SM_Wall_4x3_TealPanel`-local `(1.6, -0.16, 0)`. Its room face is flush
  with the wall and the 3 mm seam falls in the gap between moulded panels, so it is hard to spot until it opens (+Y, into the passage).
- **Wall clock:** both hands share the clock's origin (dial centre); add them with zero offset and roll them about local Y.
  At rest they point to 12. The preview shows 3:12.
- **Stiltwalker:** `SM_Stiltwalker_Placeholder` is the static standing pose built from the `SM_Stilt_*` parts. Limb parts extend
  along local -Z from their upper joint (legs and claw); the head extends along -Y from the neck. Combined pose: pelvis at
  z = 1.80 m; hip sockets at pelvis + (±0.07, ±0.07, -0.02); each upper leg rises 0.45 m while splaying 0.45 m out to a knee
  joint; each lower leg runs from the knee to a spike tip on the ground 0.95 m from the centre (diagonals); claws hang from the
  shoulders (splayed 14° outward, pitched 8° back); head pitched 35° down. Original design: four stilt legs, two claw arms,
  faceless head. Not based on any existing creature.
- **Characters (batch 3):** every character is a static, faceless placeholder plus parts pivoted at their upper joint.
  Torso = pelvis root (upright, front -Y); Head = neck base, extends +Z; Arm = shoulder, hangs -Z; Leg = hip, extends -Z.
  Combined pose: pelvis at the leg length (Attendant 0.98 m, Hollow 1.04 m); hips at (±hip/2, 0, 0); shoulders at
  (±(shoulder/2 + 0.02), 0, torso - 0.07); neck at (0, 0, torso). The exact numbers are in each part's pivot column.
  `SM_HollowGuest_B` reuses the Hollow parts under a gown (legs hidden). The attendant's cap brim keeps the dark face in shadow.
- **Shear:** body = pelvis root at z 1.03 m in the combined pose; head extends -Y from the neck; upper arm hangs -Z from the
  shoulder to the elbow (0.6 m); the blade part starts at the elbow, and its two bone blades hinge about local X at
  (0, 0, -0.26) so they can scissor; the leg is a three-segment digitigrade piece from the hip. Original design.
- **Evidence pickups:** 2.5–22 cm, lying flat, bottom-centre pivot. Paper, label and photo faces are UV-fitted 0–1 for decals.
- **Hub lift:** `SM_ElevatorDoors` fills the 2 × 2.5 m opening of `SM_Wall_4x3_DoubleDoor` (place it like the 2 m door frame);
  the two `SM_ElevatorDoor_Panel` leaves sit just behind the wall and slide 0.6 m apart.
- **Interiors (ballroom, kitchen, dining, library, study, bar, games, stair, service):** bottom-left-back footprints, guests'
  side at -Y (bar counter, manager desk drawers face +Y). Exceptions: round side table, bar stool and typewriter use bottom
  centre; the pot rack and large chandelier hang from top centre; the wall safe pivots on the wall surface with its body in +Y;
  the walk-in fridge door is a hinge-pivot leaf that fits SM_DoorFrame_1x2p2. The grand stair rises toward +Y like
  SM_Stair_1p5x5 (top at y=0, z=3). Original 1970s mountain-resort designs; no film set pieces.
- **Winter Garden (frozen conservatory):** palms, planter, fountain and garden figure use bottom centre; the bench uses the
  bottom-left-back corner; the icicle row hangs from its top-left edge (x 0–2 m, centred on y = 0, all geometry at z ≤ 0).
  `SM_Conservatory_Bay_4m` is a wall-style piece: x 0–4 m, outside face on y = 0, 0.6 m stone dwarf wall, glazing to 7.5 m,
  then an eaves curve (r 2.5 m) ending at (y −0.5, z 9.0). Half posts at x = 0 and x = 4, so bays repeat every 4 m.
  `SM_GlassRoof_Truss` is a lattice rib whose outer flange is a 16 m segmental arch (r 10 m, rise 4 m), pivot at its outer
  springing: place one at bay-local (0, −0.5, 9.0) on every bay joint; it meets the eaves curve tangentially. The opposite row of
  bays is rotated 180° about Z with its back line 17 m away. Original Victorian-style glasshouse; not modelled on a real building.
- **Creatures 2 and flooded floors:** `SM_Choir`, `SM_Drowned` and `SM_Familiar` are static, faceless placeholders with a
  bottom-centre pivot between the feet, front -Y. `SM_Drowned_Hand` and the `SM_FloatingDebris_*` set pivot on the waterline
  (z = 0): set the actor z to the water surface and anything below z = 0 is underwater. `SM_WaterSurface_4m` is a 4 × 4 m,
  8 × 8-quad plane (corner pivot, top at z = 0) that tiles with the 4 m kit. `SM_Bathroom_Tiles_Wall` matches the 0.2 m kit walls
  (back on y = 0); its tiles stand 6 mm proud of the room face.
- **Expedition kit:** bottom-left-back footprints in whole or half metres where possible, so pieces snap to the 4 m rooms;
  free-standing round things (mannequin, floor lamp) use bottom centre, and the mirror uses back centre.

## Models

| Asset | File | W × D × H (m) | Tris | Collision | Pivot | Intended use | Origin |
|---|---|---|---|---|---|---|---|
{rows}

## Placeholder materials (sRGB base colour)

| Slot | Base colour | Roughness | Metallic | Notes |
|---|---|---|---|---|
{mats}

## Textures (original, 1024², seamless, 1 tile = 1 m)

| File | Use |
|---|---|
| `SourceAssets/Generated/Textures/T_Carpet_Geometric_1K.png` | Octagon-and-lozenge carpet in burgundy / mustard / forest green / ochre. Base colour for `M_Carpet_Burgundy`. |
| `SourceAssets/Generated/Textures/T_Wallpaper_Pattern_1K.png` | Cream wallpaper with paired ochre pinstripes and a small diamond motif. Base colour for `M_Wallpaper_Cream`. |

## Previews

`Docs/assets/previews/` — contact sheets (`preview_greybox_kit`, `preview_furniture`, `preview_props`, `preview_lighting`,
`preview_extras_props`, `preview_extras_kit`, `preview_stiltwalker`, `preview_characters`, `preview_evidence`, `preview_hub`,
`preview_expedition`, `preview_ending_dawn`, `preview_interiors`, `preview_interiors_large`, `preview_conservatory`,
`preview_conservatory_large`, `preview_creatures2`, `preview_flooded`) and
three assembled vignettes (`preview_vignette_corridor`, `preview_vignette_lobby`, `preview_vignette_nursery`) built from
linked duplicates of the kit in `KAMRA_Assets.blend` (collections `VIG_*`, not exported).

## Not yet made (gaps)

- Exterior shell: roof/eaves, timber/stone facade trims, pine trees and the distant mountain backdrop (canopy and snow drifts exist).
- Lobby dressing beyond the hero props: sofa, coffee table, signage, rugs, plants, lounge lamps.
- Guest-room extras: TV/radio, toilet, wardrobe variants (desk, chair, bath, basin, curtains, single bed now exist).
- Room 312 specifics: in-wall sound emitter grille.
- Characters: no skeletons or LOD; parts are rigid meshes for procedural animation. No hands with fingers, no clothing sim.
- Ending set: dawn sky, distant mountains and trees are not included (lighting/backdrop work in UE).
- Stiltwalker: the parts have no skeleton; the game animates the separate meshes. The claw is one rigid three-segment piece.
  If its joints must bend individually, split it into per-segment meshes.
- Winter Garden: no glass roof panes between the ribs, no floor/paths or planting beds, and no gable end wall yet.
- LODs (UE auto-LOD is fine for these counts), lightmap UVs (generate in UE), and baked normal/roughness maps.
"""


# ---------------------------------------------------------------- main
def run():
    log = []
    cams = {}
    if 'build' in STEPS:
        _g['build_all']()
        log.append('built %d assets' % len(_g['ASSETS']))
    elif not _g['ASSETS']:
        raise RuntimeError('run with build first')
    if 'vignettes' in STEPS or 'previews' in STEPS:
        ensure_rig()
        cams = build_vignettes()
        log.append('vignettes')
    if 'export' in STEPS:
        log.append('exported %d fbx' % len(export_fbx()))
    if 'manifest' in STEPS:
        log.append('manifest ' + write_manifest())
    if 'save' in STEPS:
        bpy.ops.wm.save_as_mainfile(filepath=BLEND, relative_remap=True)
        log.append('saved ' + BLEND)
    if 'previews' in STEPS:
        render_previews(cams)
        log.append('previews')
        if 'save' in STEPS:
            bpy.ops.wm.save_mainfile()
    return log


if __name__ == '__main__':
    print('\n'.join(run()))
