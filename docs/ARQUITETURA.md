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
| `core/` | `Vec3`, `AABB`, utilidades de ângulo, `Random` determinístico, `Controls.hpp` (direção relativa à câmera, suavização exponencial) |
| `data/` | leitura e escrita de JSON (UTF-8, escrita atômica) |
| `race/` | `RaceDef` (atributos, proporções do corpo, `RaceVisual` com modelo, tinta e nomes de animação), `RaceRegistry`, `computeStats` |
| `faction/` | `FactionSystem`: relações simétricas -100..100 e atitude (hostil, neutro, amigável) |
| `entity/` | `Entity` e `MoveInput` (o mesmo comando serve para jogador e NPC) |
| `world/` | `World` (entidades, física, colisão círculo x caixa, raycast), `GameData` |
| `save/` | `SaveData`, gravação em JSON e reaplicação no mundo |
| `npc/` | `NpcDatabase` (lê `npcs.json`), `NpcSystem` (IA: parado, vagando, patrulha, olhar para o jogador, desvio de colisão, falas curtas por atitude), `NpcSpawner` (posiciona com uma função `escolherPonto` injetada), `InteractionSystem` (NPC mais próximo à frente do jogador) e `Conversation` (liga a sessão de diálogo ao NPC) |
| `dialogue/` | `DialogueRegistry` (lê e valida `dialogos/*.json`), condições, ações e `DialogueSession` |

## Módulos do frontend

| Pasta | Conteúdo |
|-------|----------|
| `character/` | `CharacterRenderer`: um `.glb` por raça, altura normalizada, tinta, shader holográfico, animação com crossfade e skinning na CPU (funciona com qualquer shader de iluminação via `setShader`); fallback procedural com cápsulas |
| `camera/` | `ThirdPersonCamera`: órbita com mouse, zoom suave, amortecimento e anti-clipping com `World::raycast` |
| `input/` | `PlayerInput` e `KeyBindings`: teclado/gamepad para `MoveInput` |
| `npc/` | `DialogueUI` (caixa de diálogo neon com digitação e opções) e `NpcOverlay` (nome sobre a cabeça, balão de fala e prompt "[E] Falar com") |
| `scene/` | `TestScene` (TEMPORÁRIA): chão, prédios com colliders e iluminação simples até a cidade chegar |

### Contrato do `CharacterRenderer`

```cpp
void load(const std::string& assetsDir, const RaceRegistry& races);
void unload();
void setShader(Shader shader);           // todos os materiais, exceto o holográfico
void update(const Entity& e, float dt);  // estado de animação por EntityId
void draw(const Entity& e) const;
void drawPreview(const std::string& racaId, Vector3 pos, float yaw, float time) const;
void forget(EntityId id);                // opcional: entidade removida
```

Chame `update` uma vez por frame para cada entidade e `draw` dentro de `BeginMode3D`. O skinning é feito na CPU no `draw`, então o shader passado em `setShader` não precisa suportar ossos (precisa só de `vertexPosition`, `vertexNormal`, `vertexTexCoord`, `texture0` e `colDiffuse`).
