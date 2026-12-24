"""Refina as montarias de base (issue: visual do hipogrifo, cavalo e raptor).

Os .glb originais (Polyworld, CC0) ficam em tools/blender/fontes/ e têm malhas
de pouquíssimos polígonos com normais facetadas, o que dá o visual de blocos.
Este script:
  * horse.glb / riding_lizard.glb: solda os vértices duplicados, aplica
    subdivisão Catmull-Clark (o peso dos ossos é interpolado) e sombreamento
    suave, mantendo esqueleto, nomes das malhas (campo `pecas`) e clipes;
    ganham também um clipe Idle_Loop (respiração, cabeça e cauda); o cavalo
    ganha as marchas de MARCHAS (passo, trote, meio galope e galope) e o
    raptor, a corrida Run_Loop;
  * hippogriff.glb: parte do cavalo refinado, troca a cabeça equina por uma
    cabeça de águia (bico curvo, olhos de rapina, tufos), põe colar de penas
    no pescoço, garras de águia nas patas dianteiras, cauda de penas e
    um clipe Fly_Loop com as patas recolhidas.

python -m pip install bpy
python -I tools/blender/refinar_montarias.py -- [pasta_saida]   (padrão assets/models/mounts)
"""
import bpy, bmesh, sys, math, os
from mathutils import Vector, Matrix, Quaternion

RAIZ = os.path.dirname(os.path.dirname(os.path.dirname(os.path.abspath(__file__))))
FONTES = os.path.join(RAIZ, 'tools', 'blender', 'fontes')
SAIDA = sys.argv[sys.argv.index('--') + 1] if '--' in sys.argv and len(sys.argv) > sys.argv.index('--') + 1 \
    else os.path.join(RAIZ, 'assets', 'models', 'mounts')
FPS = 30


# ------------------------------------------------------------------ utilidades
def limpar():
    bpy.ops.wm.read_factory_settings(use_empty=True)
    bpy.context.scene.render.fps = FPS


def importar(nome):
    bpy.ops.import_scene.gltf(filepath=os.path.join(FONTES, nome))
    for o in list(bpy.data.objects):
        if o.type == 'MESH' and o.parent is None and not o.vertex_groups:
            bpy.data.objects.remove(o)  # sobra do importador
    arm = next(o for o in bpy.data.objects if o.type == 'ARMATURE')
    return arm


def ativar(o):
    bpy.context.view_layer.objects.active = o
    for ob in bpy.context.view_layer.objects:
        ob.select_set(ob == o)


def refinar(o, niveis, solda=2e-4, ajuste=3):
    """Solda costuras, sombreia liso e aplica subdivisão antes do Armature.

    A subdivisão Catmull-Clark encolhe a malha (pernas e crina afinam). Antes
    de aplicar, a gaiola é ajustada (`ajuste` iterações) para que a superfície
    subdividida passe pelos vértices originais, preservando o volume."""
    me = o.data
    bm = bmesh.new()
    bm.from_mesh(me)
    bmesh.ops.remove_doubles(bm, verts=bm.verts[:], dist=solda)
    bm.to_mesh(me)
    bm.free()
    for p in me.polygons:
        p.use_smooth = True
    if niveis <= 0:
        me.update()
        return
    for m in o.modifiers:
        m.show_viewport = False
    sub = o.modifiers.new('sub', 'SUBSURF')
    sub.levels = sub.render_levels = niveis
    sub.uv_smooth = 'PRESERVE_CORNERS'
    alvo = [v.co.copy() for v in me.vertices]
    n = len(alvo)
    for _ in range(ajuste):
        dg = bpy.context.evaluated_depsgraph_get()
        ev = o.evaluated_get(dg).data
        if len(ev.vertices) < n:
            break
        # a subdivisão mantém os vértices originais primeiro, na mesma ordem
        for i in range(n):
            me.vertices[i].co += alvo[i] - ev.vertices[i].co
        me.update()
    for m in o.modifiers:
        m.show_viewport = True
    with bpy.context.temp_override(object=o, active_object=o):
        bpy.ops.object.modifier_move_to_index(modifier=sub.name, index=0)
        bpy.ops.object.modifier_apply(modifier=sub.name)
    me.update()


def niveis_por_nome(nome, regras, padrao):
    n = nome.lower()
    for trecho, nv in regras:
        if trecho in n:
            return nv
    return padrao


def refinar_tudo(regras, padrao=1, sem_ajuste=()):
    for o in [x for x in bpy.data.objects if x.type == 'MESH']:
        plano = any(t in o.name.lower() for t in sem_ajuste)  # peças finas: sem ajuste de volume
        refinar(o, niveis_por_nome(o.name, regras, padrao), ajuste=0 if plano else 3)


def exportar(arm, caminho):
    # cada ação vira uma faixa NLA, para o exportador gerar um clipe por ação
    ad = arm.animation_data or arm.animation_data_create()
    ad.action = None
    for tr in list(ad.nla_tracks):
        ad.nla_tracks.remove(tr)
    for a in bpy.data.actions:
        tr = ad.nla_tracks.new()
        tr.name = a.name
        st = tr.strips.new(a.name, int(a.frame_range[0]), a)
        st.name = a.name
        tr.mute = True
    os.makedirs(os.path.dirname(os.path.abspath(caminho)), exist_ok=True)
    bpy.ops.export_scene.gltf(
        filepath=caminho, export_format='GLB', export_yup=True, export_apply=False, export_animations=True,
        export_animation_mode='ACTIONS', export_force_sampling=True, export_frame_step=1, export_skins=True,
        export_def_bones=False, export_rest_position_armature=True, export_anim_single_armature=True,
        export_materials='EXPORT', export_extras=False)
    print('exportado:', caminho)


# ------------------------------------------------------------------ animação
def q(eixo, graus):
    return Quaternion(Vector(eixo), math.radians(graus))


def nova_acao(arm, nome):
    a = bpy.data.actions.new(nome)
    a.use_fake_user = True
    arm.animation_data_create()
    arm.animation_data.action = a
    for pb in arm.pose.bones:
        pb.rotation_mode = 'QUATERNION'
    return a


ASAS_DOBRADAS = False  # True: clipes novos já mantêm as asas dobradas (hipogrifo)


def pose(arm, quadro, rot=None, loc=None):
    """rot: {osso: Quaternion (relativo ao repouso)}; ossos ausentes = repouso."""
    rot = dict(rot or {})
    if ASAS_DOBRADAS:
        for k, v in poses_asas(arm, dobra=1.0).items():
            rot.setdefault(k, v)
    loc = loc or {}
    for pb in arm.pose.bones:
        pb.rotation_quaternion = rot.get(pb.name, Quaternion())
        pb.location = loc.get(pb.name, Vector())
        pb.keyframe_insert('rotation_quaternion', frame=quadro)
        pb.keyframe_insert('location', frame=quadro)


