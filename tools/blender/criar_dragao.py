"""Gera o Dragão Rubro (assets/models/mounts/dragon.glb): dragão ocidental de
quatro patas, pescoço longo, asas de membrana e cauda, com implantes
cyberpunk (placas de reator na espinha, garras e chifres de liga, sela).

Convenção do MountRenderer: frente em +Z do glTF (-Y do Blender), patas em
y = 0, metros. Clipes: Idle, Walk, Run, Fly, Fly_Fast (30 quadros/s).
Materiais com nomes estáveis para o campo `pecas` do montarias.json:
Escamas, Ventre, Membrana, Chifre, Garras, Olhos, Reator, Sela, SelaNeon.

blender -b --factory-startup --python tools/blender/criar_dragao.py -- <saida.glb>
(ou: python -m pip install bpy; python tools/blender/criar_dragao.py -- <saida.glb>)
"""
import bpy, bmesh, sys, math, os
from mathutils import Vector, Quaternion, Matrix

OUT = sys.argv[sys.argv.index('--') + 1] if '--' in sys.argv else 'assets/models/mounts/dragon.glb'
FPS = 30

bpy.ops.wm.read_factory_settings(use_empty=True)
sc = bpy.context.scene
sc.render.fps = FPS


# ---------------------------------------------------------------- materiais
def material(nome, cor, metal=0.0, rug=0.6, emissao=0.0):
    m = bpy.data.materials.new(nome)
    m.use_nodes = True
    p = m.node_tree.nodes.get('Principled BSDF')
    p.inputs['Base Color'].default_value = (*cor, 1.0)
    p.inputs['Metallic'].default_value = metal
    p.inputs['Roughness'].default_value = rug
    if emissao > 0:
        p.inputs['Emission Color'].default_value = (*cor, 1.0)
        p.inputs['Emission Strength'].default_value = emissao
    return m


MAT = {
    'Escamas': material('Escamas', (0.42, 0.05, 0.03), rug=0.45),
    'Ventre': material('Ventre', (0.78, 0.45, 0.22), rug=0.7),
    'Membrana': material('Membrana', (0.30, 0.04, 0.05), rug=0.8),
    'Chifre': material('Chifre', (0.20, 0.21, 0.25), metal=0.8, rug=0.3),
    'Garras': material('Garras', (0.72, 0.75, 0.80), metal=0.9, rug=0.25),
    'Olhos': material('Olhos', (1.0, 0.62, 0.10), emissao=4.0),
    'Reator': material('Reator', (1.0, 0.35, 0.08), emissao=3.0),
    'Sela': material('Sela', (0.09, 0.09, 0.11), metal=0.3, rug=0.5),
    'SelaNeon': material('SelaNeon', (0.15, 0.85, 1.0), emissao=3.0),
}

partes = []  # (objeto, ossos candidatos para os pesos)


def novo_obj(nome, bm):
    me = bpy.data.meshes.new(nome)
    bm.to_mesh(me)
    bm.free()
    o = bpy.data.objects.new(nome, me)
    sc.collection.objects.link(o)
    return o


def aplicar_mods(o):
    bpy.context.view_layer.objects.active = o
    for ob in bpy.context.view_layer.objects:
        ob.select_set(ob == o)
    for m in list(o.modifiers):
        bpy.ops.object.modifier_apply(modifier=m.name)


def _catmull(p0, p1, p2, p3, t):
    t2, t3 = t * t, t * t * t
    return 0.5 * ((2 * p1) + (-p0 + p2) * t + (2 * p0 - 5 * p1 + 4 * p2 - p3) * t2 + (-p0 + 3 * p1 - 3 * p2 + p3) * t3)


