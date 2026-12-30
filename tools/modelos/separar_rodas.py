#!/usr/bin/env python3
"""Separa as rodas dos veículos em malhas próprias, para o jogo girá-las (#167).

Nos .glb as rodas vêm fundidas na lataria, mas pneu, aro e raios são pedaços
soltos da malha: o script acha os pneus (pedaços que tocam o chão), junta a eles
o que cabe inteiro dentro do mesmo círculo e grava cada (roda, material) como
uma primitiva nova no fim. Os índices das malhas antigas não mudam. Atualiza o
campo "rodas" em assets/data/modelos_cidade.json.

Uso (uma vez por modelo, só numpy):
    python3 tools/modelos/separar_rodas.py assets/models/vehicles/*.glb
"""
import json
import pathlib
import struct
import sys

import numpy as np

CATALOGO = pathlib.Path(__file__).resolve().parents[2] / "assets/data/modelos_cidade.json"
TIPOS = {5121: np.uint8, 5123: np.uint16, 5125: np.uint32, 5126: np.float32}
COMPONENTES = {"SCALAR": 1, "VEC2": 2, "VEC3": 3, "VEC4": 4}


def ler(gltf, binario, i):
    a = gltf["accessors"][i]
    v = gltf["bufferViews"][a["bufferView"]]
    tipo, n = np.dtype(TIPOS[a["componentType"]]), COMPONENTES[a["type"]]
    inicio = v.get("byteOffset", 0) + a.get("byteOffset", 0)
    passo = v.get("byteStride") or n * tipo.itemsize
    return np.array([np.frombuffer(binario, tipo, n, inicio + k * passo) for k in range(a["count"])])


def acrescentar(gltf, binario, dados, modelo, indice):
    """Grava `dados` no fim do binário e devolve o accessor novo (formato de `modelo`)."""
    while len(binario) % 4:
        binario.append(0)
    bloco = dados.tobytes()
    gltf["bufferViews"].append({"buffer": 0, "byteOffset": len(binario), "byteLength": len(bloco),
                                "target": 34963 if indice else 34962})
    binario.extend(bloco)
    novo = dict(modelo, bufferView=len(gltf["bufferViews"]) - 1, byteOffset=0, count=len(dados))
    for chave in ("min", "max"):
        if chave in novo:
            novo[chave] = getattr(dados, chave)(axis=0).tolist()
    gltf["accessors"].append(novo)
    return len(gltf["accessors"]) - 1


def pedacos(pos, tris):
    """Componentes conexos (vértices na mesma posição contam como um só)."""
    _, solda = np.unique(np.round(pos, 3), axis=0, return_inverse=True)
    solda = solda.ravel()
    pai = list(range(solda.max() + 1))

    def raiz(x):
        while pai[x] != x:
            pai[x] = pai[pai[x]]
            x = pai[x]
        return x

    for t in tris:
        a = raiz(solda[t[0]])
        for k in t[1:]:
            pai[raiz(solda[k])] = a
    grupos = {}
    for n, t in enumerate(tris):
        grupos.setdefault(raiz(solda[t[0]]), []).append(n)
    return list(grupos.values())