def eixo_lateral(arm, osso):
    """Eixo X local do osso (rotação em torno dele = balanço para frente/trás)."""
    return (1, 0, 0)


def acao_idle(arm, nome='Idle_Loop', n=60, pescoco='Neck', cabeca='Head', cauda=('TailBase', 'TailMid')):
    nova_acao(arm, nome)
    for k in range(0, n + 1, 5):
        f = 2 * math.pi * k / n
        rot = {
            'Chest': q((1, 0, 0), 1.2 * math.sin(f)),
            pescoco: q((1, 0, 0), 3.0 * math.sin(f + 0.6)),
            cabeca: q((1, 0, 0), 4.0 * math.sin(f + 1.2)) @ q((0, 0, 1), 3.0 * math.sin(f * 0.5)),
        }
        for i, c in enumerate(cauda):
            rot[c] = q((0, 0, 1), 6.0 * math.sin(f * 2 + i * 0.8))
        pose(arm, k + 1, rot, {'Hips': Vector((0, 0.006 * math.sin(f), 0))})
    return bpy.data.actions[nome]


# ------------------------------------------------------------------ marchas
# Marchas do cavalo por cinemática inversa: cada casco segue um caminho (apoio
# reto no chão, balanço em arco) e a perna é resolvida para alcançá-lo.
# contato: fase em que cada casco toca o chão; apoio: fração do ciclo no chão;
# passada: quanto o casco recua durante o apoio (m do modelo); tempo em quadros.
# velocidade natural (m/s do modelo) = passada / (apoio * quadros / FPS).
MARCHAS = {
    'Walk_Stride': dict(quadros=32, apoio=0.62, passada=0.78, ergue=0.20, base=-0.045, sobe=0.012, fase_sobe=0.0, vezes=2,
                        arfa=0.8, fase_arfa=0.1, dobra=0.5, pescoco=4, nod=4, cauda=4,
                        contato={'HL': 0.0, 'FL': 0.25, 'HR': 0.5, 'FR': 0.75}),
    'Trot_Stride': dict(quadros=20, apoio=0.40, passada=0.92, ergue=0.32, base=-0.065, sobe=0.035, fase_sobe=0.45, vezes=2,
                        arfa=0.6, fase_arfa=0.0, dobra=0.5, pescoco=2, nod=1.5, cauda=18,
                        contato={'HL': 0.0, 'FR': 0.0, 'HR': 0.5, 'FL': 0.5}),
    # três tempos: posterior externo; diagonal; anterior da mão. Depois, suspensão
    'Canter_Loop': dict(quadros=17, apoio=0.25, passada=1.15, ergue=0.42, base=-0.10, sobe=0.055, fase_sobe=0.88, vezes=1,
                        arfa=6.0, fase_arfa=0.10, dobra=6.0, pescoco=9, nod=6, cauda=32,
                        contato={'HR': 0.0, 'HL': 0.20, 'FR': 0.24, 'FL': 0.46}),
    # quatro tempos: posteriores, anteriores e suspensão com as patas recolhidas
    'Gallop_Loop': dict(quadros=14, apoio=0.20, passada=1.28, ergue=0.50, base=-0.13, sobe=0.065, fase_sobe=0.87, vezes=1,
                        arfa=7.0, fase_arfa=0.08, dobra=10.0, pescoco=23, nod=8, cauda=52,
                        contato={'HR': 0.0, 'HL': 0.11, 'FR': 0.33, 'FL': 0.46}),
}


def _spline(pts, s):
    """Catmull-Rom não uniforme (Hermite) por [(s, y, z)]; tangentes por diferenças."""
    i = 1
    while i < len(pts) - 3 and s > pts[i + 1][0]:
        i += 1
    a, b, c, d = pts[i - 1], pts[i], pts[i + 1], pts[i + 2]
    h = c[0] - b[0]
    t = (s - b[0]) / h
    res = []
    for k in (1, 2):
        m0 = (c[k] - a[k]) / (c[0] - a[0]) * h
        m1 = (d[k] - b[k]) / (d[0] - b[0]) * h
        res.append((2 * t**3 - 3 * t**2 + 1) * b[k] + (t**3 - 2 * t**2 + t) * m0 +
                   (-2 * t**3 + 3 * t**2) * c[k] + (t**3 - t**2) * m1)
    return res


def caminho_casco(p, m, frente):
    """(y relativo à articulação de cima, altura, ângulo do casco) na fase p desde o contato."""
    meia, ap, e = m['passada'] / 2, m['apoio'], m['ergue']
    centro = 0.02 if frente else -0.06
    if p < ap:
        t = p / ap
        rola = max(0.0, (t - 0.65) / 0.35)  # o casco rola na ponta antes de sair
        return centro - meia + 2 * meia * t, -0.02 * math.sin(math.pi * t) + 0.05 * rola**2, 35 * rola**2
    s = (p - ap) / (1 - ap)
    pts = [(-0.20, meia * 0.6, 0.0), (0.0, meia, 0.05), (0.22, meia * 0.86, e * (0.75 if frente else 0.85)),
           (0.48, meia * 0.02, e), (0.72, -meia * 0.86, e * (0.72 if frente else 0.50)), (0.90, -meia * 1.12, e * 0.24),
           (1.0, -meia, 0.0), (1.15, -meia * 0.7, 0.0)]
    y, z = _spline(pts, s)
    # o casco dobra para trás no recolhimento e abre para pousar
    ang = 35 + 45 * math.sin(math.pi * min(1.0, s / 0.75)) if s < 0.375 else 80 * max(0.0, 1 - (s - 0.375) / 0.5)
    return centro + y, max(z, 0.0), ang * min(1.0, e / 0.4)


def _rx(graus):
    return Matrix.Rotation(math.radians(graus), 4, 'X')


def _em_torno(pivo, rot):
    return Matrix.Translation(pivo) @ rot @ Matrix.Translation(-Vector(pivo))


