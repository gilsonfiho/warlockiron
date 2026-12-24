"""Gera as roupas e armaduras do androide e do robô de quatro patas.

Irmão de criar_roupas.py: os dois corpos sintéticos não têm o esqueleto UAL, então
nada das peças modulares serve neles. Aqui cada peça nasce da própria malha do corpo:
  - placas: faces do corpo escolhidas por região, afastadas e com espessura, que
    ficam justas na lataria e herdam os pesos dos ossos;
  - pano (casacos, mantos, capas): malhas de revolução ou grades por fora do corpo;
  - detalhes: rebites, visores, filtros, filetes neon.

Uso: python -I criar_roupas_sinteticos.py -- <assets/models/characters> <saida> [item ...]
     (variável RACAS=androide,robo limita as raças)
"""
import math
import os
import sys

import bpy  # noqa: I001 (o bpy do pip só expõe o bmesh depois de carregado)
import bmesh
import numpy as np
from mathutils import Vector

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
import criar_roupas as cr  # noqa: E402
from criar_roupas import (aplicar, bordas, bvh_de, caixa, cilindro, elipsoide, espessura, grade,  # noqa: E402
                          material, material_textura, mundo, objeto_malha, pesar, pesos_de, sombrear_suave,
                          suavizar, textura_capa, tubo, uv_grade)

CORPOS = {'androide': 'android_robot.glb', 'robo': 'robot_quadshell.glb'}


class Corpo:
    """Malhas, esqueleto e consultas do corpo em repouso."""

    def __init__(self, raca):
        cr.limpar()
        objs = cr.importar(os.path.join(PERS_DIR, CORPOS[raca]))
        self.raca = raca
        self.ra = next(o for o in objs if o.type == 'ARMATURE')
        self.ra.data.pose_position = 'REST'
        for a in list(bpy.data.actions):
            bpy.data.actions.remove(a)
        self.malhas = {o.name.split('.0')[0]: o for o in objs if o.type == 'MESH'}
        self.bvh, _ = bvh_de(list(self.malhas.values()))

    def bvh_so(self, *nomes):
        return bvh_de([self.malhas[n] for n in nomes])[0]

    def raio(self, centro, d, alcance, folga, bvh=None, padrao=0.1):
        """Ponto da superfície vindo de fora na direção -d até `centro`, com folga."""
        hit, _, _, _ = (bvh or self.bvh).ray_cast(centro + d * alcance, -d, alcance)
        return centro + d * ((hit - centro).length + folga if hit is not None else padrao + folga)

    def placa(self, nome, malha, escolhe, afasta, grossura, mat, neon=None, raio_neon=0.012, liso=False, chanfro=0.0,
              cortes=(), mats=None):
        """Placa justa: faces de `malha` em que escolhe(centro, normal, osso) vale, como chapa.

        cortes: planos (eixo, valor) que fatiam a malha antes da escolha, para a borda da
        chapa sair reta em vez de seguir os triângulos do corpo. mats: só esses materiais."""
        o = self.malhas[malha]
        if cortes:
            o = o.copy()
            o.data = o.data.copy()
            bpy.context.collection.objects.link(o)
            bpy.context.view_layer.update()
            inv = o.matrix_world.inverted()
            bm = bmesh.new()
            bm.from_mesh(o.data)
            for eixo, valor in cortes:
                a = Vector([valor if i == eixo else 0.0 for i in range(3)])
                n = Vector([1.0 if i == eixo else 0.0 for i in range(3)])
                bmesh.ops.bisect_plane(bm, geom=bm.verts[:] + bm.edges[:] + bm.faces[:], dist=1e-6, plane_co=inv @ a,
                                       plane_no=(o.matrix_world.to_3x3().transposed() @ n).normalized())
            bm.to_mesh(o.data)
            bm.free()
        nomes = {g.index: g.name for g in o.vertex_groups}
        pts = mundo(o)
        nm = o.matrix_world.to_3x3().inverted().transposed()
        ws = []
        for v in o.data.vertices:
            w = {nomes[g.group]: g.weight for g in v.groups if g.weight > 0.001}
            ws.append(w)
        chave = [tuple(round(c, 4) for c in p) for p in pts]
        usados, faces, soma = {}, [], {}
        for f in o.data.polygons:
            if mats and o.data.materials[f.material_index].name.split('.0')[0] not in mats:
                continue
            c = sum((pts[i] for i in f.vertices), Vector()) / len(f.vertices)
            n = (nm @ f.normal).normalized()
            tot = {}
            for i in f.vertices:
                for b, x in ws[i].items():
                    tot[b] = tot.get(b, 0) + x
            osso = max(tot, key=tot.get) if tot else ''
            if not escolhe(c, n, osso):
                continue
            ids = []
            for i in f.vertices:
                ch = chave[i]
                if ch not in usados:
                    usados[ch] = (len(usados), pts[i], ws[i])
                soma[ch] = soma.get(ch, Vector((0, 0, 0))) + n
                ids.append(usados[ch][0])
            ids = list(dict.fromkeys(ids))
            if len(ids) >= 3:
                faces.append(ids)
        if cortes:
            bpy.data.objects.remove(o)
        if not faces:
            raise RuntimeError('placa sem faces: ' + nome)
        verts = [None] * len(usados)
        for ch, (i, p, _) in usados.items():
            verts[i] = p + soma[ch].normalized() * afasta
        pl = objeto_malha(nome, verts, faces, mat)
        for ch, (i, _, w) in usados.items():
            for b, x in w.items():
                (pl.vertex_groups.get(b) or pl.vertex_groups.new(name=b)).add([i], x, 'REPLACE')
        out = [pl]
        if neon is not None:
            laços = [l for l in bordas(pl, grossura, 5) if len(l) > 4]
            if laços:
                fio = tubo(nome + '_luz', laços, raio_neon, neon)
                pesar(fio, *pesos_de([pl]))
                out.append(fio)
        espessura(pl, grossura)
        if chanfro > 0:
            m = pl.modifiers.new('bv', 'BEVEL')
            m.width = chanfro
            m.segments = 1
            m.limit_method = 'ANGLE'
            aplicar(pl, m)
        if liso:
            sombrear_suave(pl)
        return out


def no_osso(objs, osso):
    for o in objs:
        pesar(o, osso=osso)
    return objs


def pesos_por_altura(o, faixas):
    """faixas: [(z, {osso: peso})] de cima para baixo, com transição linear."""
    for v in o.data.vertices:
        z = v.co.z
        w = faixas[0][1] if z >= faixas[0][0] else faixas[-1][1]
        for (z0, w0), (z1, w1) in zip(faixas, faixas[1:]):
            if z1 <= z <= z0:
                f = (z0 - z) / (z0 - z1)
                w = {n: w0.get(n, 0) * (1 - f) + w1.get(n, 0) * f for n in set(w0) | set(w1)}
                break
        for n, x in w.items():
            if x > 0.001:
                (o.vertex_groups.get(n) or o.vertex_groups.new(name=n)).add([v.index], x, 'REPLACE')


def para_fora(o, centro):
    """Vira as normais se a maioria aponta para dentro."""
    s = sum((p.normal.dot((p.center - centro).normalized()) for p in o.data.polygons), 0.0)
    if s < 0:
        o.data.flip_normals()


def anel(c, centro, raios_folga, seg, alcance, bvh, ini=0.0, fim=360.0, piso=0.0):
    """Pontos em volta de `centro` (0 = frente, -Y) na altura dele, por fora do corpo."""
    out = []
    fecha = abs(fim - ini - 360.0) < 1e-6
    n = seg if fecha else seg - 1
    for i in range(seg):
        r = math.radians(ini + (fim - ini) * i / n)
        d = Vector((math.sin(r), -math.cos(r), 0))
        p = c.raio(centro, d, alcance, raios_folga, bvh, padrao=piso)
        if (p - centro).length < piso + raios_folga:
            p = centro + d * (piso + raios_folga)
        out.append(p)
    return out


def alisar_anel(pts, vezes, fecha=True):
    for _ in range(vezes):
        n = len(pts)
        novo = []
        for i in range(n):
            if not fecha and i in (0, n - 1):
                novo.append(pts[i])
            else:
                novo.append((pts[i - 1] + pts[i] * 2 + pts[(i + 1) % n]) / 4)
        pts = novo
    return pts


def rebites(nome, pts, raio, mat):
    return [elipsoide(nome, p, (raio, raio, raio), mat, 8, 6) for p in pts]


def pedra(nome, centro, tam, semente, mat):
    bpy.ops.mesh.primitive_ico_sphere_add(subdivisions=2, radius=1.0, location=(0, 0, 0))
    o = bpy.context.active_object
    o.name = nome
    rnd = np.random.default_rng(semente)
    eixos = [Vector(rnd.normal(size=3)).normalized() for _ in range(9)]
    for v in o.data.vertices:  # corta a esfera por planos: vira uma rocha facetada
        for e in eixos:
            d = v.co.dot(e) - 0.74
            if d > 0:
                v.co -= e * d
        v.co = Vector((v.co.x * tam[0], v.co.y * tam[1], v.co.z * tam[2])) + Vector(centro)
    o.data.update()
    o.data.materials.append(mat)
    return o