def pele(nome, cadeias, mat, ossos, subdiv=1, raiz=0, lados=14, passos=4):
    """Corpo orgânico: tubo liso de seção elíptica por uma spline que passa
    pelos pontos de cada cadeia (ponto, raio ou (largura, altura)).
    subdiv/raiz ficam por compatibilidade (passos controla a densidade)."""
    bm = bmesh.new()
    for cadeia in cadeias:
        pts = [Vector(p) for p, _ in cadeia]
        rs = [Vector(r if isinstance(r, tuple) else (r, r)) for _, r in cadeia]
        n = len(pts)
        amostras = []
        for i in range(n - 1):
            p0, p1, p2, p3 = pts[max(i - 1, 0)], pts[i], pts[i + 1], pts[min(i + 2, n - 1)]
            r0, r1, r2, r3 = rs[max(i - 1, 0)], rs[i], rs[i + 1], rs[min(i + 2, n - 1)]
            for k in range(passos):
                t = k / passos
                r = _catmull(r0, r1, r2, r3, t)
                amostras.append((_catmull(p0, p1, p2, p3, t), Vector((max(r.x, 0.004), max(r.y, 0.004)))))
        amostras.append((pts[-1], rs[-1]))
        aneis = []
        for i, (c, r) in enumerate(amostras):
            a = amostras[max(i - 1, 0)][0]
            b = amostras[min(i + 1, len(amostras) - 1)][0]
            tg = (b - a).normalized()
            up = Vector((0, 0, 1))
            if abs(tg.dot(up)) > 0.95:
                up = Vector((0, -1, 0))
            lx = tg.cross(up).normalized()   # lateral
            ly = lx.cross(tg).normalized()   # "cima" da seção
            anel = []
            for j in range(lados):
                ang = 2 * math.pi * j / lados
                anel.append(bm.verts.new(c + lx * math.cos(ang) * r.x + ly * math.sin(ang) * r.y))
            aneis.append(anel)
        for i in range(len(aneis) - 1):
            for j in range(lados):
                k = (j + 1) % lados
                bm.faces.new((aneis[i][j], aneis[i][k], aneis[i + 1][k], aneis[i + 1][j]))
        for anel, c in ((aneis[0], amostras[0][0]), (aneis[-1], amostras[-1][0])):
            centro = bm.verts.new(c)
            for j in range(lados):
                bm.faces.new((anel[j], anel[(j + 1) % lados], centro))
    bmesh.ops.remove_doubles(bm, verts=bm.verts[:], dist=1e-5)
    bmesh.ops.recalc_face_normals(bm, faces=bm.faces[:])
    o = novo_obj(nome, bm)
    o.data.materials.append(MAT[mat])
    for pol in o.data.polygons:
        pol.use_smooth = True
    partes.append((o, ossos))
    return o


def cone(nome, base, ponta, raio, mat, ossos, lados=6, curva=None):
    """Chifre/espinho: cone (opcionalmente curvo) da base até a ponta."""
    bm = bmesh.new()
    base, ponta = Vector(base), Vector(ponta)
    eixo = (ponta - base)
    n = eixo.normalized()
    a = n.orthogonal().normalized()
    b = n.cross(a)
    seg = 4
    aneis = []
    for k in range(seg):
        t = k / seg
        c = base + eixo * t
        if curva is not None:
            c += Vector(curva) * math.sin(t * math.pi) * 1.0
        r = raio * (1 - t) ** 0.9
        anel = [bm.verts.new(c + (a * math.cos(2 * math.pi * i / lados) + b * math.sin(2 * math.pi * i / lados)) * r)
                for i in range(lados)]
        aneis.append(anel)
    topo = bm.verts.new(ponta)
    for k in range(seg - 1):
        for i in range(lados):
            j = (i + 1) % lados
            bm.faces.new((aneis[k][i], aneis[k][j], aneis[k + 1][j], aneis[k + 1][i]))
    for i in range(lados):
        bm.faces.new((aneis[-1][i], aneis[-1][(i + 1) % lados], topo))
    bm.faces.new(list(reversed(aneis[0])))
    bmesh.ops.recalc_face_normals(bm, faces=bm.faces)
    o = novo_obj(nome, bm)
    o.data.materials.append(MAT[mat])
    partes.append((o, ossos))
    return o


def esfera(nome, c, r, mat, ossos, esc=(1, 1, 1)):
    bm = bmesh.new()
    bmesh.ops.create_uvsphere(bm, u_segments=10, v_segments=7, radius=r)
    for v in bm.verts:
        v.co = Vector((v.co.x * esc[0], v.co.y * esc[1], v.co.z * esc[2])) + Vector(c)
    o = novo_obj(nome, bm)
    o.data.materials.append(MAT[mat])
    for pol in o.data.polygons:
        pol.use_smooth = True
    partes.append((o, ossos))
    return o


def caixa(nome, c, tam, mat, ossos, bisel=0.0):
    bm = bmesh.new()
    bmesh.ops.create_cube(bm, size=1.0)
    for v in bm.verts:
        v.co = Vector((v.co.x * tam[0], v.co.y * tam[1], v.co.z * tam[2])) + Vector(c)
    o = novo_obj(nome, bm)
    if bisel > 0:
        m = o.modifiers.new('b', 'BEVEL')
        m.width = bisel
        m.segments = 2
        aplicar_mods(o)
    o.data.materials.append(MAT[mat])
    partes.append((o, ossos))
    return o


