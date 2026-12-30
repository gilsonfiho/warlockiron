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

Carros (`models/vehicles`): car_sedan, car_compact, car_suv, car_police, car_taxi, car_sports, car_sports_future, car_pickup, car_van, moto_sport. Entram em `modelos_cidade.json` (categoria `carro`, escala 1.0) e são sorteados por distrito em `distritos.json`. As luzes saem do modelo: `farois` e `lanternas` são os índices das malhas de lente no .glb; modelo de malha única (moto) usa `farol_ponto` e `lanterna_ponto` (x, y, z).

## Pipeline Blender

1. Modele ou importe no Blender (glTF já vem embutido no Blender 5.x).
2. Aplique escala/rotação (Ctrl+A), pés na origem, Y para cima na exportação.
3. Exporte como **glTF Binary (.glb)** em `assets/models/<categoria>/`, com animações nomeadas.
4. Registre a fonte e a licença em `assets/CREDITS.md`.

## Armas (#94)

- Catálogo: `assets/data/itens.json` (armas originais) e `assets/data/armas.json` (armas novas, mesmo formato). Cada arma aponta para uma entrada própria em `combate.json` (`combate`), com `mundo` (vertice | eldoria | hibrido) e `categoria` (espada, adaga, lança, pesada, pistola, fuzil, escopeta, arco, cajado, punho).
- Modelos em `assets/models/weapons/*.glb`: os dez originais vêm do Blender (`tools/blender/criar_armas.py`); os dezesseis novos são **criação própria**, gerados por `python3 tools/modelos/criar_armas_novas.py assets/models/weapons` (só Python 3 + numpy, biblioteca em `tools/modelos/glb_lib.py`). Sem texturas externas nem modelos de terceiros: licença do próprio projeto. Convenção: punho na origem, lâmina/haste em +Y, cano ou cabeça em +Z, metros. Materiais com `emissiveFactor` (neon, runas, cristais) brilham, e a raridade aparece no modelo (anel de luz no incomum, gema no raro, ornamentos no épico, cristais flutuando no lendário).
- Efeitos, estilos de golpe e faixas de raridade: `combate.json` (`efeitos`, `estilos`, `raridades`), documentados na nota do arquivo. Os testes de `tests/test_armas_94.cpp` conferem o equilíbrio por raridade, um teste por efeito, o tamanho dos `.glb` e o acesso a cada arma por saque ou kit.
- Animações de golpe: o esqueleto UAL só traz quatro (`Sword_Attack`, `Pistol_Shoot`, `Spell_Simple_Shoot`, `Punch_Cross`/`Jab`), então `assets/data/animacoes.json` descreve clipes derivados (`Spear_Thrust`, `Heavy_Slam`, `Dagger_Flurry`, `Rifle_Burst`, `Shotgun_Blast`, `Staff_Cast`, `Bow_Release`, `Crossbow_Shot`). Cada receita emenda trechos dos clipes do esqueleto (com curva de tempo) e soma giros em ossos; `frontend/character/DerivedClips` monta os clipes ao carregar cada personagem, sem arquivo novo e sem material de terceiros. A arma escolhe o clipe pelo campo `visual.golpe`; cada tipo de arma tem o seu. O arco puxado (#124) não usa clipe: `CharacterBow` monta a pose por cinemática inversa (braço do arco estendido, mão da corda até o queixo), e o bloco `visual.arco` da arma diz onde ficam a pega e as pontas da corda, desenhada pelo jogo. `WARLOCK_DEBUG_COMBATE_DIST=<m>` põe a luta de depuração à distância. `WARLOCK_DEBUG_FASE=0..1` congela o jogador na pose do golpe (prints).
- Depuração para prints: `WARLOCK_DEBUG_ARMA=<id,id|todas>` põe as armas na mochila (sem limite de peso) e equipa a primeira, ignorando requisitos; `WARLOCK_DEBUG_INV_SEL=<espaço>` abre o inventário com o tooltip desse espaço.

## Roupas (#96)

`assets/models/outfits/<peça>/<raça>.glb` sai inteiro de dois scripts; não edite os `.glb` à mão. Para refazer:

1. `pip install bpy` (ou use o Blender 4.x/5.x com `blender -b --python <script> -- ...`).
2. Baixe o pacote CC0 [Modular Character Outfits - Fantasy](https://quaternius.itch.io/modular-character-outfits-fantasy), do Quaternius. A pasta usada é `Exports/glTF (Godot-Unreal)/Modular Parts`.
3. Rode, da raiz do projeto (sem nomes de peça, gera todas):

```sh
python3 -I tools/blender/criar_roupas.py -- "<Modular Parts>" assets/models/characters assets/models/outfits [peça ...]
python3 -I tools/blender/criar_roupas_sinteticos.py -- assets/models/characters assets/models/outfits [peça ...]
```

`RACAS=humano,anao` limita as raças. O primeiro script adapta as peças do Quaternius ao corpo de cada raça e modela luvas, manoplas, capas e mochila; o segundo modela tudo a partir da lataria do androide e do robô e não precisa do pacote.

No jogo, a pele coberta por uma peça é recolhida para dentro (`CharacterRenderer::measureCoverage`), medida pela distância até o tecido. Folha de conferência por raça: `WARLOCK_DEBUG_VITRINE`, em [MODDING.md](MODDING.md#roupas-conjuntos-e-tinturas-96).
