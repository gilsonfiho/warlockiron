# Assets

Todos os modelos são CC0 e as fontes são SIL OFL 1.1. Fonte e licença de cada pacote em [assets/CREDITS.md](../assets/CREDITS.md).

## Convenções

- Um `.glb` por modelo, com texturas embutidas, Y para cima, pés em y = 0.
- Animações ficam em ordem alfabética dentro do arquivo: procure pelo **nome**, nunca pelo índice.
- Texturas PBR em `assets/textures` (albedo + normal, 1024 px).

## Escala (1 unidade do jogo = 1 metro)

| Origem | Unidade do arquivo | Escala sugerida |
|--------|--------------------|-----------------|
| Quaternius (prédios do centro, árvores, humanos base) | metros | 1.0 (tree_twisted_1: 0.45) |
| Kenney City Kits (prédios, carros, ruas, postes) | 1 = um quarteirão de rua | 6 a 8 |
| KayKit City/Space Bits (props) | pequeno | 3 a 5 |
| Personagens KayKit (2.25 a 2.7 de altura) | chunky | 0.7 a 0.75 (anão 0.55) |
| android_robot.glb | 4.5 de altura | 0.4 |

## Personagens

| Arquivo | Uso | Idle | Andar | Correr | Pular |
|---------|-----|------|-------|--------|-------|
| human_knight, elf_ranger, elf_mage, dwarf_orc_barbarian, skeleton_warrior | KayKit | Idle | Walking_A | Running_A | Jump_Full_Short |
| human_base_male, hologram_ai_female | Quaternius UAL | Idle_Loop | Walk_Loop | Jog_Fwd_Loop / Sprint_Loop | Jump_Start, Jump_Loop, Jump_Land |
| android_robot | Quaternius | Idle | Walking | Running | Jump |
| robot_quadshell | Quaternius | Idle | Walk | Run | – |
| robot_eyedrone | Quaternius (voa, origem no centro) | Idle | – | – | – |

## Pipeline Blender

1. Modele ou importe no Blender (glTF já vem embutido no Blender 5.x).
2. Aplique escala/rotação (Ctrl+A), pés na origem, Y para cima na exportação.
3. Exporte como **glTF Binary (.glb)** em `assets/models/<categoria>/`, com animações nomeadas.
4. Registre a fonte e a licença em `assets/CREDITS.md`.
