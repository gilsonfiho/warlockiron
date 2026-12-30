# Guia técnico: dados, depuração e conteúdo

Tudo o que é ajustável no WarlockIron fica em JSON dentro de `assets/data`. Este guia reúne save, variáveis de depuração e como editar cidade, camada arcana, combate, mobs, NPCs e diálogos.

## Save e configurações

- Save: `%APPDATA%\WarlockIron\save.json` no Windows (`$XDG_DATA_HOME/warlockiron` ou `~/.local/share/warlockiron` no Linux, `~/Library/Application Support/WarlockIron` no macOS). Se a pasta não puder ser criada, usa `saves/` ao lado do executável.
- Configurações (volume, sensibilidade do mouse, tela cheia, mostrar FPS): `config.json` na mesma pasta, gravado ao sair das Opções.
- O save guarda seed da cidade, posição, raça, classe, nome, vida, energia, distrito e flags de diálogo. O jogo salva ao escolher "Salvar jogo", ao voltar ao menu e ao fechar.

As teclas ficam centralizadas em `KeyBindings` (`src/frontend/input/PlayerInput.hpp`).

## Variáveis de depuração

Úteis para gerar prints sem interação: `WARLOCK_DEBUG_SHOT=arquivo.png` salva um print e fecha (`WARLOCK_DEBUG_SHOT_TIME` em segundos, padrão 4), `WARLOCK_DEBUG_RACE=<id>` escolhe a raça inicial e `WARLOCK_DEBUG_CLASSE=<id>` a classe, `WARLOCK_DEBUG_WALK=1` anda e corre sozinho (`2` também pula), `WARLOCK_DEBUG_AGACHAR=1` mantém o jogador agachado, `WARLOCK_DEBUG_YAW` e `WARLOCK_DEBUG_DIST` posicionam a câmera, `WARLOCK_DEBUG_NPC=<id>` põe o jogador diante de um NPC e `WARLOCK_DEBUG_DIALOGO=1` já abre a conversa com ele, `WARLOCK_DEBUG_COMBATE=1` leva o jogador ao NPC hostil mais próximo e golpeia sozinho, `WARLOCK_DEBUG_MOB=<id>` faz o mesmo com um mob (`1` = qualquer mob) e `WARLOCK_DEBUG_HABILIDADE=N` usa a habilidade da tecla N a cada 2 s. `WARLOCK_DEBUG_EQUIPAR=<id>,<id>` equipa habilidades a partir da tecla 1, `WARLOCK_DEBUG_ARVORE=<id>,<id>` gasta um ponto em cada passiva da árvore, na ordem, `WARLOCK_DEBUG_TELA_HAB=N` abre a árvore de habilidades com a N-ésima escolhida e `WARLOCK_DEBUG_SHOT_HAB=1` faz o print esperar a próxima habilidade usada. `WARLOCK_CAM=px,py,pz,tx,ty,tz` fixa uma câmera de inspeção (posição e alvo) para prints da cidade. `WARLOCK_DEBUG_INTERIOR=<id>` entra num prédio, `<id>:porta` para em frente à porta e `WARLOCK_DEBUG_INTERIOR_POS=x,z,graus` escolhe o ponto da sala. `WARLOCK_DEBUG_COLETAVEL=<id>` leva o jogador para junto de um item escondido. `WARLOCK_DEBUG_SCREEN=menu|criacao|jogo|pausa|opcoes` abre direto numa tela (o padrão é o menu; as variáveis de jogador acima levam ao jogo) e `WARLOCK_SAVE_DIR=<pasta>` troca a pasta de save e configurações.

## Editar a cidade

Tudo é JSON em `assets/data` (copiado para o lado do executável a cada build; para testar sem recompilar, edite a cópia em `build/windows/Release/assets/data`):

