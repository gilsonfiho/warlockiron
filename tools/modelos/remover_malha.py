#!/usr/bin/env python3
"""Tira de um .glb as malhas que usam um material, com os dados delas.

Uso: python3 remover_malha.py car_sports_future.glb M_Glow
Foi usado para tirar as barras de neon que flutuavam fora da lataria do
car_sports_future (issue #166). Os índices de malha que vêm depois da removida
mudam: confira `vidro`, `farois` e `lanternas` em modelos_cidade.json.
"""
import json
import struct
import sys


def main(caminho, material):
    dados = open(caminho, "rb").read()
    tam_json = struct.unpack_from("<I", dados, 12)[0]
    gltf = json.loads(dados[20:20 + tam_json])
    binario = dados[28 + tam_json:]
    if gltf.get("skins") or gltf.get("animations"):
        sys.exit("só para modelos sem esqueleto nem animação")

    alvo = [i for i, m in enumerate(gltf["materials"]) if m.get("name") == material]
    if not alvo:
        sys.exit("material não encontrado: " + material)
    primitivas = [p for m in gltf["meshes"] for p in m["primitives"]]
    for m in gltf["meshes"]:
        m["primitives"] = [p for p in m["primitives"] if p.get("material") not in alvo]
        if not m["primitives"]:
            sys.exit("a malha ficaria vazia: " + m.get("name", "?"))
    ficam = [p for m in gltf["meshes"] for p in m["primitives"]]
    print("removidas:", len(primitivas) - len(ficam))

    # Renumera materiais, accessors e bufferViews, guardando só o que ainda é usado.
    materiais = sorted({p["material"] for p in ficam if "material" in p})
    usados = sorted({i for p in ficam for i in [*p["attributes"].values(), *([p["indices"]] if "indices" in p else [])]})
    vistas = sorted({gltf["accessors"][i]["bufferView"] for i in usados}
                    | {im["bufferView"] for im in gltf.get("images", []) if "bufferView" in im})
    novo_bin = bytearray()
    novas_vistas = []
    for i in vistas:
        v = dict(gltf["bufferViews"][i])
        inicio = v.get("byteOffset", 0)
        novo_bin.extend(b"\0" * (-len(novo_bin) % 4))
        v["byteOffset"] = len(novo_bin)
        novo_bin.extend(binario[inicio:inicio + v["byteLength"]])
        novas_vistas.append(v)
    novo_bin.extend(b"\0" * (-len(novo_bin) % 4))
    for p in ficam:
        if "material" in p:
            p["material"] = materiais.index(p["material"])
        p["attributes"] = {k: usados.index(i) for k, i in p["attributes"].items()}
        if "indices" in p:
            p["indices"] = usados.index(p["indices"])
    gltf["materials"] = [gltf["materials"][i] for i in materiais]
    gltf["accessors"] = [dict(gltf["accessors"][i], bufferView=vistas.index(gltf["accessors"][i]["bufferView"]))
                         for i in usados]
    for im in gltf.get("images", []):
        if "bufferView" in im:
            im["bufferView"] = vistas.index(im["bufferView"])
    gltf["bufferViews"] = novas_vistas
    gltf["buffers"] = [{"byteLength": len(novo_bin)}]

    js = json.dumps(gltf, separators=(",", ":")).encode()
    js += b" " * (-len(js) % 4)
    with open(caminho, "wb") as f:
        f.write(struct.pack("<III", 0x46546C67, 2, 28 + len(js) + len(novo_bin)))
        f.write(struct.pack("<II", len(js), 0x4E4F534A) + js)
        f.write(struct.pack("<II", len(novo_bin), 0x004E4942) + novo_bin)


if __name__ == "__main__":
    if len(sys.argv) != 3:
        sys.exit(__doc__)
    main(sys.argv[1], sys.argv[2])
