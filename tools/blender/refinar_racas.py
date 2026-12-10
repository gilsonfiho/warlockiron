"""Refina elfo/orc/anão: orelhas orgânicas (deformando a orelha original da cabeça),
traços de rosto por raça e cores de vértice brancas (a raylib lê COLOR_1).
blender -b race.blend --python refine.py -- <raca> <saida.glb>"""
import bpy, bmesh, sys, math
from mathutils import Vector

a = sys.argv[sys.argv.index('--') + 1:]
RACA, OUT = a[0], a[1]

o = next(x for x in bpy.data.objects if x.type == 'MESH')
me = o.data
M = o.matrix_world
Mi = M.inverted()


def sstep(e0, e1, x):
    t = max(0.0, min(1.0, (x - e0) / (e1 - e0)))
    return t * t * (3 - 2 * t)


# 1) remove as orelhas geométricas antigas (material M_EarSkin)
names = [m.name for m in me.materials]
if 'M_EarSkin' in names:
    idx = names.index('M_EarSkin')
    bm = bmesh.new(); bm.from_mesh(me)
    faces = [f for f in bm.faces if f.material_index == idx]
    vs = set(v for f in faces for v in f.verts)
    bmesh.ops.delete(bm, geom=faces, context='FACES_ONLY')
    bmesh.ops.delete(bm, geom=[v for v in vs if not v.link_faces], context='VERTS')
    bm.to_mesh(me); bm.free(); me.update()
    print('orelhas antigas removidas')

# materiais por vértice
vm = {}
for p in me.polygons:
    for v in p.vertices:
        vm.setdefault(v, set()).add(me.materials[p.material_index].name)

world = [M @ v.co for v in me.vertices]
eyes = [world[i] for i, s in vm.items() if 'MI_Eyes' in s]
ez = sum(p.z for p in eyes) / len(eyes)
ey = min(p.y for p in eyes)
skin = [i for i, s in vm.items() if 'MI_Superhero_Male' in s]
head = [i for i in skin if world[i].z > ez - 0.16]
nose = min((world[i] for i in head if abs(world[i].x) < 0.01 and world[i].z < ez), key=lambda p: p.y)
# escala da cabeça (o anão foi encolhido): distância olho-nariz de referência = 0.0445 no elfo
k = (ez - nose.z) / 0.0445
band = [world[i] for i in head if abs(world[i].z - ez) < 0.006 * k]
xs = max(abs(p.x) for p in band)  # face externa da orelha na altura dos olhos
print('ez %.3f ey %.3f nariz %s xs %.3f k %.3f' % (ez, ey, tuple(round(c, 3) for c in nose), xs, k))

CFG = {
    'elfo': dict(ear_len=0.11, ear_dir=(0.42, 0.55, 0.72), ear_tip=1.7, jaw=0.90, chin=-0.007, cheek=1.04,
                 nose_w=0.86, nose_fwd=0.002, brow=0.0, face_long=0.006),
    'orc': dict(ear_len=0.040, ear_dir=(0.70, 0.45, 0.50), ear_tip=1.4, jaw=1.16, chin=0.0, cheek=1.06,
                nose_w=1.30, nose_fwd=-0.004, brow=0.010, face_long=0.0),
    'anao': dict(ear_len=0.0, jaw=1.06, chin=0.0, cheek=1.04, nose_w=1.25, nose_fwd=0.006, nose_big=1.25,
                 brow=0.006, face_long=0.0),
}[RACA]

