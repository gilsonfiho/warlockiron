#!/usr/bin/env python3
"""Converte os animais Quaternius (glTF com buffer embutido, CC0) em .glb enxutos
para o WarlockIron (fauna de Eldoria, issue #84).

Uso: gltf_para_glb.py <entrada.gltf> <saida.glb> [--manter Idle,Walk,...]
         [--cor Material=r,g,b[,emissivo]] ... [--chifre]

* --manter  : clipes de animação que ficam (os demais saem do arquivo)
* --cor     : troca a cor-base (0..1) de um material e, opcionalmente, o brilho
              emissivo (0..1, multiplica a própria cor)
* --chifre  : cola um chifre espiralado (unicórnio) no osso da cabeça, com
              pesos 100% nele (acompanha a animação)
"""
import argparse
import base64
import json
import math
import struct
import sys


def carregar_glb(caminho):
    b = open(caminho, "rb").read()
    n = struct.unpack("<I", b[12:16])[0]
    j = json.loads(b[20:20 + n])
    resto = b[20 + n:]
    tam = struct.unpack("<I", resto[:4])[0]
    return j, bytearray(resto[8:8 + tam])


def gravar_glb(caminho, j, bin_):
    """Grava o .glb e devolve o tamanho em bytes."""
    js = json.dumps(j, separators=(",", ":")).encode()
    js += b" " * ((4 - len(js) % 4) % 4)
    total = 12 + 8 + len(js) + 8 + len(bin_)
    with open(caminho, "wb") as f:
        f.write(struct.pack("<III", 0x46546C67, 2, total))
        f.write(struct.pack("<II", len(js), 0x4E4F534A) + js)
        f.write(struct.pack("<II", len(bin_), 0x004E4942) + bytes(bin_))
    return total


def carregar(caminho):
    if caminho.endswith(".glb"):
        return carregar_glb(caminho)
    with open(caminho, "r", encoding="utf-8") as f:
        j = json.load(f)
    blobs = []
    for b in j["buffers"]:
        uri = b["uri"]
        assert uri.startswith("data:"), "buffer externo não suportado"
        blobs.append(base64.b64decode(uri.split(",", 1)[1]))
    assert len(blobs) == 1
    return j, bytearray(blobs[0])


def ler_acessor(j, bin_, idx):
    a = j["accessors"][idx]
    bv = j["bufferViews"][a["bufferView"]]
    comp = {5120: ("b", 1), 5121: ("B", 1), 5122: ("h", 2), 5123: ("H", 2), 5125: ("I", 4), 5126: ("f", 4)}[a["componentType"]]
    n = {"SCALAR": 1, "VEC2": 2, "VEC3": 3, "VEC4": 4, "MAT4": 16}[a["type"]]
    base = bv.get("byteOffset", 0) + a.get("byteOffset", 0)
    stride = bv.get("byteStride", comp[1] * n)
    out = []
    for i in range(a["count"]):
        off = base + i * stride
        out.append(struct.unpack_from("<" + comp[0] * n, bin_, off))
    return out


def anexar(j, bin_, dados, tipo, comp, alvo=34962, minmax=False):
    """Acrescenta dados ao buffer e devolve o índice do acessor."""
    while len(bin_) % 4:
        bin_.append(0)
    fmt = {"f": 5126, "H": 5123, "I": 5125, "B": 5121}[comp]
    n = {"SCALAR": 1, "VEC2": 2, "VEC3": 3, "VEC4": 4}[tipo]
    off = len(bin_)
    for t in dados:
        t = t if isinstance(t, (tuple, list)) else (t,)
        bin_ += struct.pack("<" + comp * n, *t)
    while len(bin_) % 4:
        bin_.append(0)
    j["bufferViews"].append({"buffer": 0, "byteOffset": off, "byteLength": len(dados) * n * struct.calcsize(comp), "target": alvo})
    a = {"bufferView": len(j["bufferViews"]) - 1, "componentType": fmt, "count": len(dados), "type": tipo}
    if minmax:
        cols = list(zip(*[t if isinstance(t, (tuple, list)) else (t,) for t in dados]))
        a["min"] = [min(c) for c in cols]
        a["max"] = [max(c) for c in cols]
    j["accessors"].append(a)
    return len(j["accessors"]) - 1


