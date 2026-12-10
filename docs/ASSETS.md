# Assets

Os modelos são CC0, exceto `car_van` e `moto_sport` (CC-BY 3.0, com crédito em CREDITS.md); as fontes são SIL OFL 1.1. Fonte e licença de cada pacote em [assets/CREDITS.md](../assets/CREDITS.md).

## Convenções

- Um `.glb` por modelo, com texturas embutidas, Y para cima, pés em y = 0.
- Animações ficam em ordem alfabética dentro do arquivo: procure pelo **nome**, nunca pelo índice.
- Texturas PBR em `assets/textures` (albedo + normal, 1024 px).

## Escala (1 unidade do jogo = 1 metro)

| Origem | Unidade do arquivo | Escala sugerida |
|--------|--------------------|-----------------|
| Quaternius (prédios do centro, árvores, humanos base) | metros | 1.0 (tree_twisted_1: 0.45) |
| Kenney City Kits (prédios, ruas, postes) | 1 = um quarteirão de rua | 6 a 8 |
| KayKit City/Space Bits (props) | pequeno | 3 a 5 |
| Carros (`models/vehicles`, Quaternius/Poly Pizza) | metros, rodas em y=0, frente +Z | 1.0 |
| android_robot.glb | 4.5 de altura | 0.4 |

## Personagens

| Arquivo | Uso | Idle | Andar | Correr | Pular |
|---------|-----|------|-------|--------|-------|
| human_base_male, hologram_ai_female, elf_realistic, dwarf_realistic, orc_realistic, mage_elf_sorceress, druid_elf, technomage, arcane_warden | Quaternius UAL (mesmo esqueleto de 65 ossos; elfo/anão/orc trazem as proporções no mesh) | Idle_Loop | Walk_Loop | Jog_Fwd_Loop / Sprint_Loop | Jump_Start, Jump_Loop, Jump_Land |
| android_robot | Quaternius | Idle | Walking | Running | Jump |
| robot_quadshell | Quaternius | Idle | Walk | Run | – |
| robot_eyedrone | Quaternius (voa, origem no centro) | Idle | – | – | – |

Modelos por NPC: `"modelo": "models/characters/<arquivo>.glb"` em `npcs.json` substitui o modelo da raça (carregado sob demanda, animações UAL, altura da raça). Magos: mage_elf_sorceress (Lethariel), druid_elf (Faelan), technomage (Vesper), arcane_warden (Orin).

Carros (`models/vehicles`): car_sedan, car_compact, car_suv, car_police, car_taxi, car_sports, car_sports_future, car_pickup, car_van, moto_sport. Entram em `modelos_cidade.json` (categoria `carro`, escala 1.0) e são sorteados por distrito em `distritos.json`.

## Pipeline Blender

1. Modele ou importe no Blender (glTF já vem embutido no Blender 5.x).
2. Aplique escala/rotação (Ctrl+A), pés na origem, Y para cima na exportação.
3. Exporte como **glTF Binary (.glb)** em `assets/models/<categoria>/`, com animações nomeadas.
4. Registre a fonte e a licença em `assets/CREDITS.md`.