# ------------------------------------------------------------------ androide
HC = Vector((0, 0, 3.55))  # centro da cabeça


def a_frente(c, x, z, bvh, folga):
    hit, _, _, _ = bvh.ray_cast(Vector((x, -3, z)), Vector((0, 1, 0)), 6)
    return Vector((x, hit.y - folga if hit is not None else -1.0, z))


def a_visor(c, m, luz):
    b = c.bvh_so('Head')
    angs = np.linspace(-86, 86, 25)
    linhas = []
    for z, f in ((3.33, 0.02), (3.45, 0.06), (3.62, 0.08), (3.78, 0.06), (3.90, 0.02)):
        fila = []
        for a in angs:
            r = math.radians(a)
            d = Vector((math.sin(r), -math.cos(r), 0))
            fila.append(Vector((0, 0, z)) + d * (1.40 - 0.10 * (abs(a) / 86) ** 2 + f))
        linhas.append(fila)
    vidro = grade('visor', linhas, luz)
    para_fora(vidro, HC)
    espessura(vidro, 0.03)
    sombrear_suave(vidro)
    aro = tubo('visor_aro', [linhas[0], linhas[-1]], 0.035, m['escuro'], fechado=False)
    out = [vidro, aro]
    for s in (-1, 1):
        p = c.raio(Vector((0, 0, 3.62)), Vector((s, 0, 0)), 3, 0.02, b)
        out.append(cilindro('visor_eixo', p + Vector((s * 0.05, 0, 0)), 0.22, 0.16, (1, 0, 0), m['metal'], 20))
        out.append(cilindro('visor_led', p + Vector((s * 0.14, 0, 0)), 0.10, 0.03, (1, 0, 0), luz, 16))
    return no_osso(out, 'Head')


def a_capacete(c, m, luz):
    out = c.placa('casco', 'Head', lambda p, n, b: p.z > 3.98 and n.z > -0.2, 0.07, 0.07, m['casco'], luz, 0.028,
                  cortes=((2, 3.98),), mats=('Main', 'Grey'))
    b = c.bvh_so('Head')
    crista = []
    for a in np.linspace(-52, 78, 16):
        r = math.radians(a)
        d = Vector((0, math.sin(r), math.cos(r)))
        crista.append(c.raio(HC, d, 3, 0.17, b))
    fio = tubo('crista', [crista], 0.045, luz, fechado=False)
    base = tubo('crista_base', [[p - (p - HC).normalized() * 0.04 for p in crista]], 0.09, m['metal'], fechado=False)
    extra = [fio, base]
    for s in (-1, 1):
        p = c.raio(Vector((0, 0.15, 3.6)), Vector((s, 0, 0)), 3, 0.03, b)
        extra.append(cilindro('fone', p + Vector((s * 0.09, 0, 0)), 0.34, 0.2, (1, 0, 0), m['metal'], 22))
        extra.append(cilindro('fone_luz', p + Vector((s * 0.20, 0, 0)), 0.20, 0.03, (1, 0, 0), luz, 20))
    p = c.raio(Vector((0, 0.15, 3.6)), Vector((1, 0, 0)), 3, 0.12, b)
    extra.append(cilindro('antena', p + Vector((0.04, 0.12, 0.62)), 0.025, 1.0, (0, 0.15, 1), m['metal'], 8))
    extra.append(elipsoide('antena_luz', p + Vector((0.04, 0.20, 1.14)), (0.06, 0.06, 0.06), luz, 10, 8))
    return out + no_osso(extra, 'Head')


def a_mascara(c, m, luz):
    b = c.bvh_so('Head')
    linhas = []
    for z, f in ((2.78, 0.02), (2.92, 0.10), (3.06, 0.16), (3.20, 0.10), (3.28, 0.02)):
        fila = []
        for a in np.linspace(-72, 72, 21):
            r = math.radians(a)
            d = Vector((math.sin(r), -math.cos(r), 0))
            bojo = 0.22 * math.cos(r) ** 6 * math.sin(math.pi * (z - 2.70) / 0.66)
            fila.append(Vector((0, 0, z)) + d * (1.33 + f + bojo))
        linhas.append(fila)
    corpo = grade('mascara', linhas, m['borracha'])
    para_fora(corpo, HC)
    espessura(corpo, 0.05)
    sombrear_suave(corpo)
    out = [corpo]
    for s in (-1, 1):
        r = math.radians(40 * s)
        d = Vector((math.sin(r), -math.cos(r), -0.18)).normalized()
        p = Vector((0, 0, 3.02)) + d * 1.52
        out.append(cilindro('filtro', p + d * 0.12, 0.25, 0.34, d, m['metal'], 22))
        for k in range(3):
            out.append(cilindro('filtro_aro', p + d * (0.03 + 0.09 * k), 0.27, 0.03, d, m['escuro'], 22))
        out.append(cilindro('filtro_luz', p + d * 0.30, 0.15, 0.03, d, luz, 18))
        pts = [c.raio(Vector((0, 0, 3.04)), Vector((math.sin(q), -math.cos(q), 0)), 3, 0.05, b)
               for q in [math.radians(x * s) for x in np.linspace(70, 180, 9)]]
        out.append(tubo('mascara_alca', [pts], 0.05, m['borracha'], fechado=False))
    return no_osso(out, 'Head')


def a_tiara(c, m, luz):
    b = c.bvh_so('Head')
    pts = []
    for a in np.linspace(-180, 180, 49)[:-1]:
        r = math.radians(a)
        d = Vector((math.sin(r), -math.cos(r), 0))
        z = 4.06 + 0.10 * max(0, math.cos(r)) ** 3
        pts.append(c.raio(Vector((0, 0, z)), d, 3, 0.05, b))
    pts = alisar_anel(pts, 2)
    aro = tubo('tiara', [pts], 0.05, m['prata'])
    fio = tubo('tiara_fio', [[p + Vector((0, 0, 0.085)) for p in pts]], 0.022, luz)
    f = c.raio(Vector((0, 0, 4.16)), Vector((0, -1, 0)), 3, 0.10, b)
    out = [aro, fio, elipsoide('tiara_gema', f, (0.11, 0.07, 0.17), luz, 6, 4)]
    for s in (-1, 1):  # pontas em V que sobem dos lados da gema
        for i, (dx, alt) in enumerate(((0.20, 0.30), (0.38, 0.20))):
            p = c.raio(Vector((s * dx, 0, 4.12)), Vector((0, -1, 0)), 3, 0.05, b)
            out.append(objeto_malha('tiara_ponta', [p + Vector((-0.06, 0, 0)), p + Vector((0.06, 0, 0)), p + Vector((0, 0.08, 0)),
                                                    p + Vector((s * 0.05, 0.03, alt))],
                                    [(0, 1, 3), (1, 2, 3), (2, 0, 3), (1, 0, 2)], m['prata']))
    return no_osso(out, 'Head')


def a_elmo_pedra(c, m, luz):
    out = c.placa('casco_pedra', 'Head', lambda p, n, b: p.z > 3.98 and n.z > -0.2, 0.06, 0.10, m['rocha'], luz, 0.024,
                  cortes=((2, 3.98),), mats=('Main', 'Grey'))
    b = c.bvh_so('Head')
    extra = []
    rnd = np.random.default_rng(5)
    for i, a in enumerate(np.linspace(-160, 160, 13)):
        r = math.radians(a)
        d = Vector((math.sin(r), -math.cos(r), 0.55)).normalized()
        p = c.raio(HC, d, 3, 0.06, b)
        t = 0.20 + 0.08 * rnd.random()
        extra.append(pedra('lasca', p, (t, t, t * (1.5 if abs(a) < 60 else 1.0)), 20 + i, m['rocha2' if i % 2 else 'rocha']))
    extra.append(pedra('topo', c.raio(HC, Vector((0, 0.1, 1)).normalized(), 3, 0.02, b), (0.5, 0.42, 0.26), 3, m['rocha2']))
    veios = []
    for a in (-70, -25, 25, 70, 140, -140):
        r0 = math.radians(a)
        pts = []
        for i, e in enumerate(np.linspace(32, 74, 6)):
            r, el = r0 + 0.10 * math.sin(i * 2.4 + a), math.radians(e)
            d = Vector((math.sin(r) * math.cos(el), -math.cos(r) * math.cos(el), math.sin(el)))
            pts.append(c.raio(HC, d, 3, 0.18, b))
        veios.append(pts)
    extra.append(tubo('veios', veios, 0.022, luz, fechado=False))
    return out + no_osso(extra, 'Head')


T_PESOS = [(2.7, {'Torso': 1}), (2.1, {'Torso': 1}), (1.75, {'Abdomen': 1}), (1.4, {'Hips': 1})]