def matmul(a, b):
    return [sum(a[r * 4 + k] * b[k * 4 + c] for k in range(4)) for r in range(4) for c in range(4)]


def local_matriz(n):
    if "matrix" in n:
        m = n["matrix"]  # coluna-maior -> linha-maior
        return [m[c * 4 + r] for r in range(4) for c in range(4)]
    t = n.get("translation", [0, 0, 0])
    q = n.get("rotation", [0, 0, 0, 1])
    s = n.get("scale", [1, 1, 1])
    x, y, z, w = q
    r = [1 - 2 * (y * y + z * z), 2 * (x * y - z * w), 2 * (x * z + y * w),
         2 * (x * y + z * w), 1 - 2 * (x * x + z * z), 2 * (y * z - x * w),
         2 * (x * z - y * w), 2 * (y * z + x * w), 1 - 2 * (x * x + y * y)]
    return [r[0] * s[0], r[1] * s[1], r[2] * s[2], t[0],
            r[3] * s[0], r[4] * s[1], r[5] * s[2], t[1],
            r[6] * s[0], r[7] * s[1], r[8] * s[2], t[2],
            0, 0, 0, 1]


def globais(j):
    pais = {}
    for i, n in enumerate(j["nodes"]):
        for c in n.get("children", []):
            pais[c] = i
    cache = {}

    def g(i):
        if i in cache:
            return cache[i]
        m = local_matriz(j["nodes"][i])
        if i in pais:
            m = matmul(g(pais[i]), m)
        cache[i] = m
        return m
    return g


def cone(base, eixo, comprimento, raio, lados=14, voltas=0.0):
    """Chifre cônico (opcionalmente torcido) saindo de `base` na direção `eixo`."""
    ex, ey, ez = eixo
    l = math.sqrt(ex * ex + ey * ey + ez * ez)
    ex, ey, ez = ex / l, ey / l, ez / l
    ref = (0, 1, 0) if abs(ey) < 0.9 else (1, 0, 0)
    ux = (ey * ref[2] - ez * ref[1], ez * ref[0] - ex * ref[2], ex * ref[1] - ey * ref[0])
    ul = math.sqrt(sum(c * c for c in ux))
    ux = tuple(c / ul for c in ux)
    vx = (ey * ux[2] - ez * ux[1], ez * ux[0] - ex * ux[2], ex * ux[1] - ey * ux[0])
    aneis = 9
    pos, nor = [], []
    for a in range(aneis + 1):
        t = a / aneis
        r = raio * (1 - t) ** 0.9
        cx = base[0] + ex * comprimento * t
        cy = base[1] + ey * comprimento * t
        cz = base[2] + ez * comprimento * t
        for k in range(lados):
            ang = 2 * math.pi * k / lados + voltas * t * 2 * math.pi
            dx = ux[0] * math.cos(ang) + vx[0] * math.sin(ang)
            dy = ux[1] * math.cos(ang) + vx[1] * math.sin(ang)
            dz = ux[2] * math.cos(ang) + vx[2] * math.sin(ang)
            pos.append((cx + dx * r, cy + dy * r, cz + dz * r))
            nor.append((dx * 0.85 + ex * 0.5, dy * 0.85 + ey * 0.5, dz * 0.85 + ez * 0.5))
    idx = []
    for a in range(aneis):
        for k in range(lados):
            p0 = a * lados + k
            p1 = a * lados + (k + 1) % lados
            idx += [p0, p1, p0 + lados, p1, p1 + lados, p0 + lados]
    return pos, nor, idx


