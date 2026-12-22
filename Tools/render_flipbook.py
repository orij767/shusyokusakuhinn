"""回想用: 人物のアニメ(Walk / Talk)を、コマ送りの絵(横に並べた1枚の PNG)にする(Blender 5 / bpy, Cycles)
使い方: python render_flipbook.py -- <アニメ付き fbx> <出力 png> <front|side|back> <コマ数> [開始フレーム] [終了フレーム]
  横向き(side)は、回想のほかの絵と同じく「左向き」
"""
import bpy, sys, math, os
from mathutils import Vector
a = sys.argv[sys.argv.index('--') + 1:]
SRC, OUT, VIEW, N = a[0], a[1], a[2], int(a[3])
bpy.ops.wm.read_factory_settings(use_empty=True)
bpy.ops.import_scene.fbx(filepath=SRC)
sc = bpy.context.scene
arm = [o for o in bpy.data.objects if o.type == 'ARMATURE'][0]
act = bpy.data.actions[0]
f0 = int(a[4]) if len(a) > 4 else int(act.frame_range[0]); f1 = int(a[5]) if len(a) > 5 else int(act.frame_range[1])
sc.render.engine = 'CYCLES'; sc.cycles.samples = 48; sc.cycles.use_denoising = True; sc.cycles.device = 'CPU'
sc.render.film_transparent = True
sc.render.resolution_x = 520; sc.render.resolution_y = 640
sc.view_settings.view_transform = 'Standard'
w = bpy.data.worlds.new('w'); sc.world = w; w.use_nodes = True
w.node_tree.nodes['Background'].inputs[0].default_value = (0.32, 0.32, 0.34, 1); w.node_tree.nodes['Background'].inputs[1].default_value = 1.0
def light(name, kind, loc, energy, size=2.0):
    l = bpy.data.lights.new(name, kind); l.energy = energy
    if kind == 'AREA': l.size = size
    o = bpy.data.objects.new(name, l); sc.collection.objects.link(o); o.location = loc
    d = Vector((0, 0, 0.9)) - Vector(loc); o.rotation_euler = d.to_track_quat('-Z', 'Y').to_euler()
# 向き: prep_human の出力は +Y が正面。横は左向きに見える側から
ang = {'front': 180.0, 'side': -90.0, 'back': 0.0}[VIEW]   # prep_human の出力は +Y が正面
r = math.radians(ang)
def around(dx, dy, z):   # 正面基準の位置を、見る向きへ回す
    return (dx * math.cos(r) - dy * math.sin(r), dx * math.sin(r) + dy * math.cos(r), z)
light('key', 'AREA', around(-2.5, -3.5, 3.2), 900, 3.0)
light('fill', 'AREA', around(3.0, -3.0, 1.6), 300, 3.0)
light('rim', 'AREA', around(0.5, 3.5, 3.0), 500, 2.0)
cam = bpy.data.objects.new('cam', bpy.data.cameras.new('cam')); sc.collection.objects.link(cam); sc.camera = cam
cam.data.type = 'ORTHO'; cam.data.ortho_scale = 2.15
cam.location = around(0, -6, 0.92); cam.rotation_euler = (math.radians(90), 0, r)
frames = [f0 + (f1 - f0) * i / N for i in range(N)]
paths = []
for i, f in enumerate(frames):
    sc.frame_set(int(f), subframe=f - int(f))
    p = f"/tmp/fbk_{os.path.basename(OUT)}_{i:02d}.png"; sc.render.filepath = p
    bpy.ops.render.render(write_still=True); paths.append(p)
print("FRAMES", len(paths))
