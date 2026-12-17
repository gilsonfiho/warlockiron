"""Gera as roupas e armaduras vestíveis (itens de cabeça, torso e pernas), uma
por raça, no esqueleto UAL dos personagens.

Base: peças modulares CC0 de "Modular Character Outfits - Fantasy" (Quaternius),
que já vêm riggadas no esqueleto UAL. Para cada raça o script:
  1. leva a peça do esqueleto da roupa para o da raça (osso a osso, com a
     escala do comprimento de cada osso);
  2. ajusta a peça por fora do corpo da raça (empurra para fora o que ficou
     dentro e espalha o empurrão pela malha, sem amassar a forma);
  3. recolore a textura conforme a paleta do item (pano, couro, metal...);
  4. soma faixas neon nas bordas e os detalhes feitos aqui (visor, capacete,
     máscara de gás, tiara, reator no peito, joelheiras);
  5. exporta um .glb só com o esqueleto e a peça (sem animação):
     assets/models/outfits/<item>/<raca>.glb

Uso (Blender 4.x/5.x ou o módulo bpy do pip):
  blender -b --python criar_roupas.py -- <pasta "Modular Parts"> <assets/models/characters> <saida> [item ...]
  python -I criar_roupas.py -- ...   (com `pip install bpy`)

Malhas com "neon" no nome do material brilham no jogo (emissivo).
"""
import bpy, bmesh, sys, os, math, colorsys
import numpy as np
from mathutils import Vector, Matrix
from mathutils.bvhtree import BVHTree
from mathutils.kdtree import KDTree

args = sys.argv[sys.argv.index('--') + 1:]
PECAS_DIR, PERS_DIR, SAIDA = args[0], args[1], args[2]
SO_ITENS = set(args[3:])

# corpo base de cada raça jogável com esqueleto UAL; 'F' usa as peças femininas
RACAS = {
    'humano': ('human_base_male.glb', 'M'),
    'elfo': ('elf_realistic.glb', 'M'),
    'anao': ('dwarf_realistic.glb', 'M'),
    'orc': ('orc_realistic.glb', 'M'),
    'ia_holografica': ('hologram_ai_female.glb', 'F'),
}

PARTES = {
    'M': dict(RBody='Male_Ranger_Body', RArms='Male_Ranger_Arms', RLegs='Male_Ranger_Legs',
              RBoots='Male_Ranger_Feet_Boots', Hood='Male_Ranger_Head_Hood', Pauldron='Male_Ranger_Acc_Pauldron',
              PBody='Male_Peasant_Body', PArms='Male_Peasant_Arms', PLegs='Male_Peasant_Legs',
              PFeet='Male_Peasant_Feet'),
    'F': dict(RBody='Female_Ranger_Body', RArms='Female_Ranger_Arms', RLegs='Female_Ranger_Legs',
              RBoots='Female_Ranger_Feet', Hood='Female_Ranger_Head_Hood', Pauldron='Female_Ranger_Acc_Pauldrons',
              PBody='Female_Peasant_Body', PArms='Female_Peasant_Arms', PLegs='Female_Peasant_Legs',
              PFeet='Female_Peasant_Feet'),
}

# Classes de cor da textura original: verde (pano do ranger), claro (pano do
# camponês), ocre (detalhes), metal (fivelas) e escuro (couro, calça).
# Cada item troca cada classe por um tom (o brilho do pixel é mantido).
ITENS = {
    'jaqueta_kevlar': dict(slot='torso', partes=['RBody', 'RArms'], neon=(255, 46, 196),
                           bordas=['RBody', 'RArms'],
                           paleta=dict(verde=(58, 62, 84), claro=(84, 88, 108), ocre=(110, 96, 130),
                                       escuro=(40, 38, 48), metal=(175, 180, 195))),
    'manto_bosque': dict(slot='torso', partes=['PBody', 'PArms'], neon=(80, 220, 140), bordas=['PBody', 'PArms'],
                         paleta=dict(verde=(80, 150, 90), claro=(96, 150, 100), ocre=(170, 210, 120),
                                     escuro=(56, 44, 34), metal=(190, 210, 200))),
    'couraca_reator': dict(slot='torso', partes=['RBody', 'RArms', 'Pauldron'], neon=(255, 196, 70),
                           bordas=['RBody'], extras=['reator'],
                           paleta=dict(verde=(84, 88, 100), claro=(96, 98, 108), ocre=(200, 160, 80),
                                       escuro=(92, 62, 36), metal=(215, 175, 95))),
    'sobretudo_runico': dict(slot='torso', partes=['PBody', 'PArms', 'Pauldron'], neon=(160, 80, 255),
                             bordas=['PBody', 'PArms'],
                             paleta=dict(verde=(70, 44, 100), claro=(46, 34, 60), ocre=(120, 80, 170),
                                         escuro=(26, 22, 32), metal=(185, 185, 205))),
    'calca_tatica': dict(slot='pernas', partes=['PLegs', 'RBoots'], neon=(0, 200, 255), extras=['joelheiras'],
                         paleta=dict(verde=(70, 80, 104), claro=(84, 94, 120), ocre=(90, 100, 130),
                                     escuro=(44, 48, 62), metal=(160, 170, 190))),
    'botas_magneticas': dict(slot='pernas', partes=['RBoots'], neon=(120, 140, 255), bordas=['RBoots'],
                             paleta=dict(verde=(60, 66, 84), claro=(70, 76, 96), ocre=(90, 96, 130),
                                         escuro=(40, 44, 56), metal=(165, 175, 205))),
    'visor_hud': dict(slot='cabeca', partes=[], extras=['visor'], neon=(0, 236, 255)),
    'capacete_neural': dict(slot='cabeca', partes=[], extras=['capacete'], neon=(120, 180, 255)),
    'mascara_gas': dict(slot='cabeca', partes=[], extras=['mascara'], neon=(255, 170, 60)),
    'tiara_runica': dict(slot='cabeca', partes=[], extras=['tiara'], neon=(200, 140, 255)),
}

