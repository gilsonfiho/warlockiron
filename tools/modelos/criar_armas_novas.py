"""Gera os modelos das armas novas do catálogo (issue #94) em assets/models/weapons/*.glb.

Roda sem Blender (Python 3 + numpy): usa tools/modelos/glb_lib.py. Modelos próprios,
sem texturas externas (licença do próprio projeto). Convenção das armas do jogo: o
punho fica na origem, a lâmina/haste sobe em +Y e cano ou cabeça apontam para +Z.
Materiais com `emissao` brilham (neon, runas, cristais). A raridade aparece no
próprio modelo: comum liso; incomum com um anel de luz; raro com insertos e gema no
pomo; épico com ornamentos maiores; lendário com cristais flutuando em volta.

python3 tools/modelos/criar_armas_novas.py assets/models/weapons [id ...]
"""
import math
import os
import sys

import numpy as np

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
from glb_lib import Modelo  # noqa: E402

SAIDA = sys.argv[1] if len(sys.argv) > 1 else "assets/models/weapons"
SO = set(sys.argv[2:])

AÇO = (0.62, 0.64, 0.70)
ESCURO = (0.12, 0.12, 0.14)
CROMO = (0.80, 0.82, 0.86)
COURO = (0.08, 0.06, 0.05)
LATÃO = (0.72, 0.55, 0.22)
POLÍMERO = (0.06, 0.07, 0.09)
MADEIRA = (0.30, 0.19, 0.10)
OSSO = (0.85, 0.82, 0.70)
PEDRA = (0.42, 0.40, 0.38)


def novo(cor_luz, cor2=None):
    m = Modelo()
    m.material("Aco", AÇO, 0.9, 0.35)
    m.material("AcoEscuro", ESCURO, 0.8, 0.5)
    m.material("Cromo", CROMO, 1.0, 0.18)
    m.material("Couro", COURO, 0.0, 0.8)
    m.material("Latao", LATÃO, 0.85, 0.4)
    m.material("Polimero", POLÍMERO, 0.1, 0.45)
    m.material("Madeira", MADEIRA, 0.0, 0.75)
    m.material("Osso", OSSO, 0.0, 0.7)
    m.material("Pedra", PEDRA, 0.0, 0.9)
    m.material("Luz", cor_luz, 0.0, 0.3, emissao=1.0)
    m.material("Luz2", cor2 or cor_luz, 0.0, 0.3, emissao=0.8)
    return m


def punho(m, y0, y1, r, voltas=5, mat="Couro", enfeite="AcoEscuro"):
    """Cabo com tiras enroladas."""
    m.cilindro(mat, (0, y0, 0), (0, y1, 0), r, lados=10)
    for i in range(voltas):
        y = y0 + (y1 - y0) * (i + 0.5) / voltas
        m.cilindro(enfeite, (0, y - 0.006, 0), (0, y + 0.006, 0), r * 1.12, lados=10)


def guarda_reta(m, y, larg, mat="AcoEscuro", esp=0.03, alt=0.03):
    m.caixa(mat, (0, y, 0), (larg, alt, esp))
    for s in (-1, 1):
        m.cone(mat, (s * larg / 2, y, 0), (s * (larg / 2 + 0.035), y + 0.01, 0), alt * 0.55, lados=6)


def acabamento(m, raridade, y_pomo, y_cabo, r=0.022, ponta=(0, 0, 0)):
    """Variação visual por raridade: anéis e insertos de luz no cabo, gema, cristais flutuando."""
    n = {"comum": 0, "incomum": 1, "raro": 2, "epico": 3, "lendario": 4}[raridade]
    if n >= 1:
        m.toro("Luz", (0, y_cabo, 0), r * 1.35, 0.005, seg=14, lados=6)
    if n >= 2:
        m.esfera("Luz", (0, y_pomo, 0), r * 0.95, seg=6)
        m.toro("Luz2", (0, y_cabo + 0.07, 0), r * 1.35, 0.004, seg=14, lados=6)
    if n >= 3:
        for s in (-1, 1):
            m.cone("Luz", (s * r * 1.5, y_pomo + 0.01, 0), (s * r * 2.6, y_pomo + 0.07, 0), r * 0.4, lados=5)
    if n >= 4:
        for i in range(5):
            t = 2 * math.pi * i / 5
            c = np.array([math.cos(t) * 0.075, y_cabo + 0.18 + 0.05 * math.sin(i * 1.7), math.sin(t) * 0.075])
            m.cone("Luz2", c - [0, 0.025, 0], c + [0, 0.035, 0], 0.012, lados=4)


