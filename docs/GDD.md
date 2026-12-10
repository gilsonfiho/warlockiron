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

1. Centro Neon: arranha-céus, letreiros, comércio.
2. Zona Industrial: fábricas e oficinas dos robôs.
3. Bosque Sintético: árvores bioluminescentes dos elfos.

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

## Jogabilidade em terceira pessoa

- **Movimento**: WASD gira com a câmera; o corpo vira suavemente para a direção do movimento (10 rad/s). Arranque em ~0,2 s e frenagem um pouco mais rápida, para responder bem sem parecer "deslizar". Velocidade e pulo vêm da raça e dos atributos (agilidade); correr multiplica por 1,8 e gasta energia, que regenera andando ou parado.
- **Pulo**: ~0,85 m de altura para um humano, ~0,55 s no ar, pouco controle no ar.
- **Câmera**: orbital com o mouse, pitch limitado, zoom suave de 1,6 m a 10 m, foco na altura do ombro e amortecimento (mais suave no eixo vertical, para o pulo não sacudir a tela). Quando um prédio fica entre a câmera e o jogador, ela se aproxima na hora e volta devagar.
- **Colisão**: o personagem desliza ao longo das paredes dos prédios.
- **Personagens**: um modelo por raça com altura normalizada por `corpo.altura`. Humano (base masculina), elfo (patrulheiro), anão (bárbaro baixo e largo), orc (o mesmo bárbaro, maior e com tinta verde), androide, robô (quatro patas) e IA holográfica (ciano translúcido, scanlines e cintilação). Animações parado/andar/correr/pular com transição suave e velocidade proporcional ao deslocamento. O mapeamento fica em `assets/data/racas.json` (`modelo`, `visual`, `tinta`, `anim`).

## Escopo v0.1.0

Cidade por seed com 3 distritos, personagem em terceira pessoa, NPCs de todas as raças com diálogo, criação de personagem, HUD, pausa, salvar e continuar.