def a_ombreiras(c, m, luz, mat):
    out = []
    for l, s in (('L', 1), ('R', -1)):
        ce = Vector((s * 0.66, 0.02, 2.44))
        o = elipsoide('ombreira', ce + Vector((s * 0.03, 0, 0.05)), (0.24, 0.27, 0.24), mat, 18, 12)
        bm = bmesh.new()
        bm.from_mesh(o.data)
        bmesh.ops.delete(bm, geom=[f for f in bm.faces if f.calc_center_median().z < ce.z - 0.04], context='FACES')
        bm.to_mesh(o.data)
        bm.free()
        fio = tubo('ombreira_luz', bordas(o, 0.01, 6), 0.018, luz)
        espessura(o, 0.035)
        out += no_osso([o, fio], 'Shoulder.' + l)
    return out


def a_chassi(c, m, luz):
    out = []
    # peito e costas separados por uma folga lateral; cinta abdominal
    for nome, s in (('peitoral', -1), ('dorsal', 1)):
        out += c.placa(nome, 'Torso', lambda p, n, b, s=s: 1.95 < p.z < 2.64 and p.y * s > 0.10 and (n.y * s > 0.1 or abs(n.x) > 0.6),
                       0.05, 0.06, m['placa'], luz, 0.016, cortes=((2, 1.95), (2, 2.64), (1, 0.10 * s)))
    b = c.bvh_so('Torso')
    p = a_frente(c, 0, 2.36, b, 0.10)
    extra = [cilindro('nucleo_base', p + Vector((0, 0.02, 0)), 0.23, 0.12, (0, 1, 0), m['escuro'], 24),
             cilindro('nucleo_aro', p + Vector((0, -0.05, 0)), 0.19, 0.05, (0, 1, 0), m['metal'], 24),
             cilindro('nucleo', p + Vector((0, -0.08, 0)), 0.13, 0.05, (0, 1, 0), luz, 20)]
    for x in (-0.38, 0.38):
        for z in (2.12, 2.58):
            extra += rebites('rebite', [a_frente(c, x, z, b, 0.12)], 0.035, m['metal'])
    no_osso(extra, 'Torso')
    faixa = [anel(c, Vector((0, 0.02, z)), 0.05, 28, 2, b) for z in (1.62, 1.72, 1.82)]
    cinta = grade('cinta', faixa, m['escuro'], fechar_u=True)
    para_fora(cinta, Vector((0, 0, 1.72)))
    espessura(cinta, 0.04)
    pesos_por_altura(cinta, T_PESOS)
    fiv = no_osso([caixa('fivela', a_frente(c, 0, 1.72, b, 0.12), (0.22, 0.06, 0.16), m['metal'], 0.02)], 'Abdomen')
    return out + extra + [cinta] + fiv + a_ombreiras(c, m, luz, m['placa'])


def a_casaco(c, m, luz, tecido, barra, comprimento, gola, aberto=True):
    """Casaco de pano: revolução por fora do torso, aberta na frente, com barra solta."""
    b = c.bvh_so('Torso')
    zs = np.linspace(2.70, comprimento, 13)
    linhas = []
    ini, fim = (14, 346) if aberto else (0.01, 359.99)
    seg = 41
    ant = None
    for z in zs:
        fila = anel(c, Vector((0, 0.02, max(z, 1.45))), 0.07, seg, 2, b, ini, fim, piso=0.55)
        solto = max(0.0, (1.85 - z) / 0.9)
        out = []
        for i, p in enumerate(fila):
            d = Vector((p.x, p.y, 0)).normalized()
            r = Vector((p.x, p.y, 0)).length + 0.30 * solto + 0.05 * solto * math.cos(i * math.pi / 2.5)
            if ant is not None and z < 1.85:
                r = max(r, ant[i])
            out.append(Vector((d.x * r, d.y * r, z)))
        ant = [Vector((q.x, q.y, 0)).length for q in out]
        linhas.append(alisar_anel(out, 2, fecha=False))
    img = textura_capa('T_casaco_' + tecido.name, *barra)
    pano = grade('casaco', linhas, material_textura('M_casaco_' + tecido.name, img))
    uv_grade(pano, len(linhas), seg)
    para_fora(pano, Vector((0, 0, 2.0)))
    espessura(pano, 0.035)
    sombrear_suave(pano)
    pesos_por_altura(pano, T_PESOS)
    frente = tubo('casaco_luz', [[l[0] + Vector((0, -0.03, 0)) for l in linhas], [l[-1] + Vector((0, -0.03, 0)) for l in linhas]],
                  0.018, luz, fechado=False)
    pesos_por_altura(frente, T_PESOS)
    cinto_l = [[Vector((p.x, p.y, 0)) * 1.05 + Vector((0, 0, z)) for p in alisar_anel(anel(c, Vector((0, 0.02, 1.80)), 0.085, 36, 2, b, piso=0.55), 1)]
               for z in (1.74, 1.86)]
    cinto = grade('cinto', cinto_l, m['escuro'], fechar_u=True)
    para_fora(cinto, Vector((0, 0, 1.8)))
    espessura(cinto, 0.04)
    pesos_por_altura(cinto, T_PESOS)
    fiv = no_osso([caixa('fivela', Vector((0, min(p.y for p in cinto_l[0]) - 0.03, 1.80)), (0.20, 0.07, 0.17), m['metal'], 0.02),
                   elipsoide('fivela_luz', Vector((0, min(p.y for p in cinto_l[0]) - 0.08, 1.80)), (0.05, 0.03, 0.05), luz, 10, 8)],
                  'Abdomen')
    gol = []
    if gola:
        gl = [alisar_anel(anel(c, Vector((0, 0.02, 2.66)), f, 33, 2, b, 24, 336, piso=0.55), 2, fecha=False) for f in (0.08, 0.16)]
        gl[1] = [p + Vector((0, 0, 0.13)) for p in gl[1]]
        g = grade('gola', gl, m['escuro'])
        para_fora(g, Vector((0, 0, 2.5)))
        espessura(g, 0.05)
        sombrear_suave(g)
        gol = no_osso([g, tubo('gola_luz', [gl[1]], 0.02, luz, fechado=False)], 'Torso')
    return [pano, frente, cinto] + fiv + gol


def a_sobretudo(c, m, luz):
    return a_casaco(c, m, luz, m['pano'], ((62, 42, 92), (34, 24, 50), (170, 100, 255)), 0.95, True) + a_ombreiras(c, m, luz, m['placa'])


def a_manto_lunar(c, m, luz):
    out = a_casaco(c, m, luz, m['pano'], ((176, 190, 228), (110, 122, 176), (225, 235, 255)), 1.15, False)
    # romeira curta sobre os ombros e lua no peito
    b = c.bvh_so('Torso', 'Shoulder.L', 'Shoulder.R')
    linhas = []
    for z, f in ((2.74, 0.02), (2.62, 0.08), (2.48, 0.13), (2.32, 0.17)):
        linhas.append(alisar_anel(anel(c, Vector((0, 0.02, max(z, 2.40))), f, 36, 2, b, piso=0.52), 3))
        for p in linhas[-1]:
            p.z = z
    rom = grade('romeira', linhas, m['seda'], fechar_u=True)
    para_fora(rom, Vector((0, 0, 2.4)))
    espessura(rom, 0.03)
    sombrear_suave(rom)
    borda = tubo('romeira_luz', [linhas[-1]], 0.02, luz)
    p = min(linhas[1], key=lambda q: q.y) + Vector((0, -0.07, -0.02))
    ext = [p + Vector((math.cos(t), 0, math.sin(t))) * 0.15 for t in np.linspace(0.6, 2 * math.pi - 0.6, 17)]
    inte = [p + Vector((0.08 + math.cos(t) * 0.105, 0, math.sin(t) * 0.105)) for t in np.linspace(0.85, 2 * math.pi - 0.85, 17)]
    lua = grade('lua', [ext, inte], luz)
    espessura(lua, 0.03)
    return out + no_osso([rom, borda, lua], 'Torso')


def a_saia_placas(c, m, luz, mat, n_placas, ate):
    """Placas penduradas do quadril (tassetas)."""
    b = c.bvh_so('Torso')
    out = []
    for i in range(n_placas):
        a = 360.0 * (i + 0.5) / n_placas
        w = 360.0 / n_placas * 0.40
        linhas = []
        for z, f in ((1.50, 0.06), (1.38, 0.10), (1.22, 0.15), (ate, 0.20)):
            fila = []
            for q in np.linspace(-1, 1, 5):
                r = math.radians(a + w * q)
                d = Vector((math.sin(r), -math.cos(r), 0))
                base = c.raio(Vector((0, 0.02, 1.48)), d, 2, f, b, padrao=0.6)
                corte = 0.09 * abs(q) if z == ate else 0
                fila.append(Vector((base.x, base.y, z + corte)))
            linhas.append(fila)
        p = grade('tasseta', linhas, mat)
        para_fora(p, Vector((0, 0, 1.4)))
        fio = tubo('tasseta_luz', [linhas[-1]], 0.014, luz, fechado=False)
        espessura(p, 0.035)
        out += [p, fio]
    return no_osso(out, 'Hips')


