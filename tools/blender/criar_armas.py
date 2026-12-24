"""Gera os modelos das armas empunháveis (assets/models/weapons/*.glb).

Convenção (lida pelo CharacterRenderer): o centro do punho fechado fica na
origem, a lâmina (ou o cabo longo) sobe em +Z do Blender (+Y no glTF) e o fio,
a cabeça do martelo ou o cano apontam para -Y do Blender (+Z no glTF). Metros.

blender -b --factory-startup --python tools/blender/criar_armas.py -- <pasta_saida>
"""
import bpy, bmesh, sys, math, os
from mathutils import Vector

OUT = sys.argv[sys.argv.index('--') + 1] if '--' in sys.argv else 'assets/models/weapons'
os.makedirs(OUT, exist_ok=True)


def limpar():
    bpy.ops.object.select_all(action='SELECT')
    bpy.ops.object.delete()
    for col in (bpy.data.meshes, bpy.data.materials, bpy.data.curves):
        for b in list(col):
            col.remove(b)


def material(nome, cor, metal=0.0, rug=0.5, emissao=0.0):
    m = bpy.data.materials.get(nome) or bpy.data.materials.new(nome)
    m.use_nodes = True
    p = m.node_tree.nodes.get('Principled BSDF')
    p.inputs['Base Color'].default_value = (*cor, 1.0)
    p.inputs['Metallic'].default_value = metal
    p.inputs['Roughness'].default_value = rug
    if emissao > 0:
        p.inputs['Emission Color'].default_value = (*cor, 1.0)
        p.inputs['Emission Strength'].default_value = emissao
    return m


def objeto(nome, bm, mat, bevel=0.0, suave=True):
    me = bpy.data.meshes.new(nome)
    bm.to_mesh(me)
    bm.free()
    o = bpy.data.objects.new(nome, me)
    bpy.context.collection.objects.link(o)
    me.materials.append(mat)
    if suave:
        for f in me.polygons:
            f.use_smooth = True
    if bevel > 0:
        b = o.modifiers.new('bevel', 'BEVEL')
        b.width = bevel
        b.segments = 2
        b.limit_method = 'ANGLE'
        b.angle_limit = math.radians(35)
        o.modifiers.new('normais', 'WEIGHTED_NORMAL')
    return o


def secoes(estacoes, fechar_ponta=True):
    """Sólido a partir de seções em z. Cada estação: (z, [(x, y), ...]) com o
    mesmo número de pontos; a última pode ser uma ponta (um ponto)."""
    bm = bmesh.new()
    aneis = []
    for z, pts in estacoes:
        aneis.append([bm.verts.new((x, y, z)) for x, y in pts])
    for a, b in zip(aneis, aneis[1:]):
        if len(b) == 1:
            for i in range(len(a)):
                bm.faces.new((a[i], a[(i + 1) % len(a)], b[0]))
        else:
            for i in range(len(a)):
                bm.faces.new((a[i], a[(i + 1) % len(a)], b[(i + 1) % len(b)], b[i]))
    if len(aneis[0]) > 2:
        bm.faces.new(list(reversed(aneis[0])))
    if fechar_ponta and len(aneis[-1]) > 2:
        bm.faces.new(aneis[-1])
    bmesh.ops.recalc_face_normals(bm, faces=bm.faces)
    return bm


def lamina(z0, z1, largura, espessura, ponta=0.12, curva=0.0, um_fio=False, n=10):
    """Lâmina losangular (fio em -Y, costas em +Y) afinando para a ponta."""
    est = []
    for i in range(n + 1):
        t = i / n
        z = z0 + (z1 - z0 - ponta) * t
        w = largura * (1.0 - 0.12 * t)
        e = espessura * (1.0 - 0.3 * t)
        off = curva * t * t
        costas = w * (0.5 if not um_fio else 0.5)
        if um_fio:  # costas grossas e chatas, fio fino
            pts = [(0.0, -w * 0.5 + off), (e * 0.5, -w * 0.1 + off), (e * 0.5, costas + off), (-e * 0.5, costas + off), (-e * 0.5, -w * 0.1 + off)]
        else:
            pts = [(0.0, -w * 0.5 + off), (e * 0.5, 0.0 + off), (0.0, w * 0.5 + off), (-e * 0.5, 0.0 + off)]
        est.append((z, pts))
    off = curva
    est.append((z1, [(0.0, -largura * 0.2 + off)]))
    return secoes(est)


