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
| `charclass/` | `ClassDef` e `ClassRegistry` (lê e valida `classes.json`: classes de cada raça e classe padrão); ver [classes.md](classes.md) |
| `ability/` | `AbilityDatabase` (`habilidades.json`), `AbilitySystem` (uso, teclas e bônus) e `SkillTree` (`arvores.json`: passivas da classe evoluídas com pontos); ver [classes.md](classes.md) |
| `faction/` | `FactionSystem`: relações simétricas -100..100 e atitude (hostil, neutro, amigável); `Reputation`: reputação do jogador com cada facção, em faixas (`reputacao.json`) |
| `entity/` | `Entity` e `MoveInput` (o mesmo comando serve para jogador e NPC) |
| `world/` | `World` (entidades, física, colisão círculo x caixa, raycast), `GameData` |
| `campaign/` | `CampaignDatabase` (lê e valida `campanha.json`) e `Campaign` (ato atual, avanço por missões e flags, finais vistos); `AreaDatabase` (áreas restritas de `areas.json`) e a escolha do lugar delas; ver [campanha.md](campanha.md) |
| `save/` | `SaveData`, gravação em JSON e reaplicação no mundo; `SavePaths` (pasta de dados do usuário com fallback, `save.json`, `config.json`) |
| `settings/` | `GameSettings` (volume, sensibilidade, tela cheia, FPS) com limites e JSON tolerante |
| `player/` | `PlayerName`: regras do nome (2 a 16 letras, caracteres aceitos, normalização) |
| `flow/` | `ScreenFlow`: pilha de telas (menu, criação, jogo, pausa, opções) dirigida por eventos |
| `core/Utf8` | codificar, decodificar e contar codepoints UTF-8 |
| `city/` | `CityDefs` (distritos, catálogo de modelos e mundo lidos do JSON), `CityGenerator` (cidade determinística por seed) e `CityLayout` (instâncias, letreiros, luzes, ruas, colliders, `districtAt`, `spawnPoint`, `randomWalkablePoint`, `applyTo(World&)`) |
| `npc/` | `NpcDatabase` (lê `npcs.json`), `NpcSystem` (IA: parado, vagando, patrulha, olhar para o jogador, desvio de colisão, falas curtas por atitude), `NpcSpawner` (posiciona com uma função `escolherPonto` injetada), `InteractionSystem` (NPC mais próximo à frente do jogador) e `Conversation` (liga a sessão de diálogo ao NPC) |
| `progression/` | `ProgressionDef` (lê `progressao.json`: curva, fontes de XP, ganho por nível, ciclos raciais, desbloqueios, ritmo de viabilidade), `Progress` (nível, XP do nível, pontos), `addXp` (subida múltipla e trava no máximo), `spendAttributePoint`, `classTraits`, `computeStats(raça, classe, progresso, regras)` e `applyProgressionStats` |
| `dialogue/` | `DialogueRegistry` (lê e valida `dialogos/*.json`), condições, ações e `DialogueSession` |

## Módulos do frontend

| Pasta | Conteúdo |
|-------|----------|
| `character/` | `CharacterRenderer`: um `.glb` por raça, altura normalizada, tinta, shader holográfico, animação com crossfade e skinning na CPU (funciona com qualquer shader de iluminação via `setShader`); fallback procedural com cápsulas |
| `camera/` | `ThirdPersonCamera`: órbita com mouse, zoom suave, amortecimento e anti-clipping com `World::raycast` |
| `input/` | `PlayerInput` e `KeyBindings`: teclado/gamepad para `MoveInput` |
| `render/` | `Environment`: shader iluminado (GLSL 330) com luz ambiente noturna, lua, até 16 luzes pontuais por frame (as mais próximas da câmera, com fade), névoa exponencial, emissivo e chão molhado; shader emissivo para neon; céu em gradiente e chuva |
| `city/` | `CityRenderer`: cada `.glb` carregado uma vez, instâncias com culling por distância e frustum, chão em malhas com UV repetido, faixas de rua, letreiros com texto em `RenderTexture` (fonte `title.ttf`), halos e cones de luz. `InspectCamera`: câmera livre/orbital de depuração (F4) |
| `ui/` | kit neon (`UiKit`: cores, fontes, painéis chanfrados, texto com brilho), `Widgets` (lista de menu, slider, sons sintetizados), `ScreenBlur`, `NameField`, `MainMenu`, `OptionsMenu`, `CharacterCreation`, `PauseMenu`, `Hud`, `Minimap` e `Progressao` (`XpHud`: barra de XP, avisos de XP e de subida de nível; `CharacterSheet`: tela de personagem) |

### Camada arcana

