#!/usr/bin/env python3
"""Prepara os modelos CC0 das criaturas de Eldoria (#82) a partir dos pacotes originais.

Uso: preparar_criaturas.py <pasta com os pacotes> <saida>
  - Quaternius "Ultimate Monsters" (Spider.glb, Bat.glb, Slime.fbx -> .glb via FBX2glTF)
  - KayKit "Adventurers Character Pack 1.0" (Rogue_Hooded.glb, Barbarian.glb, Mage.glb)
Só renomeia clipes (tira o prefixo "XArmature|") e esconde as peças de equipamento que a
criatura não usa (apagando a malha do nó). Não mexe em vértices nem em texturas.
Vide assets/CREDITS.md para a origem e a licença (CC0 1.0) de cada arquivo.
"""
import json, struct, sys, pathlib

from gltf_para_glb import carregar_glb, gravar_glb
from prender_pecas import prender

def ler(p):
    b = pathlib.Path(p).read_bytes()
    n = struct.unpack('<I', b[12:16])[0]
    j = json.loads(b[20:20 + n])
    resto = b[20 + n:]  # chunk BIN
    return j, resto

def gravar(p, j, bin_chunk):
    js = json.dumps(j, separators=(',', ':')).encode()
    js += b' ' * ((4 - len(js) % 4) % 4)
    total = 12 + 8 + len(js) + len(bin_chunk)
    pathlib.Path(p).write_bytes(struct.pack('<4sII', b'glTF', 2, total) +
                                struct.pack('<I4s', len(js), b'JSON') + js + bin_chunk)

def clarear(j, ganho):
    """Os materiais do Quaternius vêm em linear (quase pretos para o raylib, que lê o fator direto):
    converte para sRGB e aplica um ganho, para a tinta do mobs.json trabalhar sobre cores visíveis."""
    for m in j.get('materials', []):
        pbr = m.get('pbrMetallicRoughness', {})
        f = pbr.get('baseColorFactor')
        if f and 'baseColorTexture' not in pbr:
            pbr['baseColorFactor'] = [min(1.0, (c ** (1 / 2.2)) * ganho) for c in f[:3]] + [f[3]]

def preparar(origem, destino, manter=None, tirar=(), renomear=True, ganho=None):
    j, b = ler(origem)
    if ganho:
        clarear(j, ganho)
    if renomear:
        for a in j.get('animations', []):
            a['name'] = a['name'].split('|')[-1]
    for no in j['nodes']:
        nome = no.get('name', '')
        if 'mesh' in no and ((manter is not None and nome not in manter) or nome in tirar):
            del no['mesh']
    gravar(destino, j, b)
    # Chapéu, capa e olhos vêm sem pesos: sem isto ficam parados no ar enquanto o corpo anima.
    prender_pecas(destino)

def prender_pecas(caminho):
    j, b = carregar_glb(str(caminho))
    if prender(j, b):
        gravar_glb(str(caminho), j, b)

if __name__ == '__main__':
    src, out = map(pathlib.Path, sys.argv[1:3])
    out.mkdir(parents=True, exist_ok=True)
    kk = lambda n: src / 'kaykit_adventurers' / n
    # Criaturas
    preparar(src / 'monsters' / 'Spider.glb', out / 'aranha_lunar.glb', ganho=2.3)
    preparar(src / 'monsters' / 'Bat.glb', out / 'gargula.glb', ganho=3.2)
    preparar(src / 'monsters' / 'Slime.glb', out / 'gosma_runica.glb')
    # Humanoides KayKit: só o corpo, sem a arma (o raylib não leva a peça junto da mão; o golpe já mostra o ataque)
    corpo = lambda p: {p + s for s in ('_ArmLeft', '_ArmRight', '_Body', '_Head', '_LegLeft', '_LegRight')}
    preparar(kk('Rogue_Hooded.glb'), out / 'bandido.glb', (corpo('Rogue') - {'Rogue_Head'}) | {'Rogue_Head_Hooded', 'Rogue_Cape'})
    preparar(kk('Barbarian.glb'), out / 'capitao_orc.glb', corpo('Barbarian') | {'Barbarian_Cape', 'Barbarian_Hat'})
    preparar(kk('Mage.glb'), out / 'mago.glb', corpo('Mage') | {'Mage_Hat', 'Mage_Cape'})
