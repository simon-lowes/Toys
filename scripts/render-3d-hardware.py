#!/usr/bin/env python3
"""
Headless Blender 4.0.2 Cycles 3D Hardware Raytracer for TOYS.
Renders physical studio-lit 3D controls onto transparent film with a
315 deg (top-left 10:30 o'clock) tungsten key light and shadow catchers:
  - knob_bakelite.png    (7x7 grid, 49 frames -135..+135 deg)
  - knob_collet.png      (7x7 grid, 49 frames -135..+135 deg)
  - knob_fluted.png      (7x7 grid, 49 frames -135..+135 deg)
  - knob_chickenhead.png (7x7 grid, 49 frames -135..+135 deg)
  - switch_toggle.png    (2x1 grid, OFF / ON chrome bat toggle)
  - vu_frame.png         (1x1 double-stepped Bakelite VU bezel w/ curved glass sheen)

Each multi-angle knob sheet is rendered in a single Cycles scene pass (7x7
ortho array) so OIDN denoising and ray setup run once per archetype.
Run: blender -b -P scripts/render-3d-hardware.py
"""

import math
import os
import sys
import bpy
import bmesh
from mathutils import Euler, Matrix, Vector

OUT_DIR = "/tmp/toys-3d-raw"
os.makedirs(OUT_DIR, exist_ok=True)


def clear_scene():
    bpy.ops.wm.read_factory_settings(use_empty=True)


def set_bsdf(mat, color=(0.5, 0.5, 0.5, 1.0), metallic=0.0, roughness=0.35,
             coat=0.0, coat_rough=0.1, spec=0.5, alpha=1.0, emission=None, em_str=0.0):
    mat.use_nodes = True
    nt = mat.node_tree
    nt.nodes.clear()
    out = nt.nodes.new("ShaderNodeOutputMaterial")
    bsdf = nt.nodes.new("ShaderNodeBsdfPrincipled")
    bsdf.inputs["Base Color"].default_value = color
    bsdf.inputs["Metallic"].default_value = metallic
    bsdf.inputs["Roughness"].default_value = roughness
    if "Specular IOR Level" in bsdf.inputs:
        bsdf.inputs["Specular IOR Level"].default_value = spec
    elif "Specular" in bsdf.inputs:
        bsdf.inputs["Specular"].default_value = spec
    if "Coat Weight" in bsdf.inputs:
        bsdf.inputs["Coat Weight"].default_value = coat
        bsdf.inputs["Coat Roughness"].default_value = coat_rough
    elif "Clearcoat" in bsdf.inputs:
        bsdf.inputs["Clearcoat"].default_value = coat
        bsdf.inputs["Clearcoat Roughness"].default_value = coat_rough
    bsdf.inputs["Alpha"].default_value = alpha
    if emission is not None and "Emission Color" in bsdf.inputs:
        bsdf.inputs["Emission Color"].default_value = emission
        bsdf.inputs["Emission Strength"].default_value = em_str
    nt.links.new(bsdf.outputs["BSDF"], out.inputs["Surface"])
    return mat