def chifre(j, bin_):
    """Cola o chifre no osso 'Head' (pesos 100%)."""
    skin = j["skins"][0]
    nomes = [j["nodes"][i]["name"] for i in skin["joints"]]
    cab = nomes.index("Head")
    # Vértices presos à cabeça (espaço do modelo = pose de descanso)
    pts = []
    for m in j["meshes"]:
        for p in m["primitives"]:
            if "JOINTS_0" not in p["attributes"]:
                continue
            P = ler_acessor(j, bin_, p["attributes"]["POSITION"])
            J = ler_acessor(j, bin_, p["attributes"]["JOINTS_0"])
            W = ler_acessor(j, bin_, p["attributes"]["WEIGHTS_0"])
            for v, jj, ww in zip(P, J, W):
                peso = sum(w for a, w in zip(jj, ww) if a == cab)
                if peso > 0.9:
                    pts.append(v)
    ys = sorted(p[1] for p in pts)
    zs = [p[2] for p in pts]
    topo = ys[int(len(ys) * 0.97)]
    # focinho = lado de z com os vértices mais afastados do centro
    frente = 1  # os animais Quaternius olham para +Z
    cima = [p for p in pts if p[1] > topo - 0.05]
    bx = sum(p[0] for p in cima) / len(cima)
    by = topo - 0.02
    bz = sum(p[2] for p in cima) / len(cima) + frente * 0.05
    print(f"  chifre: base=({bx:.3f},{by:.3f},{bz:.3f}) frente={frente:+d} topo={topo:.3f}", file=sys.stderr)
    altura = max(p[1] for p in pts)
    comp = altura * 0.27
    pos, nor, idx = cone((bx, by, bz), (0, 0.80, frente * 0.60), comp, comp * 0.075, voltas=2.2)
    n = len(pos)
    ia = anexar(j, bin_, pos, "VEC3", "f", minmax=True)
    ib = anexar(j, bin_, nor, "VEC3", "f")
    ic = anexar(j, bin_, [(cab, 0, 0, 0)] * n, "VEC4", "H")
    iw = anexar(j, bin_, [(1.0, 0, 0, 0)] * n, "VEC4", "f")
    ii = anexar(j, bin_, idx, "SCALAR", "I", alvo=34963)
    j["materials"].append({"name": "Chifre", "pbrMetallicRoughness": {"baseColorFactor": [1.0, 0.93, 0.68, 1], "metallicFactor": 0.0, "roughnessFactor": 0.4},
                           "emissiveFactor": [0.55, 0.48, 0.28]})
    j["meshes"][0]["primitives"].append({"attributes": {"POSITION": ia, "NORMAL": ib, "JOINTS_0": ic, "WEIGHTS_0": iw}, "indices": ii, "material": len(j["materials"]) - 1})