- Backend (`src/backend/arcano/`): `ArcanoDefs` lê `assets/data/arcano.json` (cores, parâmetros por distrito, aura, aurora, desempenho); `generateGlyphs(n, seed)` inventa os traços dos glifos rúnicos; `generateArcano(city, defs, seed)` devolve `ArcanoLayout` com `RuneCircle` (cruzamentos e praças livres de colisão), `FloatingGlyph` (ao lado de letreiros e em fachadas), `Crystal` e `Portal`. Determinístico pelo seed e testado em `tests/test_arcano.cpp`. `ArcanoDefs::auraFor(raca, campoAura, cor)` decide a aura de um NPC: `"aura": "arcana"` liga, `"nenhuma"` desliga, vazio usa `aura.racas` (padrão: elfo e ia_holografica).
- Frontend (`src/frontend/arcano/`): `ArcanoTextures` rasteriza o atlas de glifos e os anéis de runas na CPU (sem fontes nem imagens); `ArcaneParticles` é um pool fixo de billboards aditivos (vagalumes, poeira, faíscas, aura, espirais); `ArcanoRenderer` desenha cristais (malha facetada procedural) e anéis de portal com o shader iluminado, e runas, glifos, vórtices (shader próprio) e partículas em passe aditivo. Tudo com culling e fade por distância. Cristais e portais viram luzes dinâmicas via `Environment::pushDynamicLight` (no máximo `desempenho.max_luzes` por frame).
- `Environment::setAurora` liga a aurora e a faixa dourada do céu (`drawSky`).
- Ordem no frame (em `Game::drawCityScene`): `pushLights` antes de `env.beginFrame`; `drawSolid` depois da cidade; `drawGlow` depois dos personagens e antes da chuva.
- Depuração: `WARLOCK_ARCANO=0` desliga a camada; `WARLOCK_DEBUG_BENCH=1` tira o vsync e, junto com `WARLOCK_DEBUG_SHOT`, grava `<print>.txt` com o tempo médio de frame.

### Contrato da cidade

```cpp
// backend (sem raylib)
CityLayout city = generateCity(seed, data.cidade);
const District* d = city.districtAt(pos);                    // d->id, d->nome
Vec3 spawn = city.spawnPoint();                              // calçada do centro, livre
Vec3 p = city.randomWalkablePoint("bosque_sintetico", rng);  // andável e livre de colisão
city.applyTo(world);                                         // colliders + limites

// frontend
env.apply(model);              // ou model.materials[i].shader = env.litShader()
characters.setShader(env.litShader());
env.pushDynamicLight(pos, cor, raio, intensidade);  // luz extra só no frame
```
| `npc/` | `DialogueUI` (caixa de diálogo neon com digitação e opções) e `NpcOverlay` (nome sobre a cabeça, balão de fala e prompt "[E] Falar com") |

### Mundos e travessia (Eldoria)

- Backend (`src/backend/realm/`): `RealmDatabase` lê `mundos.json` (mundos, regras, textos); `RealmTravel` é a máquina de estados da travessia (Saindo, Carregando, Chegando), guarda o ponto de retorno, os portais descobertos e os mundos visitados (`toJson`/`fromJson`, vai em `save.extra["mundos"]`); `EldoriaGenerator` gera o mapa de Eldoria como um `CityLayout` (regiões no lugar de distritos, terraços como pisos físicos via `World::addFloor`, ponto de chegada fixo), então o mundo, o minimapa, os NPCs, os mobs e o `CityRenderer` são os mesmos da cidade. Sem raylib; testado em `tests/test_mundos.cpp`.
- Portais (#46, `src/backend/portal/`): `PortalDefs` lê `portais.json` e sorteia o estado de cada portal pelo seed; `PortalNetwork` guarda os `PortalInfo` de cada mundo; `fastTravelOptions`/`checkFastTravel`/`travelCost` decidem destinos, custo e energia (o que a issue das fendas #47 reutiliza); a descoberta fica em `RealmTravel` (save v5). No jogo, `GameMundos.cpp` faz a descoberta por proximidade, o menu e a viagem. Testado em `tests/test_portais.cpp`.
- App (`src/app/GameMundos.cpp`): `Game` mantém o layout e o renderer dos dois mundos (`layout()`/`renderer()` escolhem pelo mundo atual); `switchRealm` copia o jogador, gera o mundo novo (`buildWorld`), religa ambiente, luzes, minimapa e camada arcana, e põe o jogador no ponto de chegada ou de retorno. O portal mais perto vem do `ArcanoLayout` (o portal-âncora de Eldoria entra como portal extra).
- `Environment::setAmbience` troca céu, névoa e luas por mundo.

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