- `mundo.json`: `seed` da cidade (mesmo seed = mesma cidade), tamanho da grade (`quarteiroes_x/z`, `tamanho_quarteirao`, `largura_rua`, `largura_calcada`), ordem e fração dos distritos de oeste para leste, e o `ambiente` (cores do céu e da névoa, densidade da névoa, luz ambiente e da lua, intensidade da chuva, quão molhado fica o chão).
- `distritos.json`: um bloco por distrito com `nome`, `descricao`, `paleta.neon` (cores em hex dos letreiros), `paleta.luz_rua`, texturas do chão, estilo de lote (`pequenos`, `medios` ou `parque`), `densidade`, faixa de `altura`, listas de modelos com peso (`predios`, `props_calcada`, `props_lote`, `arvores`, `carros`), poste e espaçamento, e `letreiros` (`chance`, `max_por_predio`, faixa de altura e a lista `textos`). Para trocar os nomes das lojas e bares, edite `letreiros.textos`.
- `modelos_cidade.json`: catálogo de modelos (arquivo `.glb`, categoria, escala, caixa do modelo e, opcionalmente, caixa de colisão própria e pontos de luz). Um modelo novo entra aqui e depois nas listas de um distrito.

Os IDs `centro_neon`, `zona_industrial` e `bosque_sintetico` são usados por outras partes do jogo; mude os nomes exibidos, não os IDs.

## Camada arcana

Runas, glifos, cristais, portais, partículas e aura de NPC ficam em `assets/data/arcano.json` (densidades e cores por distrito). Para dar aura a um NPC, acrescente `"aura": "arcana"` no `npcs.json` (elfos e IAs holográficas já têm). `WARLOCK_ARCANO=0` desliga a camada; `WARLOCK_DEBUG_BENCH=1` mede o tempo de frame sem vsync.

## Mundos e Eldoria