new = {}
for i in range(len(me.vertices)):
    p = world[i]
    if p.z < ez - 0.20 * k or p.z > ez + 0.16 * k or abs(p.x) > 0.16 * k:
        continue
    s = vm.get(i, set())
    if 'MI_Superhero_Male' not in s and 'MI_Hair_1' not in s and 'MI_Eyes' not in s:
        continue  # cabelo longo, tiara, presas etc. ficam onde estão
    q = p.copy()
    eye = 'MI_Eyes' in s
    rz = (p.z - ez) / k
    ry = (p.y - ey) / k
    front = 1.0 - sstep(-0.02, 0.05, ry)          # 1 na frente do rosto, 0 atrás
    # orelha: parte externa e superior vira ponta
    if CFG['ear_len'] > 0 and not eye:
        out = sstep(xs - 0.016 * k, xs - 0.002 * k, abs(p.x))
        up = sstep(-0.018, 0.034, rz)
        lat = 1.0 - sstep(0.035, 0.06, abs((p.y / k) - 0.02))
        w = out * lat * up ** CFG['ear_tip']
        if w > 0:
            d = Vector((math.copysign(CFG['ear_dir'][0], p.x), CFG['ear_dir'][1], CFG['ear_dir'][2])).normalized()
            q += d * (CFG['ear_len'] * k * w)
            # afina a ponta (puxa a borda para o eixo da orelha)
            q.y += (0.02 * k - (p.y - 0.0)) * 0.25 * w
    # queixo e mandíbula (abaixo da boca)
    jawW = sstep(-0.035, -0.075, rz) * (1.0 - sstep(-0.13, -0.17, rz)) * front
    if jawW > 0 and not eye:
        q.x *= 1 + (CFG['jaw'] - 1) * jawW
        q.z += CFG['chin'] * k * jawW
        q.y -= CFG.get('underbite', 0.0) * k * jawW * sstep(-0.05, -0.08, rz)
    # maçãs do rosto
    chW = math.exp(-((rz + 0.025) / 0.02) ** 2) * sstep(0.03 * k, 0.06 * k, abs(p.x)) * front
    if chW > 0 and not eye and abs(p.x) < xs - 0.012 * k:
        q.x *= 1 + (CFG['cheek'] - 1) * chW
    # sobrancelha (arco superciliar para frente)
    brW = math.exp(-((rz - 0.022) / 0.014) ** 2) * (1.0 - sstep(-0.035, 0.0, ry)) * (1.0 - sstep(0.05, 0.075, abs(p.x) / k))
    if brW > 0 and not eye:
        q.y -= CFG['brow'] * k * brW
    # nariz
    dn = (p - nose) / k
    nW = math.exp(-(dn.x ** 2 + (dn.z * 0.8) ** 2) / 0.022 ** 2) * (1.0 - sstep(-0.01, 0.03, dn.y))
    if nW > 0 and not eye:
        q.x = p.x * (1 + (CFG['nose_w'] - 1) * nW) + (q.x - p.x)
        q.y -= CFG['nose_fwd'] * k * nW
        nb = CFG.get('nose_big', 1.0)
        if nb != 1.0:
            q += (p - nose) * (nb - 1) * nW
    # rosto mais longo (testa sobe levemente)
    if CFG['face_long'] and rz > 0.0:
        q.z += CFG['face_long'] * k * sstep(0.0, 0.08, rz)
    if (q - p).length > 1e-7:
        new[i] = Mi @ q

for i, c in new.items():
    me.vertices[i].co = c
me.update()
print('vertices movidos', len(new))

# 2) cores de vértice: tudo branco opaco, menos a sobrancelha (tom escuro original na COLOR_1)
for ca in me.color_attributes:
    keep = ca.name != me.color_attributes[0].name
    dom = ca.domain
    data = ca.data
    if dom == 'POINT':
        for i, d in enumerate(data):
            if keep and 'MI_Hair_1' in vm.get(i, set()) and d.color[3] > 0.5:
                continue
            d.color = (1, 1, 1, 1)
    else:
        for li, l in enumerate(me.loops):
            if keep and 'MI_Hair_1' in vm.get(l.vertex_index, set()) and data[li].color[3] > 0.5:
                continue
            data[li].color = (1, 1, 1, 1)
me.update()

bpy.ops.export_scene.gltf(filepath=OUT, export_format='GLB', export_yup=True, export_apply=False,
                          export_animations=True, export_skins=True, export_image_format='AUTO',
                          export_unused_images=False, export_animation_mode='NLA_TRACKS', export_force_sampling=True,
                          export_optimize_animation_size=True, export_anim_single_armature=True)
bpy.ops.wm.save_as_mainfile(filepath=OUT.replace('.glb', '.blend'))
print('DONE', OUT)