def resolver_perna(topo, juntas, alvo, sinais):
    """Dobra a perna (juntas em repouso) por um único ângulo até a distância certa
    e a aponta para o alvo. Devolve as novas juntas e o ângulo (graus, eixo X) de cada osso."""
    segs = [juntas[i + 1] - juntas[i] for i in range(len(juntas) - 1)]

    def cadeia(phi):
        pts, ang, angs = [Vector((0, 0, 0))], 0.0, []
        for i, sg in enumerate(segs):
            ang += sinais[i] * phi
            angs.append(ang)
            pts.append(pts[-1] + _rx(ang).to_3x3() @ sg)
        return pts, angs

    alvo_v = alvo - topo
    lo, hi = -12.0, 120.0
    for _ in range(40):  # distância cai conforme a perna dobra
        meio = (lo + hi) / 2
        if cadeia(meio)[0][-1].length > alvo_v.length:
            lo = meio
        else:
            hi = meio
    pts, angs = cadeia((lo + hi) / 2)
    f = pts[-1]
    gira = math.degrees(math.atan2(alvo_v.z, alvo_v.y) - math.atan2(f.z, f.y))
    gira = (gira + 180) % 360 - 180
    r = _rx(gira).to_3x3()
    return [topo + r @ p for p in pts], [a + gira for a in angs]


def aplicar_deltas(arm, quadro, deltas):
    """deltas: {osso: matriz do mundo que leva o osso do repouso à pose}. Filho sem delta segue o pai."""
    final = {}
    for b in arm.data.bones:  # a ordem já traz o pai antes do filho
        base = (final[b.parent.name] @ b.parent.matrix_local.inverted() @ b.matrix_local) if b.parent else b.matrix_local
        final[b.name] = deltas[b.name] @ b.matrix_local if b.name in deltas else base.copy()
        local = base.inverted() @ final[b.name]
        pb = arm.pose.bones[b.name]
        qn = local.to_quaternion()
        if pb.rotation_quaternion.dot(qn) < 0:
            qn.negate()
        pb.rotation_quaternion = qn
        pb.location = local.to_translation()
        pb.keyframe_insert('rotation_quaternion', frame=quadro)
        pb.keyframe_insert('location', frame=quadro)


def acao_marcha(arm, nome):
    m = MARCHAS[nome]
    nova_acao(arm, nome)
    cab = {b.name: b.head_local.copy() for b in arm.data.bones}
    n = m['quadros']

    def onda(p, fase, vezes=1):
        return math.cos(2 * math.pi * (p - fase) * vezes)

    for k in range(n + 1):
        p = k / n
        # corpo: sobe na suspensão, desce no apoio; arfa (frente alta quando os posteriores pousam)
        altura = m['base'] + m['sobe'] * onda(p, m['fase_sobe'], m['vezes'])
        arfa = -m['arfa'] * onda(p, m['fase_arfa'], m['vezes'])
        corpo = Matrix.Translation((0, 0, altura)) @ _em_torno((0, 0.05, 1.25), _rx(arfa))
        # lombo: a garupa se recolhe na suspensão e se abre no impulso dos posteriores
        lombo = -m['dobra'] * onda(p, 0.93, m['vezes'])
        D = {'Hips': corpo @ _em_torno(cab['Hips'], _rx(lombo)), 'Chest': corpo}
        # pescoço estica quando a frente desce; a cabeça quase não gira
        nod = onda(p, m['fase_arfa'] + 0.5 / m['vezes'], m['vezes'])
        base_p = corpo @ cab['Neck']
        D['Neck'] = Matrix.Translation(base_p) @ _rx(m['pescoco'] + m['nod'] * nod) @ Matrix.Translation(-cab['Neck'])
        base_c = D['Neck'] @ cab['Head']
        D['Head'] = Matrix.Translation(base_c) @ _rx(m['pescoco'] * 0.15 + m['nod'] * 0.45 * onda(p, m['fase_arfa'] + 0.6 / m['vezes'], m['vezes'])) \
            @ Matrix.Translation(-cab['Head'])
        # cauda ao vento, com a onda correndo até a ponta
        ant = D['Hips']
        for i, c in enumerate(('TailBase', 'TailMid', 'TailTip')):
            ponto = ant @ cab[c]
            ang = m['cauda'] * (1.0 + 0.10 * i) + (3 + m['cauda'] * 0.14) * onda(p, 0.15 + 0.16 * i, m['vezes'])
            D[c] = Matrix.Translation(ponto) @ _rx(ang) @ Matrix.Translation(-cab[c])
            ant = D[c]
        for perna, contato in m['contato'].items():
            frente, suf = perna[0] == 'F', perna[1]
            nomes = ['ForeUpper.', 'ForeLower.', 'ForeHoof.'] if frente else \
                ['HindUpper.', 'HindLower.', 'HindCannon.', 'HindHoof.']
            nomes = [x + suf for x in nomes]
            juntas = [cab[x] for x in nomes]
            y, z, casco = caminho_casco((p - contato) % 1.0, m, frente)
            topo = D['Chest' if frente else 'Hips'] @ juntas[0]
            alvo = Vector((juntas[-1].x, juntas[0].y + y, juntas[-1].z + z))
            # a escápula (e o quadril) desliza um pouco quando a perna não alcança o chão
            alcance = sum((juntas[i + 1] - juntas[i]).length for i in range(len(juntas) - 1)) * 0.995
            falta = (alvo - topo).length - alcance
            if falta > 0:
                topo = topo + (alvo - topo).normalized() * min(falta, 0.12)
            pts, angs = resolver_perna(topo, juntas, alvo, [0, 1] if frente else [0, 1, -1.15])
            for i, nm in enumerate(nomes[:-1]):
                D[nm] = Matrix.Translation(pts[i]) @ _rx(angs[i]) @ Matrix.Translation(-juntas[i])
            D[nomes[-1]] = Matrix.Translation(pts[-1]) @ _rx(casco) @ Matrix.Translation(-juntas[-1])
        aplicar_deltas(arm, k, D)  # começa no quadro 0 para o ciclo fechar sem engasgo
    return bpy.data.actions[nome]


# Raptor: corrida em diagonal com o corpo serpenteando, como lagarto de verdade.
CORRIDA_LAGARTO = dict(quadros=14, apoio=0.24, passada=1.25, ergue=0.34, base=-0.05, sobe=0.045)


def _dois_ossos(topo, juntas, alvo):
    """IK de dois ossos em 3D; o joelho fica no plano do repouso (patas abertas)."""
    a, b = (juntas[1] - juntas[0]).length, (juntas[2] - juntas[1]).length
    v = alvo - topo
    d = max(abs(a - b) + 0.02, min(v.length, (a + b) * 0.999))
    u = v.normalized()
    polo = juntas[1] - juntas[0]
    polo = (polo - u * polo.dot(u)).normalized()
    x = (a * a - b * b + d * d) / (2 * d)
    joelho = topo + u * x + polo * math.sqrt(max(a * a - x * x, 0.0))
    return joelho, topo + u * d


