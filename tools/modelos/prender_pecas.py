#!/usr/bin/env python3
"""Prende ao esqueleto as peças rígidas (galhada, elmo, chapéu, capa, olhos) dos modelos .glb.

Uso: prender_pecas.py <modelo.glb> [...]

Essas peças vêm como malha sem pesos, filha de um osso. O raylib 5.5 não anima malha sem
pesos: o corpo anda ou cai e a peça fica parada no ar. Aqui cada uma passa a ter peso 100%
no osso de que é filha (vértices levados para o espaço do modelo, nó na raiz com a skin).
Rodar de novo não muda nada.
"""
import math
import sys

from gltf_para_glb import anexar, carregar_glb, globais, gravar_glb, ler_acessor


def normalizar(v):
    n = math.sqrt(sum(c * c for c in v)) or 1.0
    return tuple(c / n for c in v)


def cofatores(m):
    """Matriz das normais (inversa transposta, a menos de escala) da parte 3x3."""
    a, b, c, d, e, f, g, h, i = m[0], m[1], m[2], m[4], m[5], m[6], m[8], m[9], m[10]
    co = [e * i - f * h, f * g - d * i, d * h - e * g,
          c * h - b * i, a * i - c * g, b * g - a * h,
          b * f - c * e, c * d - a * f, a * e - b * d]
    sinal = -1.0 if a * co[0] + b * co[1] + c * co[2] < 0 else 1.0
    return [x * sinal for x in co]


def prender(j, bin_):
    """Devolve os nomes das peças que foram presas."""
    if not j.get("skins"):
        return []
    juntas = j["skins"][0]["joints"]
    nodes = j["nodes"]
    pais = {c: i for i, n in enumerate(nodes) for c in n.get("children", [])}
    mundo = globais(j)
    feitos = []
    for i, no in enumerate(nodes):
        if "mesh" not in no or "skin" in no:
            continue
        osso = pais.get(i)
        while osso is not None and osso not in juntas:
            osso = pais.get(osso)
        if osso is None:
            continue
        assert not no.get("children"), "peça com filhos: " + no.get("name", "")
        assert sum(n.get("mesh") == no["mesh"] for n in nodes) == 1, "malha repetida"
        m = mundo(i)
        mn = cofatores(m)
        for p in j["meshes"][no["mesh"]]["primitives"]:
            atr = p["attributes"]
            pos = [tuple(m[r * 4] * x + m[r * 4 + 1] * y + m[r * 4 + 2] * z + m[r * 4 + 3] for r in range(3))
                   for x, y, z in ler_acessor(j, bin_, atr["POSITION"])]
            n = len(pos)
            atr["POSITION"] = anexar(j, bin_, pos, "VEC3", "f", minmax=True)
            if "NORMAL" in atr:
                nor = [normalizar(tuple(mn[r * 3] * x + mn[r * 3 + 1] * y + mn[r * 3 + 2] * z for r in range(3)))
                       for x, y, z in ler_acessor(j, bin_, atr["NORMAL"])]
                atr["NORMAL"] = anexar(j, bin_, nor, "VEC3", "f")
            atr.pop("TANGENT", None)
            atr["JOINTS_0"] = anexar(j, bin_, [(juntas.index(osso), 0, 0, 0)] * n, "VEC4", "H")
            atr["WEIGHTS_0"] = anexar(j, bin_, [(1.0, 0.0, 0.0, 0.0)] * n, "VEC4", "f")
        # Malha com pesos vai para a raiz da cena, sem transformação própria.
        nodes[pais[i]]["children"].remove(i)
        if not nodes[pais[i]]["children"]:
            del nodes[pais[i]]["children"]
        for chave in ("translation", "rotation", "scale", "matrix"):
            no.pop(chave, None)
        no["skin"] = 0
        j["scenes"][j.get("scene", 0)]["nodes"].append(i)
        feitos.append(no.get("name", str(i)))
    if feitos:
        j["buffers"] = [{"byteLength": len(bin_)}]
    return feitos


def main():
    for caminho in sys.argv[1:]:
        j, bin_ = carregar_glb(caminho)
        feitos = prender(j, bin_)
        if feitos:
            gravar_glb(caminho, j, bin_)
            print(f"{caminho}: {', '.join(feitos)}")


if __name__ == "__main__":
    main()