def separar(caminho):
    dados = open(caminho, "rb").read()
    tam_json = struct.unpack_from("<I", dados, 12)[0]
    gltf = json.loads(dados[20:20 + tam_json])
    binario = bytearray(dados[28 + tam_json:])
    primitivas = gltf["meshes"][0]["primitives"]
    if len(gltf["meshes"]) != 1 or gltf["meshes"][0].get("extras", {}).get("rodas"):
        sys.exit(f"{caminho}: já separado ou com mais de uma malha")

    partes = []  # (primitiva, pos, tris, lista de pedaços)
    for p in primitivas:
        pos = ler(gltf, binario, p["attributes"]["POSITION"])
        tris = ler(gltf, binario, p["indices"]).reshape(-1, 3)
        partes.append((p, pos, tris, pedacos(pos, tris)))

    rodas = []  # centro, raio, meia largura
    for _, pos, tris, grupos in partes:
        for g in grupos:
            v = pos[tris[g].ravel()]
            mn, mx = v.min(0), v.max(0)
            if mn[1] < 0.02 and mx[1] - mn[1] > 0.5:  # pneu
                centro = (mn + mx) / 2
                if not any(np.linalg.norm(centro - c) < 0.2 for c, _, _ in rodas):
                    rodas.append((centro, (mx[1] - mn[1]) / 2, (mx[0] - mn[0]) / 2))
    if len(rodas) not in (2, 4):
        sys.exit(f"{caminho}: achei {len(rodas)} rodas")
    rodas.sort(key=lambda r: (-r[0][2], -r[0][0]))

    novas = [[] for _ in rodas]
    for p, pos, tris, grupos in partes:
        fora = np.ones(len(tris), bool)
        for i, (c, raio, meia) in enumerate(rodas):
            dentro = []
            for g in grupos:
                v = pos[tris[g].ravel()]
                if np.hypot(v[:, 1] - c[1], v[:, 2] - c[2]).max() <= raio + 0.012 \
                        and np.abs(v[:, 0] - c[0]).max() <= meia + 0.07:
                    dentro += g
            if not dentro:
                continue
            fora[dentro] = False
            usados, indices = np.unique(tris[dentro].ravel(), return_inverse=True)
            nova = dict(p, attributes={})
            for nome, ac in p["attributes"].items():
                v = ler(gltf, binario, ac)[usados]
                nova["attributes"][nome] = acrescentar(gltf, binario, v, gltf["accessors"][ac], False)
            modelo = dict(gltf["accessors"][p["indices"]], componentType=5123)
            modelo.pop("min", None)
            modelo.pop("max", None)
            nova["indices"] = acrescentar(gltf, binario, indices.ravel().astype(np.uint16), modelo, True)
            novas[i].append(nova)
        if not fora.all():
            # Malha só de pneu fica com um triângulo nulo, para os índices não mudarem.
            resto = tris[fora].ravel() if fora.any() else np.zeros(3, int)
            modelo = gltf["accessors"][p["indices"]]
            p["indices"] = acrescentar(gltf, binario, resto.astype(TIPOS[modelo["componentType"]]), modelo, True)

    catalogo = []
    for (c, raio, _), lista in zip(rodas, novas):
        malhas = list(range(len(primitivas), len(primitivas) + len(lista)))
        primitivas.extend(lista)
        entrada = {"centro": [round(float(x), 3) for x in c], "raio": round(float(raio), 3), "malhas": malhas}
        if len(rodas) == 4 and c[2] > 0:  # moto não esterça: o garfo não acompanharia
            entrada["esterca"] = True
        catalogo.append(entrada)
    gltf["meshes"][0]["extras"] = {"rodas": True}

    while len(binario) % 4:
        binario.append(0)
    gltf["buffers"][0]["byteLength"] = len(binario)
    texto = json.dumps(gltf, separators=(",", ":")).encode()
    texto += b" " * (-len(texto) % 4)
    with open(caminho, "wb") as f:
        f.write(struct.pack("<4sII", b"glTF", 2, 28 + len(texto) + len(binario)))
        f.write(struct.pack("<I4s", len(texto), b"JSON") + texto)
        f.write(struct.pack("<I4s", len(binario), b"BIN\0") + binario)
    return catalogo


def main(caminhos):
    linhas = CATALOGO.read_text(encoding="utf-8").split("\n")
    for caminho in caminhos:
        rodas = separar(caminho)
        nome = pathlib.Path(caminho).stem
        for n, linha in enumerate(linhas):
            if f'"vehicles/{nome}.glb"' in linha:
                linhas[n] = linha.replace('"min":', f'"rodas": {json.dumps(rodas)}, "min":', 1)
        print(nome, len(rodas), "rodas", [r["malhas"] for r in rodas])
    CATALOGO.write_text("\n".join(linhas), encoding="utf-8")


if __name__ == "__main__":
    main(sys.argv[1:])