def acao_corrida_lagarto(arm, nome='Run_Loop'):
    m = CORRIDA_LAGARTO
    nova_acao(arm, nome)
    cab = {b.name: b.head_local.copy() for b in arm.data.bones}
    n = m['quadros']
    rz = lambda g: Matrix.Rotation(math.radians(g), 4, 'Z')
    for k in range(n + 1):
        p = k / n
        o = lambda fase, vezes=1: math.cos(2 * math.pi * (p - fase) * vezes)
        corpo = Matrix.Translation((0, 0, m['base'] + m['sobe'] * o(0.43, 2)))
        D = {'Hips': corpo @ _em_torno(cab['Hips'], rz(9 * o(0.18)) @ _rx(1.5 * o(0.1, 2)))}
        quadril = D['Hips']
        meio = quadril @ cab['Chest']
        D['Chest'] = Matrix.Translation(meio) @ rz(-9 * o(0.18)) @ _rx(-3 + 1.5 * o(0.3, 2)) @ Matrix.Translation(-cab['Chest'])
        pp = D['Chest'] @ cab['Neck']
        D['Neck'] = Matrix.Translation(pp) @ rz(-3 * o(0.22)) @ _rx(12 + 2 * o(0.2, 2)) @ Matrix.Translation(-cab['Neck'])
        pc = D['Neck'] @ cab['Head']
        D['Head'] = Matrix.Translation(pc) @ _rx(4 + 2 * o(0.3, 2)) @ Matrix.Translation(-cab['Head'])
        ant = D['Hips']
        for i, c in enumerate(('TailBase', 'TailMid', 'TailTip', 'TailEnd')):
            pt = ant @ cab[c]
            D[c] = Matrix.Translation(pt) @ rz((13 + 5 * i) * o(0.34 + 0.13 * i)) @ _rx(10 + 2 * o(0.2 * i, 2)) @ \
                Matrix.Translation(-cab[c])
            ant = D[c]
        for perna, contato in {'HL': 0.0, 'FR': 0.03, 'HR': 0.5, 'FL': 0.53}.items():
            frente, suf = perna[0] == 'F', perna[1]
            nomes = [('Fore' if frente else 'Hind') + x + suf for x in ('Upper.', 'Lower.', 'Foot.')]
            juntas = [cab[x] for x in nomes]
            y, z, pe = caminho_casco((p - contato) % 1.0, m, frente)
            topo = D['Chest' if frente else 'Hips'] @ juntas[0]
            alvo = Vector((juntas[2].x * 0.92, juntas[2].y + y, juntas[2].z + z))
            joelho, tornozelo = _dois_ossos(topo, juntas, alvo)
            for i, (de, ate) in enumerate(((topo, joelho), (joelho, tornozelo))):
                r = (juntas[i + 1] - juntas[i]).rotation_difference(ate - de).to_matrix().to_4x4()
                D[nomes[i]] = Matrix.Translation(de) @ r @ Matrix.Translation(-juntas[i])
            D[nomes[2]] = Matrix.Translation(tornozelo) @ _rx(pe * 0.6) @ Matrix.Translation(-juntas[2])
        aplicar_deltas(arm, k, D)  # começa no quadro 0 para o ciclo fechar sem engasgo
    return bpy.data.actions[nome]


# ------------------------------------------------------------------ cavalo / lagarto
def cavalo():
    limpar()
    arm = importar('horse.glb')
    refinar_tudo([('body', 2), ('face', 2), ('muzzle', 2), ('tail', 2), ('mane', 2), ('forelock', 2), ('ears', 2),
                  ('hoof', 1), ('eye', 0), ('nostril', 1), ('saddlecloth', 1), ('saddle', 1)], 1,
                 sem_ajuste=('saddlecloth', 'border', 'stirrup', 'rein', 'strap', 'leather', 'band'))
    acao_idle(arm)
    for nome in MARCHAS:
        acao_marcha(arm, nome)
    return arm


def lagarto():
    limpar()
    arm = importar('riding_lizard.glb')
    refinar_tudo([('body', 2), ('head', 2), ('eyelid', 1), ('cheek rim', 1), ('ridge', 0), ('toe', 2), ('claw', 1),
                  ('eye', 0), ('pupil', 0), ('glint', 0), ('socket', 1)], 1)
    acao_corrida_lagarto(arm)
    return arm


# ------------------------------------------------------------------ hipogrifo
def material(nome, cor, metal=0.0, rug=0.6, emissao=0.0):
    m = bpy.data.materials.get(nome) or bpy.data.materials.new(nome)
    m.use_nodes = True
    pr = m.node_tree.nodes.get('Principled BSDF')
    pr.inputs['Base Color'].default_value = (*cor, 1.0)
    pr.inputs['Metallic'].default_value = metal
    pr.inputs['Roughness'].default_value = rug
    if emissao > 0:
        pr.inputs['Emission Color'].default_value = (*cor, 1.0)
        pr.inputs['Emission Strength'].default_value = emissao
    return m


def _catmull(p0, p1, p2, p3, t):
    t2, t3 = t * t, t * t * t
    return 0.5 * ((2 * p1) + (-p0 + p2) * t + (2 * p0 - 5 * p1 + 4 * p2 - p3) * t2 + (-p0 + 3 * p1 - 3 * p2 + p3) * t3)


def tubo(bm, cadeia, lados=12, passos=4, ponta=False):
    """Tubo liso de seção elíptica por uma spline: cadeia = [(ponto, (largura, altura))]."""
    pts = [Vector(p) for p, _ in cadeia]
    rs = [Vector(r if isinstance(r, tuple) else (r, r)) for _, r in cadeia]
    n = len(pts)
    am = []
    for i in range(n - 1):
        p0, p1, p2, p3 = pts[max(i - 1, 0)], pts[i], pts[i + 1], pts[min(i + 2, n - 1)]
        r0, r1, r2, r3 = rs[max(i - 1, 0)], rs[i], rs[i + 1], rs[min(i + 2, n - 1)]
        for k in range(passos):
            t = k / passos
            r = _catmull(r0, r1, r2, r3, t)
            am.append((_catmull(p0, p1, p2, p3, t), Vector((max(r.x, 0.002), max(r.y, 0.002)))))
    am.append((pts[-1], rs[-1]))
    aneis = []
    for i, (c, r) in enumerate(am):
        tg = (am[min(i + 1, len(am) - 1)][0] - am[max(i - 1, 0)][0]).normalized()
        up = Vector((0, 0, 1)) if abs(tg.z) < 0.95 else Vector((0, -1, 0))
        lx = tg.cross(up).normalized()
        ly = lx.cross(tg).normalized()
        aneis.append([bm.verts.new(c + lx * math.cos(2 * math.pi * j / lados) * r.x +
                                   ly * math.sin(2 * math.pi * j / lados) * r.y) for j in range(lados)])
    for i in range(len(aneis) - 1):
        for j in range(lados):
            k = (j + 1) % lados
            bm.faces.new((aneis[i][j], aneis[i][k], aneis[i + 1][k], aneis[i + 1][j]))
    for anel, c in ((aneis[0], am[0][0]), (aneis[-1], am[-1][0])):
        centro = bm.verts.new(c)
        for j in range(lados):
            bm.faces.new((anel[j], anel[(j + 1) % lados], centro))