def make_materials():
    mats = {}
    mats["bakelite"] = set_bsdf(
        bpy.data.materials.new("Bakelite"),
        color=(0.036, 0.038, 0.042, 1.0), metallic=0.04, roughness=0.22, coat=0.65, coat_rough=0.12,
    )
    mats["bakelite_matte"] = set_bsdf(
        bpy.data.materials.new("BakeliteMatte"),
        color=(0.048, 0.050, 0.055, 1.0), metallic=0.05, roughness=0.42, coat=0.25, coat_rough=0.22,
    )
    mats["gunmetal"] = set_bsdf(
        bpy.data.materials.new("Gunmetal"),
        color=(0.14, 0.15, 0.17, 1.0), metallic=0.92, roughness=0.26, coat=0.15,
    )
    mats["aluminum"] = set_bsdf(
        bpy.data.materials.new("BrushedAlum"),
        color=(0.76, 0.74, 0.70, 1.0), metallic=1.0, roughness=0.24,
    )
    mats["pewter"] = set_bsdf(
        bpy.data.materials.new("SatinPewter"),
        color=(0.56, 0.58, 0.60, 1.0), metallic=0.96, roughness=0.30,
    )
    mats["chrome"] = set_bsdf(
        bpy.data.materials.new("Chrome"),
        color=(0.88, 0.89, 0.90, 1.0), metallic=1.0, roughness=0.09, coat=0.5, coat_rough=0.04,
    )
    mats["brass"] = set_bsdf(
        bpy.data.materials.new("AgedBrass"),
        color=(0.78, 0.58, 0.24, 1.0), metallic=1.0, roughness=0.22,
    )
    mats["ivory"] = set_bsdf(
        bpy.data.materials.new("IvoryInlay"),
        color=(0.94, 0.90, 0.82, 1.0), metallic=0.0, roughness=0.38,
        emission=(0.96, 0.91, 0.82, 1.0), em_str=0.25,
    )
    mats["coral"] = set_bsdf(
        bpy.data.materials.new("CoralPointer"),
        color=(0.88, 0.36, 0.20, 1.0), metallic=0.05, roughness=0.28,
        emission=(0.95, 0.42, 0.22, 1.0), em_str=0.45,
    )
    mats["groove"] = set_bsdf(
        bpy.data.materials.new("DarkGroove"),
        color=(0.015, 0.016, 0.018, 1.0), metallic=0.1, roughness=0.65,
    )
    mats["tick"] = set_bsdf(
        bpy.data.materials.new("SkirtTick"),
        color=(0.76, 0.72, 0.65, 1.0), metallic=0.0, roughness=0.5,
    )
    mats["glass_sheen"] = set_bsdf(
        bpy.data.materials.new("GlassSheen"),
        color=(1.0, 0.98, 0.93, 1.0), metallic=0.0, roughness=0.06, alpha=0.16,
        emission=(1.0, 0.98, 0.93, 1.0), em_str=0.22,
    )
    mats["shadow"] = bpy.data.materials.new("ShadowCatcher")
    mats["shadow"].use_nodes = True
    return mats


def configure_cycles(res_x, res_y, samples=28):
    scene = bpy.context.scene
    scene.render.engine = "CYCLES"
    scene.cycles.device = "CPU"
    scene.cycles.samples = samples
    scene.cycles.use_adaptive_sampling = True
    scene.cycles.adaptive_threshold = 0.03
    scene.cycles.use_denoising = True
    try:
        scene.cycles.denoiser = "OPENIMAGEDENOISE"
    except Exception:
        scene.cycles.use_denoising = False
    scene.cycles.max_bounces = 4
    scene.cycles.diffuse_bounces = 2
    scene.cycles.glossy_bounces = 3
    scene.cycles.transparent_max_bounces = 4
    scene.render.resolution_x = res_x
    scene.render.resolution_y = res_y
    scene.render.resolution_percentage = 100
    scene.render.film_transparent = True
    scene.render.image_settings.file_format = "PNG"
    scene.render.image_settings.color_mode = "RGBA"
    try:
        scene.view_settings.view_transform = "AgX"
    except Exception:
        scene.view_settings.view_transform = "Filmic"
    scene.view_settings.exposure = 0.15

    # Warm dark studio environment reflection for metallic depth
    world = bpy.data.worlds.new("StudioWorld")
    scene.world = world
    world.use_nodes = True
    nt = world.node_tree
    nt.nodes.clear()
    out = nt.nodes.new("ShaderNodeOutputWorld")
    bg = nt.nodes.new("ShaderNodeBackground")
    tex_coord = nt.nodes.new("ShaderNodeTexCoord")
    grad = nt.nodes.new("ShaderNodeTexGradient")
    ramp = nt.nodes.new("ShaderNodeValToRGB")
    ramp.color_ramp.elements[0].position = 0.0
    ramp.color_ramp.elements[0].color = (0.04, 0.045, 0.055, 1.0)
    ramp.color_ramp.elements[1].position = 1.0
    ramp.color_ramp.elements[1].color = (0.34, 0.30, 0.25, 1.0)
    nt.links.new(tex_coord.outputs["Generated"], grad.inputs["Vector"])
    nt.links.new(grad.outputs["Fac"], ramp.inputs["Fac"])
    nt.links.new(ramp.outputs["Color"], bg.inputs["Color"])
    bg.inputs["Strength"].default_value = 0.85
    nt.links.new(bg.outputs["Background"], out.inputs["Surface"])


