# WarlockIron: Documento de Game Design

Documento vivo. Conteúdo narrativo (falas, NPCs, missões, nomes de distritos) mora em `assets/data`, nunca no código.

## Premissa

Uma metrópole vertical sob chuva constante, onde magia antiga e tecnologia sintética disputam o mesmo espaço. Humanos, elfos, anões e orcs dividem as ruas com androides, robôs e IAs holográficas.

## Lore

Cânone completo em `assets/data/lore.json` (fonte única; o jogo mostra as entradas na aba **CRÔNICAS** do glossário, tecla G no inventário).

- **Os dois mundos**: **Vértice**, planeta-cidade tecnológico de megacorporações, IAs e sintéticos (ano 2219), e **Eldoria**, reino arcano de florestas, forjas anãs, clãs orcs e dragões (Era das Sete Luas).
- **A Convergência**: há 42 anos, numa única noite, centenas de portais se abriram e fundiram os dois mundos no **Nexo**, a metrópole do jogo. Desde então chove sem parar e o sol não aparece; os portais de vórtice das ruas são as cicatrizes daquela noite. Vértice culpa o Projeto Limiar (acelerador dimensional sob o Centro Neon); Eldoria lembra o Rito das Sete Luas dos arquimagos élficos. Qual causou qual fica para a campanha (#12).
- **Linha do tempo**: Era dos Dragões termina (-300), primeira IA livre (-40), Projeto Limiar e alinhamento das luas (-12), Convergência (0), Anos de Cinza (1), Pacto do Nexo e Conselho Neon (7), reatores de cristal do Clã da Forja (15), Despertar Sintético (23), IAs em luz sólida (31), Horda Ferrugem (36) e o presente (42): os portais voltam a pulsar.
- **Raças**: humanos vêm dos dois mundos; elfos, anões e orcs de Eldoria; androides e robôs de Vértice (a mana lhes deu consciência); IAs holográficas são híbridas (mente de Vértice, corpo de magia).
- **Facções**: Conselho Neon e União Sintética do lado tecnológico; Círculo Élfico e Clã da Forja do lado arcano; Horda Ferrugem, Rede, Cidadãos e Criaturas são híbridos.
- **Distritos**: Centro Neon é o que sobrou de Vértice, o Bosque Sintético é a última floresta de Eldoria, a Zona Industrial é a mistura dos dois.
- **Dragões**: os grandes dragões sumiram na Convergência; os dragões rubros de montaria são uma linhagem menor. Rumor: ficaram presos entre os mundos.

Campos `misterio` do `lore.json` são notas para quem escreve a campanha e nunca aparecem no jogo.

![Crônicas no glossário](prints/glossario_cronicas.png)

## Pilares

1. Cidade viva: distritos com identidade visual forte, NPCs com rotina e opinião.
2. Raça importa: atributos, proporções do corpo e relações de facção mudam como o mundo reage.
3. Pronto para crescer: tudo que é conteúdo vem de dados; a simulação já é separada para virar servidor.

## Raças (MVP)

| Raça | Tipo | Traço |
|------|------|-------|
| Humano | orgânico | equilibrado |
| Elfo | orgânico | ágil, afinidade com magia |
| Anão | orgânico | robusto, afinidade com tecnologia |
| Orc | orgânico | força bruta |
| Androide | sintético | tecnologia e precisão |
| Robô | sintético | resistência industrial |
| IA holográfica | sintético | intelecto, corpo de luz |

Valores exatos em `assets/data/racas.json`.

Cada raça tem também a sua lista de classes, em `assets/data/classes.json`: ver [classes.md](classes.md).

## Distritos (MVP)

A cidade é gerada por seed (`assets/data/mundo.json`): uma grade de 7x7 quarteirões de 48 m separados por ruas de asfalto de 12 m (pista central, faixa de estacionamento e calçada de 4 m). Os distritos ocupam faixas de oeste para leste com bordas irregulares; nos quarteirões da divisa a calçada mistura os props do vizinho (árvores do bosque invadem o centro, por exemplo). Além dos limites, um anel de arranha-céus forma o horizonte que some na neblina. Noite eterna, chuva constante, asfalto molhado refletindo o neon.

| Distrito | Identidade visual | Prédios | Rua e props | Neon |
|----------|-------------------|---------|-------------|------|
| Centro Neon (meio) | arranha-céus e prédios de tijolo, letreiros horizontais e verticais em quase toda fachada | Kenney skyscrapers e comerciais, Quaternius downtown | postes duplos, semáforos, faixas de pedestre, bancos, hidrantes, terminais, táxis e carros futuristas | rosa, ciano, amarelo, roxo, vermelho, verde |
| Zona Industrial (oeste) | galpões com pátios de contêineres empilhados, tanques, chaminés e caixas d'água; luz de sódio laranja | Kenney industriais, módulos sci-fi KayKit | postes curvos, barris, cones, barreiras, caminhões e vans | laranja, amarelo, vermelho, verde |
| Bosque Sintético (leste) | parques de grama com árvores de tom bioluminescente, trilhas de pedra musgosa, postes de luz ciano | estruturas sci-fi pequenas (casas de chá, santuários) | postes bioluminescentes, samambaias, cogumelos, pedras, arbustos floridos | verde-água, ciano, lima, lilás |

Nomes, descrições, cores, modelos, densidades, alturas e os textos dos letreiros ficam em `assets/data/distritos.json`; escala e caixa de cada modelo em `assets/data/modelos_cidade.json`.

![Centro Neon](prints/cidade_centro.png)
![Rua do centro](prints/cidade_rua.png)
![Zona Industrial](prints/cidade_industrial.png)
![Bosque Sintético](prints/cidade_bosque.png)

## Controles

| Ação | Tecla | Gamepad |
|------|-------|---------|
| Mover | W A S D (relativo à câmera) | analógico esquerdo |
| Correr | Shift | analógico esquerdo (clique) ou LB |
| Agachar (segurar) | Ctrl | B / círculo |
| Pular | Espaço | A |
| Câmera | mouse | analógico direito |
| Zoom | roda do mouse | |
| Soltar o cursor | Alt (segurar) | |
| Interagir | E | |
| Habilidades equipadas | 1 a 4 | |
| Árvore de habilidades | K | |
| Mapa | M | |
| Pausa | Esc | |
| Mostrar FPS | F3 | |

## Telas e interface

Fluxo: Menu principal → Criação de personagem → Jogo ↔ Pausa; Menu → Continuar → Jogo. Opções abre por cima do menu ou da pausa. Visual neon (ciano, magenta e violeta) com cantos chanfrados, brilho e scanlines; todo texto em português.

- **Menu principal**: título WarlockIron com aberração cromática e glitch, a cidade ao fundo com câmera orbitando o ponto inicial. Continuar fica desabilitado sem save e mostra nome, raça, distrito e data do save.
- **Opções**: volume geral, sensibilidade do mouse, tela cheia e FPS; valem na hora e ficam em `config.json`.
- **Criação de personagem**: nome (2 a 16 letras, acentos aceitos, padrão "Viajante"), lista das 7 raças, prévia 3D iluminada num pedestal (arrastar gira), descrição, facção, barras dos 6 atributos e ficha derivada (vida, energia, velocidade, impulso do pulo).
- **HUD**: nome e raça, barras de vida e energia com valores, minimapa que gira com a câmera (quarteirões na cor do distrito, ruas, NPCs, seta do jogador), nome do distrito e faixa "Entrando em <distrito>" ao mudar, prompt "E Falar com <NPC>" e dicas de teclas que somem depois de alguns segundos.
- **Mapa**: M abre o mapa do mundo atual inteiro (norte para cima), com a sigla dos distritos e dos prédios em que dá para entrar (o nome inteiro aparece com o mouse em cima), jogador, pessoas e mobs, baú, portais descobertos, fendas e objetivo da missão; o jogo fica parado. M ou Esc fecha.
- **Pausa**: jogo desfocado e escurecido, Continuar, Salvar jogo (confirma com "Jogo salvo às HH:MM"), Opções, Menu principal e Sair.
- **Save**: um slot, em `%APPDATA%/WarlockIron/save.json`; salva ao pedir, ao voltar ao menu e ao fechar. Continuar regenera a cidade com a seed do save.

## Jogabilidade em terceira pessoa

- **Movimento**: WASD gira com a câmera; o corpo vira suavemente para a direção do movimento (10 rad/s). Arranque em ~0,2 s e frenagem um pouco mais rápida, para responder bem sem parecer "deslizar". Velocidade e pulo vêm da raça e dos atributos (agilidade); correr multiplica por 1,8 e gasta energia, que regenera andando ou parado.
- **Pulo**: ~0,85 m de altura para um humano, ~0,55 s no ar, pouco controle no ar.
- **Câmera**: orbital com o mouse, pitch limitado, zoom suave de 1,6 m a 10 m, foco na altura do ombro e amortecimento (mais suave no eixo vertical, para o pulo não sacudir a tela). Quando um prédio fica entre a câmera e o jogador, ela se aproxima na hora e volta devagar.
- **Colisão**: o personagem desliza ao longo das paredes dos prédios.
- **Personagens**: um modelo por raça com altura normalizada por `corpo.altura`. Humano (base masculina), elfo (patrulheiro), anão (bárbaro baixo e largo), orc (o mesmo bárbaro, maior e com tinta verde), androide, robô (quatro patas) e IA holográfica (ciano translúcido, scanlines e cintilação). Animações parado/andar/correr/pular com transição suave e velocidade proporcional ao deslocamento. O mapeamento fica em `assets/data/racas.json` (`modelo`, `visual`, `tinta`, `anim`).

## NPCs e diálogo

Cada raça tem ao menos dois NPCs espalhados pelos três distritos (lista em `assets/data/npcs.json`, falas em `assets/data/dialogos/`).

- **Comportamentos**: `parado` (fica no lugar e volta à direção de descanso), `vagando` (escolhe pontos dentro de um raio da origem, anda devagar e espera), `patrulha` (rota de pontos em loop ou vai-e-volta). Se ficar preso numa parede por 1,5 s, desiste do ponto e escolhe outro.
- **Olhar para o jogador**: funciona em qualquer comportamento. Quando o jogador chega a menos de `distancia_olhar` metros, o NPC para e vira suavemente para ele.
- **A facção importa**: a atitude da facção do NPC em relação à do jogador (`faccoes.json`) muda tudo. Amigável cumprimenta com o nome do jogador e mostra o nome em verde. Neutro olha e comenta. Hostil não dá atenção (segue a rotina), só resmunga, aparece em vermelho e abre o diálogo alternativo (`dialogo_hostil` ou uma entrada com condição `atitude: hostil`).
- **Reputação**: além da relação entre facções, o jogador tem um valor próprio com cada uma (-100 a 100, em faixas), que muda com escolhas de diálogo e missões e abre conversas, missões e áreas. A escolha de lado do Ato II é a que mais pesa.
- **Interação**: o NPC mais próximo até 2,5 m, à frente do jogador, mostra "[E] Falar com <nome>". Durante o diálogo o jogador fica travado e o NPC para e o encara.
- **Diálogo**: texto com efeito de digitação (E, Espaço, Enter ou clique pulam), opções numeradas (1-9, setas + Enter ou mouse) e Esc para sair. O cabeçalho mostra nome, raça e atitude. As opções podem depender da raça do jogador, da atitude e de flags, e podem mudar a relação entre facções ou definir flags (base para missões).
- **Desempenho**: personagens a mais de 45 m da câmera não animam nem são desenhados (o skinning é na CPU).

## Identidade: cyberpunk + magia

A cidade é neon e chuva, mas a magia é parte da infraestrutura: runas holográficas giram no asfalto dos cruzamentos e das praças, glifos flutuam ao lado dos letreiros e nas fachadas, cristais pairam acima das calçadas e portais de vórtice (roxo, dourado e ciano) cortam a rua. O Bosque Sintético é o distrito mais mágico (mais cristais e portais, vagalumes arcanos); a Zona Industrial é a mais discreta. O céu tem tons de roxo profundo, faixa dourada no horizonte e uma aurora mágica sutil.

- NPCs de magia (elfos, IAs holográficas e qualquer NPC com `"aura": "arcana"`) têm aura: círculo de runas pequeno no chão, glifos orbitando e motes de luz.
- Abrir um diálogo (tecla E) conjura um círculo de runas no chão do NPC e um surto de partículas; ao fechar, o círculo some em fade.
- Tudo é configurado em `assets/data/arcano.json` (densidades e cores por distrito, aura, aurora, alcance de culling).

## Eldoria: o segundo mundo

Os portais do Nexo atravessam para Eldoria (E perto do anel). É um mapa noturno de sete luas, sem ruas: clareira de chegada com o portal-âncora, floresta ancestral, a Fortaleza de Pedrafunda em terraços, a estepe do clã orc e ruínas élficas. Tem mobs e NPCs próprios (anão, elfa e orc) e o portal de volta leva ao mesmo ponto do Nexo. Tudo vem de `mundos.json` e `eldoria.json`.

Os portais têm estado (estável, instável ou selado) e se descobrem ao chegar perto. Com portais descobertos, E num portal estável abre a lista de destinos (viagem rápida, gasta energia); o instável treme e só atravessa para o mundo ligado; o selado não atravessa. Dados em `portais.json`.

## Nível e XP

Regras em `assets/data/progressao.json`; lógica em `src/backend/progression/` (testada em `tests/test_progression.cpp`). A campanha e as missões usam estas regras.

**Curva.** XP para ir do nível n ao n+1 = `150 × n^1,5`, arredondado para múltiplo de 10. Nível máximo 30. O XP mostrado na barra é o do nível atual (zera a cada subida); a ficha mostra também o total.

**Fontes de XP**

| Fonte | Fórmula | Exemplo (nível 10) |
|-------|---------|--------------------|
| Abate de mob | `(20 + 8 × nível do mob) × multiplicador` | mob nível 10: 100 XP |
| Missão principal | `300 + 60 × nível do jogador` | 900 XP |
| Missão secundária | `120 + 25 × nível do jogador` | 370 XP |
| Descobrir distrito | `150 + 10 × nível do jogador` (uma vez por distrito; o inicial não conta) | 250 XP |
| Descobrir local | `40 + 4 × nível do jogador` | 80 XP |

Multiplicador do abate pela diferença (mob − jogador): +10% por nível acima (teto 150%), −15% por nível abaixo (piso 10%), e 0 XP com 8 ou mais níveis abaixo (mob "cinza"). Combate e mobs chamam `Game::grantXp(data_.progressao.xpAbate(nivelMob, nivelJogador), nome)`.

**A cada nível**
- +8 de vida máxima e +5 de energia máxima, com vida e energia cheias na subida.
- +1 ponto de atributo, distribuído na tela de personagem (tecla **C**, mouse no **+** ou teclas 1 a 6).
- Ganho racial automático: a cada 2 níveis a raça ganha +1 no próximo atributo do seu ciclo (ex.: elfo magia, agilidade, intelecto...; anão vigor, tecnologia, força...).
- Desbloqueios nos níveis 2, 4, 6, 8, 10, 12, 15, 18, 20 e 25 (habilidades, implementadas na issue de habilidades) e o título "Lenda de Ferro" no 30.

**Tempo do nível 1 ao 30.** Ritmo médio assumido (em `progressao.json > viabilidade`): 2,5 abates por minuto de mobs do mesmo nível, uma missão secundária a cada 12 min e uma principal a cada 45 min. Total: **283.550 XP em cerca de 9.4 horas** de jogo. O teste `Levar do nível 1 ao máximo é viável` garante que fique entre 6 e 15 horas e que nenhum nível passe de 40 minutos.

| Nível | XP do nível | XP acumulado | XP/min | Tempo no nível | Tempo acumulado |
|-------|------------:|-------------:|-------:|---------------:|----------------:|
| 1 → 2 | 150 | 150 | 90 | 2 min | 0.0 h |
| 2 → 3 | 420 | 570 | 114 | 4 min | 0.1 h |
| 3 → 4 | 780 | 1.350 | 137 | 6 min | 0.2 h |
| 5 → 6 | 1.680 | 4.230 | 184 | 9 min | 0.5 h |
| 8 → 9 | 3.390 | 12.600 | 254 | 13 min | 1.1 h |
| 10 → 11 | 4.740 | 21.390 | 301 | 16 min | 1.6 h |
| 12 → 13 | 6.240 | 33.100 | 348 | 18 min | 2.1 h |
| 15 → 16 | 8.710 | 56.700 | 418 | 21 min | 3.1 h |
| 18 → 19 | 11.460 | 88.270 | 488 | 23 min | 4.3 h |
| 20 → 21 | 13.420 | 114.110 | 535 | 25 min | 5.1 h |
| 22 → 23 | 15.480 | 144.030 | 582 | 27 min | 6.0 h |
| 25 → 26 | 18.750 | 196.970 | 652 | 29 min | 7.4 h |
| 27 → 28 | 21.040 | 237.900 | 699 | 30 min | 8.4 h |
| 29 → 30 | 23.430 | 283.550 | 746 | 31 min | 9.4 h |

**Interface.** Barra de XP no rodapé com o selo do nível, avisos "+XP" com o motivo, aviso grande de subida de nível (ganhos e desbloqueios) e a tela de personagem (C).

![Subida de nível](prints/nivel_subida.png)
![Tela de personagem](prints/ficha_personagem.png)

**Save.** O save passa para a versão 2 com `progressao` (nível, XP, pontos livres, pontos distribuídos e ganho racial) e `descobertas`. Saves da versão 1 carregam no nível 1, sem perder nada.

## Habilidades por raça e classe

Cada raça joga diferente: uma passiva sempre ligada e três ativas nas teclas 1 a 4, liberadas nos níveis 1, 3 e 6. Custo de energia, recarga, dano (que cresce 5% por nível), atordoamento, impulso, cura, bônus temporários (dano, redução de dano, velocidade, invulnerabilidade) e marca no alvo ficam em `assets/data/habilidades.json`. Destaques: elfo com Rajada Rúnica, anão com Armadura Reforçada, orc com Investida, androide com Análise de Alvo (alvo leva +30%), robô com Blindagem, IA holográfica com Fase de Luz (invulnerável por 2 s) e humano com Adaptação (+15% de XP).

Cada classe soma quatro ativas próprias, liberadas nos níveis 1, 4, 8 e 12. Na tela de habilidades (tecla **K**) o jogador escolhe quais quatro, entre as da raça e as da classe, ficam nas teclas. Trocar é livre e não zera a recarga.

A mesma tela é a árvore de habilidades: cada nível dá 1 ponto para evoluir as passivas da classe, em dois ramos de quatro (dano, crítico, vida, energia, defesa, custo, recarga...). No nível 30 são 29 pontos para 36 graus, então cada personagem escolhe onde se especializar; os pontos podem ser devolvidos a qualquer momento. Detalhes em [classes.md](classes.md).

| Classe | Nível 1 | Nível 4 | Nível 8 | Nível 12 |
|--------|---------|---------|---------|----------|
| Guerreiro | Corte Giratório | Postura de Ferro | Quebra-Guarda | Golpe Decisivo |
| Mago | Chama Rúnica | Véu de Mana | Nova Arcana | Chuva de Estrelas |
| Arqueiro | Tiro Perfurante | Salto do Caçador | Olho do Falcão | Saraivada |
| Hacker | Curto-Circuito | Sifão de Dados | Travar Sistemas | Overclock |
| Soldado | Rajada de Supressão | Protocolo de Combate | Granada de Fragmentação | Ataque Coordenado |
| Infiltrador | Lâmina Oculta | Camuflagem Óptica | Ponto Vital | Golpe Fantasma |
| Blindado | Impacto de Carcaça | Muralha de Aço | Campo Magnético | Colapso de Titânio |
| Artilheiro | Míssil de Ombro | Estabilizadores | Barragem | Canhão de Plasma |
| Generalista | Inferência Rápida | Autocorreção | Ajuste Dinâmico | Rede Distribuída |
| Especialista | Feixe Focado | Hiperfoco | Ataque Adversarial | Singularidade |

## Veículos

O tráfego mistura magia e tecnologia: levitadores com núcleo rúnico, motos sintéticas, táxis autônomos guiados por IA holográfica, cargueiros industriais e viaturas de facção. Tipos, lore, velocidade, cor do neon, levitação, runas, rastro e quantidade por distrito ficam em `assets/data/veiculos.json`. Os veículos circulam só dentro do próprio distrito, na mão direita, com semáforo em todos os cruzamentos. Dirigir fica fora do escopo por enquanto.

## Escopo v0.1.0

Cidade por seed com 3 distritos, personagem em terceira pessoa, NPCs de todas as raças com diálogo, criação de personagem, HUD, pausa, salvar e continuar.
