import bpy, sys, math, mathutils
a = sys.argv[sys.argv.index('--') + 1:]
bpy.ops.wm.read_factory_settings(use_empty=True)
bpy.ops.import_scene.gltf(filepath=a[0])
s = bpy.context.scene
ps = [o.matrix_world @ mathutils.Vector(c) for o in s.objects if o.type == 'MESH' for c in o.bound_box]
lo = mathutils.Vector([min(p[i] for p in ps) for i in range(3)]); hi = mathutils.Vector([max(p[i] for p in ps) for i in range(3)])
c = (lo + hi) / 2; r = (hi - lo).length / 2
print('MIDE', lo, hi)
w = bpy.data.worlds.new('w'); s.world = w; w.use_nodes = True; w.node_tree.nodes['Background'].inputs[0].default_value = (.8, .85, .9, 1); w.node_tree.nodes['Background'].inputs[1].default_value = .6
l = bpy.data.objects.new('l', bpy.data.lights.new('l', 'SUN')); l.data.energy = 3; l.rotation_euler = (.7, .2, .5); s.collection.objects.link(l)
k = bpy.data.objects.new('k', bpy.data.cameras.new('k')); s.collection.objects.link(k); s.camera = k
k.data.clip_start = r / 100; k.data.clip_end = r * 100
s.render.engine = 'CYCLES'; s.cycles.samples = 24; s.cycles.use_denoising = False; s.render.resolution_x = 640; s.render.resolution_y = 480; s.view_settings.view_transform = 'Standard'
for i, (ang, alto) in enumerate([(-.9, .55), (2.2, .4)]):
    d = mathutils.Vector((math.cos(ang) * math.cos(alto), math.sin(ang) * math.cos(alto), math.sin(alto)))
    k.location = c + d * r * 3.1; k.rotation_euler = (-d).to_track_quat('-Z', 'Y').to_euler()
    s.render.filepath = f'{a[1]}-{i}.png'; bpy.ops.render.render(write_still=True)