def salvar(m, id_):
    if SO and id_ not in SO:
        return
    os.makedirs(SAIDA, exist_ok=True)
    tam = m.salvar(os.path.join(SAIDA, id_ + ".glb"), id_)
    lo, hi = m.bounds()
    print(f"{id_}: {tam / 1024:.1f} KB  min {np.round(lo, 2)}  max {np.round(hi, 2)}")


# --- espadas, adagas e lanças --------------------------------------------------
def adagas_cineticas(luz=(0.15, 1.0, 0.9)):
    """Katar cinético: duas lâminas abertas em V presas a um cabo com pistões."""
    m = novo(luz)
    punho(m, -0.09, 0.05, 0.02, 4)
    m.caixa("AcoEscuro", (0, 0.07, 0), (0.07, 0.05, 0.05))
    for s in (-1, 1):
        # pistão de cada lâmina
        m.cilindro("Cromo", (s * 0.025, 0.08, 0), (s * 0.05, 0.19, 0), 0.011, lados=8)
        m.cilindro("AcoEscuro", (s * 0.05, 0.19, 0), (s * 0.07, 0.25, 0), 0.016, lados=8)
        d = np.array([s * 0.2, 1.0, 0.0]) / math.hypot(0.2, 1.0)
        base = np.array([s * 0.07, 0.25, 0.0])
        est = [(0.0, 0.026, 0.008), (0.14, 0.03, 0.009), (0.30, 0.018, 0.006), (0.40, 0.0, 0.0)]
        # lâmina inclinada: gira o losango em torno do eixo z
        ang = math.atan2(d[0], d[1])
        c, s_ = math.cos(ang), math.sin(ang)
        aneis = []
        for t, w, h in est:
            ctr = base + d * t
            ex = np.array([c, -s_, 0.0])
            aneis.append([ctr - ex * w, ctr + [0, 0, h], ctr + ex * w, ctr - [0, 0, h]])
        m.varredura("Aco", aneis, suave=False)
        m.varredura("Luz", [[p + np.array([0, 0, 0.0]) for p in a] for a in
                            [[base + d * t - np.array([c, -s_, 0]) * 0.006, base + d * t + [0, 0, 0.011],
                              base + d * t + np.array([c, -s_, 0]) * 0.006, base + d * t - [0, 0, 0.011]]
                             for t in (0.03, 0.30)]], suave=False)
    m.esfera("Luz", (0, -0.1, 0), 0.02, seg=6)
    acabamento(m, "incomum", -0.1, 0.0, 0.02)
    salvar(m, "adagas_cineticas")


def adagas_umbra(luz=(0.55, 0.25, 1.0)):
    """Par de adagas curvas (foice curta) com lâmina de sombra, unidas pelo pomo."""
    m = novo(luz, (0.2, 0.05, 0.4))
    punho(m, -0.10, 0.06, 0.019, 5)
    m.esfera("Luz", (0, -0.115, 0), 0.026, seg=7)
    guarda_reta(m, 0.075, 0.09)
    for s in (-1, 1):
        est = []
        n = 9
        for i in range(n + 1):
            t = i / n
            y = 0.09 + 0.34 * t
            xoff = s * (0.20 * t * t)  # curva para fora
            w = 0.026 * (1 - t * t) + (0.0 if i == n else 0.002)
            est.append((y, w, 0.009 * (1 - t), xoff, 0.0))
        m.lamina("AcoEscuro", est)
        # fio de luz ao longo do gume
        est2 = [(y, w * 0.35, h * 0.35 + 0.002, x, 0.0) for (y, w, h, x, z) in est[1:-1]]
        m.lamina("Luz", est2)
    acabamento(m, "raro", -0.115, 0.0, 0.019)
    salvar(m, "adagas_umbra")