def cilindro(z0, z1, r0, r1=None, lados=16, cx=0.0, cy=0.0):
    r1 = r0 if r1 is None else r1
    pts = lambda r: [(cx + r * math.cos(2 * math.pi * i / lados), cy + r * math.sin(2 * math.pi * i / lados)) for i in range(lados)]
    return secoes([(z0, pts(r0)), (z1, pts(r1))])


def caixa(cx, cy, cz, sx, sy, sz):
    bm = bmesh.new()
    bmesh.ops.create_cube(bm, size=1.0)
    for v in bm.verts:
        v.co = Vector((cx + v.co.x * sx, cy + v.co.y * sy, cz + v.co.z * sz))
    return bm


def faixa_neon(z0, z1, y, largura, x, nome, mat, curva=0.0, n=8):
    """Filete luminoso sobre a face da lâmina (dos dois lados)."""
    for lado in (1, -1):
        bm = bmesh.new()
        prev = None
        for i in range(n + 1):
            t = i / n
            z = z0 + (z1 - z0) * t
            off = curva * ((z - z0) / max(1e-4, z1 - z0)) ** 2
            a = bm.verts.new((x * lado, y - largura * 0.5 + off, z))
            b = bm.verts.new((x * lado, y + largura * 0.5 + off, z))
            if prev:
                bm.faces.new((prev[0], prev[1], b, a) if lado > 0 else (prev[0], a, b, prev[1]))
            prev = (a, b)
        objeto(f'{nome}_{lado}', bm, mat, suave=False)


def cabo(z0, z1, raio, mat_cabo, mat_anel, aneis=5):
    objeto('cabo', cilindro(z0, z1, raio, raio * 0.95, 14), mat_cabo, bevel=0.002)
    for i in range(aneis):
        z = z0 + (z1 - z0) * (i + 0.5) / aneis
        objeto(f'anel{i}', cilindro(z - 0.003, z + 0.003, raio * 1.12, lados=14), mat_anel, bevel=0.001)


def exportar(nome):
    for o in bpy.context.scene.objects:
        o.select_set(True)
    bpy.context.view_layer.objects.active = bpy.context.scene.objects[0]
    bpy.ops.object.join()
    path = os.path.join(OUT, nome + '.glb')
    bpy.ops.export_scene.gltf(filepath=path, export_format='GLB', export_apply=True, use_selection=True,
                              export_yup=True, export_materials='EXPORT', export_animations=False)
    print('arma:', path)


aco = lambda: material('Aco', (0.62, 0.64, 0.7), metal=0.95, rug=0.28)
aco_escuro = lambda: material('AcoEscuro', (0.12, 0.12, 0.14), metal=0.9, rug=0.35)
couro = lambda: material('Couro', (0.08, 0.06, 0.05), rug=0.8)
cromo = lambda: material('Cromo', (0.8, 0.82, 0.86), metal=1.0, rug=0.15)


