# Arquitetura

## Camadas

```
app/       Game: loop principal, liga backend e frontend
  │
  ├── frontend/  raylib: janela, câmera, render, HUD, menus, input
  │       │  lê o estado do backend, nunca o altera diretamente
  │       ▼
  └── backend/   simulação pura em C++17, sem raylib
```

- `warlock_backend` (biblioteca estática): entidades, raças, atributos, facções, mundo, colisão, IA de NPC, diálogos, save/load. Depende só da STL e do nlohmann/json. É o que vira servidor no futuro.
- `warlock_frontend` (biblioteca estática): tudo que toca a raylib.
- `warlockiron` (executável): `main` e o loop do jogo.

## Fluxo de um frame

1. O frontend lê teclado e mouse e monta um comando de input (direção no mundo, correr, pular, interagir).
2. O backend avança a simulação com passo fixo de 1/60 s a partir desses comandos.
3. O frontend desenha o estado atual do backend.

No multiplayer, o passo 1 vira uma mensagem de rede e o passo 2 roda no servidor.

## Convenções

- Y para cima, chão no plano XZ, 1 unidade = 1 metro; `yaw = 0` olha para +Z.
- O backend usa `warlock::Vec3`; o frontend converte com `fe::toRl`.
- Aleatoriedade sempre via `warlock::Random` com seed, para que o mesmo seed gere o mesmo mundo em qualquer plataforma.
- Texto em UTF-8; a fonte da UI carrega glifos Latin-1 para os acentos.
- Arquivos novos em `src/*` entram no build sozinhos (glob com CONFIGURE_DEPENDS).

## Dados

Todo conteúdo fica em `assets/data/*.json` e é carregado pelo backend. Modelos `.glb` ficam em `assets/models`; se um modelo não existir, o frontend desenha uma versão procedural.

## Módulos do backend

| Pasta | Conteúdo |
|-------|----------|
| `core/` | `Vec3`, `AABB`, utilidades de ângulo, `Random` determinístico |
| `data/` | leitura e escrita de JSON (UTF-8, escrita atômica) |
| `race/` | `RaceDef` (atributos, proporções do corpo), `RaceRegistry`, `computeStats` |
| `faction/` | `FactionSystem`: relações simétricas -100..100 e atitude (hostil, neutro, amigável) |
| `entity/` | `Entity` e `MoveInput` (o mesmo comando serve para jogador e NPC) |
| `world/` | `World` (entidades, física, colisão círculo x caixa, raycast), `GameData` |
| `save/` | `SaveData`, gravação em JSON e reaplicação no mundo |
