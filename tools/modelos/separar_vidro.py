#!/usr/bin/env python3
"""Separa os vidros da picape (modelo com atlas único) numa malha própria.

Os outros carros já vêm com o vidro num material "Windows"; na picape ele é só
um cinza do atlas. O jogo precisa dele à parte para desenhá-lo translúcido e o
motorista aparecer (issue #129). Uso: python3 separar_vidro.py car_pickup.glb
Rodar uma vez: acrescenta a primitiva no fim (índice usado em modelos_cidade.json).
"""
import io
import json
import struct
import sys

from PIL import Image

CINZA_VIDRO = (68, 68, 68)
ALTURA_MIN = 1.1  # abaixo disso o mesmo cinza é lataria


def main(caminho):
    dados = open(caminho, "rb").read()
    tam_json = struct.unpack_from("<I", dados, 12)[0]
    gltf = json.loads(dados[20:20 + tam_json])
    binario = bytearray(dados[28 + tam_json:])

    def ler(i):
        a = gltf["accessors"][i]
        v = gltf["bufferViews"][a["bufferView"]]
        inicio = v.get("byteOffset", 0) + a.get("byteOffset", 0)
        n = {"SCALAR": 1, "VEC2": 2, "VEC3": 3}[a["type"]]
        f = {5121: "B", 5123: "H", 5125: "I", 5126: "f"}[a["componentType"]]
        passo = v.get("byteStride") or n * struct.calcsize(f)
        return [struct.unpack_from("<%d%s" % (n, f), binario, inicio + k * passo) for k in range(a["count"])]

    primitivas = gltf["meshes"][0]["primitives"]
    corpo = primitivas[0]
    pos = ler(corpo["attributes"]["POSITION"])
    uv = ler(corpo["attributes"]["TEXCOORD_0"])
    indices = [x[0] for x in ler(corpo["indices"])]
    vista = gltf["bufferViews"][gltf["images"][0]["bufferView"]]
    inicio = vista.get("byteOffset", 0)
    atlas = Image.open(io.BytesIO(bytes(binario[inicio:inicio + vista["byteLength"]]))).convert("RGB")
    larg, alt = atlas.size

    lataria, vidro = [], []
    for k in range(0, len(indices), 3):
        tri = indices[k:k + 3]
        u = sum(uv[i][0] for i in tri) / 3 % 1
        v = sum(uv[i][1] for i in tri) / 3 % 1
        eh_vidro = atlas.getpixel((int(u * larg), int(v * alt))) == CINZA_VIDRO \
            and min(pos[i][1] for i in tri) > ALTURA_MIN
        (vidro if eh_vidro else lataria).extend(tri)
    if not vidro:
        sys.exit("nenhum vidro encontrado (já separado?)")

    def acrescentar(lista):
        while len(binario) % 4:
            binario.append(0)
        bloco = struct.pack("<%dH" % len(lista), *lista)
        gltf["bufferViews"].append({"buffer": 0, "byteOffset": len(binario), "byteLength": len(bloco),
                                    "target": 34963})
        binario.extend(bloco)
        gltf["accessors"].append({"bufferView": len(gltf["bufferViews"]) - 1, "componentType": 5123,
                                  "count": len(lista), "type": "SCALAR"})
        return len(gltf["accessors"]) - 1

    corpo["indices"] = acrescentar(lataria)
    primitivas.append(dict(corpo, indices=acrescentar(vidro)))
    while len(binario) % 4:
        binario.append(0)
    gltf["buffers"][0]["byteLength"] = len(binario)
    texto = json.dumps(gltf, separators=(",", ":")).encode()
    texto += b" " * (-len(texto) % 4)
    with open(caminho, "wb") as f:
        f.write(struct.pack("<4sII", b"glTF", 2, 28 + len(texto) + len(binario)))
        f.write(struct.pack("<I4s", len(texto), b"JSON") + texto)
        f.write(struct.pack("<I4s", len(binario), b"BIN\0") + binario)
    print(f"{len(vidro) // 3} triângulos de vidro, primitiva {len(primitivas) - 1}")


if __name__ == "__main__":
    main(sys.argv[1])
