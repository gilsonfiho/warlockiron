# Changelog

## [Não lançado]

### Adicionado
- Nível e XP: curva em `assets/data/progressao.json` (nível máximo 30), XP por abate escalado pela diferença de nível, missões e descoberta de distritos, ganho racial automático, pontos de atributo, barra de XP, aviso de subida de nível e tela de personagem (C). Nível e XP no save (versão 2, compatível com saves antigos).

## [0.1.0] - 2026-12-10

Primeira versão jogável (MVP offline).

### Adicionado
- Estrutura em C++17 com CMake, raylib 5.5, nlohmann/json e doctest; executável Windows com runtime estático e build Linux; CI gerando zip com exe + assets.
- Backend sem raylib: 7 raças com atributos e proporções, facções e relações, mundo com física, corrida, pulo e colisão, save/load em JSON.
- Cidade gerada por seed com Centro Neon, Zona Industrial e Bosque Sintético: prédios, letreiros neon, postes, carros realistas, chuva, névoa e iluminação noturna.
- Personagem em terceira pessoa (WASD, Shift, Espaço), câmera orbital com zoom e anti-clipping, modelos animados por raça (elfo, anão e orc realistas, androide, robô e IA holográfica).
- NPCs de todas as raças com rotinas (parado, vagando, patrulha, olhar para o jogador), interação com E e diálogos com opções, condições e ações em `assets/data`.
- Atmosfera arcana: runas holográficas, glifos, cristais, portais, partículas, auras e aurora.
- Interface: menu principal, criação de personagem com prévia 3D, HUD com vida, energia, distrito e minimapa, pausa, opções, salvar e continuar.
- Modelos, texturas e fontes livres (CC0, CC-BY e OFL) creditados em `assets/CREDITS.md`.