# ---------------------------------------------------------------- esqueleto
# (nome, cabeça, cauda, pai). Frente em -Y, alto em +Z.
P = {
    'quadril': (0, 0.75, 1.55), 'peito': (0, -0.55, 1.68), 'pesc0': (0, -1.0, 1.95),
    'pesc1': (0, -1.45, 2.45), 'pesc2': (0, -1.75, 2.95), 'cab': (0, -2.05, 3.05), 'focinho': (0, -2.85, 2.85),
    'c1': (0, 1.55, 1.42), 'c2': (0, 2.4, 1.18), 'c3': (0, 3.25, 0.9), 'c4': (0, 4.05, 0.62), 'c5': (0, 4.8, 0.42),
}
OSSOS = [
    ('Quadril', P['quadril'], (0, 0.0, 1.62), None),
    ('Peito', (0, 0.0, 1.62), P['peito'], 'Quadril'),
    ('Pescoco1', P['peito'], P['pesc0'], 'Peito'),
    ('Pescoco2', P['pesc0'], P['pesc1'], 'Pescoco1'),
    ('Pescoco3', P['pesc1'], P['pesc2'], 'Pescoco2'),
    ('Cabeca', P['pesc2'], P['focinho'], 'Pescoco3'),
    ('Mandibula', (0, -1.95, 2.82), (0, -2.7, 2.62), 'Cabeca'),
    ('Cauda1', P['quadril'], P['c1'], 'Quadril'),
    ('Cauda2', P['c1'], P['c2'], 'Cauda1'),
    ('Cauda3', P['c2'], P['c3'], 'Cauda2'),
    ('Cauda4', P['c3'], P['c4'], 'Cauda3'),
    ('Cauda5', P['c4'], P['c5'], 'Cauda4'),
]
# patas e asas do lado esquerdo (+X); o direito é espelhado
PATAS = {
    'Braco': [(0.42, -0.62, 1.45), (0.5, -0.5, 0.82), (0.5, -0.66, 0.22), (0.5, -0.95, 0.04)],
    'Perna': [(0.48, 0.72, 1.4), (0.58, 0.32, 0.86), (0.56, 0.78, 0.32), (0.56, 0.5, 0.04)],
}
ASA = {
    'ombro': (0.3, -0.45, 2.02), 'cotovelo': (1.45, -0.2, 2.42), 'pulso': (2.7, -0.45, 2.55),
    'd1': (4.4, -0.05, 2.45), 'd2': (4.0, 1.2, 2.32), 'd3': (3.0, 1.95, 2.15),
}
for lado, s in (('L', 1), ('R', -1)):
    for nome, pts in PATAS.items():
        pai = 'Peito' if nome == 'Braco' else 'Quadril'
        nomes = [f'{nome}Sup.{lado}', f'{nome}Inf.{lado}', f'{nome}Pe.{lado}']
        for k in range(3):
            a = (pts[k][0] * s, pts[k][1], pts[k][2])
            b = (pts[k + 1][0] * s, pts[k + 1][1], pts[k + 1][2])
            OSSOS.append((nomes[k], a, b, pai if k == 0 else nomes[k - 1]))
    m = lambda p: (p[0] * s, p[1], p[2])
    OSSOS += [
        (f'AsaBraco.{lado}', m(ASA['ombro']), m(ASA['cotovelo']), 'Peito'),
        (f'AsaAntebraco.{lado}', m(ASA['cotovelo']), m(ASA['pulso']), f'AsaBraco.{lado}'),
        (f'AsaDedo1.{lado}', m(ASA['pulso']), m(ASA['d1']), f'AsaAntebraco.{lado}'),
        (f'AsaDedo2.{lado}', m(ASA['pulso']), m(ASA['d2']), f'AsaAntebraco.{lado}'),
        (f'AsaDedo3.{lado}', m(ASA['pulso']), m(ASA['d3']), f'AsaAntebraco.{lado}'),
    ]

arm_data = bpy.data.armatures.new('Esqueleto')
arm = bpy.data.objects.new('Esqueleto', arm_data)
sc.collection.objects.link(arm)
bpy.context.view_layer.objects.active = arm
arm.select_set(True)
bpy.ops.object.mode_set(mode='EDIT')
for nome, a, b, pai in OSSOS:
    e = arm_data.edit_bones.new(nome)
    e.head, e.tail = Vector(a), Vector(b)
    if pai:
        e.parent = arm_data.edit_bones[pai]
        e.use_connect = False
bpy.ops.object.mode_set(mode='OBJECT')