`assets/data/mundos.json` lista os mundos (`nexo` e `eldoria`): gerador (`cidade` ou `eldoria`), seed, crônica do `lore.json`, `portais_levam_a`, textos de chegada, frases da tela de carregamento, `ambiente` (céu, névoa, estrelas, `luas`, `textura_chao`) e as `regras` da travessia (raio do portal, distância de chegada, durações, se montarias e veículos atravessam). `assets/data/portais.json` define os portais (#46): `regras` (raio de descoberta, custos de energia da viagem rápida e da travessia instável), `estados` (estavel, instavel e selado: rótulo, cor, `pulso`, se serve de viagem rápida e se atravessa), `mundos` (por mundo: `estaveis_minimos`, `chance_instavel`, `chance_selado`, `fixos` e `nomes` por índice de portal, a ordem em que o arcano os gera), `sons` (ids de `audio.json`) e `textos`. O id de um portal é `mundo:indice`. Depuração: `WARLOCK_DEBUG_MENU_PORTAL=1` descobre os portais e abre o menu. `assets/data/eldoria.json` descreve o mapa de Eldoria: a grade `mapa` (cada letra é uma região da `legenda`), os `distritos` com densidades de árvores, estruturas, props, luzes e terraços, o `portal_ancora`, o `horizonte`, o bloco `arcano` e os `modelos` (`vd_*`, KayKit CC0). Mobs e NPCs de Eldoria levam `"mundo": "eldoria"` em `mobs.json` (nas áreas) e `npcs.json`. Música e passos de cada região ficam em `audio.json`, pelo id do distrito. Depuração: `WARLOCK_DEBUG_MUNDO=eldoria` entra direto no mundo, `WARLOCK_DEBUG_PORTAL=N` atravessa N vezes, `WARLOCK_DEBUG_SCREEN=continuar` abre o save existente.

## Combate

Combate corpo a corpo contra NPCs hostis (pela relação entre as facções). A lógica fica em `src/backend/combat` (sem raylib) e os números em JSON:

- `assets/data/combate.json`: `armas` (dano, tipo `fisico`/`energia`/`arcano`, alcance, ângulo do cone, recarga, custo de energia), `regras` (tempo para renascer, regeneração de vida, se neutros podem apanhar) e `ia_hostil` (raio de agressão, distância em que o NPC desiste e volta para casa).
- Golpes e combos (`combate.json`, `golpes`, `golpes_regras` e `combos`): clique esquerdo = murro, clique direito = chute (golpe forte), pular + clique direito = voadora. Emendando dentro da janela: murro, murro = direto; murro, murro, murro = gancho (atordoa); murro, murro, chute = chute giratório (atordoa, pega quem está em volta); chute, chute = chute duplo. Cada golpe multiplica dano, recarga e custo da arma equipada. No gamepad, X/quadrado = murro e Y/triângulo = chute.
- `assets/data/racas.json`, bloco `combate` de cada raça: arma padrão, multiplicador de dano e resistências por tipo de dano (negativo = fraqueza). As animações de golpe, dano e morte ficam em `anim` (`atacar`, `dano`, `morrer`).

Dano final = dano da arma x (1 + (força - 5) x `bonus_forca`) x multiplicador da raça x (1 - resistência do alvo). Ao morrer, o jogador renasce no ponto de partida da cidade; NPCs renascem onde nasceram. `CombatSystem::onKill` é o gancho para XP e saque.

## Mobs

Criaturas e máquinas do mundo aberto (`src/backend/mob`, sem raylib), sempre hostis ao jogador de qualquer raça. Usam a mesma IA dos NPCs hostis: patrulham ou vagam, percebem o jogador, perseguem, atacam e voltam.

- `assets/data/mobs.json`: `mobs` (nome, descrição, `tipo` `criatura_magica`/`drone`/`robo`/`mutante`, distrito, nível, raça base, modelo e animações opcionais, escala, `raio` de colisão em metros (opcional, padrão: o da raça vezes a escala; use em quadrúpedes e máquinas mais largas que uma pessoa), tinta, vida, dano, arma, comportamento, `percepcao`, `agressivo`, `xp` e tabela de `drops`), `areas` (distrito, mobs sorteados por peso, `max` ao mesmo tempo e `respawn` em segundos) e `regras` (quanto cada nível soma em vida e dano, tempo que o corpo fica no chão e distância mínima do jogador e do ponto de partida para nascer).
- `assets/data/eventos.json` (#47): eventos de fenda. `regras` (espera da primeira fenda, `intervalo_min`/`intervalo_max` entre sorteios, `chance`, `duracao`, `raio_onda`, distância ao jogador, `max_simultaneas` e `preferencia_instavel`), `textos` (aviso, painel e origens) e `fendas` (mundo onde abre, `origem`, `cor`, `peso`, `onda` com `mob`/`min`/`max`, `guardiao` com `mob` e `chance`, e `recompensa` com `xp` e `drops`). Cada mob de `mobs.json` leva `origem` (`arcano`, `tecnologico` ou `hibrido`). Depuração: `WARLOCK_DEBUG_FENDA=<id|1>` abre uma fenda e leva o jogador perto do portal (`WARLOCK_DEBUG_FENDA_DIST`, `WARLOCK_DEBUG_FENDA_LADO`).
- `assets/data/drops.json`: tabelas de saque com ids de `itens.json`; cada item rola a própria chance e uma quantidade entre `min` e `max`.

Derrotar um mob dá o `xp` dele ajustado pela diferença de nível (regras de abate em `progressao.json`) e põe o saque direto no inventário; os dois aparecem na tela. Há 9 mobs, 3 por distrito, do nível 2 ao 8.

## Como adicionar NPCs e diálogos

Nada de NPC ou fala fica no código: basta editar os JSON em `assets/data` e rodar o jogo de novo. Os testes (`ctest`) conferem que todo NPC tem diálogo e que nenhum diálogo aponta para nó inexistente; erros de carga aparecem no log com o nome do arquivo.

### 1. O NPC (`assets/data/npcs.json`)

Campo opcional `"modelo": "models/characters/<arquivo>.glb"` troca o modelo da raça só para esse NPC (esqueleto Quaternius UAL).

```json
{
  "id": "brokk_martelo",
  "nome": "Brokk Martelo-de-Plasma",
  "raca": "anao",
  "faccao": "cla_forja",
  "distrito": "zona_industrial",
  "comportamento": "patrulha",
  "descricao": "Ferreiro de plasma. Fala alto e ri alto.",
  "parametros": {
    "pontos": [[0, 0, 0], [6, 0, 0], [6, 0, 4]],
    "modo": "vai_e_volta",
    "espera": [2, 4],
    "ritmo": 0.5,
    "distancia_olhar": 4.5
  },
  "dialogo": "brokk_martelo",
  "dialogo_hostil": "brokk_martelo_bravo",
  "falas": { "amigavel": "Chegou na hora, {jogador}!", "neutro": "Cuidado com as faíscas.", "hostil": "Some daqui." }
}
```

| Campo | Obrigatório | Significado |
|-------|-------------|-------------|
| `id` | sim | identificador único (sem espaço) |
| `nome` | sim | nome mostrado no jogo |
| `raca` | sim | id de `racas.json` |
| `faccao` | não | id de `faccoes.json`; vazio = facção padrão da raça |
| `distrito` | sim* | `centro_neon`, `zona_industrial` ou `bosque_sintetico`: o NPC nasce num ponto livre do distrito |
| `posicao` | não | `[x, y, z]` fixo em metros; se existir, ignora o sorteio no distrito |
| `mundo` | não | `nexo` (padrão) ou `eldoria`: o NPC só nasce no mundo dele; em Eldoria, `distrito` é uma das 5 regiões de `eldoria.json` |
| `perto_de` | não | Eldoria: nasce em volta de uma estrutura da região, por id do modelo (`"vd_tavern_blue"`) ou `{"modelo": "vd_tent", "indice": 2, "distancia": [1.5, 3.5]}` (qual das estruturas do modelo e a distância da borda, em metros). Se a estrutura não existir naquele mapa, cai num ponto livre da região |
| `interior` | não | mora dentro de um prédio: `{"id": "shopping", "ponto": "armas"}` (balcão ou ponto de `interiores.json`). Fica atrás do balcão, olhando para o cliente; ignora `posicao` e `distrito`. Use `comportamento: parado` |
| `direcao_graus` | não | para onde o NPC olha parado (0 = +Z) |
| `comportamento` | não | `parado` (padrão), `vagando` ou `patrulha` |
| `parametros.raio` | vagando | distância máxima da origem, em metros (padrão 6) |
| `parametros.pontos` | patrulha | 2 ou mais pontos **relativos** ao ponto de nascimento |
| `parametros.modo` | patrulha | `loop` (A B C A) ou `vai_e_volta` (A B C B A) |
| `parametros.espera` | não | pausa em cada ponto: número ou `[min, max]` segundos |
| `parametros.ritmo` | não | fração da velocidade de caminhada da raça (0,1 a 1; padrão 0,5) |
| `parametros.olhar_jogador` | não | `true` (padrão): para e encara o jogador quando ele chega perto |
| `parametros.distancia_olhar` | não | metros (padrão 4) |
| `dialogo` | sim | id do diálogo |
| `dialogo_hostil` | não | diálogo usado quando a facção do NPC é hostil à do jogador |
| `falas` | não | balão curto quando o jogador se aproxima, por atitude (`amigavel`, `neutro`, `hostil`); `{jogador}` vira o nome do jogador |

### 2. O diálogo (`assets/data/dialogos/<qualquer_nome>.json`)

Um arquivo por NPC ou por tema. O arquivo pode ter um diálogo só (como abaixo) ou vários em `{"dialogos": [ ... ]}`.

```json
{
  "id": "brokk_martelo",
  "inicio": "abertura",
  "entradas": [
    { "no": "bravo", "condicoes": [{ "atitude": "hostil" }] },
    { "no": "primo", "condicoes": [{ "raca_jogador": "anao" }] }
  ],
  "nos": {
    "abertura": {
      "texto": "HAH! Mais um curioso na forja. Quer alguma coisa, {jogador}?",
      "opcoes": [
        { "texto": "O que você forja?", "proximo": "forja" },
        { "texto": "Precisa de ajuda?", "condicoes": [{ "sem_flag": "ajudou_brokk" }], "proximo": "ajuda" },
        { "texto": "Só passando." }
      ]
    },
    "forja": { "texto": "Lâminas, eixos e um anel de casamento de vez em quando." },
    "ajuda": {
      "texto": "Os orcs levaram meu compressor. Traga de volta e te devo uma.",
      "opcoes": [
        { "texto": "Deixa comigo.", "acoes": [{ "definir_flag": "ajudou_brokk" }, { "ajustar_relacao": 5 }], "proximo": "fim" }
      ]
    },
    "primo": { "texto": "Barba de respeito, primo!", "opcoes": [{ "texto": "Oi, primo.", "proximo": "abertura" }] },
    "bravo": { "falante": "Brokk", "texto": "Some da minha forja." }
  }
}
```

- **Nós** (`nos`): `texto` (obrigatório), `falante` (vazio = o NPC; `"jogador"` = o jogador; ou qualquer nome), `opcoes` e `acoes` (executadas ao entrar no nó). Nó sem opções mostra só "(Encerrar conversa)".
- **Opções**: `texto`, `proximo` (id de nó; sem `proximo` ou `"fim"` encerra), `condicoes` e `acoes`. Opções cujas condições falham não aparecem.
- **Entradas** (`entradas`): pontos de partida alternativos; vale o primeiro cujas condições passarem, senão `inicio` (padrão `"inicio"`).
- `{jogador}` e `{npc}` no texto viram os nomes.

| Condição | Exemplo | Passa quando |
|----------|---------|--------------|
| `raca_jogador` | `{"raca_jogador": ["orc", "anao"]}` | a raça do jogador está na lista |
| `raca_jogador_nao` | `{"raca_jogador_nao": "elfo"}` | a raça do jogador não está na lista |
| `faccao_jogador` | `{"faccao_jogador": "cla_forja"}` | a facção do jogador está na lista |
| `atitude` | `{"atitude": "hostil"}` | atitude da facção do NPC para a do jogador (`hostil`, `neutro`, `amigavel`) |
| `atitude_faccao` | `{"atitude_faccao": {"faccao": "circulo_elfico", "atitude": "hostil"}}` | atitude de outra facção para a do jogador |
| `flag` | `{"flag": "ajudou_brokk"}` | a flag foi definida |
| `sem_flag` | `{"sem_flag": "ajudou_brokk"}` | a flag não foi definida |

| Ação | Exemplo | Efeito |
|------|---------|--------|
| `ajustar_relacao` | `{"ajustar_relacao": 5}` ou `{"ajustar_relacao": {"faccao": "rede_ia", "valor": -10}}` | soma ao valor da relação entre a facção do jogador e a do NPC (ou a indicada) |
| `definir_flag` | `{"definir_flag": "ajudou_brokk"}` | define a flag |
| `remover_flag` | `{"remover_flag": "ajudou_brokk"}` | remove a flag |

## Criação e desmonte de itens (#125)

`assets/data/receitas.json` é lido depois de todos os arquivos de itens:

- `receitas`: `id`, `entrada` (lista de `item` e `qtd`, gasta), `saida` (`item` e `qtd`; equipamento sai um por vez) e, opcionais, `nivel` (mínimo do personagem), `nome`, `ferreiro` e `creditos` (veja a forja, abaixo). A ordem é a da tela. Equipamento na entrada é uma melhoria: a peça é gasta, a menos que seja favorita.
- `desmontar`: o que uma peça rende, por mundo (`nenhum`, `vertice`, `eldoria`, `hibrido`) e raridade.

Os testes exigem que todo material entre em alguma receita, que a saída valha no máximo três vezes os ingredientes e que desmontar renda menos do que criar. Material novo precisa de receita.

Para prints: `WARLOCK_DEBUG_SCREEN=inventario`, `WARLOCK_DEBUG_ITENS=id:qtd,...`, `WARLOCK_DEBUG_INVENTARIO=7[,busca]` (7 é a aba Receitas) e `WARLOCK_DEBUG_INV_SEL=<n>` (espaço da mochila ou número da receita).

### Forja do ferreiro (#182)

Receita com `"ferreiro": true` só se faz na Ferraria Brasa Funda; `creditos` é a mão de obra cobrada a cada vez, junto com os materiais. Na aba Receitas do inventário ela aparece como aviso de onde ir. O diálogo de qualquer NPC abre a forja com a ação `definir_flag: abrir_forja`. Print: `WARLOCK_DEBUG_SCREEN=forja`, com as mesmas variáveis do inventário.

## Baú e loja (#126)

`assets/data/loja.json`: `capacidade_bau` e `lojas`, uma por NPC. A venda paga `valor` x `fracao_venda` (`itens.json`) em qualquer loja.

| Campo | Significado |
|-------|-------------|
| `vendedor`, `titulo` | NPC de `npcs.json` e nome na tela |
| `margem` | preço de compra = `valor` x margem (padrão 1.5; abaixo disso, comprar ingredientes e criar passa a dar lucro) |
| `estoque` | ids de itens, sem limite de quantidade |
| `troca`, `fracao_troca` | balcão de trocas (#181), só de armas: a arma entregue abate `valor` x `fracao_troca` (padrão 0.75) e o jogador paga a diferença. A troca nunca devolve créditos |

O diálogo do NPC abre a loja dele com a ação `definir_flag: abrir_loja`; quem não tem loja própria abre a primeira da lista. O NPC com `"perto_de": "ponto_de_partida"` nasce ao lado do baú. O baú vai no save em `extra["bau"]`. Prints: `WARLOCK_DEBUG_SCREEN=bau` ou `loja` (com `WARLOCK_DEBUG_LOJA=<npc>`).

## Prédios em que dá para entrar (#180)

`assets/data/interiores.json` lista os prédios. A sala fica no mesmo mundo, longe da cidade, e as duas portas (a da fachada e a de dentro) levam de uma à outra. Hoje há dois: `shopping` (Centro Neon) e `ferraria` (Zona Industrial).

| Campo | Significado |
|-------|-------------|
| `id`, `nome`, `prompt` | identificador (vai no save), nome no HUD e no mapa, texto da tecla E |
| `fachada` | `mundo`, `distrito`, `modelos` (prédios da cidade que servem), `letreiro` e `cor`. Ganha a porta o prédio mais perto do ponto de partida com a calçada livre |
| `sala` | `tamanho` `[x, z]`, `altura`, texturas `piso`, `parede` e `teto` com suas cores |
| `ambiente`, `luzes` | luz ambiente e luzes da sala (`tremor` faz a luz oscilar) |
| `blocos` | caixas com cor e `brilho` (`colide: false` não segura ninguém) |
| `moveis` | modelos de `modelos_cidade.json` (os `int_*` são só de interior) |
| `letreiros` | textos em neon |
| `balcoes` | `id`, `nome`, `pos`, `direcao_graus` (lado do cliente), `largura`, `cor`. O NPC fica atrás |
| `pontos` | lugares de NPC sem balcão |

As posições são locais: origem no meio do piso, +Z para o fundo e a porta no meio da parede de -Z. Os testes (`tests/test_interiores.cpp`) conferem que dá para andar da porta até cada balcão e que nenhum lugar de NPC está dentro de um móvel.

Para pôr alguém atendendo, crie o NPC com `"interior": {"id": "ferraria", "ponto": "forja"}` e um diálogo que abra a tela por `definir_flag`, como faz o vendedor da #126.

O save guarda a calçada em frente à porta como posição e a posição da sala em `extra["interior"]`. Se o prédio sumir dos dados, o jogo continua na calçada.

## Itens escondidos pelo mapa (#179)

`assets/data/coletaveis.json` lista os pontos. Cada um dá um item uma única vez por personagem. O lugar sai de uma regra, não de uma coordenada: o jogo procura no distrito um topo plano e livre, o mais longe possível do ponto de partida e dos outros pontos.

| Campo | Significado |
|-------|-------------|
| `feixe`, `revelar` | altura da coluna de luz e distância (m) em que o item aparece no minimapa e no mapa |
| `id` | vai no save: não mudar depois de publicado |
| `mundo`, `distrito` | `nexo` (padrão) ou `eldoria`, e o distrito |
| `onde` | `telhado` (prédio, com montaria voadora) ou `objeto` (até 1,3 m do chão, pulando) |
| `modelos` | opcional: só em cima destes modelos do catálogo |
| `altura` | opcional: `[mínima, máxima]` do topo, em metros |
| `distancia_max` | opcional: metros até o ponto de partida |
| `itens` | ganha o primeiro que a raça do jogador pode usar |

Os testes (`tests/test_coletaveis.cpp`) voam ou pulam até cada ponto em várias cidades. Os pontos já pegos vão no save em `extra["coletaveis"]`.

## Roupas, conjuntos e tinturas (#96)

- `assets/data/roupas.json`: itens extras no formato de `itens.json`. `modelo` aponta a pasta de `models/outfits` usada pela peça (variante de cor de um modelo existente) e `tinta_base` [r,g,b] refaz a textura na cor pedida (faixas neon não mudam). Consumíveis com `efeito: {"tinta": [r,g,b]}` pintam todas as peças vestidas e `{"limpar_tinta": true}` remove a tinta.
- `assets/data/conjuntos.json`: `conjuntos` (id, nome, estilo, raça, lore, `pecas` e `bonus` por degrau de peças vestidas, acumulados) e `vestes_npc` (conjuntos que NPCs de corpo-base vestem por raça e mundo; em `npcs.json`, `"roupa"` escolhe um conjunto ou `"nenhuma"`).
- Raridade: épico brilha e lendário pulsa no corpo. Depuração: `WARLOCK_DEBUG_ROUPAS=<conjunto>` veste as peças e `WARLOCK_DEBUG_TINTA=<item de tintura>` pinta. `WARLOCK_DEBUG_VITRINE=<conjunto ou item,item...>` com `WARLOCK_DEBUG_VITRINE_ARQ=<arquivo.png>` grava uma folha com as 7 raças vestidas (frente, lado e costas, paradas e correndo).
- Slots de corpo: `cabeca`, `torso`, `pernas`, `maos` (luvas), `pes` (botas) e `costas` (capa ou mochila). Toda peça precisa de `models/outfits/<pasta>/<raça>.glb` para cada raça que pode vesti-la; o teste em `tests/test_roupas.cpp` falha se faltar algum.
- Saves antigos: a bota que ocupava `pernas` passa para `pes` (com a tinta) e `roupa_save_antigo`, em `itens.json`, diz com o que completar as peças que não existiam.
- Os modelos de `models/outfits` são gerados por `tools/blender/criar_roupas.py` (humano, elfo, anão, orc e IA holográfica) e `criar_roupas_sinteticos.py` (androide e robô). Peças-fonte e comandos em [ASSETS.md](ASSETS.md#roupas-96).