def a_joelhos(c, m, luz):
    out = []
    for l, s in (('L', 1), ('R', -1)):
        b = c.bvh_so('LowerLeg.' + l)
        p = a_frente(c, s * 0.637, 0.66, b, 0.03)
        j = elipsoide('joelheira', p, (0.15, 0.07, 0.17), m['escuro'], 14, 10)
        fio = caixa('joelheira_luz', p + Vector((0, -0.07, 0)), (0.16, 0.03, 0.03), luz, 0.008)
        out += no_osso([j, fio], 'LowerLeg.' + l)
    return out


def a_canela(c, m, luz, mat, z0, z1, frente_so):
    out = []
    for l in ('L', 'R'):
        out += c.placa('greva_' + l, 'LowerLeg.' + l,
                       lambda p, n, b: z0 < p.z < z1 and abs(n.z) < 0.8 and (not frente_so or p.y < 0.12), 0.035, 0.045, mat, luz, 0.014,
                       cortes=((2, z0), (2, z1)) + (((1, 0.12),) if frente_so else ()))
    return out


def a_coxa(c, m, luz, mat):
    out = []
    for l, s in (('L', 1), ('R', -1)):
        eixo = Vector((s * 0.65, -0.05, 0))
        linhas = []
        for z, r in ((1.32, 0.15), (1.26, 0.18), (1.10, 0.17), (0.98, 0.14)):
            linhas.append([eixo + Vector((math.sin(t) * r, -math.cos(t) * r, z)) for t in np.linspace(0, 2 * math.pi, 15)[:-1]])
        g = grade('coxote', linhas, mat, fechar_u=True)
        para_fora(g, eixo + Vector((0, 0, 1.15)))
        espessura(g, 0.03)
        fio = tubo('coxote_luz', [linhas[1]], 0.016, luz)
        out += no_osso([g, fio], 'UpperLeg.' + l)
    return out


def a_calca_tatica(c, m, luz):
    b = c.bvh_so('Torso')
    linhas = []
    for z, f in ((1.60, 0.035), (1.50, 0.05), (1.38, 0.07), (1.27, 0.09)):
        an = alisar_anel(anel(c, Vector((0, 0.02, max(z, 1.42))), f, 36, 2, b, piso=0.60), 1)
        linhas.append([Vector((p.x, p.y, z)) for p in an])
    q = grade('quadril', linhas, m['pano'], fechar_u=True)
    para_fora(q, Vector((0, 0, 1.45)))
    espessura(q, 0.03)
    sombrear_suave(q)
    out = [q, tubo('quadril_luz', [linhas[-1]], 0.014, luz)]
    for s in (-1, 1):  # bolsos laterais
        p = c.raio(Vector((0, 0.02, 1.46)), Vector((s, 0, 0)), 2, 0.12, b)
        out.append(caixa('bolso', p, (0.12, 0.30, 0.24), m['escuro'], 0.03))
    no_osso(out, 'Hips')
    return out + a_coxa(c, m, luz, m['pano']) + a_joelhos(c, m, luz)


def a_calca_blindada(c, m, luz):
    return a_saia_placas(c, m, luz, m['placa'], 8, 1.05) + a_coxa(c, m, luz, m['placa']) + \
        a_canela(c, m, luz, m['placa'], 0.30, 0.72, True) + a_joelhos(c, m, luz)


def a_grevas(c, m, luz):
    out = a_canela(c, m, luz, m['placa'], 0.12, 0.76, False) + a_coxa(c, m, luz, m['escuro'])
    for l, s in (('L', 1), ('R', -1)):
        b = c.bvh_so('LowerLeg.' + l)
        q = a_frente(c, s * 0.637, 0.60, b, 0.06)
        # joelho em cunha, com pistão de cada lado
        cunha = objeto_malha('cunha', [q + Vector(v) for v in ((-0.16, 0.10, 0), (0.16, 0.10, 0), (0, -0.10, 0.02), (0, 0.06, 0.26), (0, 0.05, -0.22))],
                             [(0, 2, 3), (2, 1, 3), (2, 0, 4), (1, 2, 4), (1, 0, 3), (0, 1, 4)], m['metal'])
        fio = tubo('cunha_luz', [[q + Vector((0, -0.09, 0.06)), q + Vector((0, 0.03, 0.22))]], 0.018, luz, fechado=False)
        ps = []
        for sx in (-1, 1):
            ps.append(cilindro('pistao', Vector((s * 0.637 + sx * 0.27, 0.02, 0.50)), 0.035, 0.42, (0, 0, 1), m['metal'], 12))
            ps.append(cilindro('pistao_camisa', Vector((s * 0.637 + sx * 0.27, 0.02, 0.40)), 0.055, 0.22, (0, 0, 1), m['escuro'], 12))
        out += no_osso([cunha, fio] + ps, 'LowerLeg.' + l)
    return out


def a_pe(c, m, luz, mat, magnetica):
    out = []
    for l, s in (('L', 1), ('R', -1)):
        nome = 'Foot.' + l
        out += c.placa('bota_' + l, nome, lambda p, n, b: n.z > -0.5, 0.03, 0.045, mat)
        pts = mundo(c.malhas[nome])
        xs, ys = [p.x for p in pts], [p.y for p in pts]
        cx, x0 = (min(xs) + max(xs)) / 2, (max(xs) - min(xs)) / 2 + 0.07
        y0, y1 = min(ys) - 0.07, max(ys) + 0.07
        contorno = []
        for t in np.linspace(0, 2 * math.pi, 25)[:-1]:  # sola em superelipse
            ct, st = math.cos(t), math.sin(t)
            contorno.append(Vector((cx + x0 * abs(ct) ** 0.6 * (1 if ct > 0 else -1),
                                    (y0 + y1) / 2 + (y1 - y0) / 2 * abs(st) ** 0.6 * (1 if st > 0 else -1), 0.05)))
        extra = [tubo('sola', [contorno], 0.045, m['escuro'])]
        if magnetica:
            extra.append(tubo('sola_luz', [[p + Vector((0, 0, 0.055)) for p in contorno]], 0.018, luz))
            for q in (0.30, 0.72):
                extra.append(cilindro('bobina', Vector((cx, y0 + (y1 - y0) * q, 0.235 if q > 0.5 else 0.21)), 0.11, 0.07, (0, 0, 1), m['metal'], 18))
                extra.append(cilindro('bobina_luz', Vector((cx, y0 + (y1 - y0) * q, 0.28 if q > 0.5 else 0.255)), 0.06, 0.03, (0, 0, 1), luz, 14))
        else:
            b = c.bvh_so(nome)
            cad = []
            for i, q in enumerate(np.linspace(0.28, 0.60, 4)):  # cadarço
                y = y0 + (y1 - y0) * q
                fila = []
                for x in np.linspace(-0.13, 0.13, 5):
                    hit, _, _, _ = b.ray_cast(Vector((cx + x, y + x * (0.3 if i % 2 else -0.3), 2)), Vector((0, 0, -1)), 3)
                    if hit is not None:
                        fila.append(hit + Vector((0, 0, 0.09)))
                if len(fila) > 2:
                    cad.append(fila)
            if cad:
                extra.append(tubo('cadarco', cad, 0.018, luz, fechado=False))
        out += no_osso(extra, nome)
    return out


def a_luvas(c, m, luz, blindada):
    """As mãos do androide já são manoplas enormes: a peça veste o antebraço e os nós dos dedos."""
    out = []
    mat = m['placa'] if blindada else m['pano']
    for l, s in (('L', 1), ('R', -1)):
        nome = 'Hand.' + l
        out += c.placa('luva_' + l, nome, lambda p, n, b: 1.62 < abs(p.x) < 2.60, 0.035, 0.05, mat, luz, 0.018,
                       cortes=((0, s * 1.62), (0, s * 2.60)), mats=('Main',))
        out += c.placa('dorso_' + l, nome, lambda p, n, b: abs(p.x) > 2.66 and (p.y > 0.0 or not blindada), 0.02, 0.035,
                       m['metal'] if blindada else m['escuro'], cortes=((0, s * 2.66), (1, 0.0)), mats=('Main',))
        b = c.bvh_so(nome)
        extra = []
        for x in ((1.85, 2.15, 2.45) if blindada else (2.15,)):
            r = [c.raio(Vector((s * x, -0.05, 2.46)), Vector((0, math.cos(t), math.sin(t))), 1.5, 0.075, b)
                 for t in np.linspace(0, 2 * math.pi, 21)[:-1]]
            extra.append(tubo('cinta', [r], 0.035, m['metal'] if blindada else m['escuro']))
        if blindada:
            topo = c.raio(Vector((s * 2.15, -0.05, 2.46)), Vector((0, 1, 0)), 1.5, 0.10, b)
            extra.append(caixa('celula', topo, (0.62, 0.10, 0.20), m['escuro'], 0.03))
            extra.append(caixa('celula_luz', topo + Vector((0, 0.055, 0)), (0.46, 0.03, 0.07), luz, 0.01))
            for x in (2.38, 1.92):
                for z in (0.17, -0.17):
                    extra += rebites('rebite', [c.raio(Vector((s * x, -0.05, 2.46 + z)), Vector((0, 1, 0)), 1.5, 0.08, b)], 0.035, m['metal'])
        else:
            topo = c.raio(Vector((s * 2.15, -0.05, 2.46)), Vector((0, 1, 0)), 1.5, 0.08, b)
            extra.append(caixa('tela', topo, (0.30, 0.06, 0.20), m['escuro'], 0.02))
            extra.append(caixa('tela_luz', topo + Vector((0, 0.035, 0)), (0.22, 0.02, 0.13), luz, 0.006))
        out += no_osso(extra, 'LowerArm.' + l)
    return out