def pena(bm, base, direcao, normal, comp, larg, esp=0.012, curva=0.25):
    """Pena: lâmina lanceolada com nervura (seção em losango), curvada para dentro."""
    d = Vector(direcao).normalized()
    nrm = (Vector(normal) - d * Vector(normal).dot(d)).normalized()
    lat = d.cross(nrm).normalized()
    seg = 5
    linhas = []
    for k in range(seg + 1):
        t = k / seg
        w = larg * 0.5 * math.sin(math.pi * min(0.12 + t * 0.9, 1.0)) ** 0.55  # ponta arredondada
        c = Vector(base) + d * (comp * t) - nrm * (curva * comp * t * t)
        e = esp * (1 - t * 0.7)
        linhas.append([bm.verts.new(c + lat * w), bm.verts.new(c + nrm * e), bm.verts.new(c - lat * w),
                       bm.verts.new(c - nrm * e * 0.4)])
    for k in range(seg):
        for j in range(4):
            a, b = linhas[k][j], linhas[k][(j + 1) % 4]
            bm.faces.new((a, b, linhas[k + 1][(j + 1) % 4], linhas[k + 1][j]))
    ini = bm.verts.new(Vector(base) - d * 0.01)
    fim = bm.verts.new(Vector(base) + d * comp * 1.04 - nrm * curva * comp)
    for j in range(4):
        bm.faces.new((linhas[0][(j + 1) % 4], linhas[0][j], ini))
        bm.faces.new((linhas[-1][j], linhas[-1][(j + 1) % 4], fim))


def dist_seg(p, a, b):
    ab = b - a
    t = max(0.0, min(1.0, (p - a).dot(ab) / max(ab.length_squared, 1e-9)))
    return (p - (a + ab * t)).length


def nova_parte(arm, nome, bm, mat, ossos, niveis=1):
    """Cria o objeto, liga ao esqueleto e pesa cada vértice pelos ossos mais próximos."""
    bmesh.ops.remove_doubles(bm, verts=bm.verts[:], dist=1e-5)
    bmesh.ops.recalc_face_normals(bm, faces=bm.faces[:])
    me = bpy.data.meshes.new(nome)
    bm.to_mesh(me)
    bm.free()
    o = bpy.data.objects.new(nome, me)
    bpy.context.scene.collection.objects.link(o)
    me.materials.append(mat)
    for pol in me.polygons:
        pol.use_smooth = True
    if niveis:
        m = o.modifiers.new('sub', 'SUBSURF')
        m.levels = m.render_levels = niveis
        with bpy.context.temp_override(object=o, active_object=o):
            bpy.ops.object.modifier_apply(modifier=m.name)
    segs = {b.name: (arm.matrix_world @ b.head_local, arm.matrix_world @ b.tail_local) for b in arm.data.bones}
    grupos = {b: o.vertex_groups.new(name=b) for b in ossos}
    for v in me.vertices:
        ds = sorted(((dist_seg(v.co, *segs[b]), b) for b in ossos))[:2]
        if len(ds) == 1 or ds[1][0] - ds[0][0] > 0.12:
            grupos[ds[0][1]].add([v.index], 1.0, 'REPLACE')
            continue
        w0 = 1.0 / max(ds[0][0], 1e-3) ** 2
        w1 = 1.0 / max(ds[1][0], 1e-3) ** 2
        grupos[ds[0][1]].add([v.index], w0 / (w0 + w1), 'REPLACE')
        grupos[ds[1][1]].add([v.index], w1 / (w0 + w1), 'REPLACE')
    o.parent = arm
    am = o.modifiers.new('Armature', 'ARMATURE')
    am.object = arm
    return o


def rot_mundo(arm, osso, eixo, graus):
    """Rotação em torno de um eixo do mundo convertida para o espaço do osso."""
    r = (arm.matrix_world.to_3x3() @ arm.data.bones[osso].matrix_local.to_3x3()).to_quaternion()
    return r.inverted() @ Quaternion(Vector(eixo), math.radians(graus)) @ r