def add_studio_lights(span_x, span_y, height_scale=1.0):
    diag = max(span_x, span_y)
    # 315 deg (top-left 10:30 o'clock) warm tungsten key light
    key_d = bpy.data.lights.new("KeyLight", "AREA")
    key_d.energy = 110.0 * (diag * diag) * 0.045
    key_d.color = (1.0, 0.90, 0.76)
    key_d.shape = "RECTANGLE"
    key_d.size = diag * 0.9
    key_d.size_y = diag * 0.65
    key = bpy.data.objects.new("KeyLight", key_d)
    bpy.context.collection.objects.link(key)
    key.location = (-diag * 0.75, diag * 0.75, diag * 1.15 * height_scale)
    direction = Vector((0.0, 0.0, 0.0)) - key.location
    key.rotation_euler = direction.to_track_quat("-Z", "Y").to_euler()

    # Soft cool-slate right fill so shadows stay sculptural & warm/cool separated
    fill_d = bpy.data.lights.new("FillLight", "AREA")
    fill_d.energy = 26.0 * (diag * diag) * 0.045
    fill_d.color = (0.72, 0.84, 0.96)
    fill_d.size = diag * 1.1
    fill = bpy.data.objects.new("FillLight", fill_d)
    bpy.context.collection.objects.link(fill)
    fill.location = (diag * 0.9, -diag * 0.3, diag * 0.75 * height_scale)
    fill.rotation_euler = (Vector((0, 0, 0)) - fill.location).to_track_quat("-Z", "Y").to_euler()

    # Crisp rim light from top-back for chamfered metal bevels
    rim_d = bpy.data.lights.new("RimLight", "SUN")
    rim_d.energy = 2.4
    rim_d.color = (1.0, 0.96, 0.88)
    rim_d.angle = math.radians(10)
    rim = bpy.data.objects.new("RimLight", rim_d)
    bpy.context.collection.objects.link(rim)
    rim.rotation_euler = Euler((math.radians(38), math.radians(-18), math.radians(-145)))


def add_shadow_plane(size_x, size_y):
    bpy.ops.mesh.primitive_plane_add(size=1.0, location=(0.0, 0.0, 0.0))
    plane = bpy.context.active_object
    plane.scale = (size_x * 1.15, size_y * 1.15, 1.0)
    plane.is_shadow_catcher = True
    return plane


def add_ortho_camera(ortho_scale, tilt_deg=10.0, center=(0.0, 0.0, 0.0)):
    cam_d = bpy.data.cameras.new("Cam")
    cam_d.type = "ORTHO"
    cam_d.ortho_scale = ortho_scale
    cam_d.clip_start = 0.1
    cam_d.clip_end = 200.0
    cam = bpy.data.objects.new("Cam", cam_d)
    bpy.context.collection.objects.link(cam)
    tilt = math.radians(tilt_deg)
    dist = 40.0
    cam.location = (center[0], center[1] - math.sin(tilt) * dist, center[2] + math.cos(tilt) * dist)
    cam.rotation_euler = Euler((tilt, 0.0, 0.0))
    bpy.context.scene.camera = cam
    return cam


def new_mesh_obj(name, bm, mat, parent):
    mesh = bpy.data.meshes.new(name)
    bm.normal_update()
    bm.to_mesh(mesh)
    bm.free()
    for p in mesh.polygons:
        p.use_smooth = True
    obj = bpy.data.objects.new(name, mesh)
    obj.data.materials.append(mat)
    obj.parent = parent
    bpy.context.collection.objects.link(obj)
    return obj