def lanca_base(m, comprimento, y0, ponta_y, haste_mat="Madeira", r=0.014):
    m.cilindro(haste_mat, (0, y0, 0), (0, ponta_y, 0), r, lados=10)


def lanca_salgueiro(luz=(0.55, 0.85, 1.0)):
    m = novo(luz)
    lanca_base(m, 1.8, -0.55, 1.05, "Madeira", 0.016)
    punho(m, -0.12, 0.12, 0.019, 4)
    # folha de salgueiro: lâmina longa em losango, com nervura de luz
    m.lamina("Cromo", [(1.0, 0.012, 0.006, 0, 0), (1.07, 0.034, 0.012, 0, 0), (1.22, 0.04, 0.013, 0, 0),
                       (1.40, 0.026, 0.009, 0, 0), (1.58, 0.0, 0.0, 0, 0)])
    m.lamina("Luz", [(1.1, 0.006, 0.014, 0, 0), (1.35, 0.005, 0.012, 0, 0)])
    for s in (-1, 1):  # aletas curvas e fitas
        m.cone("Aco", (s * 0.012, 1.02, 0), (s * 0.06, 1.1, 0), 0.01, lados=5)
        m.cilindro("Luz2", (s * 0.012, 0.9, 0), (s * 0.05, 0.72, 0.0), 0.005, lados=5)
    m.cilindro("Latao", (0, 0.99, 0), (0, 1.03, 0), 0.022, lados=10)
    m.cone("Aco", (0, -0.55, 0), (0, -0.66, 0), 0.016, lados=8)  # contra-ponta
    acabamento(m, "incomum", -0.55, 0.0, 0.019)
    salvar(m, "lanca_salgueiro")


def lanca_termica(luz=(1.0, 0.45, 0.1)):
    m = novo(luz, (1.0, 0.8, 0.3))
    m.cilindro("Polimero", (0, -0.5, 0), (0, 0.85, 0), 0.02, lados=10)
    punho(m, -0.14, 0.14, 0.024, 5)
    m.caixa("AcoEscuro", (0, 0.32, 0.0), (0.07, 0.16, 0.08))  # reservatório de gás
    m.cilindro("Cromo", (0, 0.30, 0.0), (0, 0.46, 0.0), 0.034, lados=10)
    for i in range(3):  # aletas de dissipação
        m.cilindro("Aco", (0, 0.5 + i * 0.045, 0), (0, 0.515 + i * 0.045, 0), 0.04, lados=10)
    m.cilindro("AcoEscuro", (0, 0.82, 0), (0, 1.12, 0), 0.026, 0.016, lados=10)
    m.cone("Cromo", (0, 1.1, 0), (0, 1.52, 0), 0.02, lados=8)  # ponta de demolição
    m.toro("Luz", (0, 1.15, 0), 0.03, 0.007, seg=14, lados=6)  # bico do maçarico
    m.cone("Luz2", (0, 1.28, 0), (0, 1.5, 0), 0.012, lados=6)
    for s in (-1, 1):
        m.cilindro("Cromo", (s * 0.028, 0.45, 0), (s * 0.028, 0.95, 0), 0.007, lados=6)
    m.cilindro("Latao", (0, -0.5, 0), (0, -0.56, 0), 0.026, lados=10)
    acabamento(m, "raro", -0.56, 0.0, 0.024)
    salvar(m, "lanca_termica")