def a_capa(c, m, luz):
    b = c.bvh_so('Torso')
    cols, rows = 21, 16
    linhas, ant = [], None
    for i in range(rows):
        t = i / (rows - 1)
        z = 2.66 - (2.66 - 0.42) * t
        meia = 0.60 + 0.34 * min(1, t * 3) + 0.10 * t
        fila = []
        for j in range(cols):
            u = j / (cols - 1) * 2 - 1
            x = u * meia
            hit, _, _, _ = b.ray_cast(Vector((max(-0.7, min(0.7, x)), 3, max(z, 1.45))), Vector((0, -1, 0)), 6)
            y = (hit.y if hit is not None and hit.y > 0 else 0.30) + 0.18 + 0.24 * min(1, t * 2)
            if ant is not None:
                y = max(y, ant[j])
            fila.append(Vector((x, y, z)))
        ant = [p.y for p in fila]
        linhas.append(fila)
    for i, fila in enumerate(linhas):
        t = i / (rows - 1)
        for j, p in enumerate(fila):
            u = j / (cols - 1) * 2 - 1
            p.y += (0.02 + 0.09 * t) * math.cos(u * math.pi * 3.5) + 0.35 * t * t - 0.10 * u * u * t
    pano = grade('capa', linhas, material_textura('M_capa', textura_capa('T_capa', (86, 40, 58), (48, 26, 40), m['neon'])))
    uv_grade(pano, rows, cols)
    if sum(p.normal.y for p in pano.data.polygons) < 0:
        pano.data.flip_normals()
    espessura(pano, 0.03)
    sombrear_suave(pano)
    pesos_por_altura(pano, [(2.1, {'Torso': 1}), (1.75, {'Abdomen': 1}), (1.3, {'Hips': 1})])
    gola = alisar_anel(anel(c, Vector((0, 0.02, 2.62)), 0.10, 36, 2, b, piso=0.55), 3)
    f = min(gola, key=lambda p: p.y)
    out = [tubo('capa_gola', [gola], 0.075, m['escuro']),
           elipsoide('broche', Vector((0, f.y - 0.07, f.z)), (0.13, 0.06, 0.13), m['metal'], 16, 10),
           elipsoide('broche_luz', Vector((0, f.y - 0.12, f.z)), (0.07, 0.04, 0.07), luz, 12, 8)]
    return [pano] + no_osso(out, 'Torso')


def mochila(centro, k, m, luz):
    """Mochila de campo com o dorso para +Y; k = escala."""
    x, y, z = centro
    out = [caixa('bolsa', (x, y + 0.20 * k, z - 0.05 * k), (0.86 * k, 0.40 * k, 0.92 * k), m['lona'], 0.09 * k),
           caixa('tampa', (x, y + 0.22 * k, z + 0.36 * k), (0.92 * k, 0.46 * k, 0.24 * k), m['escuro'], 0.07 * k),
           caixa('bolso', (x, y + 0.42 * k, z - 0.20 * k), (0.56 * k, 0.16 * k, 0.40 * k), m['escuro'], 0.05 * k),
           caixa('visor', (x, y + 0.51 * k, z - 0.14 * k), (0.26 * k, 0.03 * k, 0.07 * k), luz, 0.008 * k),
           cilindro('rolo', (x, y + 0.20 * k, z + 0.60 * k), 0.14 * k, 1.0 * k, (1, 0, 0), m['lona'], 20)]
    for s in (-1, 1):
        out.append(cilindro('cinta', (x + s * 0.32 * k, y + 0.20 * k, z + 0.60 * k), 0.15 * k, 0.06 * k, (1, 0, 0), m['escuro'], 20))
        c = Vector((x + s * 0.52 * k, y + 0.22 * k, z - 0.12 * k))
        out.append(cilindro('celula', c, 0.09 * k, 0.56 * k, (0, 0, 1), m['metal'], 16))
        for d in (-0.13, 0.13):
            out.append(cilindro('celula_luz', c + Vector((0, 0, d * k)), 0.095 * k, 0.05 * k, (0, 0, 1), luz, 16))
    return out


def a_mochila(c, m, luz):
    b = c.bvh_so('Torso')
    hit, _, _, _ = b.ray_cast(Vector((0, 3, 2.2)), Vector((0, -1, 0)), 6)
    out = mochila((0, hit.y + 0.04, 2.16), 1.0, m, luz)
    # alças: contornam o torso por cima do ombro, dos dois lados
    alcas = []
    for s in (-1, 1):
        pts = []
        for t in np.linspace(-20, 200, 17):
            r = math.radians(t)
            d = Vector((0, math.cos(r), math.sin(r)))
            ce = Vector((s * 0.40, 0.02, 2.30))
            pts.append(c.raio(ce, d, 2, 0.05, b, padrao=0.5))
        alcas.append(pts)
    out.append(tubo('alcas', alcas, 0.05, m['escuro'], fechado=False))
    return no_osso(out, 'Torso')


ANDROIDE = {
    'visor_hud': a_visor, 'capacete_neural': a_capacete, 'mascara_gas': a_mascara, 'tiara_runica': a_tiara,
    'elmo_pedra_viva': a_elmo_pedra, 'chassi_reforcado': a_chassi, 'sobretudo_runico': a_sobretudo,
    'manto_seda_lunar': a_manto_lunar, 'calca_tatica': a_calca_tatica, 'calca_blindada': a_calca_blindada,
    'grevas_titanio': a_grevas,
    'coturno_rua': lambda c, m, luz: a_pe(c, m, luz, m['pano'], False),
    'botas_magneticas': lambda c, m, luz: a_pe(c, m, luz, m['placa'], True),
    'luvas_taticas': lambda c, m, luz: a_luvas(c, m, luz, False),
    'manoplas': lambda c, m, luz: a_luvas(c, m, luz, True),
    'capa_vigia': a_capa, 'mochila_tatica': a_mochila,
}

# ------------------------------------------------------------------ robô de quatro patas
PATAS = [(p, l) for p in ('Front', 'Back') for l in ('L', 'R')]
RC = Vector((0, -0.10, 0.95))  # centro da carapaça


def r_topo(c, x, y, folga):
    hit, _, _, _ = c.bvh_so('QuadShell_Body').ray_cast(Vector((x, y, 3)), Vector((0, 0, -1)), 3)
    return Vector((x, y, (hit.z if hit is not None else 1.0) + folga))


def r_frente(c, x, z, folga):
    hit, _, _, _ = c.bvh_so('QuadShell_Body').ray_cast(Vector((x, -3, z)), Vector((0, 1, 0)), 6)
    return Vector((x, (hit.y if hit is not None else -0.6) - folga, z))


def r_casca(c, ang, el, folga):
    """Ponto da carapaça na direção (ang: 0 = frente; el: elevação em graus)."""
    r, e = math.radians(ang), math.radians(el)
    d = Vector((math.sin(r) * math.cos(e), -math.cos(r) * math.cos(e), math.sin(e)))
    return c.raio(RC, d, 2, folga, c.casca, padrao=0.45)


def r_visor(c, m, luz):
    linhas = []
    for el, f in ((-2, 0.012), (3, 0.030), (9, 0.034), (15, 0.028), (20, 0.012)):
        linhas.append(alisar_anel([r_casca(c, a, el, f) for a in np.linspace(-78, 78, 27)], 3, fecha=False))
    v = grade('visor', linhas, luz)
    para_fora(v, RC)
    espessura(v, 0.012)
    sombrear_suave(v)
    aro = tubo('visor_aro', [linhas[0], linhas[-1]], 0.013, m['escuro'], fechado=False)
    lat = [cilindro('visor_eixo', (linhas[0][i] + linhas[-1][i]) / 2, 0.055, 0.05, (1, 0, 0), m['metal'], 18) for i in (0, -1)]
    return no_osso([v, aro] + lat, 'Body')


