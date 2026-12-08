"""
人型キャラ(Tripo + Mixamo 形式のボーン)を、ゲームで使える形に整えて、手続きでアニメを付ける(Blender 5 / bpy)
  警官(警備員) / 所長(若い頃・年老いた頃) / 研究員 に使う
  - 向き: 上 +Z / 正面 +Y(Blender) → エンジンで 上 +Y / 正面 +Z。足元 = 0、身長 1.72m
  - アニメ: Idle(呼吸) / Talk(話しながら手ぶり) / Walk(歩く)。クリップごとに別 FBX
使い方: python prep_human.py -- <in.fbx> <outdir> <name> [身長m] [--baton] [--armswing=0.3]
"""
import bpy, sys, math, os
from mathutils import Vector, Matrix, Quaternion

args = sys.argv[sys.argv.index('--') + 1:]
SRC, OUT = args[0], args[1]
NAME = args[2] if len(args) > 2 else 'police'
HEIGHT = float(args[3]) if len(args) > 3 and not args[3].startswith('--') else 1.72
BATON = '--baton' in args          # 左手の赤い警棒(警官のみ)
ARM = 1.0                          # 歩くときの腕の振りの大きさ(白衣で物を持っているキャラは小さく)
for x in args:
    if x.startswith('--armswing='): ARM = float(x.split('=')[1])
os.makedirs(OUT, exist_ok=True)

bpy.ops.wm.read_factory_settings(use_empty=True)
bpy.ops.import_scene.fbx(filepath=SRC)
scene = bpy.context.scene
scene.render.fps = 30
arm = [o for o in bpy.data.objects if o.type == 'ARMATURE'][0]
meshes = [o for o in bpy.data.objects if o.type == 'MESH']
for o in [o for o in bpy.data.objects if o.type == 'EMPTY']:
    bpy.data.objects.remove(o)

# ---- 向きと大きさ(元は正面 -Y なので Z 軸まわりに 180 度)
R = Matrix.Rotation(math.pi, 4, 'Z')
mn = Vector((1e9,) * 3); mx = Vector((-1e9,) * 3)
for o in meshes:
    for v in o.data.vertices:
        w = R @ (o.matrix_world @ v.co); mn = Vector(map(min, mn, w)); mx = Vector(map(max, mx, w))
s = HEIGHT / (mx.z - mn.z)
M = Matrix.Translation(Vector((-(mn.x + mx.x) / 2 * s, -(mn.y + mx.y) / 2 * s, -mn.z * s))) @ Matrix.Scale(s, 4) @ R
for o in meshes:
    mw = o.matrix_world.copy(); o.parent = None; o.matrix_world = Matrix.Identity(4); o.data.transform(M @ mw)
bpy.context.view_layer.objects.active = arm
bpy.ops.object.mode_set(mode='EDIT')
AW = arm.matrix_world.copy()
conn = {eb.name: eb.use_connect for eb in arm.data.edit_bones}
for eb in arm.data.edit_bones: eb.use_connect = False          # つながったボーンが二重に動かないよう、いったん外す
for eb in arm.data.edit_bones: eb.transform(M @ AW, scale=True, roll=True)
for eb in arm.data.edit_bones: eb.use_connect = conn[eb.name]
bpy.ops.object.mode_set(mode='OBJECT')
arm.matrix_world = Matrix.Identity(4)
for o in meshes:
    o.parent = arm; o.matrix_parent_inverse = Matrix.Identity(4)
    md = [m for m in o.modifiers if m.type == 'ARMATURE']
    if md: md[0].object = arm
    else: md = o.modifiers.new('Armature', 'ARMATURE'); md.object = arm
arm.name = NAME + '_Rig'; arm.data.name = NAME + '_Rig'
for i, o in enumerate(meshes): o.name = f'{NAME}_mesh{i}'
for mat in bpy.data.materials:            # 法線マップは使わない
    if not mat.use_nodes: continue
    for n in list(mat.node_tree.nodes):
        if n.type == 'NORMAL_MAP' or (n.type == 'TEX_IMAGE' and n.image and 'normal' in n.image.name.lower()):
            mat.node_tree.nodes.remove(n)

B = arm.data.bones
PB = arm.pose.bones