def lanca_dragao_ancia(luz=(1.0, 0.55, 0.12)):
    m = novo(luz, (1.0, 0.85, 0.35))
    m.material("Escama", (0.20, 0.07, 0.05), 0.6, 0.4)
    m.cilindro("Escama", (0, -0.6, 0), (0, 1.1, 0), 0.02, lados=10)
    punho(m, -0.15, 0.15, 0.024, 6, "Couro", "Latao")
    for i in range(8):  # escamas em anéis na haste
        y = 0.3 + i * 0.09
        m.cilindro("Latao", (0, y, 0), (0, y + 0.02, 0), 0.027 - i * 0.001, lados=8)
    # ponta: dente de dragão com sulcos de brasa
    m.lamina("Osso", [(1.08, 0.02, 0.012, 0, 0), (1.2, 0.05, 0.02, 0, 0), (1.42, 0.05, 0.02, 0, 0),
                      (1.7, 0.028, 0.012, 0, 0), (1.95, 0.0, 0.0, 0, 0)])
    m.lamina("Luz", [(1.18, 0.012, 0.024, 0, 0), (1.5, 0.01, 0.022, 0, 0), (1.78, 0.004, 0.012, 0, 0)])
    for s in (-1, 1):  # asas de dragão no encaixe
        est = [(1.06 + 0.1 * t / 5, 0.012, 0.004 + 0.003 * t, s * (0.02 + 0.045 * t), 0.0) for t in range(6)]
        m.lamina("Osso", est)
        m.cone("Osso", (s * 0.07, 1.14, 0), (s * 0.15, 1.26, 0), 0.012, lados=5)
        m.cone("Luz2", (s * 0.03, 0.95, 0), (s * 0.075, 0.78, 0.0), 0.012, lados=5)
    m.esfera("Luz", (0, 1.07, 0), 0.034, seg=8)  # olho de brasa
    m.cone("Latao", (0, -0.6, 0), (0, -0.74, 0), 0.02, lados=8)
    acabamento(m, "lendario", -0.6, 0.0, 0.024)
    salvar(m, "lanca_dragao_ancia")


# --- pesadas, punhos ------------------------------------------------------------
def machado_garra_rubra(luz=(0.95, 0.25, 0.15)):
    m = novo(luz)
    m.material("Sangue", (0.45, 0.06, 0.05), 0.4, 0.5)
    m.cilindro("Madeira", (0, -0.25, 0), (0, 0.85, 0), 0.026, lados=8)
    punho(m, -0.22, 0.2, 0.03, 7, "Couro", "AcoEscuro")  # cabo enrolado em couro de lobo
    # cabeça de lâmina dupla (barbuda): duas placas chanfradas, uma para cada lado do cabo
    for lado in (1, -1):
        perfil = [(0.52, 0.04), (0.42, 0.14), (0.35, 0.30), (0.42, 0.40), (0.62, 0.34), (0.82, 0.40), (0.89, 0.30),
                  (0.82, 0.14), (0.72, 0.04)]
        m.placa("Aco", [(y, z * lado * 0.75) for y, z in perfil], 0.016, "yz")
        m.placa("Luz", [(y, z * lado * 0.75) for y, z in [(0.58, 0.14), (0.52, 0.25), (0.62, 0.3), (0.72, 0.25), (0.72, 0.14)]],
                0.02, "yz")
    m.cilindro("Cromo", (0, 0.5, 0.0), (0, 0.78, 0.0), 0.04, lados=8)
    m.caixa("Sangue", (0, 0.64, 0.0), (0.05, 0.1, 0.1))
    m.cone("Aco", (0, 0.88, 0), (0, 1.0, 0), 0.026, lados=6)  # espigão
    for s in (-1, 1):
        m.cone("Osso", (s * 0.03, 0.4, 0), (s * 0.09, 0.3, 0.0), 0.012, lados=5)  # presas de lobo penduradas
    m.esfera("Osso", (0, -0.26, 0), 0.034, seg=6)
    acabamento(m, "raro", -0.26, 0.0, 0.03)
    salvar(m, "machado_garra_rubra")


def clava_quebra_montes(luz=(1.0, 0.7, 0.3)):
    m = novo(luz, (1.0, 0.4, 0.1))
    # tronco de pinheiro com veios, bloco de pedra de montanha e runas
    m.cilindro("Madeira", (0, -0.28, 0), (0, 0.72, 0), 0.034, 0.03, lados=9)
    punho(m, -0.24, 0.18, 0.036, 6, "Couro", "Latao")
    # pedra principal: bloco facetado, irregular
    m.esfera("Pedra", (0, 0.9, 0), 0.2, seg=6, achatada=(0.95, 1.2, 1.0), ruido=0.12, semente=4, suave=False)
    m.esfera("Pedra", (0.1, 1.0, 0.06), 0.11, seg=5, ruido=0.2, semente=7, suave=False)
    m.esfera("Pedra", (-0.1, 0.8, 0.09), 0.1, seg=5, ruido=0.2, semente=9, suave=False)
    for i in range(4):  # cunhas e amarras de couro/metal
        m.toro("Latao", (0, 0.66 - i * 0.03, 0), 0.04 + i * 0.002, 0.008, seg=12, lados=5)
    for k in range(3):  # runas de luz marcadas na pedra
        t = k * 2.1
        m.caixa("Luz", (math.cos(t) * 0.19, 0.84 + 0.07 * k, math.sin(t) * 0.19), (0.03, 0.08, 0.012),
                rot=_rot_y(-t))
    m.esfera("Latao", (0, -0.3, 0), 0.04, seg=6)
    acabamento(m, "epico", -0.3, 0.0, 0.036)
    salvar(m, "clava_quebra_montes")


