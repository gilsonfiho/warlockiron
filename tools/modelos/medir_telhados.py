#!/usr/bin/env python3
"""Mede o telhado dos prédios e grava "colisao_telhado" nos catálogos (issue #128).

A caixa do .glb vai até a ponta da antena ou da torre, então pousar nela deixaria
o dragão flutuando. Aqui cada modelo vira poucas caixas [x0, z0, x1, z1, topo],
em unidades do arquivo, medidas numa grade sobre a malha. Precisa de numpy:

    python3 -I tools/modelos/medir_telhados.py
"""
import json
import re
import struct
from pathlib import Path

import numpy as np

ASSETS = Path(__file__).resolve().parents[2] / "assets"
CATALOGOS = ["data/modelos_cidade.json", "data/eldoria.json"]
GRADE, SUB = 8, 4


def triangulos(caminho):
    dados = caminho.read_bytes()
    n = struct.unpack_from("<I", dados, 12)[0]
    doc = json.loads(dados[20:20 + n])
    binario = dados[28 + n:]
    tipos = {5120: "i1", 5121: "u1", 5122: "<i2", 5123: "<u2", 5125: "<u4", 5126: "<f4"}

    def ler(i):
        a = doc["accessors"][i]
        v = doc["bufferViews"][a["bufferView"]]
        nc = {"SCALAR": 1, "VEC3": 3}[a["type"]]
        dt = np.dtype(tipos[a["componentType"]])
        passo = v.get("byteStride", nc * dt.itemsize)
        ini = v.get("byteOffset", 0) + a.get("byteOffset", 0)
        idx = ini + np.arange(a["count"])[:, None] * passo + np.arange(nc * dt.itemsize)[None, :]
        return np.frombuffer(binario, np.uint8)[idx].view(dt).reshape(a["count"], nc)

    def matriz(no):
        if "matrix" in no:
            return np.array(no["matrix"], float).reshape(4, 4).T
        x, y, z, w = no.get("rotation", [0, 0, 0, 1])
        r = np.array([[1 - 2 * (y * y + z * z), 2 * (x * y - z * w), 2 * (x * z + y * w)],
                      [2 * (x * y + z * w), 1 - 2 * (x * x + z * z), 2 * (y * z - x * w)],
                      [2 * (x * z - y * w), 2 * (y * z + x * w), 1 - 2 * (x * x + y * y)]])
        m = np.eye(4)
        m[:3, :3] = r @ np.diag(no.get("scale", [1, 1, 1]))
        m[:3, 3] = no.get("translation", [0, 0, 0])
        return m

    tris = []

    def andar(i, pai):
        no = doc["nodes"][i]
        m = pai @ matriz(no)
        if "mesh" in no:
            for prim in doc["meshes"][no["mesh"]]["primitives"]:
                v = ler(prim["attributes"]["POSITION"]).astype(float) @ m[:3, :3].T + m[:3, 3]
                ix = ler(prim["indices"]).ravel() if "indices" in prim else np.arange(len(v))
                tris.append(v[ix].reshape(-1, 3, 3))
        for filho in no.get("children", []):
            andar(filho, m)

    for raiz in doc["scenes"][doc.get("scene", 0)]["nodes"]:
        andar(raiz, np.eye(4))
    return np.concatenate(tris)


def caixas(modelo):
    t = triangulos(ASSETS / "models" / modelo["arquivo"])
    lo, hi = np.array(modelo["min"], float), np.array(modelo["max"], float)
    ab, ac = t[:, 1] - t[:, 0], t[:, 2] - t[:, 0]
    normal = np.cross(ab, ac)
    area = np.linalg.norm(normal, axis=1)
    # Só superfícies deitadas (telhado, laje); paredes não dizem onde pisar.
    deitado = np.abs(normal[:, 1]) > 0.35 * area
    rng = np.random.default_rng(128)
    k = rng.choice(len(t), 400000, p=area * deitado / (area * deitado).sum())
    u = rng.random((len(k), 2))
    fora = u.sum(1) > 1
    u[fora] = 1 - u[fora]
    p = t[k, 0] + ab[k] * u[:, :1] + ac[k] * u[:, 1:]

    n = GRADE * SUB
    fino = np.zeros((n, n))
    c = np.clip(((p[:, [0, 2]] - lo[[0, 2]]) / (hi - lo)[[0, 2]] * n).astype(int), 0, n - 1)
    np.maximum.at(fino, (c[:, 1], c[:, 0]), p[:, 1])
    # Mediana dos sub-blocos: uma antena fina não levanta a célula inteira.
    celula = np.median(fino.reshape(GRADE, SUB, GRADE, SUB).transpose(0, 2, 1, 3).reshape(GRADE, GRADE, -1), axis=2)
    degrau = 0.04 * hi[1]
    nivel = np.round(celula / degrau).astype(int)
    nivel[celula * modelo.get("escala", 1.0) < 0.5] = 0  # sem telhado aqui

    saida, usado = [], nivel == 0
    passo = (hi - lo) / GRADE
    for z in range(GRADE):
        for x in range(GRADE):
            if usado[z, x]:
                continue
            v, x1, z1 = nivel[z, x], x + 1, z + 1
            while x1 < GRADE and not usado[z, x1] and nivel[z, x1] == v:
                x1 += 1
            while z1 < GRADE and not usado[z1, x:x1].any() and (nivel[z1, x:x1] == v).all():
                z1 += 1
            usado[z:z1, x:x1] = True
            topo = float(celula[z:z1, x:x1].mean())
            saida.append([round(float(a), 3) for a in
                          (lo[0] + x * passo[0], lo[2] + z * passo[2],
                           lo[0] + x1 * passo[0], lo[2] + z1 * passo[2], topo)])
    return saida


def main():
    for nome in CATALOGOS:
        caminho = ASSETS / nome
        texto = caminho.read_text(encoding="utf-8")
        texto = re.sub(r'\s*"colisao_telhado": \[\[.*?\]\],', "", texto)
        for ident, m in json.loads(texto)["modelos"].items():
            if m.get("categoria") != "predio" or "colisao_min" in m:
                continue
            c = caixas(m)
            if len(c) == 1 and c[0][4] > 0.97 * m["max"][1]:
                continue  # telhado plano: a caixa do modelo já serve
            chave = re.compile(r'("%s":\s*\{\s*"arquivo":\s*"[^"]*",)' % re.escape(ident))
            texto, ok = chave.subn(lambda g: g.group(1) + ' "colisao_telhado": ' + json.dumps(c) + ",", texto)
            assert ok == 1, ident
            print(ident, len(c), "caixas")
        json.loads(texto)
        caminho.write_text(texto, encoding="utf-8", newline="\n")


if __name__ == "__main__":
    main()