def espada(nome, neon, larg=0.05, comp=0.86, curva=0.0, um_fio=False, aco_mat=None, guarda='cruz'):
    limpar()
    lam = aco_mat() if aco_mat else aco()
    luz = material('Neon_' + nome, neon, rug=0.3, emissao=6.0)
    objeto('lamina', lamina(0.085, comp, larg, 0.009, curva=curva, um_fio=um_fio), lam, bevel=0.0015)
    if not um_fio:
        faixa_neon(0.12, comp - 0.14, 0.0, 0.006, 0.0042, 'neon', luz, curva=curva)
    else:
        faixa_neon(0.1, comp - 0.12, larg * 0.32, 0.004, 0.0045, 'neon', luz, curva=curva)
    if guarda == 'cruz':
        objeto('guarda', caixa(0, 0, 0.074, 0.022, 0.2, 0.018), aco_escuro(), bevel=0.004)
        objeto('guarda_luz', caixa(0, 0, 0.074, 0.024, 0.06, 0.006), luz, bevel=0.001)
    else:  # tsuba
        objeto('tsuba', cilindro(0.068, 0.08, 0.042, lados=24), aco_escuro(), bevel=0.003)
    cabo(-0.075, 0.066, 0.0155, couro(), luz if guarda == 'cruz' else aco_escuro(), aneis=4)
    objeto('pomo', cilindro(-0.1, -0.075, 0.02, 0.016, 16), aco_escuro(), bevel=0.004)
    objeto('pomo_luz', cilindro(-0.105, -0.099, 0.012, lados=16), luz)
    exportar(nome)


def faca():
    limpar()
    luz = material('Plasma', (1.0, 0.35, 0.15), emissao=8.0)
    objeto('lamina', lamina(0.06, 0.3, 0.036, 0.007, ponta=0.06, n=6), aco_escuro(), bevel=0.001)
    faixa_neon(0.075, 0.25, -0.014, 0.006, 0.0036, 'plasma', luz)
    objeto('guarda', caixa(0, 0, 0.054, 0.02, 0.07, 0.012), cromo(), bevel=0.003)
    cabo(-0.06, 0.048, 0.0145, couro(), luz, aneis=3)
    objeto('pomo', cilindro(-0.075, -0.06, 0.016, 0.012), cromo(), bevel=0.003)
    exportar('faca_plasma')


def martelo():
    limpar()
    runa = material('Runa', (1.0, 0.55, 0.1), emissao=7.0)
    cabo(-0.12, 0.5, 0.017, couro(), aco_escuro(), aneis=6)
    objeto('haste_topo', cilindro(0.5, 0.56, 0.02), aco_escuro(), bevel=0.003)
    objeto('cabeca', caixa(0, 0.0, 0.62, 0.11, 0.22, 0.12), aco(), bevel=0.012)
    objeto('face', cilindro(-0.112, -0.13, 0.055, lados=20, cx=0.0, cy=0.0), aco_escuro(), bevel=0.004)
    bpy.context.scene.objects['face'].rotation_euler = (math.radians(-90), 0, 0)
    bpy.context.scene.objects['face'].location = (0, 0, 0.62)
    for i, z in enumerate((0.585, 0.655)):
        objeto(f'runa{i}', caixa(0, 0, z, 0.114, 0.16, 0.008), runa, bevel=0.001)
    objeto('pomo', cilindro(-0.15, -0.12, 0.024, 0.02), aco_escuro(), bevel=0.004)
    exportar('martelo_runico')


def machado():
    limpar()
    ferrugem = material('Ferrugem', (0.45, 0.22, 0.1), metal=0.6, rug=0.7)
    luz = material('Faisca', (1.0, 0.5, 0.15), emissao=5.0)
    cabo(-0.12, 0.56, 0.016, couro(), ferrugem, aneis=5)
    # Lâmina em meia-lua presa no topo, para o lado do fio (-Y).
    est = []
    for i in range(9):
        t = i / 8
        z = 0.44 + 0.22 * t
        fora = -0.07 - 0.12 * math.sin(math.pi * t)
        est.append((z, [(0.0, fora), (0.008, -0.02), (0.008, 0.02), (-0.008, 0.02), (-0.008, -0.02)]))
    objeto('lamina', secoes(est), aco(), bevel=0.0015)
    objeto('olho', caixa(0, 0, 0.55, 0.045, 0.06, 0.16), ferrugem, bevel=0.006)
    objeto('espigao', lamina(0.0, 0.1, 0.03, 0.012, ponta=0.05, n=3), ferrugem, bevel=0.001)
    sp = bpy.context.scene.objects['espigao']
    sp.rotation_euler = (math.radians(-90), 0, 0)
    sp.location = (0, 0.03, 0.55)
    faixa_neon(0.46, 0.64, -0.17, 0.004, 0.0085, 'fio', luz)
    exportar('machado_ferrugem')