# ---------------------------------------------------------------- malhas
CORPO = ['Quadril', 'Peito', 'Pescoco1', 'Pescoco2', 'Pescoco3', 'Cabeca', 'Cauda1', 'Cauda2', 'Cauda3', 'Cauda4', 'Cauda5']
# tronco, pescoço, cabeça e cauda numa cadeia só (raios rx = largura, ry = altura)
pele('Corpo', [[
    ((0, -2.95, 2.8), (0.07, 0.06)), ((0, -2.72, 2.86), (0.12, 0.1)), ((0, -2.45, 2.94), (0.17, 0.14)),
    ((0, -2.18, 3.02), (0.24, 0.2)), ((0, -1.92, 3.0), (0.25, 0.23)),
    ((0, -1.72, 2.86), (0.2, 0.22)), ((0, -1.5, 2.5), (0.23, 0.25)), ((0, -1.22, 2.15), (0.3, 0.32)),
    ((0, -0.92, 1.88), (0.44, 0.45)), ((0, -0.5, 1.7), (0.58, 0.58)), ((0, 0.0, 1.66), (0.62, 0.6)),
    ((0, 0.55, 1.6), (0.56, 0.55)), ((0, 1.0, 1.5), (0.44, 0.44)), ((0, 1.55, 1.38), (0.33, 0.32)),
    ((0, 2.1, 1.25), (0.25, 0.24)), ((0, 2.7, 1.07), (0.18, 0.17)), ((0, 3.3, 0.88), (0.12, 0.12)),
    ((0, 3.9, 0.68), (0.08, 0.08)), ((0, 4.45, 0.5), (0.05, 0.04)), ((0, 4.85, 0.4), (0.012, 0.01)),
]], 'Escamas', CORPO, subdiv=2, raiz=10)
# ventre claro (faixa sob o peito e o pescoço)
pele('Ventre', [[
    ((0, -1.68, 2.72), (0.13, 0.1)), ((0, -1.4, 2.32), (0.17, 0.12)), ((0, -1.05, 1.82), (0.3, 0.2)),
    ((0, -0.5, 1.33), (0.42, 0.22)), ((0, 0.1, 1.28), (0.44, 0.24)), ((0, 0.7, 1.28), (0.36, 0.2)),
    ((0, 1.25, 1.2), (0.2, 0.12)),
]], 'Ventre', CORPO, subdiv=2)
pele('Mandibula', [[
    ((0, -1.95, 2.84), (0.2, 0.1)), ((0, -2.3, 2.74), (0.15, 0.07)), ((0, -2.62, 2.66), (0.1, 0.05)),
    ((0, -2.85, 2.66), (0.05, 0.035)),
]], 'Ventre', ['Mandibula'], subdiv=2)