CAMADA = {'Belt': 2, 'Pauldron': 2, 'Bracer': 2, 'Boots': 2, 'Feet': 2, 'Legs': 0}  # resto: 1
MAX_VERTS = 2200


def lin(c):
    return tuple((x / 255.0) ** 2.2 for x in c) + (1.0,)


# ------------------------------------------------------------------ cena
def limpar():
    _cache_tex.clear()
    bpy.ops.wm.read_factory_settings(use_empty=True)


def importar(path):
    antes = set(bpy.data.objects)
    bpy.ops.import_scene.gltf(filepath=path)
    novos = [o for o in bpy.data.objects if o not in antes]
    for o in list(novos):
        if o.type == 'MESH' and o.name.startswith('Icosphere'):
            novos.remove(o)
            bpy.data.objects.remove(o)
    return novos


def mundo(o):
    """Vértices em coordenadas do mundo, na pose de repouso."""
    return [o.matrix_world @ v.co for v in o.data.vertices]


def bvh_de(objs):
    verts, polys = [], []
    for o in objs:
        base = len(verts)
        verts += mundo(o)
        polys += [[base + i for i in p.vertices] for p in o.data.polygons]
    return BVHTree.FromPolygons(verts, polys), verts


def material(nome, cor, metal=0.0, rug=0.6):
    m = bpy.data.materials.new(nome)
    m.use_nodes = True
    p = m.node_tree.nodes.get('Principled BSDF')
    p.inputs['Base Color'].default_value = lin(cor)
    p.inputs['Metallic'].default_value = metal
    p.inputs['Roughness'].default_value = rug
    if 'neon' in nome.lower():
        p.inputs['Emission Color'].default_value = lin(cor)
        p.inputs['Emission Strength'].default_value = 2.0
    return m


def objeto_malha(nome, verts, faces, mat):
    me = bpy.data.meshes.new(nome)
    me.from_pydata([tuple(v) for v in verts], [], faces)
    me.update()
    o = bpy.data.objects.new(nome, me)
    bpy.context.scene.collection.objects.link(o)
    o.data.materials.append(mat)
    return o


# ------------------------------------------------------------------ peças
def tirar_pele(o):
    """Apaga as faces de pele (material MI_Regular_*): a pele é a do corpo da raça."""
    idx = [i for i, m in enumerate(o.data.materials) if m and 'Regular' in m.name]
    if not idx:
        return
    bm = bmesh.new()
    bm.from_mesh(o.data)
    fs = [f for f in bm.faces if f.material_index in idx]
    bmesh.ops.delete(bm, geom=fs, context='FACES')
    bm.to_mesh(o.data)
    bm.free()


def espelhar(o):
    """Cópia espelhada em X (ombreira do outro lado), com os grupos _l/_r trocados."""
    c = o.copy()
    c.data = o.data.copy()
    bpy.context.scene.collection.objects.link(c)
    for v in c.data.vertices:
        v.co.x = -v.co.x
    c.data.flip_normals()
    for g in c.vertex_groups:
        n = g.name
        if n.endswith('_l'):
            g.name = n[:-2] + '_TMPR'
        elif n.endswith('_r'):
            g.name = n[:-2] + '_l'
    for g in c.vertex_groups:
        if g.name.endswith('_TMPR'):
            g.name = g.name[:-5] + '_r'
    c.name = o.name + '_espelho'
    return c


def comprimentos(arm):
    """Distância da cabeça de cada osso à do primeiro filho (no mundo)."""
    out = {}
    for b in arm.data.bones:
        if b.children:
            out[b.name] = (b.children[0].head_local - b.head_local).length
    return out


