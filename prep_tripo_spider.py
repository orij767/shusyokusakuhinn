"""
Tripo の FBX を、ゲームで使える形に整える(Blender 5 / bpy)
  - 向き: 上 = +Z, 正面 = +Y(Blender) → 書き出し後、エンジン(Assimp 左手系変換)で 上 +Y / 正面 +Z
  - 大きさ: メートル。足元 = 0, 中心 = 原点
  - ボーン名から "tripo::" を外す
  - アニメ: Idle / Walk / Run を手続きで作り、クリップごとに別 FBX(エンジンの LoadAnimation は mAnimations[0] しか読まないため)
使い方: python prep.py -- <in.fbx> <outdir> <name> <kind>
  kind: skull(地下トンネル・下水道) / fang(地下施設) / arachne(ラスボス)
"""
import bpy, sys, math, os
from mathutils import Vector, Matrix

args = sys.argv[sys.argv.index('--') + 1:]
SRC, OUT, NAME, KIND = args[0], args[1], args[2], args[3]
os.makedirs(OUT, exist_ok=True)

CFG = {
    # rot: 元のモデル → 上+Z / 正面+Y にする回転,  size: (どの寸法を, 何 m に)
    'skull':   dict(rot=Matrix.Rotation(math.radians(13), 4, 'X') @ Matrix.Rotation(math.radians(-90), 4, 'X'), size=('y', 1.45)),
    'fang':    dict(rot=Matrix.Rotation(math.radians(180), 4, 'Z'), size=('x', 1.55)),
    'arachne': dict(rot=Matrix.Rotation(math.radians(180), 4, 'Z'), size=('z', 3.0)),
}[KIND]

bpy.ops.wm.read_factory_settings(use_empty=True)
bpy.ops.import_scene.fbx(filepath=SRC)
scene = bpy.context.scene
scene.render.fps = 30
arm = [o for o in bpy.data.objects if o.type == 'ARMATURE'][0]
meshes = [o for o in bpy.data.objects if o.type == 'MESH']
for o in [o for o in bpy.data.objects if o.type == 'EMPTY']:
    bpy.data.objects.remove(o)

# ---------------------------------------------------------------- 向きと大きさ(データに直接焼き込む)
R = CFG['rot']
mn = Vector((1e9,) * 3); mx = Vector((-1e9,) * 3)
for o in meshes:
    for v in o.data.vertices:
        w = R @ (o.matrix_world @ v.co)
        mn = Vector(map(min, mn, w)); mx = Vector(map(max, mx, w))
ext = mx - mn
axis = 'xyz'.index(CFG['size'][0])
s = CFG['size'][1] / ext[axis]
M = Matrix.Translation(Vector((-(mn.x + mx.x) / 2 * s, -(mn.y + mx.y) / 2 * s, -mn.z * s))) @ Matrix.Scale(s, 4) @ R
print('SCALE', s, 'EXT', tuple(round(e * s, 3) for e in ext))

for o in meshes:
    mw = o.matrix_world.copy()
    o.parent = None
    o.matrix_world = Matrix.Identity(4)
    o.data.transform(M @ mw)
bpy.context.view_layer.objects.active = arm
bpy.ops.object.mode_set(mode='EDIT')
AW = arm.matrix_world.copy()
for eb in arm.data.edit_bones:
    eb.transform(M @ AW, scale=True, roll=True)
bpy.ops.object.mode_set(mode='OBJECT')
arm.matrix_world = Matrix.Identity(4)
for o in meshes:
    o.parent = arm
    o.matrix_parent_inverse = Matrix.Identity(4)
    md = [m for m in o.modifiers if m.type == 'ARMATURE']
    if md: md[0].object = arm
    else:
        md = o.modifiers.new('Armature', 'ARMATURE'); md.object = arm

# ---------------------------------------------------------------- 名前の整理
arm.name = NAME + '_Rig'; arm.data.name = NAME + '_Rig'
for b in arm.data.bones:
    b.name = b.name.replace('tripo::', '')
for i, o in enumerate(meshes):
    o.name = f'{NAME}_mesh{i}'