def _rot_y(a):
    c, s = math.cos(a), math.sin(a)
    return np.array([[c, 0, s], [0, 1, 0], [-s, 0, c]])


def luva_voltaica(luz=(0.25, 0.8, 1.0)):
    """Luva de choque: placa sobre o punho, três eletrodos e bobinas. Fechada ao redor do punho."""
    m = novo(luz)
    m.cilindro("Polimero", (0, -0.07, 0), (0, 0.07, 0), 0.05, lados=12)
    m.caixa("AcoEscuro", (0, 0.0, 0.058), (0.11, 0.1, 0.03))  # placa dos nós dos dedos
    for i in range(-1, 2):
        x = i * 0.035
        m.cilindro("Cromo", (x, 0.0, 0.07), (x, 0.0, 0.16), 0.011, 0.007, lados=8)  # eletrodo
        m.esfera("Luz", (x, 0.0, 0.165), 0.011, seg=5)
    for k in range(3):  # bobinas
        m.toro("Latao", (0, -0.035 + k * 0.035, 0.0), 0.058, 0.007, seg=14, lados=5)
    m.toro("Luz", (0, 0.08, 0.0), 0.055, 0.006, seg=14, lados=5)
    m.caixa("Luz2", (0, 0.0, 0.076), (0.07, 0.012, 0.008))
    m.cilindro("Couro", (0, -0.1, 0), (0, -0.07, 0), 0.045, lados=12)
    acabamento(m, "incomum", -0.1, -0.03, 0.04)
    salvar(m, "luva_voltaica")


def soqueira_hidraulica(luz=(1.0, 0.45, 0.2)):
    m = novo(luz)
    m.cilindro("AcoEscuro", (0, -0.06, 0), (0, 0.06, 0), 0.048, lados=12)
    m.caixa("Aco", (0, 0.0, 0.06), (0.12, 0.11, 0.05))  # bloco de impacto
    for i in range(4):  # pinos do punho
        m.cone("Cromo", (-0.045 + i * 0.03, 0.0, 0.085), (-0.045 + i * 0.03, 0.0, 0.125), 0.013, lados=5)
    m.cilindro("Cromo", (0.055, 0.0, -0.01), (0.055, 0.0, 0.1), 0.012, lados=8)  # pistão hidráulico
    m.cilindro("Latao", (-0.055, 0.0, -0.01), (-0.055, 0.0, 0.1), 0.012, lados=8)
    m.toro("Luz", (0, 0.0, 0.0), 0.054, 0.005, eixo=(0, 1, 0), seg=14, lados=5)
    m.cilindro("Couro", (0, -0.1, 0), (0, -0.06, 0), 0.045, lados=12)
    salvar(m, "soqueira_hidraulica")