for lado, s in (('L', 1), ('R', -1)):
    X = lambda p: (p[0] * s, p[1], p[2])
    # patas: coxa grossa afinando até o pé
    br = [X(p) for p in PATAS['Braco']]
    pele(f'Braco.{lado}', [[
        (X((0.36, -0.6, 1.5)), 0.26), (br[1], 0.15), ((br[1][0], br[1][1] - 0.05, 0.5), 0.1), (br[2], 0.1),
        ((br[3][0], br[3][1] + 0.12, 0.08), (0.13, 0.07)), (br[3], (0.1, 0.05)),
    ]], 'Escamas', [f'BracoSup.{lado}', f'BracoInf.{lado}', f'BracoPe.{lado}', 'Peito'], subdiv=1)
    pe = [X(p) for p in PATAS['Perna']]
    pele(f'Perna.{lado}', [[
        (X((0.38, 0.7, 1.45)), (0.34, 0.36)), (X((0.5, 0.5, 1.12)), 0.3), (pe[1], 0.19), (pe[2], 0.11),
        ((pe[3][0], pe[3][1] + 0.16, 0.08), (0.14, 0.07)), (pe[3], (0.11, 0.05)),
    ]], 'Escamas', [f'PernaSup.{lado}', f'PernaInf.{lado}', f'PernaPe.{lado}', 'Quadril'], subdiv=1)
    # garras de liga
    for pts, osso in ((br, f'BracoPe.{lado}'), (pe, f'PernaPe.{lado}')):
        for k in (-1, 0, 1):
            b0 = Vector(pts[3]) + Vector((0.07 * k, 0.02, 0.03))
            cone(f'Garra{osso}{k}', b0, b0 + Vector((0.05 * k, -0.2, -0.03)), 0.035, 'Garras', [osso], lados=5)
    # braço da asa: ossos finos
    A = {k: X(v) for k, v in ASA.items()}
    pele(f'AsaOsso.{lado}', [
        [(A['ombro'], 0.13), (A['cotovelo'], 0.09), (A['pulso'], 0.07), (A['d1'], 0.02)],
        [(A['pulso'], 0.06), (A['d2'], 0.02)],
        [(A['pulso'], 0.05), (A['d3'], 0.02)],
    ], 'Escamas', [f'AsaBraco.{lado}', f'AsaAntebraco.{lado}', f'AsaDedo1.{lado}', f'AsaDedo2.{lado}',
                   f'AsaDedo3.{lado}'], subdiv=1)
    # garra do polegar no pulso
    pw = Vector(A['pulso'])
    cone(f'Polegar.{lado}', pw, pw + Vector((0.12 * s, -0.3, 0.12)), 0.05, 'Garras', [f'AsaAntebraco.{lado}'], 5)
    # membrana: bordo de fuga em arcos entre os dedos, presa ao flanco
    def meio(a, b, puxa, alvo):
        m = (Vector(a) + Vector(b)) * 0.5
        return m + (Vector(alvo) - m) * puxa
    flanco = X((0.3, 1.05, 1.75))
    contorno = [A['ombro'], A['cotovelo'], A['pulso'], A['d1'], meio(A['d1'], A['d2'], 0.28, A['pulso']), A['d2'],
                meio(A['d2'], A['d3'], 0.26, A['pulso']), A['d3'], meio(A['d3'], flanco, 0.3, A['cotovelo']), flanco,
                X((0.22, 0.3, 1.95))]
    bm = bmesh.new()
    vs = [bm.verts.new(Vector(p)) for p in contorno]
    f = bm.faces.new(vs if s > 0 else list(reversed(vs)))
    bmesh.ops.triangulate(bm, faces=[f])
    bmesh.ops.subdivide_edges(bm, edges=bm.edges[:], cuts=3, use_grid_fill=True)
    bmesh.ops.triangulate(bm, faces=bm.faces[:])
    # leve curvatura (barriga da vela para baixo)
    for v in bm.verts:
        d = abs(v.co.x) / 4.4
        v.co.z -= 0.18 * math.sin(min(1.0, d) * math.pi) * 0.6
    o = novo_obj(f'Membrana.{lado}', bm)
    sol = o.modifiers.new('s', 'SOLIDIFY')
    sol.thickness = 0.025
    sol.offset = 0
    aplicar_mods(o)
    o.data.materials.append(MAT['Membrana'])
    partes.append((o, [f'AsaBraco.{lado}', f'AsaAntebraco.{lado}', f'AsaDedo1.{lado}', f'AsaDedo2.{lado}',
                       f'AsaDedo3.{lado}', 'Peito', 'Quadril']))
    # chifres de liga curvos para trás e espinhos na bochecha
    cone(f'Chifre.{lado}', X((0.14, -1.95, 3.18)), X((0.34, -1.25, 3.55)), 0.085, 'Chifre', ['Cabeca'], 7,
         curva=(0, 0, 0.12))
    cone(f'ChifreMenor.{lado}', X((0.2, -1.85, 3.05)), X((0.42, -1.45, 3.12)), 0.05, 'Chifre', ['Cabeca'], 6)
    cone(f'Bochecha.{lado}', X((0.2, -2.0, 2.88)), X((0.42, -1.75, 2.82)), 0.04, 'Chifre', ['Cabeca', 'Mandibula'], 5)
    # olhos de reator e narinas
    esfera(f'Olho.{lado}', X((0.17, -2.3, 3.07)), 0.05, 'Olhos', ['Cabeca'], esc=(0.7, 1.4, 0.8))
    for dz in (0.0,):
        cone(f'Dente.{lado}', X((0.06, -2.78, 2.74)), X((0.065, -2.8, 2.62)), 0.02, 'Garras', ['Cabeca'], 4)

# espinhos dorsais com placas de reator entre eles
coluna = [(-1.85, 3.2, 0.1), (-1.6, 2.78, 0.12), (-1.35, 2.42, 0.14), (-1.05, 2.12, 0.17), (-0.6, 2.2, 0.2),
          (-0.1, 2.2, 0.22), (0.4, 2.12, 0.2), (0.95, 1.98, 0.18), (1.5, 1.74, 0.15), (2.1, 1.52, 0.12),
          (2.7, 1.3, 0.1), (3.3, 1.06, 0.08), (3.9, 0.82, 0.06)]


