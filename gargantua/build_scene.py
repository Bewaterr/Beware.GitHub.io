# Build the Blender production scene: ring ship, disk, camera path.
# Run with:
#   blender -b -P gargantua/build_scene.py
import math
import os

import bpy
from mathutils import Vector

ROOT = os.path.dirname(os.path.abspath(__file__))
BLEND = os.path.join(ROOT, "horizon_ring.blend")

bpy.ops.wm.read_factory_settings(use_empty=True)
scene = bpy.context.scene
scene.render.engine = "CYCLES"
scene.cycles.device = "CPU"
scene.cycles.samples = 32
scene.render.resolution_x = 3840
scene.render.resolution_y = 2160
scene.render.fps = 24
scene.frame_start = 1
scene.frame_end = 720
scene.render.image_settings.file_format = "PNG"
scene.view_settings.view_transform = "Filmic"

world = bpy.data.worlds.new("DeepSpace")
scene.world = world
world.use_nodes = True
bg = world.node_tree.nodes["Background"]
bg.inputs["Color"].default_value = (0.002, 0.003, 0.008, 1)
bg.inputs["Strength"].default_value = 1.0

# Event-horizon marker. The film frames integrate bent rays per camera angle;
# this sphere is the shadow guide inside the Blender scene.
bpy.ops.mesh.primitive_uv_sphere_add(radius=1.0, location=(0, 0, 0))
horizon = bpy.context.active_object
horizon.name = "Horizon"
mat_h = bpy.data.materials.new("HorizonBlack")
mat_h.use_nodes = True
mat_h.node_tree.nodes["Principled BSDF"].inputs["Base Color"].default_value = (0, 0, 0, 1)
mat_h.node_tree.nodes["Principled BSDF"].inputs["Roughness"].default_value = 1
horizon.data.materials.append(mat_h)

# Accretion disk guide.
bpy.ops.mesh.primitive_circle_add(vertices=128, radius=13.5, fill_type="NGON", location=(0, 0, 0))
disk = bpy.context.active_object
disk.name = "AccretionDisk"
bpy.ops.object.mode_set(mode="EDIT")
bpy.ops.mesh.inset(thickness=11.1)
bpy.ops.object.mode_set(mode="OBJECT")
mat_d = bpy.data.materials.new("DiskGlow")
mat_d.use_nodes = True
nt = mat_d.node_tree
nt.nodes.clear()
em = nt.nodes.new("ShaderNodeEmission")
em.inputs["Color"].default_value = (1.0, 0.55, 0.18, 1)
em.inputs["Strength"].default_value = 8.0
out = nt.nodes.new("ShaderNodeOutputMaterial")
nt.links.new(em.outputs["Emission"], out.inputs["Surface"])
disk.data.materials.append(mat_d)

# Original twelve-module ring ship.
ship = bpy.data.objects.new("RingShip", None)
scene.collection.objects.link(ship)
hull = bpy.data.materials.new("Hull")
hull.use_nodes = True
hull.node_tree.nodes["Principled BSDF"].inputs["Base Color"].default_value = (0.72, 0.74, 0.78, 1)
hull.node_tree.nodes["Principled BSDF"].inputs["Metallic"].default_value = 0.65
hull.node_tree.nodes["Principled BSDF"].inputs["Roughness"].default_value = 0.32
glow = bpy.data.materials.new("WindowGlow")
glow.use_nodes = True
gnt = glow.node_tree
gnt.nodes.clear()
gem = gnt.nodes.new("ShaderNodeEmission")
gem.inputs["Color"].default_value = (1.0, 0.72, 0.38, 1)
gem.inputs["Strength"].default_value = 6.0
gout = gnt.nodes.new("ShaderNodeOutputMaterial")
gnt.links.new(gem.outputs["Emission"], gout.inputs["Surface"])

ring_r = 0.78
for i in range(12):
    ang = i * (2 * math.pi / 12)
    bpy.ops.mesh.primitive_cube_add(size=1, location=(math.cos(ang) * ring_r, math.sin(ang) * ring_r, 0))
    mod = bpy.context.active_object
    mod.name = f"Module_{i:02d}"
    mod.scale = (0.145, 0.055, 0.048)
    mod.rotation_euler[2] = ang + math.pi / 2
    mod.data.materials.append(hull)
    mod.parent = ship
    bpy.ops.mesh.primitive_cube_add(size=1, location=(math.cos(ang) * ring_r, math.sin(ang) * ring_r, 0.05))
    win = bpy.context.active_object
    win.name = f"Window_{i:02d}"
    win.scale = (0.09, 0.028, 0.006)
    win.rotation_euler[2] = ang + math.pi / 2
    win.data.materials.append(glow)
    win.parent = ship

bpy.ops.mesh.primitive_cube_add(size=1, location=(0, 0, 0))
hub = bpy.context.active_object
hub.name = "Hub"
hub.scale = (0.07, 0.07, 0.16)
hub.data.materials.append(hull)
hub.parent = ship

# Match the renderer's slow drift.
for frame, t in ((1, 0.0), (360, 15.0), (720, 30.0)):
    orbit = -0.18 + t * 0.012
    ship.location = (
        12.4 * math.cos(orbit) - 2.2,
        12.4 * math.sin(orbit) - 6.2,
        1.35 + 0.15 * math.sin(t * 0.2),
    )
    ship.rotation_euler[2] = t * 0.35
    ship.keyframe_insert("location", frame=frame)
    ship.keyframe_insert("rotation_euler", frame=frame)

# Camera keys, same shot structure as the film.
cam_data = bpy.data.cameras.new("FilmCam")
cam_data.lens = 28
cam = bpy.data.objects.new("FilmCam", cam_data)
scene.collection.objects.link(cam)
scene.camera = cam

keys = [
    (1, (1.2, -33.0, 7.2), (2.0, -2.4, 0.5)),
    (144, (7.5, -26.5, 5.4), (2.6, -2.2, 0.4)),
    (288, (14.0, -19.5, 3.4), (3.4, -2.6, 0.35)),
    (432, (16.5, -14.0, 1.7), (2.4, -1.8, 0.2)),
    (576, (11.5, -15.5, 3.0), (1.6, -1.4, 0.25)),
    (720, (3.5, -29.0, 8.2), (1.8, -2.2, 0.55)),
]
for frame, loc, look in keys:
    cam.location = loc
    direction = Vector(look) - Vector(loc)
    cam.rotation_euler = direction.to_track_quat("-Z", "Y").to_euler()
    cam.keyframe_insert("location", frame=frame)
    cam.keyframe_insert("rotation_euler", frame=frame)

sun = bpy.data.lights.new("KeySun", "SUN")
sun.energy = 3.0
sun_obj = bpy.data.objects.new("KeySun", sun)
scene.collection.objects.link(sun_obj)
sun_obj.rotation_euler = (0.7, 0.2, 0.8)

# Disk light so the hull picks up the warm bounce.
area = bpy.data.lights.new("DiskBounce", "AREA")
area.energy = 800
area.color = (1.0, 0.55, 0.25)
area.size = 12
area_obj = bpy.data.objects.new("DiskBounce", area)
scene.collection.objects.link(area_obj)
area_obj.location = (0, 0, -1.5)

bpy.ops.wm.save_as_mainfile(filepath=BLEND)
print("saved", BLEND)