def manopla_runo_reativa(luz=(0.95, 0.55, 1.0)):
    m = novo(luz, (0.4, 0.9, 1.0))
    m.cilindro("AcoEscuro", (0, -0.08, 0), (0, 0.08, 0), 0.055, lados=12)
    m.caixa("Aco", (0, 0.0, 0.07), (0.13, 0.12, 0.05))
    for i in range(4):
        m.caixa("Latao", (-0.042 + i * 0.028, 0.0, 0.1), (0.022, 0.1, 0.03))
    m.esfera("Luz", (0, 0.0, 0.1), 0.028, seg=7)  # núcleo reativo
    m.toro("Luz", (0, 0.0, 0.1), 0.045, 0.006, eixo=(0, 0, 1), seg=14, lados=5)
    for s in (-1, 1):  # reatores laterais com runas
        m.cilindro("Cromo", (s * 0.065, -0.04, 0.0), (s * 0.065, 0.06, 0.04), 0.018, lados=8)
        m.caixa("Luz2", (s * 0.083, 0.01, 0.025), (0.006, 0.05, 0.016))
    m.toro("Luz2", (0, -0.075, 0), 0.056, 0.006, seg=14, lados=5)
    m.cilindro("Couro", (0, -0.12, 0), (0, -0.08, 0), 0.05, lados=12)
    acabamento(m, "raro", -0.12, -0.05, 0.045)
    salvar(m, "manopla_runo_reativa")


# --- armas de fogo ------------------------------------------------------------
def cano(m, z0, z1, y, r, mat="AcoEscuro", lados=10):
    m.cilindro(mat, (0, y, z0), (0, y, z1), r, lados=lados)


def fuzil_base(m, comprimento, y_topo):
    """Receptor, coronha e empunhadura; devolve a posição do cano (y)."""
    m.caixa("Polimero", (0, y_topo - 0.035, 0.12), (0.045, 0.07, 0.34))  # receptor
    m.cilindro("Couro", (0, -0.08, -0.02), (0, y_topo - 0.06, 0.0), 0.022, lados=8)  # empunhadura
    m.caixa("Polimero", (0, y_topo - 0.05, -0.18), (0.04, 0.08, 0.22))  # coronha
    m.caixa("AcoEscuro", (0, y_topo - 0.09, -0.3), (0.045, 0.1, 0.03))
    m.caixa("AcoEscuro", (0, -0.0, 0.17), (0.035, 0.12, 0.05))  # carregador


def fuzil_nexo(luz=(0.1, 0.95, 1.0)):
    m = novo(luz)
    y = 0.06
    fuzil_base(m, 0.8, y)
    cano(m, 0.28, 0.72, y - 0.02, 0.014, "Cromo")
    m.cilindro("AcoEscuro", (0, y - 0.02, 0.5), (0, y - 0.02, 0.62), 0.026, lados=10)  # supressor
    m.cilindro("Luz", (0, y - 0.02, 0.72), (0, y - 0.02, 0.735), 0.02, 0.014, lados=10)
    m.caixa("AcoEscuro", (0, y + 0.01, 0.1), (0.03, 0.03, 0.26))  # trilho com mira
    m.caixa("Luz", (0, y + 0.032, 0.16), (0.012, 0.012, 0.1))
    m.cilindro("Cromo", (0, y + 0.045, 0.06), (0, y + 0.045, 0.2), 0.022, lados=10)  # mira óptica
    m.caixa("Luz2", (0.0235, y - 0.035, 0.12), (0.004, 0.02, 0.2))
    for s in (-1, 1):
        m.caixa("Luz", (s * 0.0235, y - 0.03, 0.45), (0.004, 0.016, 0.12))
    acabamento(m, "raro", -0.0, 0.0, 0.02)
    salvar(m, "fuzil_nexo")


def fuzil_cristal_arcano(luz=(0.7, 0.4, 1.0)):
    m = novo(luz, (0.4, 0.9, 1.0))
    m.material("Cristal", (0.6, 0.35, 1.0), 0.0, 0.2, emissao=1.0)
    y = 0.07
    fuzil_base(m, 0.8, y)
    m.caixa("Latao", (0, y - 0.045, 0.45), (0.05, 0.05, 0.3))  # guarda-mão de latão
    cano(m, 0.3, 0.7, y - 0.02, 0.013, "Cromo")
    for i in range(4):  # anéis rúnicos ao longo do cano
        m.toro("Luz", (0, y - 0.02, 0.42 + i * 0.08), 0.032, 0.005, eixo=(0, 0, 1), seg=14, lados=5)
    m.cone("Cristal", (0, y + 0.02, 0.28), (0, y + 0.24, 0.3), 0.035, lados=5)  # cristal no topo
    m.cone("Cristal", (0.03, y + 0.02, 0.22), (0.07, y + 0.14, 0.2), 0.02, lados=5)
    m.cone("Cristal", (-0.03, y + 0.02, 0.34), (-0.07, y + 0.12, 0.36), 0.02, lados=5)
    m.cone("Cristal", (0, y - 0.02, 0.7), (0, y - 0.02, 0.8), 0.022, lados=5)  # ponta do cano
    m.esfera("Luz2", (0, y - 0.04, -0.3), 0.022, seg=6)
    acabamento(m, "epico", 0.0, 0.0, 0.02)
    salvar(m, "fuzil_cristal_arcano")