def hipogrifo():
    from mathutils.bvhtree import BVHTree
    arm = cavalo()
    # fora: cabeça de cavalo, crina, arreio de cabeça e cascos dianteiros
    fora = ('long face', 'muzzle', 'nostril', 'mouth crease', 'eye', 'ears', 'ear interiors', 'forelock', 'blaze',
            'noseband', 'bit rings', 'bridle', 'browband', 'buckle', 'reins', 'mane', 'fore hoof')
    for o in list(bpy.data.objects):
        if o.type == 'MESH' and any(t in o.name.lower() for t in fora):
            bpy.data.objects.remove(o)
    for a in list(bpy.data.actions):
        if a.name == 'Idle_Loop':
            bpy.data.actions.remove(a)

    M = {
        'Plumagem': material('Plumagem', (0.78, 0.56, 0.28), rug=0.75),
        'Cabeca': material('Cabeca', (0.95, 0.92, 0.84), rug=0.75),
        'PenaDourada': material('PenaDourada', (0.68, 0.44, 0.16), rug=0.6),
        'PenaEscura': material('PenaEscura', (0.40, 0.25, 0.11), rug=0.7),
        'Bico': material('Bico', (0.95, 0.72, 0.18), metal=0.3, rug=0.35),
        'PernaAguia': material('PernaAguia', (0.92, 0.70, 0.22), rug=0.5),
        'Garras': material('Garras', (0.10, 0.10, 0.12), metal=0.6, rug=0.25),
        'OlhosAguia': material('OlhosAguia', (1.0, 0.70, 0.12), emissao=3.0),
        'Pupilas': material('Pupilas', (0.02, 0.02, 0.02), rug=0.1),
        'RunaTesta': material('RunaTesta', (1.0, 0.80, 0.30), emissao=3.0),
    }
    corpo = next(o for o in bpy.data.objects if o.type == 'MESH' and 'continuous body' in o.name.lower())
    bones = {b.name: (b.head_local.copy(), b.tail_local.copy()) for b in arm.data.bones}

    # metade da frente vira plumagem; antebraço e pé dianteiros, perna de águia
    me = corpo.data
    # traseiro de cavalo palomino (cópia do atlas com cor dourada)
    pelo = me.materials[0].copy()
    pelo.name = 'PeloPalomino'
    bsdf = next(n for n in pelo.node_tree.nodes if n.type == 'BSDF_PRINCIPLED')
    bsdf.inputs['Base Color'].default_value = (1.0, 0.78, 0.45, 1.0)
    if bsdf.inputs['Base Color'].is_linked:
        mix = pelo.node_tree.nodes.new('ShaderNodeMix')
        mix.data_type = 'RGBA'
        mix.blend_type = 'MULTIPLY'
        mix.inputs['Factor'].default_value = 1.0
        lk = bsdf.inputs['Base Color'].links[0]
        pelo.node_tree.links.new(lk.from_socket, mix.inputs['A'])
        mix.inputs['B'].default_value = (1.0, 0.78, 0.45, 1.0)
        pelo.node_tree.links.new(mix.outputs['Result'], bsdf.inputs['Base Color'])
    me.materials[0] = pelo
    me.materials.append(M['Plumagem'])
    me.materials.append(M['PernaAguia'])
    gid = {g.index: g.name for g in corpo.vertex_groups}
    for pol in me.polygons:
        c = pol.center
        dom = {}
        for vi in pol.vertices:
            for g in me.vertices[vi].groups:
                dom[gid[g.group]] = dom.get(gid[g.group], 0) + g.weight
        osso = max(dom, key=dom.get) if dom else ''
        if osso.startswith('ForeLower') and c.z < 0.55:
            pol.material_index = 2
        elif c.y < -0.32 + 0.10 * max(0.0, (c.z - 1.0)):
            pol.material_index = 1
    me.update()

    bvh = BVHTree.FromObject(corpo, bpy.context.evaluated_depsgraph_get())

    def superficie(origem, direcao):
        hit = bvh.ray_cast(Vector(origem) + Vector(direcao) * 0.6, -Vector(direcao), 1.0)
        return (hit[0], hit[1]) if hit[0] is not None else (None, None)

    # ---- cabeça de águia (osso Head: (0,-0.84,1.9) -> (0,-1.39,1.7))
    bm = bmesh.new()
    tubo(bm, [((0, -0.70, 1.80), (0.12, 0.12)), ((0, -0.84, 1.93), (0.145, 0.15)), ((0, -0.98, 1.98), (0.15, 0.145)),
              ((0, -1.10, 1.96), (0.12, 0.12)), ((0, -1.19, 1.91), (0.075, 0.085)), ((0, -1.22, 1.89), (0.03, 0.04))],
         lados=16)
    nova_parte(arm, 'Hipogrifo cabeca de aguia', bm, M['Cabeca'], ['Head', 'Neck'], niveis=2)
    # bico curvo (superior) e mandíbula
    bm = bmesh.new()
    tubo(bm, [((0, -1.11, 1.925), (0.07, 0.07)), ((0, -1.20, 1.915), (0.062, 0.062)), ((0, -1.29, 1.885), (0.045, 0.05)),
              ((0, -1.355, 1.835), (0.03, 0.036)), ((0, -1.38, 1.775), (0.017, 0.022)), ((0, -1.365, 1.735), (0.004, 0.006))],
         lados=12)
    nova_parte(arm, 'Hipogrifo bico', bm, M['Bico'], ['Head'], niveis=1)
    bm = bmesh.new()
    tubo(bm, [((0, -1.12, 1.865), (0.058, 0.035)), ((0, -1.22, 1.85), (0.045, 0.028)), ((0, -1.30, 1.83), (0.025, 0.018)),
              ((0, -1.33, 1.82), (0.006, 0.006))], lados=10)
    nova_parte(arm, 'Hipogrifo mandibula', bm, M['Bico'], ['Head'], niveis=1)
    # olhos de rapina, sobrancelha saliente e pupila
    for lado in (-1, 1):
        bm = bmesh.new()
        bmesh.ops.create_uvsphere(bm, u_segments=14, v_segments=10, radius=0.028)
        bmesh.ops.translate(bm, verts=bm.verts, vec=Vector((lado * 0.112, -1.055, 1.965)))
        nova_parte(arm, 'Hipogrifo olhos %d' % lado, bm, M['OlhosAguia'], ['Head'], niveis=0)
        bm = bmesh.new()
        bmesh.ops.create_uvsphere(bm, u_segments=10, v_segments=8, radius=0.012)
        bmesh.ops.translate(bm, verts=bm.verts, vec=Vector((lado * 0.136, -1.062, 1.966)))
        nova_parte(arm, 'Hipogrifo pupilas %d' % lado, bm, M['Pupilas'], ['Head'], niveis=0)
        bm = bmesh.new()
        tubo(bm, [((lado * 0.07, -0.99, 2.015), (0.03, 0.015)), ((lado * 0.11, -1.05, 2.005), (0.035, 0.018)),
                  ((lado * 0.10, -1.11, 1.975), (0.02, 0.01))], lados=8)
        nova_parte(arm, 'Hipogrifo sobrancelha %d' % lado, bm, M['PenaDourada'], ['Head'], niveis=1)
    # runa de navegação na testa
    bm = bmesh.new()
    tubo(bm, [((0, -0.97, 2.13), (0.022, 0.006)), ((0, -1.05, 2.105), (0.016, 0.006)), ((0, -1.10, 2.07), (0.006, 0.004))],
         lados=8)
    nova_parte(arm, 'Hipogrifo runa', bm, M['RunaTesta'], ['Head'], niveis=0)

    # ---- penas: nuca e crista, colar do pescoço e transição do peito
    bm_c, bm_d, bm_e = bmesh.new(), bmesh.new(), bmesh.new()
    for k in range(4):  # nuca: penas deitadas para trás
        for lado in (-1, 0, 1):
            b = Vector((lado * 0.06, -0.95 + k * 0.05, 2.08 - k * 0.04))
            pena(bm_d if (k + lado) % 2 else bm_c, b, (lado * 0.2, 1.0, -0.05 - k * 0.08), (lado * 0.3, 0, 1),
                 0.17 - k * 0.01, 0.09, curva=0.12)
    for lado in (-1, 1):  # tufos atrás dos olhos
        pena(bm_d, (lado * 0.125, -0.97, 1.99), (lado * 0.35, 1.0, 0.05), (lado, 0, 0.3), 0.15, 0.07, curva=0.15)
    na, nb = Vector(bones['Neck'][0]), Vector(bones['Neck'][1])
    eixo = (na - nb).normalized()  # da cabeça para o peito
    for k in range(8):
        t = 1.05 - k * 0.14
        centro = na + (nb - na) * t
        n_ang = 15
        for j in range(n_ang):
            ang = 2 * math.pi * (j + 0.5 * (k % 2)) / n_ang
            radial = Vector((math.sin(ang), 0, 0)) + Vector((0, -eixo.z, eixo.y)) * math.cos(ang)
            radial.normalize()
            p, nrm = superficie(centro, radial)
            if p is None:
                continue
            d = (eixo * 0.9 + nrm * 0.12).normalized()
            comp = 0.17 + 0.05 * (k / 7) + (0.04 if math.cos(ang) < -0.3 else 0.0)
            alvo = bm_c if (j + k) % 3 else (bm_d if k < 5 else bm_e)
            pena(alvo, p - nrm * 0.012, d, nrm, comp, 0.10 + 0.025 * (k / 7), curva=0.10)
    # anel que esconde a emenda penas/pelo no tronco
    for j in range(22):
        ang = 2 * math.pi * j / 22
        radial = Vector((math.sin(ang), 0, math.cos(ang)))
        for y0, comp in ((-0.38, 0.24), (-0.30, 0.20)):
            p, nrm = superficie((0, y0, 1.30), radial)
            if p is None or p.z < 0.85:
                continue
            d = (Vector((0, 1, 0)) * 0.9 + nrm * 0.1).normalized()
            pena(bm_c if j % 2 else bm_e, p - nrm * 0.012, d, nrm, comp, 0.11, curva=0.10)
    # "calças" de penas no alto das patas dianteiras
    for lado in (-1, 1):
        ua, ub = Vector(bones['ForeUpper.' + ('L' if lado > 0 else 'R')][0]), \
            Vector(bones['ForeUpper.' + ('L' if lado > 0 else 'R')][1])
        bm_pc, bm_pe = bmesh.new(), bmesh.new()
        for k in range(3):
            centro = ua + (ub - ua) * (0.55 + 0.17 * k)
            for j in range(9):
                ang = 2 * math.pi * (j + 0.5 * k) / 9
                radial = Vector((math.cos(ang), math.sin(ang), 0))
                p, nrm = superficie(centro, radial)
                if p is None or (p - centro).length > 0.2:  # o raio pegou o peito ou a outra perna
                    continue
                d = (Vector((0, 0, -1)) * 0.9 + nrm * 0.1).normalized()
                pena(bm_pc if (j + k) % 2 else bm_pe, p - nrm * 0.01, d, nrm, 0.15, 0.08, curva=0.10)
        # presas só ao osso da perna: com o peito junto elas se soltavam no galope
        suf = 'L' if lado > 0 else 'R'
        nova_parte(arm, 'Hipogrifo penas claras perna ' + suf, bm_pc, M['Plumagem'], ['ForeUpper.' + suf], niveis=1)
        nova_parte(arm, 'Hipogrifo penas escuras perna ' + suf, bm_pe, M['PenaEscura'], ['ForeUpper.' + suf], niveis=1)
    pesc = ['Head', 'Neck', 'Chest', 'ForeUpper.L', 'ForeUpper.R']
    nova_parte(arm, 'Hipogrifo penas claras', bm_c, M['Plumagem'], pesc, niveis=1)
    nova_parte(arm, 'Hipogrifo penas douradas', bm_d, M['PenaDourada'], pesc, niveis=1)
    nova_parte(arm, 'Hipogrifo penas escuras', bm_e, M['PenaEscura'], pesc, niveis=1)

    # ---- pés de águia: tarso escamado, três dedos para frente, um para trás, garras negras
    for lado, suf in ((1, 'L'), (-1, 'R')):
        x = lado * 0.29
        bm_p, bm_g = bmesh.new(), bmesh.new()
        tubo(bm_p, [((x, -0.515, 0.34), (0.055, 0.06)), ((x, -0.53, 0.20), (0.05, 0.05)),
                    ((x, -0.545, 0.08), (0.06, 0.055))], lados=10)
        for dx, dy in ((-0.07, -0.13), (0.0, -0.17), (0.07, -0.13), (0.0, 0.12)):
            base = Vector((x, -0.545, 0.07))
            fim = base + Vector((dx * lado, dy, -0.035))
            meio = base + (fim - base) * 0.55 + Vector((0, 0, 0.025))
            tubo(bm_p, [(base, (0.03, 0.028)), (meio, (0.024, 0.022)), (fim, (0.018, 0.016))], lados=8)
            dirg = (fim - base).normalized()
            g0 = fim + dirg * 0.005
            tubo(bm_g, [(g0, (0.016, 0.016)), (g0 + dirg * 0.04 + Vector((0, 0, 0.0)), (0.011, 0.011)),
                        (g0 + dirg * 0.065 + Vector((0, 0, -0.03)), (0.003, 0.003))], lados=8, passos=3)
        nova_parte(arm, 'Hipogrifo pe de aguia ' + suf, bm_p, M['PernaAguia'], ['ForeHoof.' + suf, 'ForeLower.' + suf],
                   niveis=1)
        nova_parte(arm, 'Hipogrifo garras ' + suf, bm_g, M['Garras'], ['ForeHoof.' + suf], niveis=1)

    asas(arm, M)

    # ---- clipes: asas dobradas em terra, batendo no voo
    global ASAS_DOBRADAS
    for a in list(bpy.data.actions):
        dobrar_asas(arm, a)
    ASAS_DOBRADAS = True
    acao_idle(arm)
    ASAS_DOBRADAS = False
    acao_voo(arm)
    return arm