def r_capacete(c, m, luz):
    linhas = []
    for el, f in ((38, 0.020), (46, 0.034), (56, 0.040), (68, 0.044), (80, 0.046)):
        linhas.append(alisar_anel([r_casca(c, a, el, f) for a in np.linspace(-180, 180, 33)[:-1]], 2))
    casco = grade('casco', linhas, m['casco'], fechar_u=True)
    bm = bmesh.new()
    bm.from_mesh(casco.data)
    bm.verts.ensure_lookup_table()
    ult = bm.verts[-32:]
    topo = bm.verts.new(sum((v.co for v in ult), Vector()) / 32 + Vector((0, 0, 0.004)))
    for j in range(32):
        bm.faces.new((ult[j], ult[(j + 1) % 32], topo))
    bm.to_mesh(casco.data)
    bm.free()
    para_fora(casco, RC)
    espessura(casco, 0.022)
    sombrear_suave(casco)
    borda = tubo('casco_luz', [linhas[0]], 0.012, luz)
    crista = [r_casca(c, 0, e, 0.085) for e in np.linspace(42, 88, 6)] + [r_casca(c, 180, e, 0.085) for e in np.linspace(84, 80, 2)]
    cb = tubo('crista', [crista], 0.028, m['metal'], fechado=False)
    cl = tubo('crista_luz', [[p + (p - RC).normalized() * 0.026 for p in crista]], 0.012, luz, fechado=False)
    out = [casco, borda, cb, cl]
    for s in (-1, 1):
        p = r_casca(c, 118 * s, 48, 0.05)
        out.append(cilindro('antena', p + Vector((0, 0.03, 0.14)), 0.010, 0.30, (0, 0.2, 1), m['metal'], 8))
        out.append(elipsoide('antena_luz', p + Vector((0, 0.06, 0.29)), (0.022, 0.022, 0.022), luz, 10, 8))
    return no_osso(out, 'Body')


def r_mascara(c, m, luz):
    linhas = []
    for el, f in ((-22, 0.015), (-15, 0.045), (-8, 0.060), (-1, 0.050), (5, 0.015)):
        fila = []
        for a in np.linspace(-34, 34, 15):
            p = r_casca(c, a, el, f)
            p.y -= 0.05 * math.cos(math.radians(a) * 2.4) ** 2
            fila.append(p)
        linhas.append(alisar_anel(fila, 2, fecha=False))
    g = grade('focinheira', linhas, m['borracha'])
    para_fora(g, RC)
    espessura(g, 0.018)
    sombrear_suave(g)
    out = [g]
    for s in (-1, 1):
        d = Vector((0.55 * s, -0.8, -0.18)).normalized()
        p = r_casca(c, 30 * s, -9, 0.05)
        out.append(cilindro('filtro', p + d * 0.05, 0.075, 0.13, d, m['metal'], 20))
        for q in range(2):
            out.append(cilindro('filtro_aro', p + d * (0.02 + 0.045 * q), 0.082, 0.012, d, m['escuro'], 20))
        out.append(cilindro('filtro_luz', p + d * 0.118, 0.045, 0.012, d, luz, 16))
        pts = alisar_anel([r_casca(c, a * s, -6 + (a - 40) * 0.10, 0.02) for a in np.linspace(40, 100, 7)], 1, fecha=False)
        out.append(tubo('mangueira', [pts], 0.020, m['borracha'], fechado=False))
    return no_osso(out, 'Body')


def r_tiara(c, m, luz):
    pts = alisar_anel([r_casca(c, a, 40 + 8 * max(0, math.cos(math.radians(a))) ** 3, 0.030) for a in np.linspace(-118, 118, 41)], 2, fecha=False)
    out = [tubo('tiara', [pts], 0.016, m['prata'], fechado=False),
           tubo('tiara_fio', [[p + Vector((0, 0, 0.028)) for p in pts]], 0.007, luz, fechado=False)]
    f = r_casca(c, 0, 50, 0.055)
    out.append(elipsoide('gema', f, (0.040, 0.030, 0.062), luz, 6, 4))
    for s in (-1, 1):
        for a, alt in ((13, 0.12), (26, 0.085), (40, 0.055)):
            p = r_casca(c, a * s, 47, 0.030)
            out.append(objeto_malha('ponta', [p + Vector((-0.022, 0, 0)), p + Vector((0.022, 0, 0)), p + Vector((0, 0.03, 0)),
                                              p + Vector((0.02 * s, 0, alt))], [(0, 1, 3), (1, 2, 3), (2, 0, 3), (1, 0, 2)], m['prata']))
    return no_osso(out, 'Body')


def r_elmo_pedra(c, m, luz):
    out = []
    rnd = np.random.default_rng(9)
    i = 0
    for el, passo, t in ((40, 30, 0.105), (60, 45, 0.120), (82, 120, 0.150)):
        for a in np.arange(-180 + el, 180 + el, passo):
            if abs((a + 180) % 360 - 180) > 118 and el < 80:  # atrás a carapaça é aberta
                continue
            p = r_casca(c, a, el, 0.0)
            q = t * (0.85 + 0.35 * rnd.random())
            out.append(pedra('rocha', p, (q, q, q * 0.62), 40 + i, m['rocha2' if i % 3 == 0 else 'rocha']))
            i += 1
    veios = [alisar_anel([r_casca(c, a + 7 * math.sin(e), e, 0.062) for e in np.linspace(36, 78, 7)], 1, fecha=False)
             for a in (-110, -72, -36, 0, 36, 72, 110)]
    out.append(tubo('veios', veios, 0.011, luz, fechado=False))
    return no_osso(out, 'Body')


def r_placa_lateral(c, m, luz, mat):
    """Saias laterais e traseira da carapaça, em três chapas por lado."""
    out = []
    for s in (-1, 1):
        for a0, a1 in ((52, 80), (84, 112), (116, 144)):
            linhas = [alisar_anel([r_casca(c, a * s, el, f) for a in np.linspace(a0, a1, 7)], 1, fecha=False)
                      for el, f in ((0, 0.030), (10, 0.036), (22, 0.036), (32, 0.026))]
            p = grade('chapa', linhas, mat)
            para_fora(p, RC)
            laço = linhas[0] + [l[-1] for l in linhas[1:-1]] + linhas[-1][::-1] + [l[0] for l in linhas[1:-1]][::-1]
            fio = tubo('chapa_luz', [[q + (q - RC).normalized() * 0.018 for q in laço]], 0.0065, luz)
            espessura(p, 0.022)
            out += [p, fio]
            out += rebites('rebite', [linhas[i][j] + (linhas[i][j] - RC).normalized() * 0.026 for i in (1, 2) for j in (1, -2)],
                           0.012, m['metal'])
    return out


def r_chassi(c, m, luz):
    out = r_placa_lateral(c, m, luz, m['placa'])
    p = r_frente(c, 0, 0.98, 0.02)
    out += [cilindro('nucleo_base', p, 0.085, 0.06, (0, 1, 0.25), m['escuro'], 24),
            cilindro('nucleo_aro', p + Vector((0, -0.03, 0)), 0.070, 0.02, (0, 1, 0.25), m['metal'], 24),
            cilindro('nucleo', p + Vector((0, -0.042, 0)), 0.048, 0.02, (0, 1, 0.25), luz, 20)]
    return no_osso(out, 'Body')


def r_pano(c, m, luz, cores, ate, seg=49, ini=16, fim=344):
    """Gualdrapa: pano que cai da carapaça em volta do corpo, aberto na frente."""
    linhas = []
    for i in range(12):
        t = i / 11
        fila = []
        for j, a in enumerate(np.linspace(ini, fim, seg)):
            if t < 0.45:
                p = r_casca(c, a, 34 - 34 * t / 0.45, 0.036)
            else:
                q = r_casca(c, a, 0, 0.036)
                g = (t - 0.45) / 0.55
                d = Vector((q.x, q.y - RC.y, 0)).normalized()
                p = q + d * (0.06 * g + 0.022 * g * math.cos(j * math.pi / 2.0)) + Vector((0, 0, (ate - q.z) * g))
            fila.append(p)
        linhas.append(alisar_anel(fila, 1, fecha=False))
    pano = grade('gualdrapa', linhas, material_textura('M_gualdrapa', textura_capa('T_gualdrapa', *cores)))
    uv_grade(pano, len(linhas), seg)
    para_fora(pano, RC)
    fios = tubo('gualdrapa_luz', [linhas[0], linhas[-1], [l[0] for l in linhas], [l[-1] for l in linhas]], 0.008, luz, fechado=False)
    espessura(pano, 0.012)
    sombrear_suave(pano)
    return [pano, fios]


def r_sobretudo(c, m, luz):
    out = r_pano(c, m, luz, ((62, 42, 92), (34, 24, 50), (170, 100, 255)), 0.62)
    for s in (-1, 1):  # ombreiras sobre as patas da frente
        p = r_casca(c, 48 * s, 22, 0.03)
        o = elipsoide('ombreira', p, (0.13, 0.13, 0.09), m['placa'], 18, 12)
        out += [o, tubo('ombreira_luz', [[p + Vector((math.cos(t) * 0.133, math.sin(t) * 0.133, 0.0)) for t in np.linspace(0, 2 * math.pi, 21)[:-1]]], 0.009, luz)]
    return no_osso(out, 'Body')