# ---- 重みの手直し: 腕を下ろした姿勢で自動で付いた重みは、手と太ももが混ざっている(歩くと布のように伸びる)
#      腕と脚の両方に重みがある頂点は、近いほうのボーンの列だけに寄せる
def chain(name):
    n = name.split(':')[-1]
    if any(k in n for k in ('UpLeg', 'Leg', 'Foot', 'Toe')): return 'leg'
    if any(k in n for k in ('Shoulder', 'Arm', 'Hand')): return 'arm'
    return 'body'
def seg_dist(p, a, b):
    ab = b - a; t = max(0.0, min(1.0, (p - a).dot(ab) / max(ab.length_squared, 1e-9)))
    return (a + ab * t - p).length
RAD = {'leg': 0.085, 'arm': 0.040}
cand = [(b.name, chain(b.name)) for b in B if chain(b.name) in ('arm', 'leg')]
fixed = 0
for o in meshes:
    gi = {g.index: g.name for g in o.vertex_groups}
    for v in o.data.vertices:
        if not (0.45 < v.co.z < 1.10): continue                   # 手と太ももが並ぶ高さだけ
        ws = [(gi[g.group], g.weight) for g in v.groups if g.weight > 0.0 and g.group in gi]
        kinds = {chain(n) for n, w in ws}
        if not (kinds & {'arm', 'leg'}): continue
        bestn, bestd = None, 1e9
        for n, k in cand:
            d = seg_dist(v.co, B[n].head_local, B[n].tail_local) - RAD[k]
            if d < bestd: bestd, bestn = d, n
        win = chain(bestn)
        lose = 'leg' if win == 'arm' else 'arm'
        if lose not in kinds: continue
        for n, w in ws: o.vertex_groups[n].remove([v.index])
        if bestn not in o.vertex_groups: o.vertex_groups.new(name=bestn)
        o.vertex_groups[bestn].add([v.index], 1.0, 'REPLACE')
        fixed += 1