# Asas de penas de verdade, com ossos (Asa1 ombro→cotovelo, Asa2 →punho, Asa3 →ponta).
# Em repouso ficam abertas; os clipes de terra as dobram ao longo do flanco.
ASA = [(0.28, -0.36, 1.80), (0.80, -0.30, 1.88), (1.38, -0.24, 1.86), (2.10, -0.16, 1.76)]


def asas(arm, M):
    ativar(arm)
    bpy.ops.object.mode_set(mode='EDIT')
    eb = arm.data.edit_bones
    for lado, suf in ((1, 'L'), (-1, 'R')):
        pai = eb['Chest']
        for i in range(3):
            b = eb.new('Asa%d.%s' % (i + 1, suf))
            b.head = Vector((ASA[i][0] * lado, ASA[i][1], ASA[i][2]))
            b.tail = Vector((ASA[i + 1][0] * lado, ASA[i + 1][1], ASA[i + 1][2]))
            b.roll = 0.0
            b.parent = pai
            b.use_connect = i > 0
            pai = b
    bpy.ops.object.mode_set(mode='OBJECT')

    for lado, suf in ((1, 'L'), (-1, 'R')):
        A = [Vector((x * lado, y, z)) for x, y, z in ASA]
        ossos = ['Asa1.' + suf, 'Asa2.' + suf, 'Asa3.' + suf]
        bm = bmesh.new()  # bordo de ataque (braço da asa)
        tubo(bm, [(A[0] + Vector((-0.06 * lado, 0, -0.02)), (0.08, 0.06)), (A[1], (0.055, 0.04)),
                  (A[2], (0.04, 0.028)), (A[3], (0.012, 0.01))], lados=10)
        nova_parte(arm, 'Hipogrifo asa braco ' + suf, bm, M['Plumagem'], ossos, niveis=1)
        grupos = {}

        def add(osso, mat, *args, **kw):
            chave = (osso, mat)
            if chave not in grupos:
                grupos[chave] = bmesh.new()
            pena(grupos[chave], *args, **kw)

        cima = Vector((0, 0, 1))
        # secundárias (ombro→punho) e primárias (punho→ponta), abertas para trás
        for k in range(16):
            u = k / 15
            base = A[0].lerp(A[2], u) + Vector((0, 0.03, -0.01))
            osso = ossos[0] if u < 0.5 else ossos[1]
            d = Vector((0.08 * lado * u, 1.0, -0.05))
            add(osso, 'PenaDourada', base, d, cima, 0.42 + 0.16 * u, 0.15, esp=0.01, curva=0.06)
        for k in range(11):
            u = k / 10
            base = A[2].lerp(A[3], u * 0.92) + Vector((0, 0.02, -0.005))
            d = Vector((lado * (0.15 + 0.85 * u), 1.0 - 0.45 * u, -0.04))
            add(ossos[2], 'PenaEscura', base, d, cima, 0.62 + 0.12 * math.sin(u * math.pi * 0.8), 0.13, esp=0.01,
                curva=0.05)
        # coberteiras: duas fileiras curtas por cima
        for fila, (atras, comp) in enumerate(((0.02, 0.30), (0.14, 0.22))):
            for k in range(20):
                u = k / 19
                if u > 0.95:
                    continue
                base = A[0].lerp(A[3], u * 0.9) + Vector((0, atras, 0.035 - 0.01 * fila))
                osso = ossos[0] if u < 0.3 else (ossos[1] if u < 0.62 else ossos[2])
                d = Vector((lado * 0.15 * u, 1.0, -0.08))
                add(osso, 'Plumagem', base, d, cima, comp * (1.0 - 0.3 * u), 0.12, esp=0.012, curva=0.04)
        for (osso, mat), b in grupos.items():
            nova_parte(arm, 'Hipogrifo asa %s %s' % (mat.lower(), osso), b, M[mat], [osso], niveis=1)