def osso_em(y):
    if y < -1.65: return ['Cabeca', 'Pescoco3']
    if y < -1.3: return ['Pescoco3', 'Pescoco2']
    if y < -0.8: return ['Pescoco2', 'Pescoco1']
    if y < 0.3: return ['Peito', 'Quadril']
    if y < 1.5: return ['Quadril', 'Cauda1']
    if y < 2.4: return ['Cauda1', 'Cauda2']
    if y < 3.25: return ['Cauda2', 'Cauda3']
    return ['Cauda3', 'Cauda4']


for i, (y, z, h) in enumerate(coluna):
    if -0.45 < y < 0.35:
        continue  # a sela fica aqui
    cone(f'Espinho{i}', (0, y, z - 0.08), (0, y + h * 1.4, z + h * 1.6), h * 0.45, 'Chifre', osso_em(y), 5)
    if i + 1 < len(coluna) and not (-0.9 < y < 0.35):
        y2, z2, _ = coluna[i + 1]
        caixa(f'Reator{i}', (0, (y + y2) / 2, (z + z2) / 2 - 0.05), (0.05, abs(y2 - y) * 0.45, 0.06), 'Reator',
              osso_em((y + y2) / 2))
# ponta da cauda: lâmina de liga
cone('LaminaCauda', (0, 4.5, 0.5), (0, 5.15, 0.36), 0.12, 'Garras', ['Cauda5'], 4)

# sela de fibra de carbono com filetes de neon e cinta
caixa('Sela', (0, -0.05, 2.22), (0.56, 0.78, 0.12), 'Sela', ['Peito', 'Quadril'], bisel=0.04)
caixa('SelaEncosto', (0, 0.32, 2.34), (0.46, 0.1, 0.22), 'Sela', ['Quadril'], bisel=0.03)
caixa('SelaPito', (0, -0.42, 2.32), (0.18, 0.1, 0.18), 'Sela', ['Peito'], bisel=0.03)
caixa('SelaNeonL', (0.29, -0.05, 2.22), (0.025, 0.74, 0.03), 'SelaNeon', ['Peito', 'Quadril'])
caixa('SelaNeonR', (-0.29, -0.05, 2.22), (0.025, 0.74, 0.03), 'SelaNeon', ['Peito', 'Quadril'])
pele('Cinta', [[((0.62, -0.1, 2.1), 0.035), ((0.66, -0.1, 1.6), 0.035), ((0.0, -0.1, 1.02), 0.035),
                ((-0.66, -0.1, 1.6), 0.035), ((-0.62, -0.1, 2.1), 0.035)]], 'Sela', ['Peito'], subdiv=0)


# ---------------------------------------------------------------- pesos
def dist_seg(p, a, b):
    ab = b - a
    t = max(0.0, min(1.0, (p - a).dot(ab) / max(ab.length_squared, 1e-9)))
    return (p - (a + ab * t)).length


bones = {b.name: (arm.matrix_world @ b.head_local, arm.matrix_world @ b.tail_local) for b in arm_data.bones}
for o, candidatos in partes:
    for nome in candidatos:
        if nome not in o.vertex_groups:
            o.vertex_groups.new(name=nome)
    for v in o.data.vertices:
        p = o.matrix_world @ v.co
        ds = sorted(((dist_seg(p, *bones[n]), n) for n in candidatos))[:2]
        ws = [(1.0 / (d ** 3 + 1e-4), n) for d, n in ds]
        tot = sum(w for w, _ in ws)
        for w, n in ws:
            if w / tot > 0.02:
                o.vertex_groups[n].add([v.index], w / tot, 'REPLACE')

# junta tudo numa malha e prende ao esqueleto
for o in bpy.context.view_layer.objects:
    o.select_set(o.type == 'MESH')
corpo = bpy.data.objects['Corpo']
bpy.context.view_layer.objects.active = corpo
bpy.ops.object.join()
corpo.name = 'Dragao'
corpo.data.name = 'Dragao'
corpo.parent = arm
mod = corpo.modifiers.new('arm', 'ARMATURE')
mod.object = arm
tris = sum(len(p.vertices) - 2 for p in corpo.data.polygons)
print('DRAGAO triangulos:', tris)

# ---------------------------------------------------------------- animação
REST = {b.name: b.matrix_local.to_quaternion() for b in arm_data.bones}
PB = arm.pose.bones
for pb in PB:
    pb.rotation_mode = 'QUATERNION'


def q(eixo, graus):
    return Quaternion(Vector(eixo).normalized(), math.radians(graus))


def espelho(qt):
    return Quaternion((qt.w, qt.x, -qt.y, -qt.z))