def retarget(objs, oa, ra):
    """Leva as malhas do esqueleto da roupa (oa) para o da raça (ra), osso a osso."""
    lo, lr = comprimentos(oa), comprimentos(ra)
    esc = {}
    for b in oa.data.bones:
        if b.name not in ra.data.bones:
            continue
        s = None
        if b.name in lo and lo[b.name] > 0.02 and b.name in lr:
            s = lr[b.name] / lo[b.name]
        p = b.parent
        while s is None and p is not None:
            if p.name in esc:
                s = esc[p.name]
            p = p.parent
        esc[b.name] = max(0.7, min(1.35, s if s else 1.0))
    T = {}
    for b in oa.data.bones:
        if b.name not in esc:
            continue
        rb = ra.data.bones[b.name]
        om = oa.matrix_world @ b.matrix_local
        rm = ra.matrix_world @ rb.matrix_local
        T[b.name] = rm @ Matrix.Scale(esc[b.name], 4) @ om.inverted()
    for o in objs:
        nomes = {g.index: g.name for g in o.vertex_groups}
        novos = []
        for v, p in zip(o.data.vertices, mundo(o)):
            acc, tw = Vector((0, 0, 0)), 0.0
            for g in v.groups:
                n = nomes[g.group]
                if n in T and g.weight > 0:
                    acc += (T[n] @ p) * g.weight
                    tw += g.weight
            novos.append(acc / tw if tw > 0 else p)
        o.parent = None
        o.matrix_world = Matrix.Identity(4)
        for m in list(o.modifiers):
            o.modifiers.remove(m)
        for v, p in zip(o.data.vertices, novos):
            v.co = p


def ajustar_fora(objs, bvh, margem, rodadas=6, passos=12):
    """Empurra para fora da superfície (bvh) o que estiver a menos de `margem`,
    espalhando o empurrão pelos vizinhos para a peça não amassar."""
    for o in objs:
        me = o.data
        n = len(me.vertices)
        if n == 0:
            continue
        ed = np.array([e.vertices[:] for e in me.edges], dtype=np.int64).reshape(-1, 2)
        grau = np.zeros(n)
        np.add.at(grau, ed[:, 0], 1)
        np.add.at(grau, ed[:, 1], 1)
        grau = np.maximum(grau, 1)
        for _ in range(rodadas):
            co = np.array([v.co[:] for v in me.vertices])
            d = np.zeros((n, 3))
            for i in range(n):
                loc, nrm, _, _ = bvh.find_nearest(Vector(co[i]))
                if loc is None:
                    continue
                s = (Vector(co[i]) - loc).dot(nrm)
                if s < margem:
                    d[i] = np.array(nrm[:]) * (margem - s)
            for _ in range(passos):
                soma = np.zeros((n, 3))
                np.add.at(soma, ed[:, 0], d[ed[:, 1]])
                np.add.at(soma, ed[:, 1], d[ed[:, 0]])
                med = soma / grau[:, None] * 0.9
                maior = np.linalg.norm(d, axis=1) >= np.linalg.norm(med, axis=1)
                d = np.where(maior[:, None], d, med)
            co += d
            for v, p in zip(me.vertices, co):
                v.co = p
            if np.abs(d).max() < margem * 0.05:
                break


def subdividir(o):
    """Malhas leves (calça, ombreira) ganham vértices para o ajuste ao corpo não furar."""
    if len(o.data.vertices) > 1800:
        return
    bm = bmesh.new()
    bm.from_mesh(o.data)
    bmesh.ops.subdivide_edges(bm, edges=bm.edges[:], cuts=1, use_grid_fill=True)
    bm.to_mesh(o.data)
    bm.free()


def decimar(o):
    n = len(o.data.vertices)
    if n <= MAX_VERTS:
        return
    m = o.modifiers.new('dec', 'DECIMATE')
    m.ratio = MAX_VERTS / n
    bpy.context.view_layer.objects.active = o
    with bpy.context.temp_override(object=o, active_object=o):
        bpy.ops.object.modifier_apply(modifier=m.name)


# ------------------------------------------------------------------ textura
def classes(rgb):
    hsv = np.array([colorsys.rgb_to_hsv(*p) for p in rgb.reshape(-1, 3)]).reshape(rgb.shape)
    h, s, v = hsv[..., 0], hsv[..., 1], hsv[..., 2]
    c = np.full(h.shape, 'escuro', dtype=object)
    c[(s < 0.4) & (v > 0.5)] = 'claro'
    c[(h > 0.06) & (h < 0.17) & (s >= 0.4) & (v > 0.35)] = 'ocre'
    c[(h > 0.17) & (h < 0.5) & (s > 0.2)] = 'verde'
    c[(s < 0.07) & (v > 0.6)] = "metal"
    return c, v


_cache_tex = {}