# 法線マップは使わない(エンジンは diffuse だけ読む)。書き出し時にコピーされないよう外す
for mat in bpy.data.materials:
    if not mat.use_nodes: continue
    nt = mat.node_tree
    for n in list(nt.nodes):
        if n.type == 'NORMAL_MAP' or (n.type == 'TEX_IMAGE' and n.image and 'normal' in n.image.name.lower()):
            nt.nodes.remove(n)

# ---------------------------------------------------------------- 骨の分類(名前ではなく形で)
bones = arm.data.bones
height = max(ext[2] * s, 0.01)
span = max(ext[0], ext[1]) * s
root = [b for b in bones if b.parent is None][0]
center = root.head_local.copy()

def chain_from(b):
    out = [b]
    while len(out[-1].children) >= 1:
        kids = sorted(out[-1].children, key=lambda c: -(c.tail_local - c.head_local).length)
        out.append(kids[0])
    return out

chains = []
for c in root.children:
    ch = chain_from(c)
    tip = ch[-1].tail_local
    L = sum((b.tail_local - b.head_local).length for b in ch)
    chains.append(dict(bones=[b.name for b in ch], tip=tip.copy(), base=ch[0].head_local.copy(), L=L))
low = 0.40 * height if KIND != 'skull' else 0.55 * height
legs, high, others = [], [], []
for c in chains:
    if c['L'] >= 0.22 * span and c['tip'].z <= low:
        legs.append(c)
    elif c['L'] >= 0.22 * span:
        high.append(c)
    else:
        others.append(c)
# 歩き方: 左右それぞれ前から順に、交互(4本ずつ2組)
for c in legs:
    c['side'] = 1 if c['tip'].x > center.x else -1
for sd in (-1, 1):
    lst = sorted([c for c in legs if c['side'] == sd], key=lambda c: -c['tip'].y)
    for i, c in enumerate(lst):
        c['phase'] = 0.5 * ((i + (1 if sd > 0 else 0)) % 2)
# いちばん低い(体重を支える)2本は、必ず交互に動かす(両方同時に上がると体が浮く)
lowest = sorted(legs, key=lambda c: c['tip'].z)[:2]
if len(lowest) == 2 and lowest[0]['phase'] == lowest[1]['phase']:
    lowest[1]['phase'] = 0.5 - lowest[1]['phase']
print('LEGS', len(legs), 'HIGH', len(high), 'OTHER', len(others))
for c in legs: print('  leg', c['bones'][0], 'tip', tuple(round(x, 2) for x in c['tip']), 'phase', c['phase'])
for c in high: print('  high', c['bones'][0], 'tip', tuple(round(x, 2) for x in c['tip']))

# ---------------------------------------------------------------- 手続きアニメ
pb = arm.pose.bones
for b in pb:
    b.rotation_mode = 'QUATERNION'
UP = Vector((0, 0, 1))

def reset():
    for b in pb:
        b.location = (0, 0, 0); b.rotation_quaternion = (1, 0, 0, 0); b.scale = (1, 1, 1)
    bpy.context.view_layer.update()

def rot_about(name, pivot, axis, ang):
    """ボーンを、アーマチュア空間の pivot を中心に axis まわりに ang 回す(子も一緒に動く)"""
    if abs(ang) < 1e-6: return
    p = pb[name]
    Mrot = Matrix.Translation(pivot) @ Matrix.Rotation(ang, 4, axis.normalized()) @ Matrix.Translation(-pivot)
    p.matrix = Mrot @ p.matrix
    bpy.context.view_layer.update()