def add_fluted_profile(bm, n_seg, r_base, r_top, z0, z1, flute_count=0, flute_amp=0.0):
    rings = []
    steps = 5
    for s in range(steps + 1):
        t = s / steps
        z = z0 + (z1 - z0) * t
        r_lin = r_base + (r_top - r_base) * t
        ring = []
        for i in range(n_seg):
            ang = 2.0 * math.pi * i / n_seg
            r = r_lin
            if flute_count > 0 and flute_amp > 0.0:
                wave = math.cos(flute_count * ang)
                # Sharper scalloped flutes
                r -= flute_amp * (0.5 - 0.5 * wave) ** 0.72
            ring.append(bm.verts.new((math.cos(ang) * r, math.sin(ang) * r, z)))
        rings.append(ring)
    for s in range(steps):
        for i in range(n_seg):
            ni = (i + 1) % n_seg
            bm.faces.new((rings[s][i], rings[s][ni], rings[s + 1][ni], rings[s + 1][i]))
    bm.faces.new(list(reversed(rings[0])))
    bm.faces.new(rings[-1])


def add_box(bm, cx, cy, cz, sx, sy, sz, rot_z=0.0):
    m = Matrix.Translation((cx, cy, cz)) @ Matrix.Rotation(rot_z, 4, "Z") @ Matrix.Diagonal((sx, sy, sz, 1.0))
    bmesh.ops.create_cube(bm, size=1.0, matrix=m)