def recolorir(img, paleta, nome):
    chave = (img.name, nome)
    if chave in _cache_tex:
        return _cache_tex[chave]
    w, h = img.size
    px = np.empty(w * h * 4, dtype=np.float32)
    img.pixels.foreach_get(px)
    px = px.reshape(h, w, 4)
    px = px.reshape(h // 2, 2, w // 2, 2, 4).mean(axis=(1, 3))  # 1024 -> 512
    rgb = np.clip(px[..., :3], 0, 1) ** (1 / 2.2)  # trabalha em sRGB
    cls, v = classes(rgb)
    out = rgb.copy()
    for k, cor in paleta.items():
        mask = cls == k
        if not mask.any():
            continue
        ref = max(np.percentile(v[mask], 80), 0.05)
        alvo = np.array([(x / 255.0) for x in cor])
        out[mask] = np.clip(alvo[None, :] * (v[mask] / ref)[:, None], 0, 1)
    novo = bpy.data.images.new(nome, w // 2, h // 2, alpha=False)
    out = out ** 2.2
    full = np.concatenate([out, np.ones(out.shape[:2] + (1,))], axis=2).astype(np.float32)
    novo.pixels.foreach_set(full.ravel())
    novo.pack()
    _cache_tex[chave] = novo
    return novo


def retexturizar(objs, paleta, item):
    feitos = {}
    for o in objs:
        for i, m in enumerate(o.data.materials):
            if m is None or 'neon' in m.name.lower():
                continue
            if m.name in feitos:
                o.data.materials[i] = feitos[m.name]
                continue
            nm = m.copy()
            nm.name = 'M_%s_%s' % (item, m.name)
            nt = nm.node_tree
            pr = next(n for n in nt.nodes if n.type == 'BSDF_PRINCIPLED')
            img = next((n.image for n in nt.nodes if n.type == 'TEX_IMAGE' and n.image and
                        'BaseColor' in n.image.name), None)
            for l in list(nt.links):
                if l.to_node == pr:
                    nt.links.remove(l)  # mix com cor de vértice, normal, ORM: a raylib não usa
            if img is not None:
                tex = recolorir(img, paleta, 'T_%s' % item)
                tn = nt.nodes.new('ShaderNodeTexImage')
                tn.image = tex
                nt.links.new(tn.outputs['Color'], pr.inputs['Base Color'])
            pr.inputs['Metallic'].default_value = 0.0
            pr.inputs['Roughness'].default_value = 0.6
            feitos[m.name] = nm
            o.data.materials[i] = nm


# ------------------------------------------------------------------ pesos
def pesos_de(ref_objs):
    """KDTree dos vértices de referência com os pesos por nome de osso."""
    pts, ws = [], []
    for o in ref_objs:
        nomes = {g.index: g.name for g in o.vertex_groups}
        for v, p in zip(o.data.vertices, mundo(o)):
            pts.append(p)
            ws.append({nomes[g.group]: g.weight for g in v.groups if g.weight > 0.01})
    kd = KDTree(len(pts))
    for i, p in enumerate(pts):
        kd.insert(p, i)
    kd.balance()
    return kd, ws


def pesar(o, kd=None, ws=None, osso=None):
    """Pesos do vértice de referência mais próximo, ou tudo num osso só."""
    grupos = {}

    def g(n):
        if n not in grupos:
            grupos[n] = o.vertex_groups.get(n) or o.vertex_groups.new(name=n)
        return grupos[n]
    for v, p in zip(o.data.vertices, mundo(o)):
        if osso:
            g(osso).add([v.index], 1.0, 'REPLACE')
            continue
        _, i, _ = kd.find(p)
        for n, w in ws[i].items():
            g(n).add([v.index], w, 'REPLACE')


# ------------------------------------------------------------------ geração
def tubo(nome, laços, raio, mat, fechado=True):
    """Tubo ao longo de polilinhas (faixa neon, borda, alça)."""
    cu = bpy.data.curves.new(nome, 'CURVE')
    cu.dimensions = '3D'
    cu.bevel_depth = raio
    cu.bevel_resolution = 1
    cu.use_fill_caps = True
    for pts in laços:
        sp = cu.splines.new('POLY')
        sp.points.add(len(pts) - 1)
        for i, p in enumerate(pts):
            sp.points[i].co = (p.x, p.y, p.z, 1.0)
        sp.use_cyclic_u = fechado
    tmp = bpy.data.objects.new(nome + '_c', cu)
    bpy.context.scene.collection.objects.link(tmp)
    dg = bpy.context.evaluated_depsgraph_get()
    me = bpy.data.meshes.new_from_object(tmp.evaluated_get(dg))
    bpy.data.objects.remove(tmp)
    o = bpy.data.objects.new(nome, me)
    bpy.context.scene.collection.objects.link(o)
    me.materials.clear()
    me.materials.append(mat)
    return o


def bordas(o, afasta, minimo=10):
    """Laços de borda da malha (gola, barra, punhos), afastados pela normal."""
    bm = bmesh.new()
    bm.from_mesh(o.data)
    bm.normal_update()
    livres = {e for e in bm.edges if e.is_boundary}
    laços = []
    while livres:
        e = livres.pop()
        cadeia = [e.verts[0], e.verts[1]]
        avancou = True
        while avancou:
            avancou = False
            ult = cadeia[-1]
            for e2 in ult.link_edges:
                if e2 in livres:
                    livres.discard(e2)
                    nv = e2.other_vert(ult)
                    if nv == cadeia[0]:
                        break
                    cadeia.append(nv)
                    avancou = True
                    break
        if len(cadeia) >= minimo:
            comp = sum((cadeia[i].co - cadeia[i - 1].co).length for i in range(1, len(cadeia)))
            if comp > 0.12:
                laços.append([v.co + v.normal * afasta for v in cadeia])
    bm.free()
    return laços


class Cabeca:
    """Medidas da cabeça da raça (repouso): centro, olhos, nariz, topo."""

    def __init__(self, corpo, ra, bvh):
        self.bvh = bvh
        hb = ra.data.bones['Head']
        self.h0 = (ra.matrix_world @ hb.head_local)
        olhos = []
        for o in corpo:
            mats = o.data.materials
            M = o.matrix_world
            for p in o.data.polygons:
                m = mats[p.material_index] if p.material_index < len(mats) else None
                if m and 'Eye' in m.name:
                    olhos += [M @ o.data.vertices[i].co for i in p.vertices]
        if not olhos:
            olhos = [self.h0 + Vector((0, -0.08, 0.09))]
        self.olho = sum(olhos, Vector()) / len(olhos)
        self.olho_y = min(p.y for p in olhos)
        cab = [p for o in corpo for p in mundo(o) if p.z > self.h0.z and abs(p.x - self.h0.x) < 0.2]
        self.topo = max(p.z for p in cab)
        self.c = Vector((self.h0.x, (self.olho.y + max(p.y for p in cab if p.z > self.olho.z)) / 2,
                         (self.olho.z + self.topo) / 2 - 0.01))
        self.k = (self.topo - self.olho.z) / 0.11  # escala da cabeça (humano ~ 1)

    def raio(self, ang, z, folga, cz=None):
        """Ponto da superfície da cabeça na direção `ang` (0 = frente, -Y), altura z."""
        d = Vector((math.sin(ang), -math.cos(ang), 0))
        c = Vector((self.c.x, self.c.y, z if cz is None else cz))
        ini = c + d * 0.5 + Vector((0, 0, z - c.z))
        alvo = Vector((c.x, c.y, z))
        dirv = (alvo - ini).normalized()
        hit, nrm, _, _ = self.bvh.ray_cast(ini, dirv, 0.6)
        if hit is None:
            return alvo + d * 0.09 * self.k
        return hit + (hit - alvo).normalized() * folga


def grade(nome, pontos, mat, fechar_u=False):
    rows, cols = len(pontos), len(pontos[0])
    verts = [p for r in pontos for p in r]
    faces = []
    for i in range(rows - 1):
        for j in range(cols - (0 if fechar_u else 1)):
            j2 = (j + 1) % cols
            faces.append((i * cols + j, i * cols + j2, (i + 1) * cols + j2, (i + 1) * cols + j))
    return objeto_malha(nome, verts, faces, mat)


def suavizar(o, vezes=4, fator=0.5):
    m = o.modifiers.new('sm', 'SMOOTH')
    m.iterations = vezes
    m.factor = fator
    aplicar(o, m)


def espessura(o, t):
    m = o.modifiers.new('so', 'SOLIDIFY')
    m.thickness = t
    m.offset = 1.0
    aplicar(o, m)


def aplicar(o, m):
    with bpy.context.temp_override(object=o, active_object=o):
        bpy.ops.object.modifier_apply(modifier=m.name)


def sombrear_suave(o):
    for p in o.data.polygons:
        p.use_smooth = True


def gerar_visor(cab, item, neon):
    k = cab.k
    z0, z1 = cab.olho.z - 0.026 * k, cab.olho.z + 0.024 * k
    angs = [math.radians(a) for a in np.linspace(-98, 98, 29)]
    linhas = [[cab.raio(a, z, 0.013 * k) for a in angs] for z in np.linspace(z0, z1, 5)]
    vidro = grade('visor_vidro', linhas, material('Neon_%s' % item, neon, rug=0.2))
    suavizar(vidro, 3, 0.4)
    espessura(vidro, 0.004 * k)
    sombrear_suave(vidro)
    escuro = material('M_%s_aro' % item, (28, 30, 38), metal=0.6, rug=0.35)
    aro = tubo('visor_aro', [linhas[0], linhas[-1]], 0.0035 * k, escuro, fechado=False)
    # haste até a orelha
    haste = tubo('visor_haste', [[cab.raio(a, cab.olho.z, 0.008 * k) for a in
                                  [math.radians(x) for x in np.linspace(96, 140, 6)]],
                                 [cab.raio(a, cab.olho.z, 0.008 * k) for a in
                                  [math.radians(x) for x in np.linspace(-96, -140, 6)]]],
                 0.004 * k, escuro, fechado=False)
    return [vidro, aro, haste]


def gerar_capacete(cab, item, neon):
    k = cab.k
    rows = []
    zs = np.linspace(cab.olho.z - 0.085 * k, cab.topo - 0.022 * k, 16)
    angs = [math.radians(a) for a in np.linspace(-180, 180, 41)[:-1]]
    for z in zs:
        row = []
        for a in angs:
            frente = max(0.0, math.cos(a))  # 1 na frente
            corte = cab.olho.z + (0.022 * k) * frente ** 2 - 0.085 * k * (1 - frente ** 2)
            zz = max(z, corte)
            row.append(cab.raio(a, zz, 0.011 * k))
        rows.append(row)
    # tampa: fecha o topo num ponto
    topo = Vector((cab.c.x, cab.c.y, cab.topo + 0.01 * k))
    hit, _, _, _ = cab.bvh.ray_cast(topo + Vector((0, 0, 0.3)), Vector((0, 0, -1)), 1.0)
    if hit is not None:
        topo = hit + Vector((0, 0, 0.016 * k))
    casco = grade('capacete_casco', rows, material('M_%s_casco' % item, (62, 72, 96), metal=0.5, rug=0.3),
                  fechar_u=True)
    me = casco.data
    bm = bmesh.new()
    bm.from_mesh(me)
    ultimo = [v for v in bm.verts][-len(angs):]
    vt = bm.verts.new(topo)
    for j in range(len(angs)):
        bm.faces.new((ultimo[j], ultimo[(j + 1) % len(angs)], vt))
    bm.normal_update()
    bm.to_mesh(me)
    bm.free()
    suavizar(casco, 2, 0.5)
    me.flip_normals() if me.polygons[0].normal.dot(me.polygons[0].center - cab.c) < 0 else None
    espessura(casco, 0.007 * k)
    sombrear_suave(casco)
    neonm = material('Neon_%s' % item, neon, rug=0.3)
    borda = tubo('capacete_borda', [rows[0]], 0.0045 * k, neonm)
    # crista central (frente -> nuca) e faixa lateral
    crista = [cab.raio(0, z, 0.024 * k) for z in np.linspace(rows[0][len(angs) // 2].z + 0.02, cab.topo, 6)]
    for y in np.linspace(cab.c.y - 0.03 * k, cab.c.y + 0.04 * k, 4):
        h, _, _, _ = cab.bvh.ray_cast(Vector((cab.c.x, y, cab.topo + 0.3)), Vector((0, 0, -1)), 1.0)
        crista.append((h if h is not None else Vector((cab.c.x, y, cab.topo))) + Vector((0, 0, 0.02 * k)))
    crista += [cab.raio(math.pi, z, 0.024 * k) for z in np.linspace(cab.topo - 0.02 * k, cab.olho.z - 0.04 * k, 6)]
    cr = tubo('capacete_crista', [crista], 0.004 * k, neonm, fechado=False)
    suavizar(cr, 2, 0.5)
    return [casco, borda, cr]


def gerar_mascara(cab, item, neon):
    k = cab.k
    borracha = material('M_%s_borracha' % item, (58, 62, 56), rug=0.75)
    z0, z1 = cab.olho.z - 0.115 * k, cab.olho.z - 0.024 * k
    angs = [math.radians(a) for a in np.linspace(-80, 80, 19)]
    linhas = [[cab.raio(a, z, 0.012 * k) for a in angs] for z in np.linspace(z0, z1, 8)]
    # projeta para a frente no meio (focinho do filtro)
    for i, l in enumerate(linhas):
        for j, p in enumerate(l):
            f = math.cos(angs[j]) ** 4 * math.sin(math.pi * (i + 0.5) / len(linhas))
            p.y -= 0.022 * k * f
    corpo = grade('mascara_corpo', linhas, borracha)
    suavizar(corpo, 6, 0.6)
    espessura(corpo, 0.005 * k)
    sombrear_suave(corpo)
    metal = material('M_%s_filtro' % item, (150, 160, 140), metal=0.7, rug=0.35)
    filtros = []
    for lado in (-1, 1):
        a = math.radians(38) * lado
        zc = cab.olho.z - 0.078 * k
        p = cab.raio(a, zc, 0.03 * k)
        d = Vector((math.sin(a), -math.cos(a), -0.25)).normalized()
        bpy.ops.mesh.primitive_cylinder_add(vertices=20, radius=0.024 * k, depth=0.032 * k, location=p)
        f = bpy.context.active_object
        f.rotation_euler = d.to_track_quat('Z', 'Y').to_euler()
        bpy.ops.object.transform_apply(location=True, rotation=True, scale=True)
        f.data.materials.append(metal)
        sombrear_suave(f)
        filtros.append(f)
        # anel neon na boca do filtro
        anel = [p + d * 0.017 * k + (d.orthogonal().normalized() @ Matrix.Rotation(t, 3, d)) * 0.024 * k
                for t in np.linspace(0, 2 * math.pi, 17)[:-1]]
        filtros.append(tubo('mascara_anel', [anel], 0.0028 * k, material('Neon_%s' % item, neon)))
    alca = tubo('mascara_alca', [[cab.raio(math.radians(a), cab.olho.z - 0.03 * k, 0.006 * k)
                                  for a in np.linspace(75, 285, 22)]], 0.005 * k, borracha, fechado=False)
    return [corpo, alca] + filtros


def gerar_tiara(cab, item, neon):
    k = cab.k
    z = cab.olho.z + 0.042 * k
    anel = [cab.raio(math.radians(a), z + 0.012 * k * math.cos(math.radians(a)), 0.004 * k)
            for a in np.linspace(-180, 180, 41)[:-1]]
    prata = material('M_%s_prata' % item, (205, 210, 225), metal=0.9, rug=0.25)
    aro = tubo('tiara_aro', [anel], 0.0042 * k, prata)
    frente = cab.raio(0, z + 0.016 * k, 0.012 * k)
    bpy.ops.mesh.primitive_ico_sphere_add(subdivisions=2, radius=0.011 * k, location=frente)
    gema = bpy.context.active_object
    gema.scale = (1.0, 0.6, 1.35)
    bpy.ops.object.transform_apply(scale=True)
    gema.data.materials.append(material('Neon_%s' % item, neon, rug=0.1))
    engaste = tubo('tiara_engaste', [[frente + Vector((math.cos(t) * 0.014 * k, 0.004 * k,
                                                      math.sin(t) * 0.018 * k))
                                      for t in np.linspace(0, 2 * math.pi, 13)[:-1]]], 0.0025 * k, prata)
    return [aro, gema, engaste]


def gerar_reator(ra, bvh, item, neon, k):
    sp = ra.matrix_world @ ra.data.bones['spine_03'].head_local
    ini = Vector((sp.x, sp.y - 0.6, sp.z + 0.06 * k))
    hit, nrm, _, _ = bvh.ray_cast(ini, Vector((0, 1, 0)), 1.0)
    if hit is None:
        return []
    d = Vector((0, -1, 0))
    metal = material('M_%s_reator' % item, (200, 165, 90), metal=0.9, rug=0.3)
    bpy.ops.mesh.primitive_cylinder_add(vertices=28, radius=0.05 * k, depth=0.022 * k,
                                        location=hit + d * 0.011 * k)
    base = bpy.context.active_object
    base.rotation_euler = (math.radians(90), 0, 0)
    bpy.ops.object.transform_apply(location=True, rotation=True, scale=True)
    base.data.materials.append(metal)
    bpy.ops.mesh.primitive_cylinder_add(vertices=28, radius=0.032 * k, depth=0.012 * k,
                                        location=hit + d * 0.024 * k)
    nucleo = bpy.context.active_object
    nucleo.rotation_euler = (math.radians(90), 0, 0)
    bpy.ops.object.transform_apply(location=True, rotation=True, scale=True)
    nucleo.data.materials.append(material('Neon_%s' % item, neon, rug=0.2))
    aro = tubo('reator_aro', [[hit + d * 0.023 * k + Vector((math.cos(t), 0, math.sin(t))) * 0.042 * k
                               for t in np.linspace(0, 2 * math.pi, 25)[:-1]]], 0.005 * k, metal)
    for o in (base, nucleo):
        sombrear_suave(o)
    return [base, nucleo, aro]


def gerar_joelheiras(ra, bvh, item, neon, k):
    out = []
    plast = material('M_%s_joelheira' % item, (40, 44, 56), metal=0.3, rug=0.4)
    for lado in ('l', 'r'):
        joelho = ra.matrix_world @ ra.data.bones['calf_%s' % lado].head_local
        ini = Vector((joelho.x, joelho.y - 0.6, joelho.z))
        hit, nrm, _, _ = bvh.ray_cast(ini, Vector((0, 1, 0)), 1.0)
        if hit is None:
            continue
        bpy.ops.mesh.primitive_uv_sphere_add(segments=20, ring_count=12, radius=1.0, location=hit)
        j = bpy.context.active_object
        j.scale = (0.05 * k, 0.022 * k, 0.07 * k)
        bpy.ops.object.transform_apply(scale=True)
        for v in j.data.vertices:  # achata a parte de trás contra a perna
            if v.co.y > hit.y:
                v.co.y = hit.y + (v.co.y - hit.y) * 0.15
        j.data.materials.append(plast)
        sombrear_suave(j)
        out.append((j, 'calf_%s' % lado))
        faixa = tubo('joelheira_neon', [[hit + Vector((x * 0.035 * k, -0.023 * k, -0.01 * k))
                                         for x in np.linspace(-1, 1, 6)]], 0.003 * k,
                     material('Neon_%s' % item, neon), fechado=False)
        out.append((faixa, 'calf_%s' % lado))
    return out


# ------------------------------------------------------------------ principal
def exportar(ra, objs, caminho):
    os.makedirs(os.path.dirname(caminho), exist_ok=True)
    bpy.ops.object.select_all(action='DESELECT')
    ra.select_set(True)
    for o in objs:
        o.parent = ra
        o.matrix_parent_inverse = ra.matrix_world.inverted()
        m = o.modifiers.new('arm', 'ARMATURE')
        m.object = ra
        o.select_set(True)
    bpy.context.view_layer.objects.active = ra
    bpy.ops.export_scene.gltf(filepath=caminho, export_format='GLB', use_selection=True,
                              export_animations=False, export_morph=False, export_image_format='JPEG',
                              export_jpeg_quality=82, export_yup=True, export_skins=True,
                              export_def_bones=False)
    print('EXPORTADO', caminho, os.path.getsize(caminho) // 1024, 'KB')


def montar(raca, item, cfg):
    limpar()
    arquivo, sexo = RACAS[raca]
    objs_raca = importar(os.path.join(PERS_DIR, arquivo))
    ra = next(o for o in objs_raca if o.type == 'ARMATURE')
    ra.data.pose_position = 'REST'
    for a in list(bpy.data.actions):
        bpy.data.actions.remove(a)
    corpo = [o for o in objs_raca if o.type == 'MESH']
    bvh_corpo, _ = bvh_de(corpo)
    alt = max(p.z for o in corpo for p in mundo(o))
    k = alt / 1.80
    margem = 0.006 * k

    pecas = []
    for nome in cfg['partes']:
        arq = PARTES[sexo][nome]
        novos = importar(os.path.join(PECAS_DIR, arq + '.gltf'))
        oa = next(o for o in novos if o.type == 'ARMATURE')
        ms = [o for o in novos if o.type == 'MESH']
        for m in ms:
            tirar_pele(m)
            m['parte'] = nome
        if nome == 'Pauldron' and sexo == 'M':
            e = espelhar(ms[0])
            e['parte'] = nome
            ms.append(e)
        retarget(ms, oa, ra)
        bpy.data.objects.remove(oa)
        for m in ms:
            subdividir(m)
            decimar(m)
        pecas += ms

    def camada(o):
        for chave, c in CAMADA.items():
            if chave in o.name:
                return c
        return 1
    # torso: por fora de qualquer calça (calça do camponês ajustada como referência)
    ref = list(corpo)
    if cfg['slot'] == 'torso':
        novos = importar(os.path.join(PECAS_DIR, PARTES[sexo]['PLegs'] + '.gltf'))
        oa = next(o for o in novos if o.type == 'ARMATURE')
        calca = [o for o in novos if o.type == 'MESH']
        retarget(calca, oa, ra)
        for c in calca:
            subdividir(c)
        bpy.data.objects.remove(oa)
        ajustar_fora(calca, bvh_corpo, margem)
        ref += calca
    for c in (0, 1, 2):
        grupo = [o for o in pecas if camada(o) == c]
        if not grupo:
            continue
        bvh, _ = bvh_de(ref)
        ajustar_fora(grupo, bvh, margem * (1 + c * 0.6))
        ref += grupo
    if cfg['slot'] == 'torso':
        for o in calca:
            bpy.data.objects.remove(o)
    for o in pecas:
        decimar(o)

    if pecas:
        retexturizar(pecas, cfg['paleta'], item)
    extras = []
    neon = cfg['neon']
    neonm = material('Neon_%s' % item, neon, rug=0.3)
    kd, ws = pesos_de(pecas) if pecas else (None, None)
    for nome in cfg.get('bordas', []):
        for o in [p for p in pecas if p.get('parte') == nome and camada(p) < 2 or
                  (nome == 'RBoots' and p.get('parte') == nome)]:
            laços = bordas(o, 0.002 * k)
            if laços:
                t = tubo('borda_neon_%s' % o.name, laços, 0.0032 * k, neonm)
                pesar(t, kd, ws)
                extras.append(t)
    bvh_tudo, _ = bvh_de(corpo + pecas)
    cab = Cabeca(corpo, ra, bvh_corpo) if cfg['slot'] == 'cabeca' else None
    for ex in cfg.get('extras', []):
        if ex == 'visor':
            ger = gerar_visor(cab, item, neon)
        elif ex == 'capacete':
            ger = gerar_capacete(cab, item, neon)
        elif ex == 'mascara':
            ger = gerar_mascara(cab, item, neon)
        elif ex == 'tiara':
            ger = gerar_tiara(cab, item, neon)
        elif ex == 'reator':
            ger = gerar_reator(ra, bvh_tudo, item, neon, k)
            for o in ger:
                pesar(o, osso='spine_03')
            extras += ger
            continue
        elif ex == 'joelheiras':
            for o, osso in gerar_joelheiras(ra, bvh_tudo, item, neon, k):
                pesar(o, osso=osso)
                extras.append(o)
            continue
        for o in ger:
            pesar(o, osso='Head')
        extras += ger

    for o in corpo:
        bpy.data.objects.remove(o)
    tudo = pecas + extras
    exportar(ra, tudo, os.path.join(SAIDA, item, raca + '.glb'))


for item, cfg in ITENS.items():
    if SO_ITENS and item not in SO_ITENS:
        continue
    for raca in RACAS:
        if os.environ.get('RACAS') and raca not in os.environ['RACAS'].split(','):
            continue
        montar(raca, item, cfg)