print('WEIGHT FIX', fixed)
baton = 0
if BATON:
    # 左手に握っている赤い警棒(テクスチャが赤い所)は、まるごと左手に付ける(太ももに引っぱられないように)
    import numpy as np
    hips = [b.name for b in B if b.name.endswith(':Hips')][0]
    for o in meshes:
        img = None
        for m in o.data.materials:
            if m and m.use_nodes:
                for n in m.node_tree.nodes:
                    if n.type == 'TEX_IMAGE' and n.image and 'normal' not in n.image.name.lower(): img = n.image
        if img is None: continue
        W_, H_ = img.size
        px = np.array(img.pixels[:], dtype=np.float32).reshape(H_, W_, -1)
        uvl = o.data.uv_layers.active.data
        red = set()
        for poly in o.data.polygons:
            for li in poly.loop_indices:
                u, v = uvl[li].uv
                c = px[min(H_ - 1, max(0, int(v * H_))), min(W_ - 1, max(0, int(u * W_)))]
                if c[0] > 0.3 and c[0] > 1.8 * c[1] and c[0] > 1.8 * c[2]:
                    red.add(o.data.loops[li].vertex_index)
        # 赤い部分と、そのすぐ近く(握り・つなぎ目)の頂点
        reds = [o.data.vertices[i].co.copy() for i in red]
        if not reds: continue
        mx_ = sorted(r.x for r in reds)[len(reds) // 2]                 # 赤い頂点のまとまり(片側)だけを使う
        reds = [r for r in reds if abs(r.x - mx_) < 0.08]
        lo = Vector((min(r.x for r in reds), min(r.y for r in reds), min(r.z for r in reds))) - Vector((0.02, 0.02, 0.02))
        hi = Vector((max(r.x for r in reds), max(r.y for r in reds), max(r.z for r in reds))) + Vector((0.02, 0.02, 0.01))
        print('BATON box', tuple(round(x, 2) for x in lo), tuple(round(x, 2) for x in hi), 'red verts', len(red))
        hand = min((b.name for b in B if b.name.split(':')[-1] in ('LeftHand', 'RightHand')),
                   key=lambda n: (B[n].head_local - (lo + hi) * 0.5).length)
        print('BATON hand', hand)
        if hand not in o.vertex_groups: o.vertex_groups.new(name=hand)
        for v in o.data.vertices:
            c = v.co
            if not (lo.x <= c.x <= hi.x and lo.y <= c.y <= hi.y and lo.z <= c.z <= hi.z): continue
            for g in list(v.groups):
                o.vertex_groups[g.group].remove([v.index])
            o.vertex_groups[hand].add([v.index], 1.0, 'REPLACE')
            baton += 1
print('BATON VERTS', baton)
# 手と太ももが1枚の面でつながっている所(Tripo の形のくっつき)は、腕を動かすと伸びるので切り離す
import bmesh
cut = 0
for o in meshes:
    gi = {g.index: g.name for g in o.vertex_groups}
    dom = {}
    for v in o.data.vertices:
        best = max(((g.weight, gi.get(g.group, '')) for g in v.groups), default=(0, ''))
        dom[v.index] = chain(best[1]) if best[1] else 'body'
    bm = bmesh.new(); bm.from_mesh(o.data)
    bad = [f for f in bm.faces if {'arm', 'leg'} <= {dom[v.index] for v in f.verts}]
    cut += len(bad)
    bmesh.ops.delete(bm, geom=bad, context='FACES_ONLY')
    bm.to_mesh(o.data); bm.free()
print('BRIDGE FACES CUT', cut)
def bn(short):
    for b in B:
        if b.name.endswith(':' + short) or b.name == short: return b.name
    return None
names = {k: bn(k) for k in ['Hips', 'Spine', 'Spine1', 'Spine2', 'Neck', 'Head', 'LeftUpLeg', 'LeftLeg', 'LeftFoot', 'RightUpLeg', 'RightLeg', 'RightFoot',
                             'LeftShoulder', 'LeftArm', 'LeftForeArm', 'LeftHand', 'RightShoulder', 'RightArm', 'RightForeArm', 'RightHand']}
print('BONES', {k: v for k, v in names.items()})
assert names['Hips'] and names['LeftUpLeg'] and names['RightArm']
# 左右の確認(正面 +Y のとき、左手は -X 側)
print('LeftArm x', round(B[names['LeftArm']].head_local.x, 3), 'RightArm x', round(B[names['RightArm']].head_local.x, 3))
SIDE = 1.0 if B[names['LeftArm']].head_local.x < 0 else -1.0     # 念のため

for p in PB: p.rotation_mode = 'QUATERNION'
order = []
def walk(b):
    order.append(b.name)
    for c in b.children: walk(c)
for b in B:
    if b.parent is None: walk(b)

def rot(axis, deg): return Matrix.Rotation(math.radians(deg), 4, axis)
def about(head, R4): return Matrix.Translation(head) @ R4 @ Matrix.Translation(-head)

def apply_pose(W, hip_off):
    """W: ボーン名 → 世界の軸での回転(静止姿勢のボーンの付け根まわり)。親の動きを子へ積み重ねて、matrix_basis にする"""
    motion = {}; pose = {}
    for name in order:
        b = B[name]
        par = motion[b.parent.name] if b.parent else Matrix.Translation(hip_off)
        m = par @ about(b.head_local, W.get(name, Matrix.Identity(4)))
        motion[name] = m
        pose[name] = m @ b.matrix_local
    for name in order:
        b = B[name]
        if b.parent: basis = b.matrix_local.inverted() @ b.parent.matrix_local @ pose[b.parent.name].inverted() @ pose[name]
        else: basis = b.matrix_local.inverted() @ pose[name]
        PB[name].matrix_basis = basis

TAU = 2 * math.pi
def frame(clip, u):
    W = {}; off = Vector((0, 0, 0))
    def add(k, Rm):
        n = names.get(k)
        if n: W[n] = Rm @ W.get(n, Matrix.Identity(4))
    if clip == 'Idle':
        br = math.sin(TAU * u)
        add('Spine1', rot('X', -1.2 * br)); add('Spine2', rot('X', -1.0 * br))
        add('Head', rot('Z', 3.0 * math.sin(TAU * u + 0.7)) @ rot('X', 1.5 * math.sin(TAU * 2 * u)))
        add('LeftArm', rot('Y', SIDE * -(2.0 + 1.0 * br))); add('RightArm', rot('Y', SIDE * (2.0 + 1.0 * br)))
        add('LeftForeArm', rot('X', 6)); add('RightForeArm', rot('X', 6))
        off = Vector((0.006 * math.sin(TAU * u), 0, -0.003 * (1 - br) * 0.5))
    elif clip == 'Talk':
        br = math.sin(TAU * u)
        add('Spine1', rot('X', -1.0 * br)); add('Spine2', rot('Z', 2.0 * math.sin(TAU * u)))
        add('Head', rot('Z', 6.0 * math.sin(TAU * u + 0.5)) @ rot('X', 4.0 * math.sin(TAU * 2 * u)))
        g = 0.5 - 0.5 * math.cos(TAU * u)                     # 右手を胸の前に上げて、話しながら振る
        add('RightArm', rot('X', 35 * g + 8) @ rot('Y', SIDE * 10 * g))
        add('RightForeArm', rot('X', 55 * g + 10) @ rot('Z', 12 * math.sin(TAU * 2 * u) * g))
        add('RightHand', rot('X', -10 * g))
        add('LeftArm', rot('Y', SIDE * -3)); add('LeftForeArm', rot('X', 8))
        off = Vector((0.008 * math.sin(TAU * u * 0.5), 0, 0))
    else:   # Walk: 1周 = 左右1歩ずつ
        for side, ph in (('Left', u), ('Right', u + 0.5)):
            a = TAU * ph
            th = 24 * math.sin(a)                                  # 太ももを前後に
            k = 6 + 48 * max(0.0, math.cos(a)) ** 1.4              # 足を前へ運ぶ間、ひざを曲げる
            add(side + 'UpLeg', rot('X', th))
            add(side + 'Leg', rot('X', -k))
            add(side + 'Foot', rot('X', -(th - k) * 0.55 - 4))
            arm_a = -16 * ARM * math.sin(a)                        # 腕は脚と逆に振る
            add(side + 'Arm', rot('X', arm_a) @ rot('Y', SIDE * (-3 if side == 'Left' else 3)))
            add(side + 'ForeArm', rot('X', (12 + 8 * max(0.0, -math.sin(a))) * (0.4 + 0.6 * ARM)))
        add('Hips', rot('Z', 5 * math.sin(TAU * u)))
        add('Spine', rot('Z', -4 * math.sin(TAU * u)) @ rot('X', 3))
        add('Spine2', rot('Z', -3 * math.sin(TAU * u)))
        add('Head', rot('Z', 3 * math.sin(TAU * u)))
        off = Vector((0.012 * math.sin(TAU * u), 0, 0.022 * math.cos(2 * TAU * u) - 0.012))
    apply_pose(W, off)

CLIPS = {'Idle': 90, 'Talk': 75, 'Walk': 30}
arm.animation_data_create()
for clip, n in CLIPS.items():
    act = bpy.data.actions.new(clip); act.use_fake_user = True
    arm.animation_data.action = act
    for f in range(n + 1):
        frame(clip, (f % n) / n)
        for p in PB:
            p.keyframe_insert('location', frame=f + 1)
            p.keyframe_insert('rotation_quaternion', frame=f + 1)
            p.keyframe_insert('scale', frame=f + 1)
arm.animation_data.action = None
for p in PB: p.matrix_basis = Matrix.Identity(4)

def export(path, action):
    arm.animation_data.action = bpy.data.actions[action] if action else None
    if action:
        a = bpy.data.actions[action]
        scene.frame_start = int(a.frame_range[0]); scene.frame_end = int(a.frame_range[1]) - 1
    bpy.ops.object.select_all(action='DESELECT')
    arm.select_set(True)
    for o in meshes: o.select_set(True)
    bpy.context.view_layer.objects.active = arm
    bpy.ops.export_scene.fbx(filepath=path, use_selection=True, object_types={'ARMATURE', 'MESH'},
                             add_leaf_bones=False, bake_anim=bool(action), bake_anim_use_all_actions=False,
                             bake_anim_use_nla_strips=False, bake_anim_force_startend_keying=True,
                             bake_anim_simplify_factor=0.0, bake_anim_step=1.0,
                             axis_forward='-Z', axis_up='Y', bake_space_transform=True,
                             apply_unit_scale=True, apply_scale_options='FBX_SCALE_ALL',
                             path_mode='COPY' if not action else 'STRIP', embed_textures=False,
                             use_mesh_modifiers=False, mesh_smooth_type='FACE', use_armature_deform_only=False)
export(os.path.join(OUT, NAME + '.fbx'), None)
for clip in CLIPS: export(os.path.join(OUT, f'{NAME}_{clip}.fbx'), clip)
bpy.ops.wm.save_as_mainfile(filepath=os.path.join(OUT, NAME + '.blend'))
print('DONE')