def build_knob_instance(style, mats, parent):
    if style == "bakelite":
        # Wide glossy beveled Bakelite skirt
        bm = bmesh.new()
        add_fluted_profile(bm, 72, 0.80, 0.73, 0.0, 0.14)
        new_mesh_obj("Skirt", bm, mats["bakelite"], parent)

        # 12 subtle engraved skirt ticks
        bm = bmesh.new()
        for i in range(12):
            ang = math.radians(i * 30.0)
            r = 0.72
            add_box(bm, math.sin(ang) * r, math.cos(ang) * r, 0.105, 0.018, 0.12, 0.03, rot_z=-ang)
        new_mesh_obj("Ticks", bm, mats["tick"], parent)

        # 16-flute tapered barrel
        bm = bmesh.new()
        add_fluted_profile(bm, 128, 0.60, 0.49, 0.13, 0.60, flute_count=16, flute_amp=0.055)
        new_mesh_obj("Barrel", bm, mats["bakelite_matte"], parent)

        # Chamfered spun-aluminum top cap
        bm = bmesh.new()
        add_fluted_profile(bm, 72, 0.43, 0.40, 0.59, 0.67)
        new_mesh_obj("Cap", bm, mats["aluminum"], parent)

        # Deep ivory pointer line spanning cap down to skirt edge (+Y = 12 o'clock)
        bm = bmesh.new()
        add_box(bm, 0.0, 0.30, 0.665, 0.068, 0.25, 0.045)
        add_box(bm, 0.0, 0.57, 0.42, 0.068, 0.16, 0.26)
        add_box(bm, 0.0, 0.71, 0.13, 0.068, 0.15, 0.06)
        new_mesh_obj("Pointer", bm, mats["ivory"], parent)

    elif style == "collet":
        # Base dark recessed flange
        bm = bmesh.new()
        add_fluted_profile(bm, 72, 0.79, 0.75, 0.0, 0.10)
        new_mesh_obj("Flange", bm, mats["groove"], parent)

        # 36-ridge CNC-knurled dark gunmetal barrel
        bm = bmesh.new()
        add_fluted_profile(bm, 144, 0.73, 0.69, 0.09, 0.56, flute_count=36, flute_amp=0.036)
        new_mesh_obj("Knurl", bm, mats["gunmetal"], parent)

        # Bright chamfered aluminum top face
        bm = bmesh.new()
        add_fluted_profile(bm, 72, 0.66, 0.61, 0.55, 0.64)
        new_mesh_obj("Face", bm, mats["aluminum"], parent)

        # Recessed dark center cap
        bm = bmesh.new()
        add_fluted_profile(bm, 64, 0.34, 0.32, 0.62, 0.68)
        new_mesh_obj("CenterCap", bm, mats["bakelite"], parent)

        # Coral-amber anodized pointer slot
        bm = bmesh.new()
        add_box(bm, 0.0, 0.46, 0.645, 0.075, 0.30, 0.05)
        add_box(bm, 0.0, 0.64, 0.48, 0.070, 0.08, 0.26)
        new_mesh_obj("Pointer", bm, mats["coral"], parent)

    elif style == "fluted":
        # Broadcast 14-flute satin pewter cylinder
        bm = bmesh.new()
        add_fluted_profile(bm, 140, 0.76, 0.70, 0.0, 0.58, flute_count=14, flute_amp=0.068)
        new_mesh_obj("FlutedBody", bm, mats["pewter"], parent)

        # Dark collar ring
        bm = bmesh.new()
        add_fluted_profile(bm, 72, 0.54, 0.52, 0.57, 0.62)
        new_mesh_obj("Collar", bm, mats["gunmetal"], parent)

        # Raised bright aluminum cap
        bm = bmesh.new()
        add_fluted_profile(bm, 72, 0.49, 0.46, 0.61, 0.67)
        new_mesh_obj("Cap", bm, mats["aluminum"], parent)

        # Raised ivory triangular pointer wedge
        bm = bmesh.new()
        v1 = bm.verts.new((-0.11, 0.22, 0.675))
        v2 = bm.verts.new((0.11, 0.22, 0.675))
        v3 = bm.verts.new((0.0, 0.60, 0.675))
        v4 = bm.verts.new((-0.11, 0.22, 0.72))
        v5 = bm.verts.new((0.11, 0.22, 0.72))
        v6 = bm.verts.new((0.0, 0.60, 0.72))
        bm.faces.new((v1, v3, v2))
        bm.faces.new((v4, v5, v6))
        bm.faces.new((v1, v2, v5, v4))
        bm.faces.new((v2, v3, v6, v5))
        bm.faces.new((v3, v1, v4, v6))
        new_mesh_obj("Wedge", bm, mats["ivory"], parent)

    elif style == "chickenhead":
        # Mounting hub flange
        bm = bmesh.new()
        add_fluted_profile(bm, 48, 0.42, 0.39, 0.0, 0.16)
        new_mesh_obj("Hub", bm, mats["bakelite"], parent)

        # Sculpted tapered phenolic beak (+Y = tip, -Y = rounded tail)
        bm = bmesh.new()
        profile_pts = [
            (0.00, 0.84), (0.09, 0.74), (0.19, 0.44), (0.31, 0.12),
            (0.35, -0.06), (0.30, -0.26), (0.18, -0.40), (0.00, -0.44),
            (-0.18, -0.40), (-0.30, -0.26), (-0.35, -0.06), (-0.31, 0.12),
            (-0.19, 0.44), (-0.09, 0.74),
        ]
        bot = [bm.verts.new((x, y, 0.06)) for x, y in profile_pts]
        mid = [bm.verts.new((x * 0.90, y * 0.94, 0.44)) for x, y in profile_pts]
        top = [bm.verts.new((x * 0.56, y * 0.88, 0.66)) for x, y in profile_pts]
        n = len(profile_pts)
        for i in range(n):
            ni = (i + 1) % n
            bm.faces.new((bot[i], bot[ni], mid[ni], mid[i]))
            bm.faces.new((mid[i], mid[ni], top[ni], top[i]))
        bm.faces.new(list(reversed(bot)))
        bm.faces.new(top)
        new_mesh_obj("Beak", bm, mats["bakelite"], parent)

        # Crisp ivory tip pointer stripe
        bm = bmesh.new()
        add_box(bm, 0.0, 0.56, 0.64, 0.075, 0.34, 0.10)
        add_box(bm, 0.0, 0.75, 0.42, 0.068, 0.10, 0.34)
        new_mesh_obj("TipStripe", bm, mats["ivory"], parent)

        # Slotted brass center screw
        bm = bmesh.new()
        add_fluted_profile(bm, 32, 0.135, 0.125, 0.64, 0.71)
        new_mesh_obj("BrassScrew", bm, mats["brass"], parent)
        bm = bmesh.new()
        add_box(bm, 0.0, 0.0, 0.712, 0.22, 0.032, 0.03, rot_z=0.55)
        new_mesh_obj("ScrewSlot", bm, mats["groove"], parent)


