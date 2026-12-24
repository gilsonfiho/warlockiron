# Campanha

O motor da campanha (#85) guarda em que ponto da história o jogador está. Os atos ficam em `assets/data/campanha.json`; as missões continuam em `assets/data/missoes` (ver [missoes.md](missoes.md)) e as flags de história são as mesmas dos diálogos e das missões.

## Formato

```json
{
  "inicial": "ato_1",
  "prologo": {
    "flag": "prologo_visto",
    "titulo": "NEXO, ANO 42 DA CONVERGÊNCIA",
    "dicas": { "continuar": "continuar", "comecar": "começar", "pular": "pular" },
    "abertura": ["Página comum a todas as raças."],
    "racas": { "elfo": ["Página só do elfo."] },
    "fecho": ["Última página. {jogador} vira o nome."]
  },
  "atos": [
    {
      "id": "ato_1",
      "rotulo": "ATO I",
      "titulo": "O Pulso",
      "resumo": "Resumo do ato.",
      "faixa": "Frase da faixa de transição.",
      "missao_inicial": "ninguem_viu_nada",
      "missoes": ["ninguem_viu_nada", "luz_sem_voz"],
      "avanco": { "flag": ["flag_a", "flag_b"] },
      "ao_entrar": ["ato_1"],
      "proximo": "ato_2"
    }
  ]
}
```

- `missoes`: obrigatórias; o ato só avança com todas concluídas.
- `avanco.flag` (texto ou lista): flags que também precisam estar definidas. Um ato precisa de missões, de flags ou dos dois.
- `ao_entrar`: flags definidas ao entrar no ato. É o que libera conteúdo: use `"requisitos": { "flag": "ato_2" }` nas missões ou `{ "flag": "ato_2" }` nos diálogos. As flags dos atos anteriores continuam valendo; para algo exclusivo do Ato I, some `"sem_flag": "ato_2"`.
- `proximo`: ato seguinte; `""` marca o ato final, que conclui a campanha.
- `missao_inicial`: missão que começa sozinha quando o jogador está no ato e ela está disponível. Precisa existir.
- `pendente`: o conteúdo do ato ainda não existe, então ele nunca avança. Os três atos já estão completos.
- `aviso_pendente`: texto de um ato `pendente`. Aparece numa segunda faixa logo depois da transição e no diário quando não há missão ativa, para o jogador saber que a história continua em outra versão. Sai junto com `pendente`.
- `aviso_conclusao`: no ato final, o texto mostrado numa faixa e no diário depois de concluído.

O **prólogo** é uma tela de páginas mostrada uma vez, antes de o jogador ganhar o controle: `abertura`, depois as páginas da raça e por fim `fecho`. Ao terminar (ou pular com Esc) define a `flag`, que vai no save. Toda raça jogável precisa ter páginas em `racas`.

## Ato I: O Pulso

| Ordem | Missão | Onde | O que ensina ou revela |
|-------|--------|------|------------------------|
| 1 | Ninguém Viu Nada | Centro Neon | conversar, inventário e glossário |
| 2 | O Que os Drones Vigiam | Centro Neon | combate; primeiro portal pulsando |
| 3 | O Turno do Reator 7 | Zona Industrial | primeira pista do Projeto Limiar (`pista_limiar`) |
| 4 | Raízes no Mesmo Ritmo | Bosque Sintético | RX-90 apresenta o jogador ao Círculo Élfico |
| 5 | Luz sem Voz | Bosque Sintético | Lethariel e as runas |
| 6 | As Duas Metades | Bosque Sintético | primeira pista do Rito das Sete Luas (`pista_rito`) e volta a Mira |

O Círculo Élfico começa hostil a orcs, e NPC hostil não conversa. A apresentação de RX-90 melhora essa relação; sem ela a campanha trava para quem joga de orc. O teste do Ato I roda com as sete raças para garantir isso.

## Ato II: Duas Versões

O jogador ouve os dois lados e escolhe um em conversa com Mira, ao entregar Duas Portas. A escolha pede confirmação e não tem volta.

| Ordem | Conselho Neon | Círculo Élfico |
|-------|---------------|----------------|
| 1 | Duas Portas (Mira, Otávio Brandt, Lethariel) | a mesma |
| 2 | Ordem de Serviço (Otávio, Orin) | A Última Página (Lethariel, Ilvaren em Eldoria) |
| 3 | O Registro que Falta (Perímetro Zero) | O Que as Raízes Viram (Clareira Velada) |
| 4 | Silêncio de Serviço | Sementes no Concreto |
| 5 | A Mesma Noite (Vesper, Hilda, Mira) | a mesma |
| Secundária | Selos Vencidos (Orin, reputação 40) | Vigília dos Brotos (Lethariel, reputação 40) |

Os dois ramos terminam na flag `verdade_ouvida`, que está em `avanco`. Para ramos exclusivos, siga esse padrão: cada ramo define a mesma flag no fim, e missões de um só ramo ficam fora de `missoes`, ou quem escolheu o outro lado fica preso.

Flags que o Ato III (#88) e os finais (#89) podem ler, todas no save:

| Flag | Quando |
|------|--------|
| `lado_conselho` / `lado_circulo` | a escolha (sempre uma só) |
| `passe_perimetro` / `passe_clareira` | acesso à área do lado escolhido |
| `abafador_no_bosque` / `semente_no_centro` | o que o jogador fez contra o outro lado |
| `verdade_ouvida` | fim do ramo |
| `versao_completa` | as duas metades juntas, fim do ato |

Mira tem um salvo-conduto (`salvo_conduto`) que melhora a relação com o Conselho antes da escolha e, se o Conselho voltar a ficar hostil, ela intercede de novo. Sem isso uma raça malvista ficaria sem com quem falar. Os testes percorrem os dois ramos com as sete raças.

## Ato III: A Última Noite

| Ordem | Missão | O que acontece |
|-------|--------|----------------|
| 1 | A Porta Debaixo | Mira acha as plantas e Hilda lê o poço |
| 2 | Ordem de Abertura (Conselho) ou A Raiz que Desce (Círculo) | o lado escolhido abre a entrada (`entrada_aberta`) |
| 3 | Sob o Centro Neon | o Poço do Limiar (área `poco_do_limiar`) e a primeira parte da revelação |
| 4 | A Última Noite | ponto sem volta com Mira, a Sentinela do Limiar e o chefe (`noite_encerrada`) |

A resposta ao mistério do cânone só aparece aqui: nem o Limiar nem o Rito começaram. Algo no vão entre os mundos chamou os dois, e os grandes dragões seguram a passagem desde então. A passagem continua aberta depois do chefe: o que fazer com ela é a decisão dos finais.

## Finais

Depois do chefe, Mira Santos oferece fechar, manter ou abrir a passagem (com confirmação). A conversa define `passagem_decidida` e `decisao_fechar` / `decisao_manter` / `decisao_abrir`; ao fechar o diálogo vêm o epílogo, os créditos e a tela final, com continuar explorando ou voltar ao menu. A flag `epilogo_visto` marca o fim: fechar o jogo antes dela faz o epílogo abrir de novo.

`assets/data/finais.json` traz textos, condições, variantes por lado, imagem opcional e créditos. Vale o primeiro final cujas condições batem:

| Final | Condição |
|-------|----------|
| A Porta Fechada | fechar |
| A Vigília | manter |
| As Duas Margens | abrir, com reputação 65 no Conselho (lado do Conselho) ou 75 no Círculo (lado do Círculo), o que na prática pede a missão secundária do lado. Quem já nasce na facção (humano no Conselho, elfo no Círculo) chega lá sem ela |
| A Porta Arrombada | abrir sem essa confiança |

Os créditos de modelos, texturas, fontes e áudio saem das tabelas de `assets/CREDITS.md`, junto com os parágrafos de atribuição CC-BY. O menu principal lista os finais já vistos. Código em `src/backend/campaign/Endings.*`, `src/app/GameFinais.cpp` e `src/frontend/ui/Epilogo.*`. Depuração: `WARLOCK_DEBUG_EPILOGO=<página|creditos|fim>` com `WARLOCK_DEBUG_FLAGS=prologo_visto,passagem_decidida,decisao_fechar`.

## Chefes

`assets/data/chefes.json` descreve a arena (um círculo fechado fora do mapa da cidade), as flags de diálogo que levam até ela (`flag_descer`), acordam o chefe (`flag_despertar`) e marcam a vitória (`flag_vitoria`), as fases e as variantes por facção. Cada fase começa numa fração de vida (`vida_ate`), tem ataques em ciclo (`pulso`, `marca`, `anel`) com aviso no chão (`preparo`) e pode chamar reforços. O mob do chefe usa `implacavel: true`, que impede a IA de desistir e se curar.

O jogo salva sozinho antes de descer, e um save feito lá embaixo guarda a posição de cima. Morrer devolve o jogador à entrada da câmara e o chefe volta inteiro. A lógica fica em `src/backend/boss/Boss.*` (testada em `tests/test_chefe.cpp`), a ligação em `src/app/GameChefe.cpp` e o desenho em `src/frontend/campaign/ArenaFx.*`. Depuração: `WARLOCK_DEBUG_ATO=ato_3` com `WARLOCK_DEBUG_FLAGS=lado_conselho,descer_agora,despertar_chamador` vai direto à luta.

O reforço muda com o lado (`variantes`), e `reforco_dano` multiplica o dano dele: os dois lados chamam mobs de níveis diferentes e a escolha do Ato II não pode decidir a luta. A faixa com o texto do lado passa antes de o chefe aparecer, para não cobrir os avisos no chão.

## Ritmo e dificuldade

Nível de quem joga só a história, sem secundárias nem lutas extras:

| Momento | Nível do jogador | Inimigos |
|---------|------------------|----------|
| Ato I | 1 a 5 | 2 a 5 |
| Ato II | 5 a 6 | 2 a 5 |
| Ato III até o chefe | 7 | 3 e 4 |
| O Chamador | 7 | 9 |
| Fim da campanha | 8 | |

`tests/test_balanceamento.cpp` joga a campanha com as sete raças e os dois lados, soma o XP e simula cada luta obrigatória com o combate e a IA de verdade. O piloto simulado usa só o kit inicial, repete o golpe leve, demora de 0,35 a 0,65 s para reagir e leva metade das curas que a história deu. Os testes exigem que toda luta comum seja vencida sem cura, que o chefe seja vencido em pelo menos 6 de 8 tentativas e gaste curas, e que os dois lados tenham dificuldade parecida. Depois de mexer em XP, mobs ou chefe, veja a tabela completa com `warlock_tests -ns -tc="Balanceamento: relatório"`.

`tests/test_campanha_completa.cpp` vai do prólogo a cada um dos quatro finais e confere que toda missão é alcançável, todo objetivo tem onde ser cumprido e todo ato tem saída.

## Reputação

`assets/data/reputacao.json` define o valor inicial, o bônus na facção do próprio personagem e as faixas (de Persona non grata a Um dos seus). O valor vai de -100 a 100 e muda com `ajustar_relacao` nos diálogos (uma vez por opção) e com `relacoes` nas recompensas de qualquer missão. É diferente da relação entre facções (`faccoes.json`), que decide quem ataca.

Diálogos e missões leem o valor com `"reputacao": { "faccao": "conselho_neon", "min": 40 }` (aceita `max`). A aba REPUTAÇÃO do diário mostra todas as facções. No save fica em `extra["reputacao"]`; um save sem o campo recalcula o valor pelas missões já concluídas.

## Áreas restritas

`assets/data/areas.json` lista círculos dentro de um distrito: `aparece` (flags que fazem a área existir), `acesso` (flag que abre a barreira), `negado` (aviso para quem é barrado) e a recuperação de vida e energia de quem entra. O lugar sai da semente da cidade, longe de portais e NPCs. O objetivo `chegar` aceita o id da área.

## Validação

Ao carregar, o jogo confere ids únicos, ato inicial e seguinte existentes, atos em ciclo ou nunca alcançados, ato sem condição, missões inexistentes (inclusive a `missao_inicial`), prólogo sem flag, título ou página de alguma raça e flags de avanço que ninguém define. Erro de estrutura deixa a campanha vazia e vai para o log; os testes falham em qualquer um deles.

## Save

Desde a versão 6 o save tem `extra["campanha"]`: `{"ato", "concluidos", "concluida", "finais"}`. As flags seguem em `extra["flags"]`. Saves antigos abrem no Ato I e mostram a faixa. `Campaign::unlockEnding` grava os finais vistos, e um jogo novo os leva adiante (`endingsInSave`).

## Código

`src/backend/campaign/Campaign.*` (dados e máquina de estados, testados em `tests/test_campanha.cpp`), `src/backend/campaign/Area.*` (áreas) e `src/backend/faction/Reputation.*` (reputação), testados em `tests/test_reputacao.cpp`, `src/app/GameCampanha.cpp` e `src/app/GameAreas.cpp` (ligação com o jogo), `src/frontend/campaign/AreaFx.*` (barreira) e `src/frontend/ui/AtoBanner.*` (faixa). Depuração: `WARLOCK_DEBUG_ATO=<id>` vai direto a um ato, com os anteriores concluídos (some `WARLOCK_DEBUG_XP=2600` no Ato II ou `6500` no Ato III para chegar no nível esperado); `WARLOCK_DEBUG_PROLOGO=<página>` mostra o prólogo nos prints automáticos (0 é a primeira página); `WARLOCK_DEBUG_FLAGS=a,b` define flags ao entrar; `WARLOCK_DEBUG_AREA=<id>` leva à área; `WARLOCK_DEBUG_SCREEN=diario` com `WARLOCK_DEBUG_DIARIO=2` abre a aba de reputação. A tela do prólogo é `src/frontend/ui/Prologo.*`.