def escopeta_demolidora(luz=(1.0, 0.5, 0.15)):
    m = novo(luz)
    y = 0.06
    fuzil_base(m, 0.7, y)
    for s in (-1, 1):  # cano duplo
        m.cilindro("Cromo", (s * 0.018, y - 0.005, 0.1), (s * 0.018, y - 0.005, 0.55), 0.02, lados=10)
        m.cilindro("AcoEscuro", (s * 0.018, y - 0.005, 0.55), (s * 0.018, y - 0.005, 0.58), 0.024, 0.02, lados=10)
        m.cilindro("Luz", (s * 0.018, y - 0.005, 0.58), (s * 0.018, y - 0.005, 0.585), 0.016, lados=8)
    m.caixa("Madeira", (0, y - 0.06, 0.33), (0.07, 0.05, 0.2))  # coronha dianteira
    m.caixa("AcoEscuro", (0, y + 0.03, 0.2), (0.07, 0.03, 0.2))  # tampa de reator
    m.cilindro("Latao", (0, y + 0.05, 0.12), (0, y + 0.05, 0.3), 0.012, lados=8)
    for i in range(3):
        m.caixa("Luz", (0, y + 0.047, 0.28 - i * 0.03), (0.04, 0.006, 0.012))
    m.cilindro("Latao", (0.04, -0.01, 0.2), (0.04, 0.06, 0.2), 0.014, lados=8)  # cartuchos
    acabamento(m, "raro", 0.0, 0.0, 0.02)
    salvar(m, "escopeta_demolidora")


def besta_cristal(luz=(0.35, 1.0, 0.8)):
    """Besta compacta: arco de fibra com cabos de luz e cristal no trilho. Cano em +Z, arco no plano XZ... em pé."""
    m = novo(luz)
    m.material("Cristal", (0.3, 1.0, 0.8), 0.0, 0.2, emissao=1.0)
    m.caixa("Polimero", (0, 0.0, 0.14), (0.04, 0.05, 0.4))  # trilho
    m.cilindro("Couro", (0, -0.1, 0.0), (0, 0.0, 0.0), 0.022, lados=8)
    m.caixa("Polimero", (0, -0.01, -0.12), (0.045, 0.06, 0.16))
    # arco: duas pernas curvas para os lados, na frente
    for s in (-1, 1):
        pts = [np.array([s * (0.03 + 0.28 * t), 0.03, 0.34 + 0.12 * t * t]) for t in np.linspace(0, 1, 7)]
        for a, b in zip(pts[:-1], pts[1:]):
            m.cilindro("Aco", a, b, 0.016, 0.014, lados=6)
        m.cone("Cristal", pts[-1], pts[-1] + [s * 0.04, 0.0, 0.05], 0.014, lados=5)
        m.cilindro("Luz", pts[-1], np.array([0.0, 0.035, 0.12]), 0.003, lados=4)  # corda de luz
    m.cilindro("Cromo", (0, 0.03, 0.34), (0, 0.03, 0.42), 0.012, lados=8)
    m.cone("Cristal", (0, 0.04, 0.2), (0, 0.04, 0.34), 0.016, lados=5)  # virote de cristal
    m.caixa("Luz2", (0, 0.027, 0.06), (0.012, 0.004, 0.12))
    acabamento(m, "incomum", -0.1, -0.05, 0.022)
    salvar(m, "besta_cristal")