def gira(nome, qarm, quadro):
    """Rotação dada nos eixos do esqueleto (frente -Y, alto +Z) aplicada no osso."""
    r = REST[nome]
    pb = PB[nome]
    pb.rotation_quaternion = r.inverted() @ qarm @ r
    pb.keyframe_insert('rotation_quaternion', frame=quadro)


def lados(base, qarm_L, quadro):
    gira(base + '.L', qarm_L, quadro)
    gira(base + '.R', espelho(qarm_L), quadro)


def move(nome, d, quadro):
    r = REST[nome]
    PB[nome].location = r.inverted() @ Vector(d)
    PB[nome].keyframe_insert('location', frame=quadro)


ASA_DOBRADA = {  # asa recolhida ao longo do flanco
    'AsaBraco': q((1, 0, 0), 78) @ q((0, 1, 0), 62),
    'AsaAntebraco': q((0, 0, 1), -160),
    'AsaDedo1': q((0, 0, 1), 165),
    'AsaDedo2': q((0, 0, 1), 150),
    'AsaDedo3': q((0, 0, 1), 128),
}


def asas_dobradas(quadro, respira=0.0):
    for k, v in ASA_DOBRADA.items():
        extra = q((0, 1, 0), -4 * respira) if k == 'AsaBraco' else Quaternion()
        lados(k, extra @ v, quadro)


def asas_bater(quadro, f, amp=1.0, varre=0.0):
    """f em [0,1): fase da batida (0 = asa no alto)."""
    c = math.cos(2 * math.pi * f)
    sobe = 38 * amp * c          # + = alto
    lados('AsaBraco', q((0, 0, 1), varre) @ q((0, 1, 0), -sobe + 6), quadro)
    lados('AsaAntebraco', q((0, 0, 1), -varre * 0.6) @ q((0, 1, 0), -14 * amp * math.cos(2 * math.pi * (f - 0.08))), quadro)
    for i, k in enumerate(('AsaDedo1', 'AsaDedo2', 'AsaDedo3')):
        lados(k, q((0, 1, 0), -10 * amp * math.cos(2 * math.pi * (f - 0.16 - 0.03 * i))), quadro)


def corpo_neutro(quadro, cauda=0.0, cauda_fase=0.0, pescoco=0.0, ondula=1.0):
    for i in range(1, 6):
        ang = cauda * math.sin(2 * math.pi * cauda_fase - i * 0.7) * (0.5 + i * 0.25)
        gira(f'Cauda{i}', q((0, 0, 1), ang * ondula), quadro)
    gira('Pescoco1', q((1, 0, 0), pescoco), quadro)
    gira('Pescoco2', q((1, 0, 0), -pescoco * 0.4), quadro)
    gira('Pescoco3', q((1, 0, 0), -pescoco * 0.5), quadro)
    gira('Cabeca', Quaternion(), quadro)
    gira('Mandibula', Quaternion(), quadro)


def patas(quadro, fase, amp, joelho):
    # marcha lateral: perna E 0, braço E 0.25, perna D 0.5, braço D 0.75
    for nome, ph in (('Perna.L', 0.0), ('Braco.L', 0.25), ('Perna.R', 0.5), ('Braco.R', 0.75)):
        base, lado = nome.split('.')
        t = 2 * math.pi * (fase + ph)
        a = amp * math.sin(t)                 # + = para trás
        ergue = max(0.0, -math.cos(t))        # na volta (pata no ar)
        sinal = 1 if base == 'Perna' else -1
        gira(f'{base}Sup.{lado}', q((1, 0, 0), a), quadro)
        gira(f'{base}Inf.{lado}', q((1, 0, 0), sinal * joelho * ergue), quadro)
        gira(f'{base}Pe.{lado}', q((1, 0, 0), -a * 0.6 - sinal * joelho * ergue * 0.5), quadro)


def patas_paradas(quadro):
    for base in ('Braco', 'Perna'):
        for lado in ('L', 'R'):
            for seg in ('Sup', 'Inf', 'Pe'):
                gira(f'{base}{seg}.{lado}', Quaternion(), quadro)


def patas_recolhidas(quadro, osc=0.0):
    for lado in ('L', 'R'):
        gira(f'PernaSup.{lado}', q((1, 0, 0), 55 + osc), quadro)
        gira(f'PernaInf.{lado}', q((1, 0, 0), 25), quadro)
        gira(f'PernaPe.{lado}', q((1, 0, 0), 40), quadro)
        gira(f'BracoSup.{lado}', q((1, 0, 0), 35 + osc), quadro)
        gira(f'BracoInf.{lado}', q((1, 0, 0), -70), quadro)
        gira(f'BracoPe.{lado}', q((1, 0, 0), 40), quadro)