def pose_frame(clip, u):
    """u: 0..1 (ループ)"""
    reset()
    tau = 2 * math.pi
    if clip == 'Idle':   swing, lift, bob, sway, rate = 0.05, 0.06, 0.012, 0.10, 1
    elif clip == 'Walk': swing, lift, bob, sway, rate = 0.30, 0.38, 0.025, 0.06, 1
    else:                swing, lift, bob, sway, rate = 0.42, 0.55, 0.045, 0.05, 1
    if KIND == 'arachne':
        swing *= 0.8; lift *= 0.8
    # 体の上下
    rb = pb[root.name]
    rb.matrix = Matrix.Translation(Vector((0, 0, bob * height * (0.5 + 0.5 * math.sin(2 * tau * u))))) @ rb.matrix
    bpy.context.view_layer.update()
    for c in legs:
        ph = (u + c['phase']) % 1.0
        if clip == 'Idle':
            sw = swing * math.sin(tau * (u + c['phase'] * 0.37 + c['tip'].y)); lf = lift * max(0.0, math.sin(tau * (u * 2 + c['phase'])))
        else:
            # 接地(0..0.55): 前→後ろ / 振り上げ(0.55..1): 後ろ→前に持ち上げて戻す
            if ph < 0.55:
                k = ph / 0.55; sw = swing * (1 - 2 * k); lf = 0.0
            else:
                k = (ph - 0.55) / 0.45; sw = swing * (-1 + 2 * k); lf = lift * math.sin(math.pi * k)
        first = c['bones'][0]
        base = pb[first].head.copy()
        # 体の中心から足先への水平方向
        d = (c['tip'] - center); d.z = 0
        if d.length < 1e-4: d = Vector((c['side'], 0, 0))
        d.normalize()
        # swing: 上下軸まわり。前へ振る向き(+Y)になる符号
        sgn = 1.0 if d.x * 1.0 >= 0 else -1.0
        rot_about(first, base, UP, sw * sgn)
        # lift: 足先を持ち上げる(水平で、脚に直角な軸)
        lax = UP.cross(d)
        rot_about(first, base, lax, -lf)
        if len(c['bones']) >= 2:          # ひざを少し曲げる
            b2 = c['bones'][1]
            rot_about(b2, pb[b2].head.copy(), lax, -lf * 0.35)
    for i, c in enumerate(high):          # 高く上げた脚: ゆっくり宙をかく
        first = c['bones'][0]
        d = (c['tip'] - center); d.z = 0
        if d.length < 1e-4: d = Vector((1, 0, 0))
        d.normalize()
        amp = 0.10 if clip == 'Idle' else 0.22
        rot_about(first, pb[first].head.copy(), UP.cross(d), amp * math.sin(tau * (u * (1 if clip == 'Idle' else 2) + 0.23 * i)))
        rot_about(first, pb[first].head.copy(), UP, 0.6 * amp * math.sin(tau * (u + 0.31 * i)))
    for i, c in enumerate(others):        # 頭・腹・腕など: 小さく揺れる
        first = c['bones'][0]
        rot_about(first, pb[first].head.copy(), Vector((1, 0, 0)), sway * math.sin(tau * (u + 0.17 * i)))
        rot_about(first, pb[first].head.copy(), UP, sway * 0.7 * math.sin(tau * (u * 0.5 + 0.29 * i)))

CLIPS = {'Idle': 60, 'Walk': 24, 'Run': 14}
if arm.animation_data is None: arm.animation_data_create()
for clip, n in CLIPS.items():
    act = bpy.data.actions.new(clip); act.use_fake_user = True
    arm.animation_data.action = act
    for f in range(n + 1):                 # 最後のフレーム = 最初(ループ)。エンジンは keys の数で割った余り
        pose_frame(clip, (f % n) / n)
        for b in pb:
            b.keyframe_insert('location', frame=f + 1)
            b.keyframe_insert('rotation_quaternion', frame=f + 1)
            b.keyframe_insert('scale', frame=f + 1)
arm.animation_data.action = None
reset()

# ---------------------------------------------------------------- 書き出し
def export(path, action):
    arm.animation_data.action = bpy.data.actions[action] if action else None
    if action:
        a = bpy.data.actions[action]
        scene.frame_start = int(a.frame_range[0]); scene.frame_end = int(a.frame_range[1]) - 1   # ループの重複フレームは除く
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
for clip in CLIPS:
    export(os.path.join(OUT, f'{NAME}_{clip}.fbx'), clip)
bpy.ops.wm.save_as_mainfile(filepath=os.path.join(OUT, NAME + '.blend'))
print('DONE', NAME, 'height', round(height, 3), 'span', round(span, 3), 'bones', len(bones))
