"""Biblioteca mínima para montar modelos .glb sem Blender (só numpy).

Usada por tools/modelos/criar_armas_novas.py. Cada Modelo guarda triângulos por
material; o glTF sai com normais planas (arestas nítidas) ou suaves (cilindros).
Convenção das armas do jogo (lida pelo CharacterRenderer): o centro do punho
fechado fica na origem, a lâmina (ou a haste) sobe em +Y e o fio, a cabeça do
martelo ou o cano apontam para +Z. Metros.
"""
import json
import math
import struct

import numpy as np


def _norm(v):
    n = np.linalg.norm(v)
    return v / n if n > 1e-9 else np.array([0.0, 1.0, 0.0])


def _basis(axis):
    """Dois vetores perpendiculares a `axis`."""
    a = _norm(np.asarray(axis, float))
    ref = np.array([1.0, 0.0, 0.0]) if abs(a[0]) < 0.9 else np.array([0.0, 0.0, 1.0])
    u = _norm(np.cross(a, ref))
    v = np.cross(a, u)
    return u, v


class Modelo:
    def __init__(self):
        self.mats = {}   # nome -> dict(cor, metal, rug, emissao)
        self.prims = {}  # nome -> (pos[], nrm[], idx[])

    def material(self, nome, cor, metal=0.0, rug=0.5, emissao=0.0):
        """emissao > 0: o material brilha na própria cor (neon, runas, cristais)."""
        self.mats[nome] = dict(cor=cor, metal=metal, rug=rug, emissao=emissao)
        self.prims.setdefault(nome, ([], [], []))

    # --- primitivas de baixo nível -----------------------------------------
    def _emitir(self, mat, tris, suave=False, fechado=True):
        """Grava os triângulos de uma forma. Fechada: o sentido dos triângulos é corrigido pelo
        volume com sinal (faces para fora, senão o culling esconde o modelo). suave: normais
        médias entre faces vizinhas a menos de ~50 graus (cilindros, esferas); senão, planas."""
        tris = [tuple(np.asarray(p, float) for p in t) for t in tris]
        tris = [t for t in tris if np.linalg.norm(np.cross(t[1] - t[0], t[2] - t[0])) > 1e-12]
        if not tris:
            return
        if fechado:
            vol = sum(float(np.dot(a, np.cross(b, c))) for a, b, c in tris) / 6.0
            if vol < 0:
                tris = [(a, c, b) for a, b, c in tris]
        fn = [_norm(np.cross(b - a, c - a)) for a, b, c in tris]
        pos, nrm, idx = self.prims[mat]
        viz = {}
        if suave:
            for i, t in enumerate(tris):
                for p in t:
                    viz.setdefault(tuple(np.round(p, 5)), []).append(i)
        lim = math.cos(math.radians(50))
        for i, t in enumerate(tris):
            base = len(pos)
            for p in t:
                n = fn[i]
                if suave:
                    soma = np.zeros(3)
                    for j in viz[tuple(np.round(p, 5))]:
                        if float(np.dot(fn[j], fn[i])) > lim:
                            soma += fn[j]
                    n = _norm(soma)
                pos.append(p)
                nrm.append(n)
            idx.extend([base, base + 1, base + 2])

    def tri(self, mat, a, b, c):
        self._emitir(mat, [(a, b, c)], fechado=False)

    def quad(self, mat, a, b, c, d):
        self._emitir(mat, [(a, b, c), (a, c, d)], fechado=False)

    @staticmethod
    def _tiras(aneis, ini, fim):
        tris = []
        n = len(aneis[0])
        for i in range(len(aneis) - 1):
            for k in range(n):
                k2 = (k + 1) % n
                a, b, c, d = aneis[i][k], aneis[i][k2], aneis[i + 1][k2], aneis[i + 1][k]
                tris += [(a, b, c), (a, c, d)]
        for cond, anel in ((ini, aneis[0]), (fim, aneis[-1])):
            if cond:
                ctr = np.mean(anel, axis=0)
                tris += [(ctr, anel[k], anel[(k + 1) % n]) for k in range(n)]
        return tris

    # --- formas ------------------------------------------------------------
    def varredura(self, mat, aneis, suave=False, ini=True, fim=True, fechado=True):
        """Sólido a partir de anéis (listas de pontos 3D de mesmo tamanho)."""
        aneis = [[np.asarray(p, float) for p in r] for r in aneis]
        self._emitir(mat, self._tiras(aneis, ini, fim), suave=suave, fechado=fechado)

    def cilindro(self, mat, p0, p1, r0, r1=None, lados=14, suave=True, tampas=True):
        r1 = r0 if r1 is None else r1
        p0, p1 = np.asarray(p0, float), np.asarray(p1, float)
        u, v = _basis(p1 - p0)
        ang = [2 * math.pi * k / lados for k in range(lados)]
        a0 = [p0 + r0 * (math.cos(t) * u + math.sin(t) * v) for t in ang]
        a1 = [p1 + r1 * (math.cos(t) * u + math.sin(t) * v) for t in ang]
        self.varredura(mat, [a0, a1], suave=suave, ini=tampas, fim=tampas)

    def cone(self, mat, base, ponta, r, lados=14):
        self.cilindro(mat, base, ponta, r, 0.0001, lados=lados, tampas=True)

    def caixa(self, mat, c, tam, rot=None):
        """Caixa centrada em c; tam = (x, y, z); rot = matriz 3x3 opcional."""
        h = np.asarray(tam, float) / 2
        pts = np.array([[sx * h[0], sy * h[1], sz * h[2]] for sx in (-1, 1) for sy in (-1, 1) for sz in (-1, 1)])
        if rot is not None:
            pts = pts @ np.asarray(rot).T
        pts = pts + np.asarray(c, float)
        tris = []
        for a, b, c2, d in [(0, 1, 3, 2), (4, 6, 7, 5), (0, 4, 5, 1), (2, 3, 7, 6), (0, 2, 6, 4), (1, 5, 7, 3)]:
            tris += [(pts[a], pts[b], pts[c2]), (pts[a], pts[c2], pts[d])]
        self._emitir(mat, tris)

    def esfera(self, mat, c, r, seg=10, achatada=(1, 1, 1), ruido=0.0, semente=1, suave=True):
        """ruido > 0 deforma a superfície (rocha); suave=False deixa as facetas à mostra."""
        c = np.asarray(c, float)
        rng = np.random.default_rng(semente)
        aneis = []
        for i in range(1, seg):
            phi = math.pi * i / seg
            aneis.append([c + (1 + ruido * rng.uniform(-1, 1)) * np.array([r * achatada[0] * math.sin(phi) * math.cos(t),
                                        r * achatada[1] * math.cos(phi),
                                        r * achatada[2] * math.sin(phi) * math.sin(t)])
                          for t in (2 * math.pi * k / (seg * 2) for k in range(seg * 2))])
        tris = self._tiras(aneis, False, False)
        n = len(aneis[0])
        topo, base = c + np.array([0, r * achatada[1], 0]), c - np.array([0, r * achatada[1], 0])
        for k in range(n):
            tris.append((topo, aneis[0][(k + 1) % n], aneis[0][k]))
            tris.append((base, aneis[-1][k], aneis[-1][(k + 1) % n]))
        self._emitir(mat, tris, suave=suave)

    def toro(self, mat, c, R, r, eixo=(0, 1, 0), seg=18, lados=8):
        c = np.asarray(c, float)
        u, v = _basis(eixo)
        e = _norm(np.asarray(eixo, float))
        aneis = []
        for i in range(seg):
            t = 2 * math.pi * i / seg
            d = math.cos(t) * u + math.sin(t) * v
            centro = c + R * d
            aneis.append([centro + r * (math.cos(2 * math.pi * k / lados) * d + math.sin(2 * math.pi * k / lados) * e)
                          for k in range(lados)])
        aneis.append(aneis[0])
        self._emitir(mat, self._tiras(aneis, False, False), suave=True)

    def placa(self, mat, perfil, espessura, plano="yz", x=0.0):
        """Placa chanfrada (cabeça de machado, escudo): `perfil` é o contorno (a, b) no plano
        escolhido, convexo ou em estrela em torno do centro; o miolo sobe `espessura` e o fio
        fica no contorno, com espessura zero."""
        pts = [np.asarray(p, float) for p in perfil]
        ctr = np.mean(pts, axis=0)

        def p3(q, off):
            return np.array([off, q[0], q[1]]) if plano == "yz" else np.array([q[0], q[1], off])
        tris = []
        n = len(pts)
        for k in range(n):
            a, b = pts[k], pts[(k + 1) % n]
            tris.append((p3(ctr, x + espessura), p3(a, x), p3(b, x)))
            tris.append((p3(ctr, x - espessura), p3(b, x), p3(a, x)))
        self._emitir(mat, tris, fechado=True)

    def lamina(self, mat, estacoes):
        """Lâmina em losango. estacoes: lista de (y, meia_largura, meia_espessura, x_desvio, z_desvio).
        A última estação pode ter largura 0 (ponta). Seção em losango: fio nítido."""
        aneis = []
        for y, w, h, dx, dz in estacoes:
            aneis.append([np.array([dx - w, y, dz]), np.array([dx, y, dz + h]),
                          np.array([dx + w, y, dz]), np.array([dx, y, dz - h])])
        self.varredura(mat, aneis, suave=False, ini=True, fim=True)

    # --- saída -------------------------------------------------------------
    def bounds(self):
        todos = [p for pos, _, _ in self.prims.values() for p in pos]
        a = np.array(todos)
        return a.min(axis=0), a.max(axis=0)

    def salvar(self, caminho, nome="arma"):
        blob = bytearray()
        views, accs, prims, mats = [], [], [], []
        ordem = [n for n in self.prims if self.prims[n][0]]
        for nome_mat in ordem:
            m = self.mats[nome_mat]
            mat = {"name": nome_mat,
                   "pbrMetallicRoughness": {"baseColorFactor": [*m["cor"], 1.0], "metallicFactor": m["metal"],
                                            "roughnessFactor": m["rug"]}}
            if m["emissao"] > 0:
                mat["emissiveFactor"] = [min(1.0, c * m["emissao"]) for c in m["cor"]]
            mats.append(mat)
        for mi, nome_mat in enumerate(ordem):
            pos, nrm, idx = self.prims[nome_mat]
            P = np.array(pos, dtype="<f4")
            N = np.array(nrm, dtype="<f4")
            usa32 = len(P) > 65000
            I = np.array(idx, dtype="<u4" if usa32 else "<u2")
            atts = {}
            for chave, arr, alvo in (("POSITION", P, 34962), ("NORMAL", N, 34962)):
                while len(blob) % 4:
                    blob.append(0)
                views.append({"buffer": 0, "byteOffset": len(blob), "byteLength": arr.nbytes, "target": alvo})
                blob.extend(arr.tobytes())
                acc = {"bufferView": len(views) - 1, "componentType": 5126, "count": len(arr), "type": "VEC3"}
                if chave == "POSITION":
                    acc["min"] = [float(x) for x in arr.min(axis=0)]
                    acc["max"] = [float(x) for x in arr.max(axis=0)]
                accs.append(acc)
                atts[chave] = len(accs) - 1
            while len(blob) % 4:
                blob.append(0)
            views.append({"buffer": 0, "byteOffset": len(blob), "byteLength": I.nbytes, "target": 34963})
            blob.extend(I.tobytes())
            accs.append({"bufferView": len(views) - 1, "componentType": 5125 if usa32 else 5123, "count": len(I),
                         "type": "SCALAR"})
            prims.append({"attributes": atts, "indices": len(accs) - 1, "material": mi})
        j = {"asset": {"version": "2.0", "generator": "warlockiron tools/modelos/glb_lib.py"},
             "scene": 0, "scenes": [{"nodes": [0]}], "nodes": [{"mesh": 0, "name": nome}],
             "meshes": [{"name": nome, "primitives": prims}], "materials": mats,
             "accessors": accs, "bufferViews": views, "buffers": [{"byteLength": len(blob)}]}
        js = json.dumps(j, separators=(",", ":")).encode()
        js += b" " * (-len(js) % 4)
        while len(blob) % 4:
            blob.append(0)
        total = 12 + 8 + len(js) + 8 + len(blob)
        with open(caminho, "wb") as f:
            f.write(struct.pack("<III", 0x46546C67, 2, total))
            f.write(struct.pack("<II", len(js), 0x4E4F534A))
            f.write(js)
            f.write(struct.pack("<II", len(blob), 0x004E4942))
            f.write(blob)
        return total
