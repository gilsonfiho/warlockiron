# Classes

Além da raça, o jogador tem uma classe, e cada raça oferece a sua lista. Esta página descreve as classes da 0.2.5 (#143 a #150): números, itens, habilidades, árvore e balanceamento.

## Classes de cada raça

| Raças | Classes | Padrão |
|-------|---------|--------|
| Humano, anão, orc | Guerreiro, Mago, Arqueiro, Hacker | Guerreiro |
| Elfo | Guerreiro, Mago, Arqueiro, Hacker | Arqueiro |
| Androide | Soldado, Infiltrador | Soldado |
| Robô | Blindado, Artilheiro | Blindado |
| IA holográfica | Generalista, Especialista | Generalista |

Na criação do personagem a classe é escolhida depois da raça (#146).

## Números dos humanoides (#144)

| Classe | Atributos | Vida e energia | Golpes e movimento | Resistência | Crescimento (a cada 3 níveis) |
|--------|-----------|----------------|--------------------|-------------|-------------------------------|
| Guerreiro | força +1, vigor +2 | energia -10 | velocidade -3%, dano +10% | físico 5% | força, vigor |
| Mago | magia +3, intelecto +2 | vida -10, energia +30 | dano -10% | arcano 15% | magia, intelecto, magia |
| Arqueiro | agilidade +2, vigor +1 | vida +5 | dano +40% | | agilidade, força, agilidade |
| Hacker | tecnologia +3, intelecto +2 | vida -25, energia +15 | dano -8% | energia 15% | tecnologia, intelecto |

Os efeitos dos atributos (vida, energia, velocidade, dano por força) somam com os da tabela. O dano da classe vale para golpes e tiros; o que Mago e Hacker fazem de próprio vem com os itens iniciais e as habilidades (#148).

## Números das máquinas (#145)

| Classe | Atributos | Vida e energia | Golpes e movimento | Resistência | Crescimento (a cada 3 níveis) |
|--------|-----------|----------------|--------------------|-------------|-------------------------------|
| Soldado | força +1, tecnologia +1 | vida -5, energia -10 | dano -4% | energia 10% | tecnologia, vigor, força |
| Infiltrador | agilidade +3, tecnologia +1 | vida -10 | velocidade +3%, dano +2% | | agilidade, tecnologia |
| Blindado | vigor +2 | vida -15, energia -10 | velocidade -5%, dano -12% | energia 15% | vigor, força, vigor |
| Artilheiro | tecnologia +3 | vida -65, energia +10 | velocidade -6%, dano +5% | | tecnologia, força |
| Generalista | todos os seis +1 | vida +38 | dano +3% | arcano 10% | intelecto, vigor, tecnologia, agilidade, magia, força |
| Especialista | intelecto +3, magia +2 | vida +18, energia +25 | dano +10% | arcano 15% | intelecto, magia, intelecto |

Os números já trazem o ajuste da #150. Blindado troca dano por aguentar mais, e Artilheiro paga o dano em vida, para o Chamador continuar cobrando curas. Como nos humanoides, nenhuma classe tira atributos, para não travar equipamento de save antigo.

## Itens iniciais (#147)

O personagem novo começa com o kit da classe, já vestido. Todas levam 3 nanomedkits, 2 células de energia, calça tática e coturno.

| Classe | Arma na mão | Além do básico |
|--------|-------------|----------------|
| Guerreiro | Espada Neon (humano, elfo), Martelo Rúnico (anão), Machado da Horda (orc) | peitoral da raça, 3 bandagens |
| Mago | Cajado das Sete Luas | manto, 2 elixires arcanos |
| Arqueiro | Arco de Fibra Óptica (elfo), Besta de Cabos e Cristal (demais) | peitoral da raça, 2 estimulantes |
| Hacker | Pistola Neon (anão: Lâmina de Plasma) | visor HUD, 2 granadas EMP, peitoral da raça |
| Soldado | Pistola Neon (Lâmina de Plasma na mochila) | chassi, 1 granada EMP |
| Infiltrador | Adagas Cinéticas | chassi, 2 estimulantes |
| Blindado | Lâmina de Plasma | chassi, 2 kits de reparo |
| Artilheiro | Escopeta Demolidora | chassi, 1 kit de reparo |
| Generalista | Pistola Neon | firewall holográfico, 2 bandagens |
| Especialista | Cajado das Sete Luas | firewall holográfico, 2 elixires arcanos |

Em `classes.json`, `kit_inicial` tem a lista `padrao` e uma por raça, com os mesmos pares `item` e `qtd` de `itens.json`; a primeira arma da lista é a que começa equipada. O kit é `padrao` mais o da raça e substitui o kit inteiro de `itens.json`, que só vale para classe sem `kit_inicial`. Saves que já têm inventário não mudam.

## Formato (`assets/data/classes.json`)

```json
{
  "regras": { "crescimento_a_cada_niveis": 3 },
  "padrao": { "elfo": "arqueiro" },
  "classes": [
    {
      "id": "mago", "nome": "Mago", "descricao": "...",
      "racas": ["humano", "elfo", "anao", "orc"],
      "atributos": { "magia": 3, "vigor": -1 },
      "vida": -10, "energia": 25,
      "velocidade": 1.0, "dano": 0.9,
      "resistencias": { "arcano": 0.1 },
      "crescimento": ["magia", "intelecto"]
    }
  ]
}
```

Os números acima são só exemplo.

| Campo | Efeito |
|-------|--------|
| `id`, `racas` | Obrigatórios. A ordem no arquivo é a ordem em que a raça mostra as classes. |
| `atributos` | Somados aos da raça; podem ser negativos, e o total nunca fica abaixo de 0. |
| `vida`, `energia` | Somados ao máximo da ficha. |
| `velocidade`, `dano` | Multiplicadores (1.0 não muda nada). `dano` vale para golpes e tiros, não para habilidades. |
| `resistencias` | Fração por tipo (`fisico`, `energia`, `arcano`) somada à da raça e do equipamento, com o mesmo teto. |
| `kit_inicial` | Itens do personagem novo (ver acima). |
| `crescimento` | Ciclo de atributos: +1 no próximo da lista a cada `regras.crescimento_a_cada_niveis` níveis (3, 6, 9...). |
| `padrao` | Classe de quem ainda não escolheu. Toda raça precisa de uma. |

O crescimento é calculado a partir do nível e não vai no save. Por isso, mudar os números de uma classe, ou trocar a classe de um personagem, refaz a ficha inteira sem migração. A força da classe (ajuste e crescimento) aumenta o dano dos golpes, como a da raça; os pontos distribuídos pelo jogador e o ganho racial continuam sem entrar nessa conta.

Ao carregar, o jogo recusa id repetido, atributo ou tipo de dano desconhecido, multiplicador que não é positivo, raça inexistente, raça sem classe e padrão que a raça não pode usar. O motivo vai para o log.

## Save

O save passa para a versão 7, com dois campos novos em `jogador`:

- `classe`: id da classe.
- `classe_escolhida`: `false` enquanto a classe for a padrão, sem escolha do jogador.

Saves da versão 6 e anteriores abrem com a classe padrão da raça e `classe_escolhida: false`; nível, XP, atributos, inventário, missões e campanha não mudam. Classe inexistente, ou de outra raça, também volta para a padrão (`normalizeSave`). Personagens criados antes da tela de classe (#146) ficam na mesma situação, então essa tela pode oferecer a escolha uma vez a todos eles.

## Tela de criação

`CharacterCreation` tem dois passos: nome e raça, depois classe (`classes.forRace(raca)`, com descrição, atributos e ficha). No Continuar, um save com `classe_escolhida: false` abre antes a mesma tela só no passo da classe (`precisaEscolherClasse` e `escolherClasse` em `save/SaveGame.hpp`); voltar leva ao menu sem mudar o save. Para prints: `WARLOCK_DEBUG_SCREEN=criacao` com `WARLOCK_DEBUG_CLASSE` e `WARLOCK_DEBUG_RACE` abre no passo da classe.

## Código

- `src/backend/charclass/CharacterClass.*`: `ClassDef` e `ClassRegistry` (`forRace`, `findFor`, `defaultFor`, `attributesAt`), em `GameData::classes`.
- `classTraits(classes, entidade)` (`Progression.hpp`) devolve a classe com o nível aplicado. `effectiveAttributes`, `computeStats` e `applyProgressionStats` recebem esse valor.
- `Entity::classeId` e `Entity::classeEscolhida`: só o jogador tem classe; em NPCs e mobs o id fica vazio.
- `World::spawnCharacter(..., classeId)` e `Game::startNewGame(nome, raca, classe)` já aceitam a classe.
- Testes em `tests/test_classes.cpp`. Depuração: `WARLOCK_DEBUG_CLASSE=<id>`, junto com `WARLOCK_DEBUG_RACE=<id>`.

## Habilidades (#148)

Em `habilidades.json`, o campo `classe` diz de qual classe é a habilidade. Se também houver `raca`, ela é só daquela raça com aquela classe; sem `classe`, continua sendo da raça. Toda classe tem quatro ativas, nos níveis 1, 4, 8 e 12.

```json
{ "id": "chama_runica", "classe": "mago", "tipo": "ativa", "nivel": 1, "nome": "Chama Rúnica", "custo": 14, "recarga": 5,
  "descricao": "...", "cor": [255, 130, 60],
  "efeito": { "dano": 21, "tipo_dano": "arcano", "alcance": 11, "angulo": 18, "aplica": [{ "efeito": "queimadura" }] } }
```

`aplica` deixa nos alvos atingidos efeitos de `combate.json`, na proporção do dano que entrou; `potencia` (opcional, padrão 1) multiplica o efeito.

**Teclas.** As equipadas são uma lista de ids na ordem das teclas, em `progressao.habilidades.equipadas` no save; `""` é uma tecla esvaziada. A lista só existe depois da primeira troca. Sem ela:

- classe escolhida: as quatro primeiras em ordem de nível, com a da classe antes da raça no empate;
- classe ainda padrão (save antigo): só as da raça, como antes. As da classe podem ser equipadas na tela.

Se um id não serve mais (a classe mudou, a habilidade saiu do jogo), a tecla recebe uma das padrão.

**Código.** `AbilityDatabase::forClass`, `forRace` e `loadout`; `AbilitySystem::loadout`, `equip` e `unequip`; `abilityLines` e `abilityIcon` (`AbilityView.hpp`) dão o texto e o símbolo para qualquer tela. A tela é `src/frontend/ui/AbilityScreen.*`. Testes em `tests/test_habilidades_classe.cpp`.

## Árvore de habilidades (#149)

A tela da tecla K é a árvore da classe: no meio, as quatro ativas; de cada lado, um ramo com quatro passivas, nos níveis 1, 4, 8 e 12; embaixo, as habilidades da raça.

- **Ativas** liberam só pelo nível, como antes, e são equipadas nas teclas. Não custam pontos.
- **Passivas** evoluem com pontos: 1 por nível a partir do 2, 29 no nível 30. Cada árvore tem 36 graus, então não dá para completar tudo. As dos níveis 1, 4 e 8 têm 5 graus; a do nível 12 tem 3, mais fortes. Cada uma pede 2 graus na anterior do ramo.
- **Devolver pontos** (R duas vezes) é livre e sem custo.

`assets/data/arvores.json`:

```json
{
  "regras": { "pontos_por_nivel": 1, "graus_para_avancar": 2 },
  "arvores": [
    { "classe": "mago", "ramos": ["Destruição", "Fonte"], "nos": [
      { "habilidade": "foco_arcano", "ramo": 0, "graus": 5, "requer": [] },
      { "habilidade": "chama_runica" },
      { "habilidade": "verbo_curto", "ramo": 0, "graus": 5, "requer": ["foco_arcano"] }
    ] }
  ]
}
```

O nó é identificado pelo id da habilidade em `habilidades.json`, que dá nome, nível em que libera e efeito (o de **um** grau). `ramo` é o índice em `ramos`; `requer` cita passivas escritas antes na mesma árvore. Ao carregar, o jogo recusa classe sem árvore, habilidade de classe fora da árvore, requisito fora de ordem e ativa com graus.

Campos de `efeito` que só valem em passivas:

| Campo | Efeito por grau |
|-------|-----------------|
| `vida_max`, `energia_max` | Somados à ficha. |
| `critico` | Chance somada à do equipamento, nos golpes. |
| `mult_habilidade` | Multiplica o dano das habilidades. |
| `mult_custo`, `mult_recarga` | Multiplicam a energia gasta e a recarga das habilidades. |

Os outros (`mult_dano`, `reducao_dano`, `mult_velocidade`, `mult_xp`, `regen_vida`, `regen_energia`) são os mesmos das passivas de raça. Multiplicadores se acumulam grau a grau; o resto soma. Habilidades de item não mudam com a árvore.

**Save.** Só os graus, em `progressao.habilidades.graus` (`{ "foco_arcano": 3 }`). Os pontos livres são calculados do nível, então personagens antigos recebem os pontos dos níveis que já têm, sem migração. Grau que não vale mais (classe trocada, passiva removida, limite menor) é ignorado e o ponto volta.

**Código.** `src/backend/ability/SkillTree.*`: `SkillTreeDatabase` (`GameData::arvores`) e `SkillTree` (`grades`, `freePoints`, `check`, `upgrade`, `reset`, `mods`). A vida e a energia entram na ficha por `classTraits(GameData, Entity)`; o resto, por `AbilitySystem::mods`, `cost` e `recharge`. Testes em `tests/test_arvore_habilidades.cpp`. Depuração: `WARLOCK_DEBUG_ARVORE=<id>,<id>` gasta um ponto em cada passiva, na ordem.

## Balanceamento (#150)

`tests/test_balanceamento.cpp` repete as lutas da campanha com as 22 combinações de raça e classe: arma e kit da classe, habilidades nas teclas, 8 tentativas por luta e metade das curas que a história e o kit dão. A medida principal é o **dano sofrido**, em barras de vida: 1,5 quer dizer que a luta custou uma vida e meia, e a diferença saiu de curas e regeneração. Contra o Chamador, na média dos dois lados do Ato II:

| | Antes | Depois |
|---|---|---|
| Menor dano sofrido | 0,67 (orc hacker) | 0,93 (orc hacker) |
| Maior dano sofrido | 2,43 (IA generalista) | 2,18 (IA generalista) |
| Combinação com menos vitórias | 8 de 8 | 7 de 8 (o chefe ficou mais difícil) |
| Vitórias parado nos círculos e sem cura | 55 de 176 | 10 de 176 |

O que mudou:

- **Chamador:** golpes avisados no chão 60% mais fortes e intervalos 25% menores. Quem desvia sente um pouco mais; quem fica parado e sem cura quase sempre perde, inclusive o robô.
- **Mais fortes:** Arqueiro (o arco e a besta causam menos dano por segundo que a pistola), Guerreiro, Generalista e Especialista.
- **Mais fracas:** Hacker, Infiltrador, Blindado e Artilheiro. O Mago bate menos com o cajado e mais com a Chama Rúnica.
- **Orc:** Sangue Quente dá +5% de dano, e não +10%.

As passivas da árvore foram medidas nos dois ramos e nos níveis 7, 12 e 20: ajudam, mas nenhuma decide a luta. Os testes exigem, para cada combinação:

- toda luta comum da história vencida sem cura (6 de 8);
- o Chamador vencido em 6 de 8, gastando ao menos uma cura, com dano sofrido e tempo perto da mediana de todas;
- parado e sem cura, ninguém vence sempre, e a média geral fica em até 1 de 8;
- qualquer ramo da árvore continua vencendo, sem reduzir o dano sofrido em mais de 40%.

As lutas são simuladas, sem ninguém no controle: servem para comparar combinações, não para dizer se a luta é divertida. Depois de mexer em classes, armas, habilidades ou chefe, veja a tabela com `warlock_tests -ns -tc="Balanceamento: relatório das classes"`.
