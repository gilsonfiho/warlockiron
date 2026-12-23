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
- `pendente`: o conteúdo do ato ainda não existe, então ele nunca avança. O Ato I já está completo (#86); as issues #87 e #88 tiram o campo ao preencher os outros dois.
- `aviso_pendente`: texto de um ato `pendente`. Aparece numa segunda faixa logo depois da transição e no diário quando não há missão ativa, para o jogador saber que a história continua em outra versão. Sai junto com `pendente`.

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

Para ramos exclusivos (Ato II), faça cada ramo terminar definindo a mesma flag e use essa flag em `avanco`; não liste missões de um só ramo em `missoes`, ou quem escolheu o outro lado fica preso.

## Validação

Ao carregar, o jogo confere ids únicos, ato inicial e seguinte existentes, atos em ciclo ou nunca alcançados, ato sem condição, missões inexistentes (inclusive a `missao_inicial`), prólogo sem flag, título ou página de alguma raça e flags de avanço que ninguém define. Erro de estrutura deixa a campanha vazia e vai para o log; os testes falham em qualquer um deles.

## Save

Desde a versão 6 o save tem `extra["campanha"]`: `{"ato", "concluidos", "concluida", "finais"}`. As flags seguem em `extra["flags"]`. Saves antigos abrem no Ato I e mostram a faixa. `Campaign::unlockEnding` grava os finais vistos (o catálogo de finais é da #89).

## Código

`src/backend/campaign/Campaign.*` (dados e máquina de estados, testados em `tests/test_campanha.cpp`), `src/app/GameCampanha.cpp` (ligação com o jogo) e `src/frontend/ui/AtoBanner.*` (faixa). Depuração: `WARLOCK_DEBUG_ATO=<id>` vai direto a um ato, com os anteriores concluídos; `WARLOCK_DEBUG_PROLOGO=<página>` mostra o prólogo nos prints automáticos (0 é a primeira página). A tela do prólogo é `src/frontend/ui/Prologo.*`.