def pistola():
    limpar()
    luz = material('Pulso', (0.0, 0.9, 1.0), emissao=7.0)
    corpo = material('Polimero', (0.06, 0.07, 0.09), metal=0.3, rug=0.5)
    # cabo inclinado (na mão) e o ferrolho para a frente (-Y)
    objeto('cabo', caixa(0, 0.012, 0.0, 0.03, 0.034, 0.12), corpo, bevel=0.006)
    bpy.context.scene.objects['cabo'].rotation_euler = (math.radians(-12), 0, 0)
    objeto('ferrolho', caixa(0, -0.045, 0.082, 0.032, 0.21, 0.04), cromo(), bevel=0.005)
    objeto('cano', cilindro(0, 0.05, 0.009, lados=14), aco_escuro(), bevel=0.001)
    c = bpy.context.scene.objects['cano']
    c.rotation_euler = (math.radians(90), 0, 0)
    c.location = (0, -0.15, 0.082)
    objeto('guarda_mato', caixa(0, -0.035, 0.045, 0.01, 0.05, 0.006), corpo, bevel=0.002)
    objeto('celula', caixa(0, -0.03, 0.104, 0.034, 0.1, 0.006), luz, bevel=0.001)
    objeto('mira', caixa(0, 0.05, 0.106, 0.006, 0.012, 0.01), luz)
    exportar('pistola_neon')


def arco():
    limpar()
    fibra = material('Fibra', (0.1, 0.3, 0.22), metal=0.4, rug=0.35)
    luz = material('Luz', (0.45, 1.0, 0.65), emissao=6.0)
    # Braços do arco curvando para a frente (-Y), simétricos em z.
    est = []
    n = 14
    for i in range(n + 1):
        t = i / n * 2 - 1  # -1..1
        z = 0.62 * t
        y = -0.12 * (1 - t * t) + 0.04 * t ** 4
        r = 0.016 * (1 - 0.6 * abs(t)) + 0.004
        est.append((z, [(r * math.cos(a), y + r * 0.6 * math.sin(a)) for a in [2 * math.pi * k / 8 for k in range(8)]]))
    objeto('bracos', secoes(est), fibra, bevel=0.0)
    faixa = bmesh.new()
    prev = None
    for i in range(n + 1):
        t = i / n * 2 - 1
        z = 0.6 * t
        y = -0.12 * (1 - t * t) + 0.04 * t ** 4 - 0.012
        a = faixa.verts.new((-0.003, y, z))
        b = faixa.verts.new((0.003, y, z))
        if prev:
            faixa.faces.new((prev[0], prev[1], b, a))
        prev = (a, b)
    objeto('luz', faixa, luz, suave=False)
    objeto('empunhadura', cilindro(-0.06, 0.06, 0.02, 0.02, 12, cy=-0.12), couro(), bevel=0.002)
    # A corda (de z = -0.6 a 0.6, em y = 0.04) é desenhada pelo jogo, que a puxa no tiro (#124).
    exportar('arco_optico')


espada('espada_neon', (0.0, 0.9, 1.0))
espada('espada_sucata', (0.9, 0.45, 0.15), larg=0.062, comp=0.8,
       aco_mat=lambda: material('Sucata', (0.42, 0.3, 0.22), metal=0.7, rug=0.65))
espada('katana_mono', (1.0, 0.18, 0.75), larg=0.034, comp=0.98, curva=0.045, um_fio=True, guarda='tsuba')
espada('sabre_runico', (0.62, 0.3, 1.0), larg=0.042, comp=0.9, curva=0.03, um_fio=True)
espada('lamina_eclipse', (1.0, 0.72, 0.2), larg=0.036, comp=1.0, curva=0.05, um_fio=True, guarda='tsuba',
       aco_mat=lambda: material('Eclipse', (0.03, 0.03, 0.04), metal=0.9, rug=0.2))
faca()
martelo()
machado()
pistola()
arco()
