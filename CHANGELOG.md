# Changelog

## [Não lançado]

### Adicionado
- Combate corpo a corpo: vida, energia, dano, morte e renascimento no ponto seguro, com armas e resistências por raça em `assets/data` (#7).
- IA hostil que persegue, ataca e volta para casa; barra de vida do alvo, números de dano e animações de golpe, dano e morte.
- Mobs do mundo aberto: 9 criaturas e máquinas (3 por distrito, níveis 2 a 8) em `assets/data/mobs.json`, spawn por área com limite, respawn longe do jogador, XP e saque sorteado de `assets/data/drops.json`, selo de nível e barra de vida (#17).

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