def nova_acao(nome):
    a = bpy.data.actions.new(nome)
    arm.animation_data_create()
    arm.animation_data.action = a
    try:
        if a.slots:
            arm.animation_data.action_slot = a.slots[0]
    except Exception:
        pass
    for pb in PB:
        pb.rotation_quaternion = Quaternion()
        pb.location = Vector()
    return a


def fechar(a, n):
    a.use_frame_range = True
    a.frame_start, a.frame_end = 0, n
    a.use_fake_user = True
    arm.animation_data.action = None


acoes = []
# Idle: respira, cauda balança, cabeça olha
a = nova_acao('Idle'); N = 60
for f in range(0, N + 1, 5):
    t = f / N
    s = math.sin(2 * math.pi * t)
    move('Quadril', (0, 0, 0.02 * s), f)
    patas_paradas(f)
    asas_dobradas(f, s)
    corpo_neutro(f, cauda=6, cauda_fase=t, pescoco=4 * s)
    gira('Cabeca', q((0, 0, 1), 10 * math.sin(2 * math.pi * t + 1.0)), f)
fechar(a, N); acoes.append(a)

# Walk
a = nova_acao('Walk'); N = 36
for f in range(0, N + 1, 3):
    t = f / N
    move('Quadril', (0, 0, 0.04 * math.sin(4 * math.pi * t)), f)
    patas(f, t, 24, 45)
    asas_dobradas(f)
    corpo_neutro(f, cauda=7, cauda_fase=t, pescoco=3 * math.sin(4 * math.pi * t))
fechar(a, N); acoes.append(a)

# Run: passada longa, asas meio abertas
a = nova_acao('Run'); N = 20
for f in range(0, N + 1, 2):
    t = f / N
    move('Quadril', (0, 0, 0.09 * math.sin(4 * math.pi * t)), f)
    patas(f, t, 38, 60)
    for k, v in ASA_DOBRADA.items():
        lados(k, Quaternion().slerp(v, 0.8), f)
    corpo_neutro(f, cauda=5, cauda_fase=t, pescoco=-6 + 4 * math.sin(4 * math.pi * t))
fechar(a, N); acoes.append(a)

# Fly: batida lenta, patas recolhidas, cauda de leme
a = nova_acao('Fly'); N = 36
for f in range(0, N + 1, 2):
    t = f / N
    move('Quadril', (0, 0, -0.12 * math.cos(2 * math.pi * (t - 0.25))), f)
    patas_recolhidas(f, 4 * math.sin(2 * math.pi * t))
    asas_bater(f, t, 1.0)
    corpo_neutro(f, cauda=4, cauda_fase=t, pescoco=-10, ondula=0.6)
    for i in range(1, 6):
        gira(f'Cauda{i}', q((1, 0, 0), -3 - 1.5 * math.sin(2 * math.pi * t - i * 0.5)), f)
fechar(a, N); acoes.append(a)

# Fly_Fast: batida rápida com asas mais varridas, pescoço esticado
a = nova_acao('Fly_Fast'); N = 20
for f in range(0, N + 1, 1):
    t = f / N
    move('Quadril', (0, 0, -0.08 * math.cos(2 * math.pi * (t - 0.25))), f)
    patas_recolhidas(f, 2 * math.sin(2 * math.pi * t))
    asas_bater(f, t, 1.15, varre=22)
    corpo_neutro(f, cauda=2, cauda_fase=t, pescoco=-18, ondula=0.4)
    for i in range(1, 6):
        gira(f'Cauda{i}', q((1, 0, 0), -4), f)
fechar(a, N); acoes.append(a)

# cada ação vira uma faixa NLA para o exportador gerar um clipe por ação
arm.animation_data_create()
for a in acoes:
    tr = arm.animation_data.nla_tracks.new()
    tr.name = a.name
    st = tr.strips.new(a.name, 0, a)
    st.name = a.name
    tr.mute = True

os.makedirs(os.path.dirname(os.path.abspath(OUT)), exist_ok=True)
bpy.ops.export_scene.gltf(
    filepath=OUT, export_format='GLB', export_yup=True, export_apply=False, export_animations=True,
    export_animation_mode='ACTIONS', export_force_sampling=True, export_frame_step=1, export_skins=True,
    export_def_bones=False, export_rest_position_armature=True, export_anim_single_armature=True,
    export_materials='EXPORT', export_vertex_color='NONE', export_extras=False)
print('DRAGAO exportado:', OUT)
