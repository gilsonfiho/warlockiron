# WarlockIron: Documento de Game Design

Documento vivo. Conteúdo narrativo (falas, NPCs, missões, nomes de distritos) mora em `assets/data`, nunca no código.

## Premissa

Uma metrópole vertical sob chuva constante, onde magia antiga e tecnologia sintética disputam o mesmo espaço. Humanos, elfos, anões e orcs dividem as ruas com androides, robôs e IAs holográficas.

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
| Pular | Espaço | A |
| Câmera | mouse | analógico direito |
| Zoom | roda do mouse | |
| Soltar o cursor | Alt (segurar) | |
| Interagir | E | |
| Pausa | Esc | |
| Mostrar FPS | F3 | |

## Telas e interface

Fluxo: Menu principal → Criação de personagem → Jogo ↔ Pausa; Menu → Continuar → Jogo. Opções abre por cima do menu ou da pausa. Visual neon (ciano, magenta e violeta) com cantos chanfrados, brilho e scanlines; todo texto em português.

- **Menu principal**: título WarlockIron com aberração cromática e glitch, a cidade ao fundo com câmera orbitando o ponto inicial. Continuar fica desabilitado sem save e mostra nome, raça, distrito e data do save.
- **Opções**: volume geral, sensibilidade do mouse, tela cheia e FPS; valem na hora e ficam em `config.json`.
- **Criação de personagem**: nome (2 a 16 letras, acentos aceitos, padrão "Viajante"), lista das 7 raças, prévia 3D iluminada num pedestal (arrastar gira), descrição, facção, barras dos 6 atributos e ficha derivada (vida, energia, velocidade, impulso do pulo).
- **HUD**: nome e raça, barras de vida e energia com valores, minimapa que gira com a câmera (quarteirões na cor do distrito, ruas, NPCs, seta do jogador), nome do distrito e faixa "Entrando em <distrito>" ao mudar, prompt "E Falar com <NPC>" e dicas de teclas que somem depois de alguns segundos.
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
- **Interação**: o NPC mais próximo até 2,5 m, à frente do jogador, mostra "[E] Falar com <nome>". Durante o diálogo o jogador fica travado e o NPC para e o encara.
- **Diálogo**: texto com efeito de digitação (E, Espaço, Enter ou clique pulam), opções numeradas (1-9, setas + Enter ou mouse) e Esc para sair. O cabeçalho mostra nome, raça e atitude. As opções podem depender da raça do jogador, da atitude e de flags, e podem mudar a relação entre facções ou definir flags (base para missões).
- **Desempenho**: personagens a mais de 45 m da câmera não animam nem são desenhados (o skinning é na CPU).

## Identidade: cyberpunk + magia

A cidade é neon e chuva, mas a magia é parte da infraestrutura: runas holográficas giram no asfalto dos cruzamentos e das praças, glifos flutuam ao lado dos letreiros e nas fachadas, cristais pairam acima das calçadas e portais de vórtice (roxo, dourado e ciano) cortam a rua. O Bosque Sintético é o distrito mais mágico (mais cristais e portais, vagalumes arcanos); a Zona Industrial é a mais discreta. O céu tem tons de roxo profundo, faixa dourada no horizonte e uma aurora mágica sutil.

- NPCs de magia (elfos, IAs holográficas e qualquer NPC com `"aura": "arcana"`) têm aura: círculo de runas pequeno no chão, glifos orbitando e motes de luz.
- Abrir um diálogo (tecla E) conjura um círculo de runas no chão do NPC e um surto de partículas; ao fechar, o círculo some em fade.
- Tudo é configurado em `assets/data/arcano.json` (densidades e cores por distrito, aura, aurora, alcance de culling).

## Escopo v0.1.0

Cidade por seed com 3 distritos, personagem em terceira pessoa, NPCs de todas as raças com diálogo, criação de personagem, HUD, pausa, salvar e continuar.
