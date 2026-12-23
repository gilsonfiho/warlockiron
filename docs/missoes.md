# Missões

Missões ficam em `assets/data/missoes/*.json`, um arquivo com uma missão ou com `{"missoes": [...]}`. Todo texto narrativo (título, descrição, objetivos, conclusão) mora nesses arquivos e nos diálogos; o código só executa. Ids de mob, item e facção são conferidos ao carregar o jogo, e os testes conferem NPCs, distritos e diálogos.

## Missão

```json
{
  "id": "compressor_do_brokk",
  "titulo": "O Compressor de Brokk",
  "distrito": "zona_industrial",
  "tipo": "secundaria",
  "descricao": "Texto do diário.",
  "ordem": "sequencial",
  "entrega": "brokk_martelo",
  "requisitos": { "nivel_min": 2, "flag": "x", "sem_flag": "y", "missao_concluida": "outra",
                  "reputacao": [{ "faccao": "conselho_neon", "min": 40 }] },
  "ao_iniciar": ["flag_a"],
  "falha_se_flag": ["flag_b"],
  "ao_falhar": ["flag_c"],
  "objetivos": [ ... ],
  "recompensa": {
    "xp": 120,
    "itens": [{ "item": "kit_reparo", "quantidade": 1 }],
    "relacoes": [{ "faccao": "cla_forja", "valor": 5 }],
    "flags": ["ajudou_brokk"]
  },
  "texto_conclusao": "Aparece no diário depois de concluída."
}
```

- `tipo`: `principal` ou `secundaria`. Sem `xp` na recompensa, vale a fórmula de `progressao.json` para o tipo e o nível do jogador.
- `ordem`: `sequencial` (padrão, só o primeiro objetivo pendente avança) ou `livre`.
- `entrega`: NPC que recebe a conclusão. Com ele, ao terminar os objetivos a missão fica "pronta para entrega" e o diálogo do NPC conclui com `concluir_missao`. Sem ele, conclui sozinha.
- `requisitos` (todos precisam valer), `ao_iniciar`, `falha_se_flag`, `ao_falhar` e `recompensa.flags` são o gancho para a campanha: missões encadeiam por flags e por `missao_concluida`.

## Objetivos

| tipo | campos | avança quando |
|------|--------|---------------|
| `falar` | `alvo` (NPC) | o jogador abre a conversa com o NPC |
| `matar` | `alvo` (mob), `quantidade` | o jogador derrota o mob |
| `coletar` | `alvo` (item), `quantidade` | a mochila tem os itens (não consome) |
| `entregar` | `alvo` (item), `quantidade`, `npc` | o jogador conversa com o NPC tendo os itens (consome) |
| `chegar` | `alvo` (distrito ou área de `areas.json`) ou `posicao: [x, z]` e `raio` | o jogador entra no distrito ou na área |
| `abrir` | `alvo` (`inventario`, `glossario` ou `diario`) | o jogador abre a tela |
| `portal` | `alvo` (distrito, opcional) e `raio` (padrão 8) | o jogador chega perto de um portal, do distrito indicado ou de qualquer um |

Todo objetivo tem `descricao` (texto do diário) e aceita `"opcional": true` (não bloqueia a conclusão). Com `"cena": { "rotulo", "titulo", "texto" }`, concluir o objetivo mostra uma faixa narrativa na tela.

O objetivo atual da missão acompanhada aparece no minimapa como um losango dourado, preso à borda quando está longe.

## Diálogos

Condições (nas entradas e nas opções): `missao_disponivel`, `missao_ativa`, `missao_pronta`, `missao_concluida`, `missao_falha` e `reputacao` (`{ "faccao", "min", "max" }`, ver [campanha.md](campanha.md)). Ações: `iniciar_missao`, `concluir_missao`, `falhar_missao`. Um padrão que funciona: uma entrada `{ "no": "entrega", "condicoes": [{ "missao_pronta": "id" }] }` para a entrega, e opções `missao_disponivel` / `missao_ativa` no nó de abertura para a oferta e o lembrete. Veja `assets/data/dialogos/kael_voss.json`.

## Save

O estado vai em `extra["missoes"]` (`{"estados": {id: {"status", "progresso"}}, "rastreada": id}`). Saves antigos, sem o campo, abrem sem missões; missões removidas dos dados são ignoradas ao carregar.

## Código

`src/backend/quest/Quest.*` (QuestDatabase e QuestLog, lógica pura testada em `tests/test_missoes.cpp`), `src/app/GameMissoes.cpp` (gatilhos, recompensas e avisos) e `src/frontend/ui/Missoes.*` (diário e marcador). Depuração: `WARLOCK_DEBUG_MISSAO=id,id` inicia missões ao entrar e `WARLOCK_DEBUG_SCREEN=diario` abre o diário.