def r_manto_lunar(c, m, luz):
    out = r_pano(c, m, luz, ((176, 190, 228), (110, 122, 176), (225, 235, 255)), 0.70)
    p = r_frente(c, 0, 1.02, 0.035)
    ext = [p + Vector((math.cos(t), 0, math.sin(t))) * 0.075 for t in np.linspace(0.6, 2 * math.pi - 0.6, 17)]
    inte = [p + Vector((0.04 + math.cos(t) * 0.052, 0, math.sin(t) * 0.052)) for t in np.linspace(0.85, 2 * math.pi - 0.85, 17)]
    lua = grade('lua', [ext, inte], luz)
    espessura(lua, 0.018)
    return no_osso(out + [lua], 'Body')


def r_segmento(c, ossos, lim, afasta, grossura, mat, luz):
    out = []
    for p, l in PATAS:
        nomes = {'%s_%s.%s' % (p, o, l) for o in ossos}
        out += c.placa('pata_%s%s' % (p, l), 'QuadShell_Legs', lambda q, n, b, nomes=nomes: b in nomes and lim(q, n),
                       afasta, grossura, mat, None)
    return out


def r_faixas(c, osso, prox, fracoes, folga, raio, mat):
    """Anéis em volta de um segmento da pata."""
    out = []
    b = c.bvh_so('QuadShell_Legs')
    for p, l in PATAS:
        a = cr.osso_mundo(c.ra, '%s_%s.%s' % (p, osso, l))
        z = cr.osso_mundo(c.ra, '%s_%s.%s' % (p, prox, l))
        eixo = (z - a).normalized()
        aneis = [cr.anel_em_volta(b, a.lerp(z, f), eixo, folga, seg=16, alcance=0.14) for f in fracoes]
        out += no_osso([tubo('anel', aneis, raio, mat)], '%s_%s.%s' % (p, osso, l))
    return out


def r_coxa_placa(c, m, luz, mat, osso, prox, f0, f1, larg, folga):
    """Escudo arqueado do lado de fora de cada segmento."""
    out = []
    b = c.bvh_so('QuadShell_Legs')
    for p, l in PATAS:
        a = cr.osso_mundo(c.ra, '%s_%s.%s' % (p, osso, l))
        z = cr.osso_mundo(c.ra, '%s_%s.%s' % (p, prox, l))
        eixo = (z - a).normalized()
        fora = Vector((a.x + z.x, a.y + z.y, 0)).normalized() + Vector((0, 0, 0.8))
        fora = (fora - eixo * fora.dot(eixo)).normalized()
        lado = eixo.cross(fora).normalized()
        linhas = []
        for f in np.linspace(f0, f1, 7):
            ce = a.lerp(z, f)
            w = larg * (0.70 + 0.30 * math.sin(math.pi * (f - f0) / (f1 - f0)))
            fila = []
            for q in np.linspace(-1, 1, 7):
                r = q * math.radians(w)
                d = fora * math.cos(r) + lado * math.sin(r)
                hit, _, _, _ = b.ray_cast(ce + d * 0.2, -d, 0.2)
                fila.append(ce + d * (((hit - ce).length if hit is not None else 0.05) + folga))
            linhas.append(alisar_anel(fila, 2, fecha=False))
        g = grade('escudo', linhas, mat)
        para_fora(g, a.lerp(z, (f0 + f1) / 2))
        meio = [linhas[i][3] + fora * 0.016 for i in range(1, 6)]
        fio = tubo('escudo_luz', [meio], 0.008, luz, fechado=False)
        espessura(g, 0.014)
        sombrear_suave(g)
        out += no_osso([g, fio], '%s_%s.%s' % (p, osso, l))
    return out


def ponta_pata(c, p, l):
    """Vetor até a ponta da pata (o osso Leg3 não tem filho)."""
    a = cr.osso_mundo(c.ra, '%s_Leg3.%s' % (p, l))
    pts = [q for q in mundo(c.malhas['QuadShell_Legs']) if q.x * a.x > 0 and q.y * a.y > 0]
    return a, min(pts, key=lambda q: q.z)


def r_calca_tatica(c, m, luz):
    return r_coxa_placa(c, m, luz, m['pano'], 'Leg1', 'Leg2', 0.08, 0.80, 95, 0.012) + \
        r_faixas(c, 'Leg2', 'Leg3', (0.35, 0.65), 0.012, 0.012, m['escuro']) + \
        r_faixas(c, 'Leg1', 'Leg2', (0.5,), 0.026, 0.010, m['escuro'])


def r_calca_blindada(c, m, luz):
    return r_coxa_placa(c, m, luz, m['placa'], 'Leg1', 'Leg2', 0.02, 0.85, 80, 0.022) + \
        r_coxa_placa(c, m, luz, m['placa'], 'Leg2', 'Leg3', 0.12, 0.82, 85, 0.020)


def r_grevas(c, m, luz):
    out = r_coxa_placa(c, m, luz, m['placa'], 'Leg2', 'Leg3', 0.08, 0.86, 100, 0.018)
    for p, l in PATAS:  # joelho em cunha com pistão
        a = cr.osso_mundo(c.ra, '%s_Leg3.%s' % (p, l))
        r = Vector((a.x, a.y, 0)).normalized()
        t = Vector((-r.y, r.x, 0))
        q = a + r * 0.07 + Vector((0, 0, 0.02))
        cunha = objeto_malha('cunha', [q - t * 0.06, q + t * 0.06, q + r * 0.09, q + Vector((0, 0, 0.13)), q - Vector((0, 0, 0.09))],
                             [(0, 2, 3), (2, 1, 3), (2, 0, 4), (1, 2, 4), (1, 0, 3), (0, 1, 4)], m['metal'])
        para_fora(cunha, q)
        fio = tubo('cunha_luz', [[q + r * 0.092, q + r * 0.02 + Vector((0, 0, 0.12))]], 0.008, luz, fechado=False)
        out += no_osso([cunha, fio], '%s_Leg3.%s' % (p, l))
    return out + r_faixas(c, 'Leg1', 'Leg2', (0.45, 0.60), 0.014, 0.012, m['metal'])


def r_pes(c, m, luz, mat, magnetica):
    out = []
    b = c.bvh_so('QuadShell_Legs')
    for p, l in PATAS:
        a, z = ponta_pata(c, p, l)
        eixo = (z - a).normalized()
        fs = (0.52, 0.56, 0.72, 0.88, 0.97)
        aneis = [cr.anel_em_volta(b, a.lerp(z, f), eixo, g, seg=14, alcance=0.14) for f, g in zip(fs, (0.022, 0.015, 0.014, 0.014, 0.020))]
        bota = grade('bota', aneis, mat, fechar_u=True)
        para_fora(bota, a.lerp(z, 0.75))
        espessura(bota, 0.010)
        extra = [bota]
        r = Vector((a.x, a.y, 0)).normalized()
        pe = Vector((z.x, z.y, 0.028))
        if magnetica:
            extra += [cilindro('ima', pe, 0.095, 0.045, (0, 0, 1), m['metal'], 22),
                      cilindro('ima_luz', pe + Vector((0, 0, 0.026)), 0.080, 0.012, (0, 0, 1), luz, 22),
                      tubo('bota_luz', [aneis[0]], 0.009, luz)]
        else:
            sola = cilindro('sola', pe, 0.075, 0.05, (0, 0, 1), m['escuro'], 18)
            bico = elipsoide('biqueira', pe + r * 0.045 + Vector((0, 0, 0.025)), (0.06, 0.06, 0.05), m['escuro'], 14, 10)
            extra += [sola, bico, tubo('cadarco', aneis[1:4], 0.007, luz)]
        out += no_osso(extra, '%s_Leg3.%s' % (p, l))
    return out


def r_canhoes(c, m, luz, blindada):
    """O robô não tem mãos: a peça veste os dois canhões."""
    out = []
    b = c.bvh_so('QuadShell_Body')
    pts = mundo(c.malhas['QuadShell_Body'])
    ponta = min(p.y for p in pts)
    for l, s in (('L', 1), ('R', -1)):
        g = cr.osso_mundo(c.ra, 'Gun.' + l)
        bico = [p for p in pts if p.y < ponta + 0.02 and p.x * s > 0]
        ce = sum(bico, Vector()) / len(bico)
        base = Vector((g.x, -0.50, g.z + (ce.z - g.z) * (g.y + 0.50) / (g.y - ce.y) if abs(g.y - ce.y) > 1e-4 else g.z))
        eixo = (ce - base).normalized()
        r0 = max((p - ce).length for p in bico)
        comp = (ce - base).length
        extra = []
        perfil = ((0.10, 1.75), (0.16, 1.9), (0.55, 1.6), (0.60, 1.35)) if blindada else ((0.12, 1.45), (0.20, 1.55), (0.62, 1.5), (0.68, 1.35))
        u = eixo.orthogonal().normalized()
        v = eixo.cross(u)
        aneis = [[base.lerp(ce, f) + (u * math.cos(t) + v * math.sin(t)) * r0 * k for t in np.linspace(0, 2 * math.pi, 19)[:-1]] for f, k in perfil]
        man = grade('manga', aneis, m['placa'] if blindada else m['pano'], fechar_u=True)
        para_fora(man, base.lerp(ce, 0.4))
        espessura(man, 0.010)
        extra += [man, tubo('manga_luz', [aneis[1], aneis[2]], 0.007, luz)]
        if blindada:
            extra.append(cilindro('freio', ce - eixo * 0.03, r0 * 1.7, 0.09, eixo, m['metal'], 18))
            extra.append(cilindro('freio_luz', ce - eixo * 0.03, r0 * 1.78, 0.018, eixo, luz, 18))
            for t in np.linspace(0, 2 * math.pi, 5)[:-1]:
                d = u * math.cos(t) + v * math.sin(t)
                q = base.lerp(ce, 0.36) + d * r0 * 1.95
                extra.append(elipsoide('nervura', q, (0.014, comp * 0.20, 0.014), m['metal'], 10, 8))
        else:
            for f in (0.30, 0.45):
                extra.append(cilindro('cinta', base.lerp(ce, f), r0 * 1.72, 0.022, eixo, m['escuro'], 18))
        out += no_osso(extra, 'Gun.' + l)
    return out