def render_knob_sheet(style):
    clear_scene()
    mats = make_materials()
    grid = 7
    cell = 2.4
    total = grid * cell
    res = grid * 144  # 1008x1008
    configure_cycles(res, res, samples=24)

    for idx in range(grid * grid):
        row = idx // grid
        col = idx % grid
        norm = idx / float(grid * grid - 1)
        angle_deg = -135.0 + 270.0 * norm
        cx = (col - (grid - 1) * 0.5) * cell
        # Top row (row 0) at +Y so slicing row-major matches frames 0..48
        cy = ((grid - 1) * 0.5 - row) * cell

        empty = bpy.data.objects.new(f"Knob_{idx}", None)
        bpy.context.collection.objects.link(empty)
        empty.location = (cx, cy, 0.0)
        # Positive Blender Z rotation is CCW; audio knob sweep CW needs negative Z
        empty.rotation_euler = Euler((0.0, 0.0, -math.radians(angle_deg)))
        build_knob_instance(style, mats, empty)

    add_shadow_plane(total, total)
    add_studio_lights(total, total, height_scale=0.65)
    add_ortho_camera(total, tilt_deg=9.0)

    out_path = os.path.join(OUT_DIR, f"knob_{style}.png")
    bpy.context.scene.render.filepath = out_path
    bpy.ops.render.render(write_still=True)
    print(f"RENDERED {out_path}", flush=True)


def render_toggle_sheet():
    clear_scene()
    mats = make_materials()
    cell_w, cell_h = 2.2, 2.6
    configure_cycles(256, 148, samples=28)

    for i, tilt_sign in enumerate((-1.0, 1.0)):  # 0 = OFF (down), 1 = ON (up)
        cx = (i - 0.5) * cell_w
        root = bpy.data.objects.new(f"Toggle_{i}", None)
        bpy.context.collection.objects.link(root)
        root.location = (cx, 0.0, 0.0)

        # Chrome hexagonal mounting nut
        bm = bmesh.new()
        add_fluted_profile(bm, 6, 0.56, 0.54, 0.0, 0.16)
        new_mesh_obj("HexNut", bm, mats["chrome"], root)

        # Dark threaded bushing collar
        bm = bmesh.new()
        add_fluted_profile(bm, 32, 0.36, 0.34, 0.15, 0.28)
        new_mesh_obj("Bushing", bm, mats["gunmetal"], root)

        bm = bmesh.new()
        add_fluted_profile(bm, 24, 0.22, 0.22, 0.25, 0.32)
        new_mesh_obj("Hole", bm, mats["groove"], root)

        # Tapered chrome bat lever tilted up/down
        lever_pivot = bpy.data.objects.new(f"LeverPivot_{i}", None)
        bpy.context.collection.objects.link(lever_pivot)
        lever_pivot.parent = root
        lever_pivot.location = (0.0, 0.0, 0.22)
        lever_pivot.rotation_euler = Euler((-tilt_sign * math.radians(34.0), 0.0, 0.0))

        bm = bmesh.new()
        add_fluted_profile(bm, 36, 0.13, 0.24, 0.0, 1.05)
        bmesh.ops.create_uvsphere(bm, u_segments=28, v_segments=14, radius=0.24,
                                  matrix=Matrix.Translation((0.0, 0.0, 1.05)))
        new_mesh_obj("BatLever", bm, mats["chrome"], lever_pivot)

    add_shadow_plane(cell_w * 2.0, cell_h)
    add_studio_lights(cell_w * 2.0, cell_h, height_scale=1.1)
    add_ortho_camera(cell_w * 2.0, tilt_deg=6.0)

    out_path = os.path.join(OUT_DIR, "switch_toggle.png")
    bpy.context.scene.render.filepath = out_path
    bpy.ops.render.render(write_still=True)
    print(f"RENDERED {out_path}", flush=True)


