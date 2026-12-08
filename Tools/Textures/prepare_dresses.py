"""KAMRA - turn the two free dresses (Fab: Formal Dress by Paradoox, Dress Rose by Pocolov, both CC-BY) into clean
standing static meshes for Room 322 (Margaret Harrow's gowns): joined, base at the floor, 150 cm tall, centred.

    blender -b --python Tools/Textures/prepare_dresses.py
"""
import os
import bpy
import mathutils

ROOT = os.path.abspath(os.path.join(os.path.dirname(__file__), "..", ".."))
SRC = {
    # (Formal_Dress.fbx is ASCII FBX, which Blender cannot read: Unreal imports it directly, see import_props4.py)
    "SM_Dress_Rose": os.path.join(ROOT, "SourceAssets/Fab/DressRose/source/Avatall_Eve_Dress_Rose_Ex_extracted/Avatall_Eve_Dress_Rose_Ex.obj"),
}
OUT = os.path.join(ROOT, "SourceAssets/Generated/Models/Props4")

for name, path in SRC.items():
    bpy.ops.wm.read_factory_settings(use_empty=True)
    if path.endswith(".fbx"):
        bpy.ops.import_scene.fbx(filepath=path)
    else:
        bpy.ops.wm.obj_import(filepath=path)
    meshes = [o for o in bpy.context.scene.objects if o.type == "MESH"]
    for o in [o for o in bpy.context.scene.objects if o.type != "MESH"]:
        bpy.data.objects.remove(o)
    bpy.ops.object.select_all(action="DESELECT")
    for o in meshes:
        o.select_set(True)
        for m in list(o.modifiers):
            if m.type == "ARMATURE":
                o.modifiers.remove(m)
        o.parent = None
    bpy.context.view_layer.objects.active = meshes[0]
    if len(meshes) > 1:
        bpy.ops.object.join()
    o = bpy.context.view_layer.objects.active
    bpy.ops.object.transform_apply(location=True, rotation=True, scale=True)
    pts = [o.matrix_world @ v.co for v in o.data.vertices]
    mn = mathutils.Vector((min(p.x for p in pts), min(p.y for p in pts), min(p.z for p in pts)))
    mx = mathutils.Vector((max(p.x for p in pts), max(p.y for p in pts), max(p.z for p in pts)))
    h = mx.z - mn.z
    s = 1.5 / h
    for v in o.data.vertices:
        p = o.matrix_world @ v.co
        v.co = mathutils.Vector(((p.x - (mn.x + mx.x) / 2) * s, (p.y - (mn.y + mx.y) / 2) * s, (p.z - mn.z) * s))
    o.matrix_world = mathutils.Matrix.Identity(4)
    o.name = name
    o.data.materials.clear()
    print(f"KB {name}: was {h:.3f} tall, now 1.5 m, {len(o.data.vertices)} verts")
    bpy.ops.export_scene.fbx(filepath=os.path.join(OUT, name + ".fbx"), use_selection=False, object_types={"MESH"},
                             apply_unit_scale=True, apply_scale_options="FBX_SCALE_UNITS", mesh_smooth_type="FACE",
                             axis_forward="-Y", axis_up="Z")
