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

As luvas, manoplas, capas e a mochila são modeladas aqui, sobre o corpo de cada
raça. Androide e robô ficam em criar_roupas_sinteticos.py, que reusa estas funções.

Uso (Blender 4.x/5.x ou o módulo bpy do pip; onde baixar as peças: docs/ASSETS.md):
  blender -b --python criar_roupas.py -- <pasta "Modular Parts"> <assets/models/characters> <saida> [item ...]
  python -I criar_roupas.py -- ...   (com `pip install bpy`)

Malhas com "neon" no nome do material brilham no jogo (emissivo).
"""
import bpy, bmesh, sys, os, math, colorsys
import numpy as np
from mathutils import Vector, Matrix
from mathutils.bvhtree import BVHTree
from mathutils.kdtree import KDTree

PECAS_DIR = PERS_DIR = SAIDA = ''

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
    'manto_seda_lunar': dict(slot='torso', partes=['PBody', 'PArms'], neon=(190, 220, 255),
                             bordas=['PBody', 'PArms'], extras=['broche_lua'],
                             paleta=dict(verde=(170, 185, 225), claro=(196, 206, 238), ocre=(225, 230, 250),
                                         escuro=(92, 100, 150), metal=(235, 240, 255))),
    'calca_tatica': dict(slot='pernas', partes=['PLegs'], neon=(0, 200, 255), extras=['joelheiras'],
                         paleta=dict(verde=(70, 80, 104), claro=(84, 94, 120), ocre=(90, 100, 130),
                                     escuro=(44, 48, 62), metal=(160, 170, 190))),
    'calca_blindada': dict(slot='pernas', partes=['RLegs'], neon=(120, 220, 255), extras=['joelheiras', 'coxotes'],
                           paleta=dict(verde=(74, 78, 92), claro=(110, 114, 130), ocre=(150, 140, 120),
                                       escuro=(48, 48, 58), metal=(190, 196, 210))),
    'coturno_rua': dict(slot='pes', partes=['PFeet'], neon=(255, 120, 60), bordas=[],
                        paleta=dict(verde=(66, 62, 62), claro=(84, 78, 74), ocre=(92, 80, 70),
                                    escuro=(46, 42, 42), metal=(150, 150, 155))),
    'botas_magneticas': dict(slot='pes', partes=['RBoots'], neon=(120, 140, 255), bordas=['RBoots'],
                             paleta=dict(verde=(60, 66, 84), claro=(70, 76, 96), ocre=(90, 96, 130),
                                         escuro=(40, 44, 56), metal=(165, 175, 205))),
    'luvas_taticas': dict(slot='maos', partes=[], extras=['luvas'], neon=(0, 200, 255)),
    'manoplas': dict(slot='maos', partes=[], extras=['luvas', 'bracadeiras'], neon=(120, 220, 255)),
    'capa_vigia': dict(slot='costas', partes=[], extras=['capa'], neon=(255, 60, 120)),
    'mochila_tatica': dict(slot='costas', partes=[], extras=['mochila'], neon=(0, 220, 255)),
    'visor_hud': dict(slot='cabeca', partes=[], extras=['visor'], neon=(0, 236, 255)),
    'capacete_neural': dict(slot='cabeca', partes=[], extras=['capacete'], neon=(120, 180, 255)),
    'mascara_gas': dict(slot='cabeca', partes=[], extras=['mascara'], neon=(255, 170, 60)),
    'tiara_runica': dict(slot='cabeca', partes=[], extras=['tiara'], neon=(200, 140, 255)),
    'elmo_pedra_viva': dict(slot='cabeca', partes=[], extras=['elmo_pedra'], neon=(255, 170, 70)),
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


def bvh_tronco(objs):
    """BVH só das faces do tronco (sem cabeça, cabelo, pescoço e braços), para assentar alças."""
    ok = {'pelvis', 'spine_01', 'spine_02', 'spine_03', 'clavicle_l', 'clavicle_r'}
    verts, polys = [], []
    for o in objs:
        base = len(verts)
        verts += mundo(o)
        nomes = {g.index: g.name for g in o.vertex_groups}
        dono = [nomes[max(v.groups, key=lambda g: g.weight).group] if v.groups else None for v in o.data.vertices]
        polys += [[base + i for i in p.vertices] for p in o.data.polygons if all(dono[i] in ok for i in p.vertices)]
    return BVHTree.FromPolygons(verts, polys)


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


def gerar_elmo_pedra(cab, item, neon):
    """Capacete talhado em rocha: casco facetado, lascas em volta da testa e veios acesos."""
    k = cab.k
    casco, borda, crista = gerar_capacete(cab, item, neon)
    bpy.data.objects.remove(crista)
    pedra = material('M_%s_rocha' % item, (128, 116, 100), rug=0.95)
    casco.data.materials.clear()
    casco.data.materials.append(pedra)
    rnd = np.random.default_rng(7)
    for v in casco.data.vertices:  # relevo irregular, sem abrir a malha (mesmo ponto, mesmo desvio)
        d = (v.co - cab.c).normalized()
        n = math.sin(d.x * 17 + 1.3) * math.sin(d.y * 15 + 0.4) * math.sin(d.z * 19)
        v.co += d * 0.006 * k * n
    for p in casco.data.polygons:
        p.use_smooth = False
    out = [casco, borda]
    clara = material('M_%s_lasca' % item, (168, 154, 132), rug=0.95)
    for i, a in enumerate(np.linspace(-150, 150, 11)):
        ang = math.radians(a)
        frente = max(0.0, math.cos(ang))
        z = cab.olho.z + (0.045 + 0.012 * frente) * k
        base = cab.raio(ang, z, 0.018 * k)
        d = Vector((math.sin(ang), -math.cos(ang), 0))
        alt = (0.042 + 0.050 * frente + 0.012 * rnd.random()) * k
        larg = 0.019 * k
        lado = Vector((-d.y, d.x, 0))
        topo = base + Vector((0, 0, alt)) - d * 0.006 * k
        vs = [base - lado * larg, base + d * 0.010 * k, base + lado * larg, base - d * 0.012 * k, topo,
              base - Vector((0, 0, 0.016 * k))]
        fs = [(0, 1, 4), (1, 2, 4), (2, 3, 4), (3, 0, 4), (1, 0, 5), (2, 1, 5), (3, 2, 5), (0, 3, 5)]
        out.append(objeto_malha('lasca_%d' % i, vs, fs, clara))
    veio = material('Neon_%s' % item, neon, rug=0.3)
    linhas = []
    for a0 in (-60, 0, 60, 180):
        pts = [cab.raio(math.radians(a0 + 9 * math.sin(i * 2.1 + a0)), z, 0.0195 * k)
               for i, z in enumerate(np.linspace(cab.olho.z + 0.075 * k, cab.topo - 0.012 * k, 6))]
        linhas.append(pts)
    out.append(tubo('elmo_veios', linhas, 0.0028 * k, veio, fechado=False))
    return out


DEDOS = ('thumb', 'index', 'middle', 'ring', 'pinky')


def osso_mundo(ra, nome, ponta=False):
    b = ra.data.bones[nome]
    return ra.matrix_world @ (b.tail_local if ponta else b.head_local)


def casca_do_corpo(corpo, escolhe, afasta, mat, nome):
    """Copia as faces do corpo escolhidas por `escolhe(pesos, ponto)` em todos os vértices,
    afastadas pela normal. Leva junto os pesos, então acompanha dedos e articulações."""
    verts, faces, pesos, mapa = [], [], [], {}
    for o in corpo:
        nomes = {g.index: g.name for g in o.vertex_groups}
        pts = mundo(o)
        nm = o.matrix_world.to_3x3().inverted().transposed()
        ws = [{nomes[g.group]: g.weight for g in v.groups if g.weight > 0.001} for v in o.data.vertices]
        ok = [escolhe(w, p) for w, p in zip(ws, pts)]
        # costuras de UV duplicam vértices: soma a normal dos que ocupam o mesmo ponto
        soma = {}
        for v, p in zip(o.data.vertices, pts):
            ch = tuple(round(c, 5) for c in p)
            soma[ch] = soma.get(ch, Vector((0, 0, 0))) + (nm @ v.normal).normalized()
        for f in o.data.polygons:
            if not all(ok[i] for i in f.vertices):
                continue
            ids = []
            for i in f.vertices:
                ch = tuple(round(c, 5) for c in pts[i])
                if ch not in mapa:
                    mapa[ch] = len(verts)
                    verts.append(pts[i] + soma[ch].normalized() * afasta)
                    pesos.append(ws[i])
                ids.append(mapa[ch])
            if len(set(ids)) >= 3:
                faces.append(tuple(dict.fromkeys(ids)))
    if not faces:
        return None
    o = objeto_malha(nome, verts, faces, mat)
    for i, w in enumerate(pesos):
        for n, x in w.items():
            (o.vertex_groups.get(n) or o.vertex_groups.new(name=n)).add([i], x, 'REPLACE')
    sombrear_suave(o)
    return o


def elipsoide(nome, centro, escala, mat, seg=14, aneis=9):
    bpy.ops.mesh.primitive_uv_sphere_add(segments=seg, ring_count=aneis, radius=1.0, location=centro)
    o = bpy.context.active_object
    o.name = nome
    o.scale = escala
    bpy.ops.object.transform_apply(location=True, rotation=True, scale=True)
    o.data.materials.append(mat)
    sombrear_suave(o)
    return o


def gerar_luvas(ra, corpo, item, neon, k):
    couro = material('M_%s_couro' % item, (44, 46, 58), rug=0.8)
    placa = material('M_%s_placa' % item, (96, 104, 124), metal=0.5, rug=0.4)
    luz = material('Neon_%s' % item, neon, rug=0.3)
    out = []
    for l in ('l', 'r'):
        pulso = osso_mundo(ra, 'hand_%s' % l)
        braco = (pulso - osso_mundo(ra, 'lowerarm_%s' % l)).normalized()
        mao = {'hand_%s' % l}
        for b in ra.data.bones:
            if b.name.endswith('_%s' % l) and b.name.split('_')[0] in DEDOS:
                mao.add(b.name)

        def escolhe(w, p, mao=mao, l=l, pulso=pulso, braco=braco):
            m = sum(x for n, x in w.items() if n in mao)
            perto = w.get('lowerarm_%s' % l, 0) + sum(x for n, x in w.items() if n.startswith('lowerarm') and n.endswith(l))
            return m > 0.5 or (m + perto > 0.6 and (p - pulso).dot(braco) > -0.035 * k)
        luva = casca_do_corpo(corpo, escolhe, 0.0045 * k, couro, 'luva_%s' % l)
        if luva is None:
            continue
        laços = bordas(luva, 0.0015 * k)
        if laços:
            punho = tubo('luva_punho_%s' % l, laços, 0.0045 * k, luz)
            pesar(punho, *pesos_de([luva]))
            out.append(punho)
        bvh, _ = bvh_de([luva])
        for d in DEDOS[1:]:  # protetor de cada nó dos dedos, no dorso (palma para baixo no repouso)
            n = '%s_01_%s' % (d, l)
            if n not in ra.data.bones:
                continue
            p = osso_mundo(ra, n)
            hit, _, _, _ = bvh.ray_cast(p + Vector((0, 0, 0.1 * k)), Vector((0, 0, -1)), 0.2 * k)
            if hit is None:
                continue
            e = elipsoide('luva_no', hit, (0.013 * k, 0.0085 * k, 0.0055 * k), placa, 10, 7)
            pesar(e, osso=n)
            out.append(e)
        out.append(luva)
    return out


def anel_em_volta(bvh, centro, eixo, folga, seg=20, alcance=0.16):
    """Pontos de um anel em volta do eixo, por fora de tudo o que está em `bvh`."""
    u = eixo.orthogonal().normalized()
    v = eixo.cross(u)
    pts = []
    for i in range(seg):
        t = 2 * math.pi * i / seg
        d = u * math.cos(t) + v * math.sin(t)
        hit, _, _, _ = bvh.ray_cast(centro + d * alcance, -d, alcance)
        pts.append((d, (hit - centro).length if hit is not None else 0.03))
    raios = [r for _, r in pts]
    lisos = [max(raios[i], (raios[i - 1] + raios[i] + raios[(i + 1) % seg]) / 3) for i in range(seg)]
    return [centro + d * (r + folga) for (d, _), r in zip(pts, lisos)]


def gerar_bracadeiras(ra, bvh, item, neon, k):
    metal = material('M_%s_metal' % item, (150, 160, 182), metal=0.8, rug=0.3)
    luz = material('Neon_%s' % item, neon, rug=0.3)
    out = []
    for l in ('l', 'r'):
        a, b = osso_mundo(ra, 'lowerarm_%s' % l), osso_mundo(ra, 'hand_%s' % l)
        eixo = (b - a).normalized()
        comp = (b - a).length
        ts = [0.30, 0.34, 0.50, 0.66, 0.82, 0.93]
        folga = [0.014, 0.011, 0.009, 0.008, 0.008, 0.013]
        aneis = [anel_em_volta(bvh, a + eixo * comp * t, eixo, f * k, alcance=0.16 * k) for t, f in zip(ts, folga)]
        tubo_m = grade('manopla_%s' % l, aneis, metal, fechar_u=True)
        suavizar(tubo_m, 1, 0.3)
        if tubo_m.data.polygons[0].normal.dot(tubo_m.data.polygons[0].center - (a + eixo * comp * 0.32)) < 0:
            tubo_m.data.flip_normals()
        espessura(tubo_m, 0.004 * k)
        sombrear_suave(tubo_m)
        out.append((tubo_m, 'lowerarm_%s' % l))
        filetes = tubo('manopla_luz_%s' % l, [[p + (p - (a + eixo * comp * t)).normalized() * 0.005 * k for p in an]
                                              for t, an in ((ts[0], aneis[0]), (ts[5], aneis[5]))], 0.0032 * k, luz)
        out.append((filetes, 'lowerarm_%s' % l))
        # crista no dorso do antebraço
        c = a + eixo * comp * 0.6
        hit, _, _, _ = bvh.ray_cast(c + Vector((0, 0, 0.2 * k)), Vector((0, 0, -1)), 0.3 * k)
        topo = hit if hit is not None else c + Vector((0, 0, 0.05 * k))
        cr = elipsoide('manopla_crista', topo + Vector((0, 0, 0.012 * k)), (comp * 0.24, 0.018 * k, 0.012 * k), metal)
        out.append((cr, 'lowerarm_%s' % l))
        # placa do dorso da mão
        m = osso_mundo(ra, 'hand_%s' % l).lerp(osso_mundo(ra, 'middle_01_%s' % l), 0.55)
        hit, _, _, _ = bvh.ray_cast(m + Vector((0, 0, 0.1 * k)), Vector((0, 0, -1)), 0.2 * k)
        if hit is not None:
            dorso = elipsoide('manopla_dorso', hit + Vector((0, 0, 0.004 * k)), (0.036 * k, 0.030 * k, 0.010 * k), metal)
            out.append((dorso, 'hand_%s' % l))
            gema = elipsoide('manopla_gema', hit + Vector((0, 0, 0.013 * k)), (0.010 * k, 0.010 * k, 0.005 * k), luz, 10, 7)
            out.append((gema, 'hand_%s' % l))
    return out


def gerar_coxotes(ra, bvh, item, neon, k):
    """Placas da frente e de fora das coxas."""
    metal = material('M_%s_coxote' % item, (150, 156, 172), metal=0.7, rug=0.35)
    luz = material('Neon_%s' % item, neon, rug=0.3)
    out = []
    for l, sx in (('l', 1), ('r', -1)):
        a, b = osso_mundo(ra, 'thigh_%s' % l), osso_mundo(ra, 'calf_%s' % l)
        lado = 1 if a.x > 0 else -1
        linhas = []
        for t in np.linspace(0.34, 0.80, 7):
            c = a.lerp(b, t)
            fila = []
            for ang in np.linspace(-38, 92, 9):
                r = math.radians(ang)
                d = Vector((math.sin(r) * lado, -math.cos(r), 0))
                hit, _, _, _ = bvh.ray_cast(c + d * 0.3 * k, -d, 0.3 * k)
                base = hit if hit is not None else c + d * 0.08 * k
                fila.append(base + d * (0.010 + 0.006 * math.sin(math.pi * (t - 0.34) / 0.46)) * k)
            linhas.append(fila)
        # cantos arredondados
        for i, f in ((0, 0.35), (len(linhas) - 1, 0.35)):
            viz = linhas[1] if i == 0 else linhas[-2]
            for j in (0, len(viz) - 1):
                linhas[i][j] = linhas[i][j].lerp(viz[j].lerp(viz[1 if j == 0 else -2], 0.5), f + 0.3)
        p = grade('coxote_%s' % l, linhas, metal)
        suavizar(p, 3, 0.5)
        c = a.lerp(b, 0.57)
        if p.data.polygons[24].normal.dot(p.data.polygons[24].center - c) < 0:
            p.data.flip_normals()
        espessura(p, 0.006 * k)
        sombrear_suave(p)
        out.append((p, 'thigh_%s' % l))
        fio = [linhas[i][4] + (linhas[i][4] - a.lerp(b, 0.57)).normalized() * 0.008 * k for i in range(1, 6)]
        out.append((tubo('coxote_luz', [fio], 0.003 * k, luz, fechado=False), 'thigh_%s' % l))
    return out


def gerar_broche_lua(ra, bvh, item, neon, k):
    """Broche em lua crescente no peito."""
    sp = osso_mundo(ra, 'spine_03')
    hit, _, _, _ = bvh.ray_cast(Vector((sp.x, sp.y - 0.6, sp.z + 0.10 * k)), Vector((0, 1, 0)), 1.0)
    if hit is None:
        return []
    c = hit + Vector((0, -0.010 * k, 0))
    ext = [c + Vector((math.cos(t), 0, math.sin(t))) * 0.034 * k for t in np.linspace(0.6, 2 * math.pi - 0.6, 17)]
    d = Vector((0.018 * k, 0, 0))
    inte = [c + d + Vector((math.cos(t), 0, math.sin(t))) * 0.024 * k for t in np.linspace(0.85, 2 * math.pi - 0.85, 17)]
    lua = grade('broche_lua', [ext, inte], material('Neon_%s' % item, neon, rug=0.2))
    espessura(lua, 0.006 * k)
    return [lua]


def textura_capa(nome, fundo, barra, runa, w=256, h=512):
    """Tecido com trama, dobras sombreadas, barra larga e uma fileira de glifos na barra."""
    y, x = np.mgrid[0:h, 0:w]
    u, v = x / (w - 1), y / (h - 1)  # v = 0 na barra de baixo
    tom = 0.86 + 0.10 * np.cos(u * math.pi * 14) + 0.04 * (((x // 2) + (y // 2)) % 2)
    tom *= 0.80 + 0.20 * v
    rgb = np.array(fundo)[None, None, :] / 255.0 * tom[..., None]
    bar = (v < 0.13) | (u < 0.05) | (u > 0.95)
    rgb[bar] = (np.array(barra) / 255.0 * tom[..., None])[bar]
    fio = ((np.abs(v - 0.13) < 0.004) & (u > 0.05) & (u < 0.95)) | ((np.abs(u - 0.05) < 0.006) | (np.abs(u - 0.95) < 0.006)) & (v > 0.13)
    rgb[fio] = np.array(runa) / 255.0
    rnd = np.random.default_rng(11)
    for i in range(7):  # glifos: traços num quadro 3x4
        cx, cy = int(w * (0.14 + 0.12 * i)), int(h * 0.035)
        pts = [(cx + int(a * 7), cy + int(b * 11)) for a in range(-1, 2) for b in range(4)]
        for _ in range(4):
            (x0, y0), (x1, y1) = pts[rnd.integers(12)], pts[rnd.integers(12)]
            n = max(abs(x1 - x0), abs(y1 - y0), 1)
            for t in range(n + 1):
                xx, yy = x0 + (x1 - x0) * t // n, y0 + (y1 - y0) * t // n
                rgb[yy:yy + 2, xx:xx + 2] = np.array(runa) / 255.0
    img = bpy.data.images.new(nome, w, h, alpha=False)
    full = np.concatenate([np.clip(rgb, 0, 1), np.ones((h, w, 1))], axis=2).astype(np.float32)
    img.pixels.foreach_set(full.ravel())
    img.pack()
    return img


def material_textura(nome, img, rug=0.85):
    m = bpy.data.materials.new(nome)
    m.use_nodes = True
    nt = m.node_tree
    pr = nt.nodes.get('Principled BSDF')
    tn = nt.nodes.new('ShaderNodeTexImage')
    tn.image = img
    nt.links.new(tn.outputs['Color'], pr.inputs['Base Color'])
    pr.inputs['Metallic'].default_value = 0.0
    pr.inputs['Roughness'].default_value = rug
    m.use_backface_culling = False
    return m


def uv_grade(o, rows, cols):
    """UV de uma malha feita por grade() (linha 0 = topo do pano)."""
    uv = o.data.uv_layers.new(name='UVMap')
    for p in o.data.polygons:
        for li in p.loop_indices:
            i = o.data.loops[li].vertex_index % (rows * cols)
            uv.data[li].uv = ((i % cols) / (cols - 1), 1.0 - (i // cols) / (rows - 1))


def gerar_capa(ra, bvh, item, neon, k):
    """Capa dos ombros à panturrilha, com dobras; de cima para baixo os pesos passam da
    coluna para o quadril e as coxas, então o pano acompanha a passada."""
    p3, pel = osso_mundo(ra, 'spine_03'), osso_mundo(ra, 'pelvis')
    omb = {l: osso_mundo(ra, 'upperarm_%s' % l) for l in ('l', 'r')}
    joe = osso_mundo(ra, 'calf_l')
    pesc = osso_mundo(ra, 'neck_01')
    topo = pesc.z - 0.005 * k
    base = joe.z - 0.10 * k
    larg_o = abs(omb['l'].x) * 0.98
    cols, rows = 23, 22
    linhas = []
    ant = None
    for i in range(rows):
        t = i / (rows - 1)
        z = topo + (base - topo) * t
        meia = larg_o * (0.62 + 0.38 * min(1.0, t / 0.10)) * (1.0 + 0.22 * t)
        fila = []
        for j in range(cols):
            u = j / (cols - 1) * 2 - 1
            x = u * meia
            hit, _, _, _ = bvh.ray_cast(Vector((x, 0.8, z)), Vector((0, -1, 0)), 1.6)
            costas = hit.y if hit is not None and hit.y > p3.y - 0.05 * k else p3.y - 0.02 * k
            y = costas + (0.022 + 0.05 * min(1.0, t * 2.2)) * k
            if ant is not None:  # o pano cai reto: não entra de volta na cintura
                y = max(y, ant[j].y - 0.002 * k)
            fila.append(Vector((x, y, z)))
        # alisa na horizontal para o pano não copiar o relevo das costas
        for _ in range(3):
            ys = [p.y for p in fila]
            for j in range(1, cols - 1):
                fila[j].y = max(ys[j], (ys[j - 1] + ys[j] + ys[j + 1]) / 3)
        ant = [p.copy() for p in fila]
        linhas.append(fila)
    for _ in range(8):  # alisa também na vertical, sem encostar no corpo
        for i in range(1, rows - 1):
            for j in range(cols):
                linhas[i][j].y = max(linhas[i][j].y, (linhas[i - 1][j].y + linhas[i + 1][j].y) / 2)
    for i, fila in enumerate(linhas):
        t = i / (rows - 1)
        for j, p in enumerate(fila):
            u = j / (cols - 1) * 2 - 1
            p.y += (0.004 + 0.022 * t) * k * math.cos(u * math.pi * 3.5) - 0.045 * k * t * u * u
    tec = material_textura('M_%s_tecido' % item, textura_capa('T_%s' % item, (86, 40, 58), (48, 26, 40), neon))
    pano = grade('capa_pano', linhas, tec)
    uv_grade(pano, rows, cols)
    if sum(p.normal.y for p in pano.data.polygons) < 0:
        pano.data.flip_normals()
    espessura(pano, 0.004 * k)
    sombrear_suave(pano)
    # gola: rolo de pano em volta do pescoço, fechado na frente por um broche
    couro = material('M_%s_couro' % item, (52, 34, 44), rug=0.8)
    cg = Vector((pesc.x, pesc.y, topo))
    volta = []
    for a in np.linspace(0, 360, 25)[:-1]:
        r = math.radians(a)
        d = Vector((math.sin(r), -math.cos(r), 0))
        frente = max(0.0, math.cos(r))
        z = topo - 0.050 * k * frente - 0.012 * k
        c = Vector((cg.x, cg.y, z))
        hit, _, _, _ = bvh.ray_cast(c + d * 0.4 * k, -d, 0.4 * k)
        raio = (hit - c).length if hit is not None else 0.08 * k
        volta.append(c + d * (min(raio, (0.105 + 0.035 * frente) * k) + 0.014 * k))
    for _ in range(3):
        volta = [(volta[i - 1] + volta[i] * 2 + volta[(i + 1) % len(volta)]) / 4 for i in range(len(volta))]
    gola = tubo('capa_gola', [volta], 0.017 * k, couro)
    sombrear_suave(gola)
    luz = material('Neon_%s' % item, neon, rug=0.2)
    metal = material('M_%s_metal' % item, (190, 180, 160), metal=0.8, rug=0.3)
    broche = elipsoide('capa_broche', volta[0] + Vector((0, -0.014 * k, 0)), (0.020 * k, 0.008 * k, 0.020 * k), metal)
    gema = elipsoide('capa_gema', volta[0] + Vector((0, -0.021 * k, 0)), (0.010 * k, 0.005 * k, 0.010 * k), luz)
    out = [(gola, 'spine_03'), (broche, 'spine_03'), (gema, 'spine_03')]

    alturas = [(topo, {'spine_03': 1.0}), (p3.z, {'spine_03': 1.0}),
               (osso_mundo(ra, 'spine_02').z, {'spine_02': 1.0}), (osso_mundo(ra, 'spine_01').z, {'spine_01': 1.0}),
               (pel.z, {'pelvis': 1.0}), (joe.z + (pel.z - joe.z) * 0.45, {'pelvis': 0.55, 'coxa': 0.45}),
               (base, {'pelvis': 0.42, 'coxa': 0.58})]
    for v in pano.data.vertices:
        z = v.co.z
        w = dict(alturas[-1][1]) if z <= alturas[-1][0] else dict(alturas[0][1])
        for (z0, w0), (z1, w1) in zip(alturas, alturas[1:]):
            if z1 <= z <= z0 and z0 > z1:
                f = (z0 - z) / (z0 - z1)
                w = {n: w0.get(n, 0) * (1 - f) + w1.get(n, 0) * f for n in set(w0) | set(w1)}
                break
        c = w.pop('coxa', 0)
        if c > 0:  # divide entre as coxas conforme o lado, suave no meio
            e = 0.5 + 0.5 * max(-1.0, min(1.0, v.co.x / (larg_o * 0.8))) * (1 if omb['l'].x > 0 else -1)
            w['thigh_l'], w['thigh_r'] = c * e, c * (1 - e)
        for n, x in w.items():
            if x > 0.001:
                (pano.vertex_groups.get(n) or pano.vertex_groups.new(name=n)).add([v.index], x, 'REPLACE')
    return [(pano, None)] + out


def caixa(nome, centro, tam, mat, chanfro):
    bpy.ops.mesh.primitive_cube_add(size=1.0, location=centro)
    o = bpy.context.active_object
    o.name = nome
    o.scale = tam
    bpy.ops.object.transform_apply(location=True, rotation=True, scale=True)
    o.data.materials.append(mat)
    m = o.modifiers.new('bv', 'BEVEL')
    m.width = chanfro
    m.segments = 3
    aplicar(o, m)
    return o


def cilindro(nome, centro, raio, comp, eixo, mat, seg=18):
    bpy.ops.mesh.primitive_cylinder_add(vertices=seg, radius=raio, depth=comp, location=centro)
    o = bpy.context.active_object
    o.name = nome
    o.rotation_euler = Vector(eixo).to_track_quat('Z', 'Y').to_euler()
    bpy.ops.object.transform_apply(location=True, rotation=True, scale=True)
    o.data.materials.append(mat)
    return o


def gerar_mochila(ra, molde, item, neon, k):
    """Mochila de campo: bolsa, tampa, rolo, duas células de energia e alças."""
    bvh, (kd, ws) = molde  # só o tronco: cabelo e braços não empurram a bolsa nem seguram as alças
    p3 = osso_mundo(ra, 'spine_03')
    lona = material('M_%s_lona' % item, (100, 110, 90), rug=0.9)
    couro = material('M_%s_couro' % item, (72, 62, 54), rug=0.8)
    metal = material('M_%s_metal' % item, (140, 146, 160), metal=0.8, rug=0.3)
    luz = material('Neon_%s' % item, neon, rug=0.2)
    zc = p3.z - 0.035 * k
    ys = []
    for z in np.linspace(zc - 0.14 * k, zc + 0.14 * k, 7):
        for x in (-0.07 * k, 0, 0.07 * k):
            hit, _, _, _ = bvh.ray_cast(Vector((x, 0.8, z)), Vector((0, -1, 0)), 1.6)
            if hit is not None:
                ys.append(hit.y)
    y0 = (max(ys) if ys else p3.y + 0.1 * k) + 0.004 * k
    corpo = caixa('mochila_corpo', (0, y0 + 0.055 * k, zc - 0.02 * k), (0.25 * k, 0.12 * k, 0.29 * k), lona, 0.028 * k)
    tampa = caixa('mochila_tampa', (0, y0 + 0.060 * k, zc + 0.115 * k), (0.265 * k, 0.140 * k, 0.07 * k), couro, 0.024 * k)
    bolso = caixa('mochila_bolso', (0, y0 + 0.125 * k, zc - 0.075 * k), (0.17 * k, 0.05 * k, 0.12 * k), couro, 0.018 * k)
    rolo = cilindro('mochila_rolo', (0, y0 + 0.055 * k, zc + 0.185 * k), 0.040 * k, 0.29 * k, (1, 0, 0), lona, 20)
    out = [corpo, tampa, bolso, rolo]
    for x in (-0.095 * k, 0.095 * k):
        out.append(cilindro('mochila_cinta', (x, y0 + 0.055 * k, zc + 0.185 * k), 0.042 * k, 0.016 * k, (1, 0, 0), couro, 20))
        c = Vector((x * 1.55, y0 + 0.060 * k, zc - 0.05 * k))
        out.append(cilindro('mochila_celula', c, 0.024 * k, 0.15 * k, (0, 0, 1), metal, 16))
        for dz in (-0.035, 0.035):
            out.append(cilindro('mochila_luz', c + Vector((0, 0, dz * k)), 0.0255 * k, 0.014 * k, (0, 0, 1), luz, 16))
    out.append(caixa('mochila_visor', (0, y0 + 0.151 * k, zc - 0.055 * k), (0.07 * k, 0.006 * k, 0.016 * k), luz, 0.002 * k))
    # alças: saem do alto da mochila, passam por cima do ombro, descem pelo peito e voltam por baixo do braço
    ombro = abs(osso_mundo(ra, 'upperarm_l').x)
    folga = 0.012 * k
    alcas = []
    for sx in (-1, 1):
        x = sx * min(0.60 * ombro, 0.125 * k)
        cz, zb = p3.z, zc - 0.11 * k
        pts = [Vector((sx * 0.085 * k, y0 + 0.01 * k, zc + 0.12 * k))]
        for graus in range(35, 181, 12):  # costas -> alto do ombro -> frente, no plano vertical
            d = Vector((0, math.cos(math.radians(graus)), math.sin(math.radians(graus))))
            hit, _, _, _ = bvh.ray_cast(Vector((x, p3.y, cz)) + d * 0.9, -d, 1.2)
            if hit is not None:
                pts.append(hit + d * folga)
        for z in np.linspace(cz - 0.03 * k, zb, 5):  # peito
            hit, _, _, _ = bvh.ray_cast(Vector((x, -0.9, z)), Vector((0, 1, 0)), 1.8)
            if hit is not None:
                pts.append(hit + Vector((0, -folga, 0)))
        for graus in range(35, 156, 12):  # contorna o flanco até o fundo da mochila
            d = Vector((sx * math.sin(math.radians(graus)), -math.cos(math.radians(graus)), 0))
            hit, _, _, _ = bvh.ray_cast(Vector((0, p3.y, zb)) + d * 0.9, -d, 1.0)
            if hit is not None:
                pts.append(hit + d * folga)
        pts.append(Vector((sx * 0.095 * k, y0 + 0.01 * k, zb)))
        alcas.append(pts)
    al = tubo('mochila_alcas', alcas, 0.012 * k, couro, fechado=False)
    sombrear_suave(al)
    pesar(al, kd, ws)  # as alças dobram junto com o tronco
    for o in out:
        sombrear_suave(o)  # chanfro facetado vira uma grade de riscos no jogo
    return [(o, 'spine_03') for o in out] + [(al, None)]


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
    calca = []
    if cfg['slot'] in ('torso', 'pes'):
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
    por_cima = bvh_tudo
    if set(cfg.get('extras', [])) & {'bracadeiras', 'capa', 'mochila'}:  # vestem por cima do casaco mais grosso
        casaco = []
        for nome in ('RBody', 'RArms'):
            novos = importar(os.path.join(PECAS_DIR, PARTES[sexo][nome] + '.gltf'))
            oa = next(o for o in novos if o.type == 'ARMATURE')
            ms = [o for o in novos if o.type == 'MESH']
            retarget(ms, oa, ra)
            for m in ms:
                subdividir(m)
            bpy.data.objects.remove(oa)
            casaco += ms
        ajustar_fora(casaco, bvh_corpo, margem * 1.6, rodadas=3)
        por_cima, _ = bvh_de(corpo + casaco)
        tronco = (bvh_tronco(corpo + casaco), pesos_de(corpo))
        for o in casaco:
            bpy.data.objects.remove(o)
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
        elif ex == 'elmo_pedra':
            ger = gerar_elmo_pedra(cab, item, neon)
        elif ex == 'luvas':
            extras += gerar_luvas(ra, corpo, item, neon, k)
            continue
        elif ex in ('bracadeiras', 'coxotes', 'capa', 'mochila'):
            fn = {'bracadeiras': gerar_bracadeiras, 'coxotes': gerar_coxotes, 'capa': gerar_capa,
                  'mochila': gerar_mochila}[ex]
            # coxotes: só a calça serve de molde (o avental do anão fica na frente das pernas)
            molde = bvh_de(pecas)[0] if ex == 'coxotes' and pecas else por_cima
            if ex == 'mochila':
                molde = tronco
            for o, osso in fn(ra, molde, item, neon, k):
                if osso:
                    pesar(o, osso=osso)
                extras.append(o)
            continue
        elif ex == 'broche_lua':
            ger = gerar_broche_lua(ra, bvh_tudo, item, neon, k)
            for o in ger:
                pesar(o, osso='spine_03')
            extras += ger
            continue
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


def main():
    global PECAS_DIR, PERS_DIR, SAIDA
    args = sys.argv[sys.argv.index('--') + 1:]
    PECAS_DIR, PERS_DIR, SAIDA = args[:3]
    so_itens = set(args[3:])
    for item, cfg in ITENS.items():
        if so_itens and item not in so_itens:
            continue
        for raca in RACAS:
            if os.environ.get('RACAS') and raca not in os.environ['RACAS'].split(','):
                continue
            montar(raca, item, cfg)


if __name__ == '__main__':
    main()