def render_vu_frame():
    clear_scene()
    mats = make_materials()
    w, h = 3.30, 2.10
    win_w, win_h = 2.76, 1.56
    configure_cycles(330, 210, samples=28)

    root = bpy.data.objects.new("VuFrame", None)
    bpy.context.collection.objects.link(root)

    # Double-stepped molded Bakelite bezel (4 thick chamfered bars leaving transparent window!)
    bm = bmesh.new()
    bar_x = (w - win_w) * 0.5
    bar_y = (h - win_h) * 0.5
    # Outer skirt
    add_box(bm, 0.0, (win_h + bar_y) * 0.5, 0.18, w, bar_y, 0.36)
    add_box(bm, 0.0, -(win_h + bar_y) * 0.5, 0.18, w, bar_y, 0.36)
    add_box(bm, -(win_w + bar_x) * 0.5, 0.0, 0.18, bar_x, win_h + 0.04, 0.36)
    add_box(bm, (win_w + bar_x) * 0.5, 0.0, 0.18, bar_x, win_h + 0.04, 0.36)
    # Inner stepped rim around window
    rim = 0.09
    add_box(bm, 0.0, (win_h - rim) * 0.5, 0.28, win_w, rim, 0.24)
    add_box(bm, 0.0, -(win_h - rim) * 0.5, 0.28, win_w, rim, 0.24)
    add_box(bm, -(win_w - rim) * 0.5, 0.0, 0.28, rim, win_h, 0.24)
    add_box(bm, (win_w - rim) * 0.5, 0.0, 0.28, rim, win_h, 0.24)
    bmesh.ops.bevel(bm, geom=list(bm.edges), offset=0.04, segments=3, affect="EDGES", clamp_overlap=True)
    new_mesh_obj("BakeliteBezel", bm, mats["bakelite"], root)

    # 4 recessed slotted brass corner screws + bottom-center zero-adjust screw
    bm_screw = bmesh.new()
    bm_slot = bmesh.new()
    screw_pts = [
        (-w * 0.46, h * 0.43, 0.365, 0.075, 0.5),
        (w * 0.46, h * 0.43, 0.365, 0.075, -0.7),
        (-w * 0.46, -h * 0.43, 0.365, 0.075, 1.1),
        (w * 0.46, -h * 0.43, 0.365, 0.075, -0.3),
        (0.0, -h * 0.435, 0.365, 0.088, 0.25),
    ]
    for sx, sy, sz, sr, rot in screw_pts:
        m = Matrix.Translation((sx, sy, sz))
        bmesh.ops.create_cone(bm_screw, cap_ends=True, cap_tris=False, segments=24, radius1=sr, radius2=sr * 0.92, depth=0.04, matrix=m)
        add_box(bm_slot, sx, sy, sz + 0.022, sr * 1.65, 0.018, 0.015, rot_z=rot)
    new_mesh_obj("BrassScrews", bm_screw, mats["brass"], root)
    new_mesh_obj("ScrewSlots", bm_slot, mats["groove"], root)

    # Subtle diagonal curved-glass reflection sheen ribbon across window
    bm_gl = bmesh.new()
    verts = [
        bm_gl.verts.new((-1.25, 0.72, 0.31)),
        bm_gl.verts.new((-0.55, 0.72, 0.31)),
        bm_gl.verts.new((-1.32, -0.25, 0.31)),
        bm_gl.verts.new((-1.32, 0.25, 0.31)),
    ]
    bm_gl.faces.new(verts)
    new_mesh_obj("GlassSheen", bm_gl, mats["glass_sheen"], root)

    add_studio_lights(w * 1.2, h * 1.2, height_scale=1.15)
    add_ortho_camera(w, tilt_deg=0.0)

    out_path = os.path.join(OUT_DIR, "vu_frame.png")
    bpy.context.scene.render.filepath = out_path
    bpy.ops.render.render(write_still=True)
    print(f"RENDERED {out_path}", flush=True)


def main():
    for style in ("bakelite", "collet", "fluted", "chickenhead"):
        render_knob_sheet(style)
    render_toggle_sheet()
    render_vu_frame()
    print("ALL 3D HARDWARE RENDERS COMPLETE", flush=True)


if __name__ == "__main__":
    main()