# --- cajados -------------------------------------------------------------------
def cajado_sete_luas(luz=(0.8, 0.85, 1.0)):
    m = novo(luz, (0.55, 0.45, 1.0))
    m.cilindro("Madeira", (0, -0.55, 0), (0, 1.0, 0), 0.02, 0.016, lados=9)
    punho(m, -0.1, 0.16, 0.024, 4, "Couro", "Latao")
    # ramos que sobem trançados, abraçando a esfera (a lua)
    for k in range(4):
        t = k * math.pi / 2
        pts = [np.array([math.cos(t + 0.9 * u) * (0.02 + 0.07 * math.sin(u * math.pi)), 0.95 + 0.38 * u,
                         math.sin(t + 0.9 * u) * (0.02 + 0.07 * math.sin(u * math.pi))])
               for u in np.linspace(0, 1, 9)]
        for a, b in zip(pts[:-1], pts[1:]):
            m.cilindro("Madeira", a, b, 0.012, lados=5)
    m.esfera("Luz", (0, 1.15, 0), 0.07, seg=9)  # a lua cheia
    for i in range(7):  # sete luas orbitando em anel
        t = 2 * math.pi * i / 7
        m.esfera("Luz2" if i % 2 else "Luz", (math.cos(t) * 0.14, 1.15 + 0.03 * math.sin(i * 2), math.sin(t) * 0.14),
                 0.018 + (0.006 if i == 0 else 0), seg=5)
    m.toro("Latao", (0, 1.15, 0), 0.14, 0.005, eixo=(0, 1, 0), seg=18, lados=5)
    m.cone("Latao", (0, -0.55, 0), (0, -0.65, 0), 0.02, lados=8)
    acabamento(m, "raro", -0.55, 0.0, 0.024)
    salvar(m, "cajado_sete_luas")


def cajado_nucleo_instavel(luz=(1.0, 0.45, 0.95)):
    m = novo(luz, (0.2, 0.9, 1.0))
    m.cilindro("AcoEscuro", (0, -0.55, 0), (0, 0.95, 0), 0.022, lados=10)
    punho(m, -0.12, 0.16, 0.026, 5)
    for i in range(5):  # segmentos mecânicos
        y = 0.25 + i * 0.12
        m.cilindro("Cromo", (0, y, 0), (0, y + 0.05, 0), 0.03, lados=10)
    # garras em torno de um núcleo instável (esfera de luz + anéis cruzados)
    for k in range(4):
        t = k * math.pi / 2
        a = np.array([math.cos(t) * 0.03, 0.93, math.sin(t) * 0.03])
        b = np.array([math.cos(t) * 0.12, 1.1, math.sin(t) * 0.12])
        c = np.array([math.cos(t) * 0.05, 1.28, math.sin(t) * 0.05])
        m.cilindro("Aco", a, b, 0.014, 0.011, lados=6)
        m.cilindro("Aco", b, c, 0.011, 0.007, lados=6)
    m.esfera("Luz", (0, 1.1, 0), 0.075, seg=9)
    m.toro("Luz2", (0, 1.1, 0), 0.115, 0.007, eixo=(1, 0, 0), seg=18, lados=5)
    m.toro("Luz2", (0, 1.1, 0), 0.115, 0.007, eixo=(0, 0, 1), seg=18, lados=5)
    m.toro("Luz", (0, 1.1, 0), 0.15, 0.004, eixo=(1, 1, 0), seg=20, lados=4)
    for s in (-1, 1):  # reatores presos à haste
        m.cilindro("AcoEscuro", (s * 0.045, 0.3, 0), (s * 0.045, 0.7, 0), 0.016, lados=8)
        m.caixa("Luz2", (s * 0.062, 0.5, 0), (0.005, 0.28, 0.014))
    m.cone("Cromo", (0, -0.55, 0), (0, -0.66, 0), 0.022, lados=8)
    acabamento(m, "epico", -0.55, 0.0, 0.026)
    salvar(m, "cajado_nucleo_instavel")


FABRICAS = [adagas_cineticas, adagas_umbra, lanca_salgueiro, lanca_termica, lanca_dragao_ancia,
            machado_garra_rubra, clava_quebra_montes, luva_voltaica, soqueira_hidraulica, manopla_runo_reativa,
            fuzil_nexo, fuzil_cristal_arcano, escopeta_demolidora, besta_cristal, cajado_sete_luas,
            cajado_nucleo_instavel]

if __name__ == "__main__":
    for f in FABRICAS:
        f()