def main():
    ap = argparse.ArgumentParser()
    ap.add_argument("entrada")
    ap.add_argument("saida")
    ap.add_argument("--manter", default="")
    ap.add_argument("--cor", action="append", default=[])
    ap.add_argument("--chifre", action="store_true")
    ap.add_argument("--remover", default="", help="regex: nós cujo nome casa perdem a malha (selas, rédeas...)")
    ap.add_argument("--listar", action="store_true")
    a = ap.parse_args()
    j, bin_ = carregar(a.entrada)
    if a.listar:
        for i, m in enumerate(j["materials"]):
            print(i, m["name"], m["pbrMetallicRoughness"].get("baseColorFactor"))
        return
    for c in a.cor:
        nome, vals = c.split("=")
        v = [float(x) for x in vals.split(",")]
        for m in j["materials"]:
            if m["name"] == nome:
                m["pbrMetallicRoughness"]["baseColorFactor"] = [v[0], v[1], v[2], 1.0]
                if len(v) > 3 and v[3] > 0:
                    m["emissiveFactor"] = [min(1, v[0] * v[3]), min(1, v[1] * v[3]), min(1, v[2] * v[3])]
                break
        else:
            sys.exit("material não encontrado: " + nome)
    if a.chifre:
        chifre(j, bin_)
    if a.remover:
        import re
        rx = re.compile(a.remover, re.I)
        tirados = 0
        for n in j["nodes"]:
            if "mesh" in n and rx.search(n.get("name", "")):
                del n["mesh"]
                n.pop("skin", None)
                tirados += 1
        # descarta malhas que nenhum nó usa mais e reindexa
        usadas = sorted({n["mesh"] for n in j["nodes"] if "mesh" in n})
        novo_idx = {old: i for i, old in enumerate(usadas)}
        j["meshes"] = [j["meshes"][i] for i in usadas]
        for n in j["nodes"]:
            if "mesh" in n:
                n["mesh"] = novo_idx[n["mesh"]]
        print(f"  removidos {tirados} nós", file=sys.stderr)
    from prender_pecas import prender
    presas = prender(j, bin_)
    if presas:
        print(f"  presas ao osso: {', '.join(presas)}", file=sys.stderr)
    if a.manter:
        ficam = set(a.manter.split(","))
        j["animations"] = [x for x in j["animations"] if x["name"] in ficam]
    # compacta: só o que as animações e malhas ainda usam
    usados = set()
    for m in j["meshes"]:
        for p in m["primitives"]:
            usados.update(p["attributes"].values())
            if "indices" in p:
                usados.add(p["indices"])
    for s in j.get("skins", []):
        if "inverseBindMatrices" in s:
            usados.add(s["inverseBindMatrices"])
    for an in j["animations"]:
        for sm in an["samplers"]:
            usados.add(sm["input"])
            usados.add(sm["output"])
    mapa = {old: new for new, old in enumerate(sorted(usados))}
    # reconstrói bufferViews/acessores apenas com os usados
    novo = bytearray()
    novos_bv, novos_ac = [], []
    for old in sorted(usados):
        ac = dict(j["accessors"][old])
        bv = j["bufferViews"][ac["bufferView"]]
        comp = {5120: 1, 5121: 1, 5122: 2, 5123: 2, 5125: 4, 5126: 4}[ac["componentType"]]
        n = {"SCALAR": 1, "VEC2": 2, "VEC3": 3, "VEC4": 4, "MAT4": 16}[ac["type"]]
        tam = comp * n * ac["count"]
        origem = bv.get("byteOffset", 0) + ac.get("byteOffset", 0)
        if bv.get("byteStride", comp * n) != comp * n:
            sys.exit("bufferView intercalado não suportado")
        while len(novo) % 4:
            novo.append(0)
        off = len(novo)
        novo += bin_[origem:origem + tam]
        v = {"buffer": 0, "byteOffset": off, "byteLength": tam}
        if "target" in bv:
            v["target"] = bv["target"]
        novos_bv.append(v)
        ac["bufferView"] = len(novos_bv) - 1
        ac.pop("byteOffset", None)
        novos_ac.append(ac)
    for m in j["meshes"]:
        for p in m["primitives"]:
            p["attributes"] = {k: mapa[v] for k, v in p["attributes"].items()}
            if "indices" in p:
                p["indices"] = mapa[p["indices"]]
    for s in j.get("skins", []):
        if "inverseBindMatrices" in s:
            s["inverseBindMatrices"] = mapa[s["inverseBindMatrices"]]
    for an in j["animations"]:
        for sm in an["samplers"]:
            sm["input"] = mapa[sm["input"]]
            sm["output"] = mapa[sm["output"]]
    j["accessors"], j["bufferViews"] = novos_ac, novos_bv
    while len(novo) % 4:
        novo.append(0)
    j["buffers"] = [{"byteLength": len(novo)}]
    total = gravar_glb(a.saida, j, novo)
    print(f"{a.saida}: {total/1024:.0f} KB, {len(j['animations'])} clipes", file=sys.stderr)


if __name__ == "__main__":
    main()
