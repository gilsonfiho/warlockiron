# Campanha

O motor da campanha (#85) guarda em que ponto da história o jogador está. Os atos ficam em `assets/data/campanha.json`; as missões continuam em `assets/data/missoes` (ver [missoes.md](missoes.md)) e as flags de história são as mesmas dos diálogos e das missões.

## Formato

```json
{
  "inicial": "ato_1",
  "atos": [
    {
      "id": "ato_1",
      "rotulo": "ATO I",
      "titulo": "O Pulso",
      "resumo": "Resumo do ato.",
      "faixa": "Frase da faixa de transição.",
      "missoes": ["luz_sem_voz"],
      "avanco": { "flag": ["flag_a", "flag_b"] },
      "ao_entrar": ["ato_1"],
      "proximo": "ato_2",
      "pendente": true
    }
  ]
}
```

- `missoes`: obrigatórias; o ato só avança com todas concluídas.
- `avanco.flag` (texto ou lista): flags que também precisam estar definidas. Um ato precisa de missões, de flags ou dos dois.
- `ao_entrar`: flags definidas ao entrar no ato. É o que libera conteúdo: use `"requisitos": { "flag": "ato_2" }` nas missões ou `{ "flag": "ato_2" }` nos diálogos. As flags dos atos anteriores continuam valendo; para algo exclusivo do Ato I, some `"sem_flag": "ato_2"`.
- `proximo`: ato seguinte; `""` marca o ato final, que conclui a campanha.
- `pendente`: o conteúdo do ato ainda não existe, então ele nunca avança. As issues #86, #87 e #88 tiram o campo ao preencher cada ato.

Para ramos exclusivos (Ato II), faça cada ramo terminar definindo a mesma flag e use essa flag em `avanco`; não liste missões de um só ramo em `missoes`, ou quem escolheu o outro lado fica preso.

## Validação

Ao carregar, o jogo confere ids únicos, ato inicial e seguinte existentes, atos em ciclo ou nunca alcançados, ato sem condição, missões inexistentes e flags de avanço que ninguém define. Erro de estrutura deixa a campanha vazia e vai para o log; os testes falham em qualquer um deles.

## Save

Desde a versão 6 o save tem `extra["campanha"]`: `{"ato", "concluidos", "concluida", "finais"}`. As flags seguem em `extra["flags"]`. Saves antigos abrem no Ato I e mostram a faixa. `Campaign::unlockEnding` grava os finais vistos (o catálogo de finais é da #89).

## Código

`src/backend/campaign/Campaign.*` (dados e máquina de estados, testados em `tests/test_campanha.cpp`), `src/app/GameCampanha.cpp` (ligação com o jogo) e `src/frontend/ui/AtoBanner.*` (faixa). Depuração: `WARLOCK_DEBUG_ATO=<id>` vai direto a um ato, com os anteriores concluídos.