def poses_asas(arm, dobra=1.0, bate=0.0, fase=0.0):
    """Rotações das asas. dobra=1: dobradas no flanco; bate: ângulo (graus) do bater."""
    rot = {}
    for lado, suf in ((1, 'L'), (-1, 'R')):
        # dobrar: deita o plano das penas na vertical e varre a asa para trás
        dob1 = Quaternion((0, 0, 1), math.radians(80 * lado * dobra)) @ \
            Quaternion((0, 1, 0), math.radians(-10 * lado * dobra)) @ Quaternion((1, 0, 0), math.radians(-82 * dobra))
        sobe = Quaternion((0, 1, 0), math.radians(-bate * lado))
        r1 = (arm.matrix_world.to_3x3() @ arm.data.bones['Asa1.' + suf].matrix_local.to_3x3()).to_quaternion()
        rot['Asa1.' + suf] = r1.inverted() @ (sobe @ dob1) @ r1
        rot['Asa2.' + suf] = rot_mundo(arm, 'Asa2.' + suf, (0, 0, 1), -8 * lado * dobra) @ \
            rot_mundo(arm, 'Asa2.' + suf, (0, 1, 0), 0.45 * bate * lado * math.cos(fase))
        rot['Asa3.' + suf] = rot_mundo(arm, 'Asa3.' + suf, (0, 0, 1), 10 * lado * dobra) @ \
            rot_mundo(arm, 'Asa3.' + suf, (0, 1, 0), 0.35 * bate * lado * math.cos(fase + 0.6))
    return rot


def dobrar_asas(arm, acao):
    """Acrescenta as asas dobradas (constantes) a um clipe de terra."""
    ad = arm.animation_data
    ad.action = acao
    try:
        if acao.slots:
            ad.action_slot = acao.slots[0]
    except AttributeError:
        pass
    rot = poses_asas(arm, dobra=1.0)
    ini, fim = int(acao.frame_range[0]), int(math.ceil(acao.frame_range[1]))
    for nome, qt in rot.items():
        pb = arm.pose.bones[nome]
        pb.rotation_mode = 'QUATERNION'
        pb.rotation_quaternion = qt
        for f in (ini, fim):
            pb.keyframe_insert('rotation_quaternion', frame=f)
            pb.keyframe_insert('location', frame=f)


def acao_voo(arm, nome='Fly_Loop', n=24):
    """Voo: asas batendo, patas dianteiras recolhidas, traseiras esticadas, pescoço à frente."""
    nova_acao(arm, nome)
    X = (1, 0, 0)
    for k in range(0, n + 1, 2):
        f = 2 * math.pi * k / n
        rot = poses_asas(arm, dobra=0.0, bate=10 + 38 * math.sin(f), fase=f)
        for s in ('L', 'R'):
            rot['ForeUpper.' + s] = rot_mundo(arm, 'ForeUpper.' + s, X, -35 + 4 * math.sin(f))
            rot['ForeLower.' + s] = rot_mundo(arm, 'ForeLower.' + s, X, 105)
            rot['ForeHoof.' + s] = rot_mundo(arm, 'ForeHoof.' + s, X, 30)
            rot['HindUpper.' + s] = rot_mundo(arm, 'HindUpper.' + s, X, 55 + 4 * math.sin(f + 1.0))
            rot['HindLower.' + s] = rot_mundo(arm, 'HindLower.' + s, X, 10)
            rot['HindCannon.' + s] = rot_mundo(arm, 'HindCannon.' + s, X, 20)
            rot['HindHoof.' + s] = rot_mundo(arm, 'HindHoof.' + s, X, 25)
        rot['Neck'] = rot_mundo(arm, 'Neck', X, 22 + 3 * math.sin(f + 0.5))
        rot['Head'] = rot_mundo(arm, 'Head', X, -18 - 3 * math.sin(f + 0.5))
        rot['TailBase'] = rot_mundo(arm, 'TailBase', X, 40 + 6 * math.sin(f * 2))
        rot['TailMid'] = rot_mundo(arm, 'TailMid', X, 8 * math.sin(f * 2 + 0.7))
        pose(arm, k + 1, rot)
    return bpy.data.actions[nome]


if __name__ == '__main__':
    exportar(cavalo(), os.path.join(SAIDA, 'horse.glb'))
    exportar(lagarto(), os.path.join(SAIDA, 'riding_lizard.glb'))
    exportar(hipogrifo(), os.path.join(SAIDA, 'hippogriff.glb'))