def r_capa(c, m, luz):
    cols, rows = 21, 15
    linhas = []
    for i in range(rows):
        t = i / (rows - 1)
        fila = []
        for j in range(cols):
            u = j / (cols - 1) * 2 - 1
            if t < 0.45:
                y = 0.02 + (0.40 - 0.02) * t / 0.45
                x = u * (0.34 + 0.10 * t / 0.45)
                p = r_topo(c, x, min(y, 0.36), 0.035)
                p.y = y
            else:
                g = (t - 0.45) / 0.55
                x = u * (0.44 + 0.10 * g)
                p = r_topo(c, u * 0.44, 0.36, 0.035)
                p = Vector((x, 0.40 + 0.20 * math.sin(g * math.pi / 2) + 0.10 * g, p.z + (0.34 - p.z) * g ** 1.25))
                p.y += 0.03 * g * math.cos(u * math.pi * 3.5)
            fila.append(p)
        linhas.append(alisar_anel(fila, 2, fecha=False))
    for _ in range(3):
        for i in range(1, rows - 1):
            for j in range(cols):
                linhas[i][j].z = max(linhas[i][j].z, (linhas[i - 1][j].z + linhas[i + 1][j].z) / 2) if i < rows * 0.5 else linhas[i][j].z
    pano = grade('capa', linhas, material_textura('M_capa', textura_capa('T_capa', (86, 40, 58), (48, 26, 40), m['neon'])))
    uv_grade(pano, rows, cols)
    para_fora(pano, Vector((0, -0.2, 0.6)))
    espessura(pano, 0.012)
    sombrear_suave(pano)
    gola = tubo('capa_gola', [linhas[0]], 0.028, m['escuro'], fechado=False)
    out = [pano, gola]
    for s, i in ((-1, 0), (1, -1)):
        q = linhas[0][i]
        out += [elipsoide('broche', q + Vector((0, 0, 0.02)), (0.045, 0.045, 0.025), m['metal'], 14, 8),
                elipsoide('broche_luz', q + Vector((0, 0, 0.04)), (0.024, 0.024, 0.014), luz, 10, 8)]
    return no_osso(out, 'Body')


def r_mochila(c, m, luz):
    """A mesma mochila, deitada sobre o fim da carapaça e presa por duas cintas."""
    itens = mochila((0, 0, 0), 0.42, m, luz)
    p = r_topo(c, 0, 0.17, 0.0)
    q = r_topo(c, 0, 0.02, 0.0)
    inc = math.atan2(p.z - q.z, 0.15)
    for o in itens:
        for v in o.data.vertices:
            x, y, z = v.co  # dorso (+Y) vira para cima; topo da mochila para a frente
            yy, zz = -z, y
            v.co = Vector((x, 0.17 + yy * math.cos(inc) - zz * math.sin(inc), p.z + yy * math.sin(inc) + zz * math.cos(inc)))
        o.data.update()
    cintas = []
    for y in (0.08, 0.28):
        cintas.append([r_topo(c, x, y, 0.012) for x in np.linspace(-0.50, 0.50, 17)])
    itens.append(tubo('cintas', cintas, 0.014, m['escuro'], fechado=False))
    return no_osso(itens, 'Body')


ROBO = {
    'visor_hud': r_visor, 'capacete_neural': r_capacete, 'mascara_gas': r_mascara, 'tiara_runica': r_tiara,
    'elmo_pedra_viva': r_elmo_pedra, 'chassi_reforcado': r_chassi, 'sobretudo_runico': r_sobretudo,
    'manto_seda_lunar': r_manto_lunar, 'calca_tatica': r_calca_tatica, 'calca_blindada': r_calca_blindada,
    'grevas_titanio': r_grevas,
    'coturno_rua': lambda c, m, luz: r_pes(c, m, luz, m['pano'], False),
    'botas_magneticas': lambda c, m, luz: r_pes(c, m, luz, m['placa'], True),
    'luvas_taticas': lambda c, m, luz: r_canhoes(c, m, luz, False),
    'manoplas': lambda c, m, luz: r_canhoes(c, m, luz, True),
    'capa_vigia': r_capa, 'mochila_tatica': r_mochila,
}

# cor da placa e do pano por item; o neon é o mesmo das outras raças
CORES = {
    'chassi_reforcado': dict(neon=(80, 200, 255), placa=(150, 164, 188), pano=(60, 66, 84)),
    'grevas_titanio': dict(neon=(80, 200, 255), placa=(160, 172, 196), pano=(60, 66, 84)),
    'sobretudo_runico': dict(placa=(120, 112, 150), pano=(62, 42, 92)),
    'calca_tatica': dict(placa=(90, 100, 130), pano=(66, 76, 100)),
    'coturno_rua': dict(placa=(84, 78, 74), pano=(84, 74, 68)),
    'botas_magneticas': dict(placa=(100, 110, 146), pano=(60, 66, 84)),
    'luvas_taticas': dict(placa=(96, 104, 124), pano=(58, 62, 78)),
}


def materiais(item):
    cor = CORES.get(item, {})
    neon = cor.get('neon') or cr.ITENS[item]['neon']
    m = dict(
        neon=neon,
        placa=material('M_%s_placa' % item, cor.get('placa', (150, 156, 172)), 0.7, 0.35),
        casco=material('M_%s_casco' % item, (62, 72, 96), 0.5, 0.3),
        pano=material('M_%s_pano' % item, cor.get('pano', (74, 78, 92)), 0.0, 0.85),
        seda=material('M_%s_seda' % item, (196, 206, 238), 0.0, 0.5),
        lona=material('M_%s_lona' % item, (70, 76, 70), 0.0, 0.9),
        escuro=material('M_%s_escuro' % item, (40, 42, 52), 0.2, 0.6),
        borracha=material('M_%s_borracha' % item, (58, 62, 56), 0.0, 0.75),
        metal=material('M_%s_metal' % item, (178, 184, 198), 0.9, 0.3),
        prata=material('M_%s_prata' % item, (205, 210, 225), 0.9, 0.25),
        rocha=material('M_%s_rocha' % item, (128, 116, 100), 0.0, 0.95),
        rocha2=material('M_%s_lasca' % item, (168, 154, 132), 0.0, 0.95),
    )
    return m, material('Neon_%s' % item, neon, rug=0.3)


def carapaca(c):
    """Só a carapaça do robô (sem canhões), para os raios não pegarem o cano."""
    o = c.malhas['QuadShell_Body']
    nomes = {g.index: g.name for g in o.vertex_groups}
    canhao = {v.index for v in o.data.vertices for g in v.groups if nomes[g.group].startswith('Gun') and g.weight > 0.5}
    pts = mundo(o)
    return cr.BVHTree.FromPolygons(pts, [list(p.vertices) for p in o.data.polygons if not any(i in canhao for i in p.vertices)])


def juntar(objs):
    """Uma malha só (por peça) deixa menos chamadas de desenho no jogo."""
    bpy.ops.object.select_all(action='DESELECT')
    for o in objs:
        o.select_set(True)
    bpy.context.view_layer.objects.active = objs[0]
    bpy.ops.object.join()
    return [objs[0]]


def main():
    global PERS_DIR
    args = sys.argv[sys.argv.index('--') + 1:]
    PERS_DIR, saida = args[:2]
    so = set(args[2:])
    for raca, tabela in (('androide', ANDROIDE), ('robo', ROBO)):
        if os.environ.get('RACAS') and raca not in os.environ['RACAS'].split(','):
            continue
        for item, fn in tabela.items():
            if so and item not in so:
                continue
            c = Corpo(raca)
            if raca == 'robo':
                c.casca = carapaca(c)
            m, luz = materiais(item)
            pecas = fn(c, m, luz)
            for o in c.malhas.values():
                bpy.data.objects.remove(o)
            cr.exportar(c.ra, juntar(pecas), os.path.join(saida, item, raca + '.glb'))


if __name__ == '__main__':
    main()
