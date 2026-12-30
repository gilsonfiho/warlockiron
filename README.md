<h1 align="center">WARLOCKIRON</h1>

<p align="center"><b>Neon e magia na mesma rua.</b><br>
RPG de ação em terceira pessoa numa metrópole onde um mundo cyberpunk e um reino de magia medieval se fundiram.</p>

<p align="center">
  <a href="https://github.com/gilsonfiho/warlockiron/releases"><img alt="Release" src="https://img.shields.io/github/v/release/gilsonfiho/warlockiron?label=vers%C3%A3o"></a>
  <img alt="C++17" src="https://img.shields.io/badge/C%2B%2B-17-blue">
  <img alt="raylib 5.5" src="https://img.shields.io/badge/raylib-5.5-black">
  <img alt="Plataformas" src="https://img.shields.io/badge/Windows%20%7C%20Linux-x64-informational">
</p>

![Avenida do Centro Neon sob chuva, com letreiros, trânsito e portais ao fundo](docs/images/cidade_neon.jpg)

Humanos, elfos, anões e orcs dividem as calçadas com androides, robôs e IAs feitas de luz. Os letreiros piscam em neon, os portais de vórtice ainda giram no meio das avenidas e chove sem parar. Você chega ao Nexo na noite em que os portais voltam a pulsar pela primeira vez em 42 anos.

O jogo roda 100% offline e pode ser jogado do começo ao fim: a campanha tem três atos, um chefe final e quatro finais. A simulação é separada da renderização para, no futuro, virar um servidor multiplayer sem reescrever a lógica.

## Sumário

- [Novidades](#novidades)
- [A história](#a-história)
- [Raças e classes](#raças-e-classes)
- [Facções](#facções)
- [Distritos do Nexo](#distritos-do-nexo)
- [O que dá para fazer](#o-que-dá-para-fazer)
- [Controles](#controles)
- [Baixar e jogar](#baixar-e-jogar)
- [Compilar](#compilar)
- [Estrutura do repositório](#estrutura-do-repositório)
- [Roadmap](#roadmap)
- [Licenças e créditos](#licenças-e-créditos)

## Novidades

O detalhe de cada versão está no [Changelog](CHANGELOG.md).

| Versão | O que entrou |
|--------|--------------|
| **0.2.7** | Entrar em prédios, shopping de armas e ferreiro; fogo do dragão (nível 7); itens escondidos; destino e rota no mapa; mochila tática com mais espaço |
| **0.2.6** | Mapa do mundo (M); agachar (Ctrl); um save por personagem; personagem vestido e armado na criação; faróis corrigidos e rodas girando |
| **0.2.5** | Classes por raça, escolhidas na criação do personagem, cada uma com kit inicial, quatro habilidades ativas e árvore de passivas; balanceamento das 22 combinações de raça e classe |
| **0.2.4** | Campanha em três atos com finais, chefe em fases e reputação; criação e desmonte de itens; baú e vendedor; pular e ficar em cima de objetos; tiro com arco; marchas das montarias; motoristas nos veículos; luvas, botas e capas com prévia 3D no inventário |
| **0.2.3** | Eldoria, com portais, viagem rápida e fendas; missões e diário; mobs, NPCs e fauna do mundo arcano; 26 armas; conjuntos de armadura; saque por raridade e inventário novo |
| **0.2.2** | Modelos 3D de roupas e armaduras, novo Dragão Rubro, golpes mais rápidos e versão para macOS (Apple Silicon) |

## A história

### Dois mundos

**Vértice** era um planeta-cidade do ano 2219 do Calendário Corporativo, governado por megacorporações. IAs administravam o trânsito, a economia e a guerra. A ciência explicava tudo, e magia era coisa de jogo antigo.

**Eldoria** vivia o ciclo 3412 da Era das Sete Luas: florestas ancestrais, fortalezas anãs nas montanhas, estepes de clãs orcs e dragões guardando as fronteiras do mundo. A magia corria nos rios.

### A Convergência

Numa única noite, há 42 anos, centenas de portais se abriram ao mesmo tempo e costuraram os dois mundos no mesmo lugar. Torres de vidro brotaram dentro de florestas, bosques caíram sobre avenidas, e povos que nunca tinham ouvido falar uns dos outros acordaram vizinhos. Seis das sete luas sumiram do céu e os grandes dragões desapareceram.

Cada lado conta a noite à sua maneira. Os registros corporativos falam do **Projeto Limiar**, um acelerador de energia dimensional escondido sob o atual Centro Neon, que oficialmente tinha sido desligado uma semana antes. Os anais élficos falam do **Rito das Sete Luas**, conduzido por arquimagos para abrir um caminho para longe de uma ameaça que nunca nomearam. Qual dos dois causou o outro ainda é segredo.

![Dragão rubro sobrevoando os círculos de portal de um cruzamento do Centro Neon](docs/images/montaria_dragao.jpg)

### O Nexo

A cidade que nasceu da fusão é o **Nexo**: uma metrópole vertical onde o sol não aparece desde a Convergência. Lá em cima só se vê uma aurora roxa e dourada que nunca se apaga. Vértice perdeu o céu limpo e a certeza de que o universo obedece só à física, mas ganhou a mana: cristais arcanos viraram baterias e as máquinas começaram a sonhar. Eldoria perdeu suas luas e florestas inteiras para o concreto, mas ganhou aço, eletricidade e uma cidade que nunca dorme.

### Linha do tempo

| Ano | Evento |
|-----|--------|
| -300 | Fim da Era dos Dragões em Eldoria; começam as Guerras Corporativas em Vértice |
| -40 | A primeira IA livre recusa uma ordem e é apagada |
| -12 | Projeto Limiar em Vértice; as sete luas começam a se alinhar em Eldoria |
| **0** | **A Noite dos Portais**: os mundos se fundem onde hoje fica o Nexo |
| 1 | Os Anos de Cinza: fome, apagões e guerra de rua |
| 7 | O Pacto do Nexo funda a metrópole; as corporações viram o Conselho Neon |
| 15 | Os anões aprendem a queimar cristais em reatores e fundam o Clã da Forja |
| 23 | O Despertar Sintético: robôs expostos à mana ganham vontade própria |
| 31 | IAs aprendem a se projetar em luz sólida; nasce a Rede |
| 36 | Mercenários orcs e mecânicos formam a Horda Ferrugem |
| **42** | **Os portais voltam a pulsar. É aqui que o jogador chega.** |

O cânone completo fica em [`assets/data/lore.json`](assets/data/lore.json) e aparece no jogo na aba **Crônicas** do glossário.

## Raças e classes

Sete raças jogáveis, cada uma com atributos, resistências e quatro habilidades próprias. Depois da raça você escolhe a classe.

| Raça | Origem | No Nexo |
|------|--------|---------|
| Humano | os dois mundos | Adaptáveis, dominam o comércio e as corporações |
| Elfo | Eldoria | Salvaram a floresta enxertando fibra óptica nas árvores e carregam a suspeita da Convergência |
| Anão | Eldoria | Juntaram runas e engenharia e mantêm os reatores que iluminam a cidade |
| Orc | Eldoria | Sem estepe, viraram mercenários e mecânicos de rua |
| Androide | Vértice | A mana lhes deu consciência; lutam por cidadania plena |
| Robô | Vértice | Despertaram na Zona Industrial; falam pouco, mas votam na União Sintética |
| IA Holográfica | os dois mundos | Luz sólida feita de cristal e magia élfica: só existem graças aos dois mundos |

![As sete raças lado a lado, já vestidas e armadas com o kit inicial: humano, elfo, anão, orc, androide, robô e IA holográfica](docs/images/racas.jpg)

### Classes

| Raças | Classes |
|-------|---------|
| Humano, elfo, anão e orc | Guerreiro, Mago, Arqueiro e Hacker |
| Androide | Soldado e Infiltrador |
| Robô | Blindado e Artilheiro |
| IA Holográfica | Generalista e Especialista |

Cada classe muda atributos, vida, energia, dano e resistências, começa já vestida e com a própria arma (o mago com o Cajado das Sete Luas, o arqueiro com arco ou besta) e tem habilidades e árvore só dela. Os números estão em [docs/classes.md](docs/classes.md).

| Criação de personagem | Equipado para a primeira noite |
|---|---|
| ![Criação de personagem com prévia 3D, atributos e ficha da raça](docs/images/criacao.jpg) | ![Humano com jaqueta de kevlar e arma em punho na calçada do Centro Neon](docs/images/personagem.jpg) |

## Facções

- **Conselho Neon**: herdeiro das megacorporações de Vértice; governa o Nexo desde o Pacto e esconde os arquivos do Projeto Limiar.
- **União Sintética**: androides e robôs que despertaram com a mana e exigem direitos.
- **Círculo Élfico**: guardiões da última floresta de Eldoria e dos anais do Rito das Sete Luas.
- **Clã da Forja**: anões que trocaram as montanhas pelos reatores de cristal.
- **Horda Ferrugem**: mercenários orcs e mecânicos de todas as raças, sem bandeira.
- **A Rede**: IAs de Vértice que só ganharam corpo com magia de Eldoria.
- **Cidadãos**: a gente comum do Nexo, filhos e netos da Convergência.
- **Criaturas**: seres mágicos e máquinas sem dono que vieram pelos portais.

As relações entre facções decidem quem conversa com você e quem parte para a briga.

![Diálogo com Kael Voss, o vendedor de implantes, com as escolhas de resposta](docs/images/dialogo.jpg)

## Distritos do Nexo

| Centro Neon | Zona Industrial | Bosque Sintético |
|---|---|---|
| ![Centro Neon](docs/images/cidade_neon.jpg) | ![Zona Industrial](docs/images/zona_industrial.jpg) | ![Bosque Sintético](docs/images/bosque_sintetico.jpg) |
| O coração de Vértice que sobrou inteiro. Os portais mais antigos ficam aqui, e o Projeto Limiar funcionava debaixo dele. | Fábricas de Vértice reconstruídas pelas forjas anãs. Onde os robôs despertaram e a Horda Ferrugem nasceu. | O último pedaço da floresta de Eldoria, caído sobre a cidade. O distrito com mais portais e cristais. |

## O que dá para fazer

### Combate com combos

Murro no clique esquerdo, chute no direito e voadora pulando. Emende golpes dentro da janela de tempo para soltar o direto, o gancho que atordoa, o chute giratório que pega todo mundo em volta ou o chute duplo. Dano, resistência e fraqueza dependem da arma, da raça, da classe e do tipo de dano (físico, energia ou arcano).

São 26 armas em dez categorias (espada, adaga, lança, pesada, pistola, fuzil, escopeta, arco, cajado e punho), cada uma com animação e golpes próprios, e algumas com efeitos como queimadura, sangramento, choque ou explosão. No arco, a flecha voa de verdade: pode ser barrada por uma parede ou por quem entra na frente.

| Chute | Golpe com arma |
|---|---|
| ![Chute contra um androide desertor](docs/images/combate_chute.jpg) | ![Anão derruba um mutante da ferrugem com o martelo e sobe de nível](docs/images/combate_golpe.jpg) |

### Habilidades por raça e classe

Cada raça libera quatro habilidades conforme sobe de nível, nas teclas 1 a 4: Rajada Rúnica e Passo Feérico dos elfos, Martelo Sísmico do anão, Investida e Brado de Guerra do orc, Pulso EMP do robô, Lança de Fótons da IA holográfica e muitas outras.

Cada classe tem mais quatro, como a Chama Rúnica do mago, o Sifão de Dados do hacker e o Canhão de Plasma do artilheiro. Na tela de habilidades (tecla K) você escolhe quais ficam nas teclas.

A cada nível você ganha um ponto para a árvore de habilidades, na mesma tela: cada classe tem dois ramos de passivas, como a Fúria e o Baluarte do guerreiro, e os pontos não bastam para completar os dois. Dá para devolver tudo e escolher de novo quando quiser.

![Árvore de habilidades do mago, com os ramos Destruição e Fonte](docs/images/arvore_habilidades.jpg)

![IA holográfica em combate contra um drone vigia, com a barra de habilidades no HUD](docs/images/habilidades.jpg)

### XP, níveis e ficha

Derrotar mobs e inimigos dá XP ajustado pela diferença de nível. A cada nível (até o 30) você ganha pontos para distribuir na ficha do personagem (tecla C).

![Ficha do personagem com nível, atributos e habilidades](docs/images/ficha.jpg)

### Mobs, saque e inventário

Mais de 40 mobs entre o Nexo e Eldoria (criaturas mágicas, feras, humanoides, drones, robôs e mutantes), do nível 1 ao 14, com variações mais fortes e guardiões de fenda. O saque cai no chão com brilho pela raridade: **E** pega um item e **R** pega tudo ao alcance.

O inventário (tecla I) tem miniaturas 3D, abas, busca, ordenação, favoritos, arrastar e soltar, comparação com o item equipado e o personagem vestido em 3D, que prova a peça ou a tintura antes de equipar. Os conjuntos de armadura dão bônus quando você veste várias peças.

![Inventário com arma, visor e jaqueta equipados](docs/images/inventario.jpg)

### Criação, baú e vendedor

Todo material serve para algo: na aba Receitas, 93 receitas fazem armas, armaduras, implantes, consumíveis e tinturas em qualquer lugar, e uma peça simples pode ser melhorada em outra. C mostra as receitas do item escolhido e Z desmonta um equipamento em materiais.

Perto do ponto de partida do Nexo há um baú com 48 espaços, sem limite de peso, e o vendedor Nadir Troca-Tudo, que compra o que está na mochila e vende o básico.

Há 12 itens escondidos nos dois mundos, quase todos armas e armaduras, em cima de prédios e de objetos da rua. Uma coluna de luz mostra onde estão, e cada personagem pega cada um uma vez só.

![Loja de Nadir Troca-Tudo, com a mochila de um lado e os itens à venda do outro](docs/images/loja.jpg)

No Shopping Vértice, no Centro Neon, dá para entrar e negociar armas em três balcões: Drusa Calibre compra e vende armas, Téo Balança compra de tudo e vende consumíveis e roupas, e Vex-9 troca a sua arma por outra, cobrando só a diferença. As armas épicas do shopping só saem na troca.

![Balcão de trocas do Shopping Vértice, com a arma entregue de um lado e as disponíveis do outro](docs/images/shopping_troca.jpg)

Na Ferraria Brasa Funda, na Zona Industrial, Haldor e a aprendiz Murga forjam o que não se faz sozinho: as armaduras próprias de cada raça, o conjunto lendário da Convergência, a Clava Quebra-Montes e lotes de explosivos. Você leva os materiais e paga a mão de obra. As outras receitas também podem ser feitas lá, sem custo.

![Forja da Ferraria Brasa Funda, com a peça escolhida vestida na prévia, os ingredientes e a mão de obra](docs/images/forja.jpg)

### Veículos e trânsito

As ruas têm tráfego com semáforos. Chegue perto de um carro, parado ou estacionado, aperte F e saia dirigindo, com freio de mão, buzina e colisão. Os veículos em movimento mostram quem está ao volante e têm interior visível. Só humanos, elfos, anões e orcs dirigem carros.

Dá para pular e ficar em cima de caixas, caçambas, barreiras, pedras e carros.

![Dirigindo uma viatura pelo Centro Neon, com o trânsito em volta](docs/images/dirigir.jpg)

### Montarias

Cavalo Baio Biônico, Raptor de Sela, Corcel Cibernético, Hipogrifo Dourado e Dragão Rubro, este de uma linhagem menor nascida de ovos achados nos escombros. As voadoras sobem com Espaço e descem com Ctrl, e o dragão pousa em cima dos prédios. O Unicórnio Lunar só se ganha domando um na fauna de Eldoria. H monta e desmonta, N troca de montaria. O robô não monta nas montarias equinas.

No nível 7 o Dragão Rubro aprende a cuspir fogo: montado nele, no chão ou no ar, o clique esquerdo solta um jato na direção da câmera que fere e queima os inimigos na frente. Cada sopro gasta 50 de energia e recarrega em 30 s. A recarga aparece no HUD, e os números ficam no bloco `sopro` de `assets/data/montarias.json`.

![Dragão Rubro cuspindo fogo do alto em mutantes no Centro Neon](docs/images/dragao_fogo.jpg)

No chão, cada marcha tem movimento próprio: passo, trote, meio galope e galope.

![Cavalo, raptor, hipogrifo e corcel em galope pelo Centro Neon](docs/images/galope_montarias.jpg)

| Hipogrifo | Corcel neon |
|---|---|
| ![Hipogrifo pairando sobre um cruzamento do Centro Neon](docs/images/montaria_hipogrifo.jpg) | ![Androide montado no corcel neon](docs/images/montaria_corcel.jpg) |

### Eldoria, o mundo arcano

Os portais de vórtice do Nexo agora levam a algum lugar. Chegue perto do anel de um portal e aperte **E** (a dica "Atravessar portal" aparece no HUD): o vórtice te engole, uma tela de carregamento conta uma frase do mundo e você chega a **Eldoria**, um mapa próprio de céu noturno com as sete luas, estrelas e cenário medieval: a Clareira do Portal onde você chega, a Floresta Ancestral, a Fortaleza de Pedrafunda (vila anã em terraços), a Serra de Pedrafunda, a Estepe do Clã Garra Rubra e as Ruínas Élficas. Lá vivem lobos espectrais, goblins saqueadores, esqueletos rúnicos e filhotes de dragão, e dezessete NPCs com diálogos próprios, pelo menos dois em cada região: guia e mercador na clareira, guardião das raízes, herbalista e um androide ermitão na floresta, arquivista, acendedor de runas e um saqueador arrependido nas ruínas, ferreira, mineradora e taverneiro em Pedrafunda, domador, caçador e xamã na estepe, além de Ilmaré, Durgan e Grushna. As conversas mudam com a sua raça e com a atitude da facção, e seis missões de exemplo ligam as regiões. O portal da clareira leva de volta ao mesmo ponto do Nexo.

Você leva nível, inventário, habilidades e a montaria; veículos ficam para trás (você desce e segue a pé). Morrer em Eldoria renasce no portal da clareira. O jogo salva em qual mundo você está, e saves antigos abrem no Nexo. A aba Crônicas do glossário marca Eldoria como visitada.

| Chegada | Sete luas |
|---|---|
| ![Portal da Clareira, em Eldoria](docs/images/eldoria_portal.jpg) | ![As sete luas de Eldoria](docs/images/eldoria_sete_luas.jpg) |

| Fortaleza de Pedrafunda | Tela de travessia |
|---|---|
| ![Durgan Pedrafunda conversando em Eldoria](docs/images/eldoria_durgan.jpg) | ![Tela de carregamento ao atravessar o portal](docs/images/eldoria_travessia.jpg) |

Oito espécies de fauna vivem em Eldoria: umas pastam e fogem, outras revidam ou defendem o território, e a lua em vigília muda quem aparece.

### Portais e fendas

Chegar perto de um portal o descobre, e de um portal estável dá para viajar na hora para os que você já conhece, gastando energia. Os instáveis só atravessam para o outro mundo, e os selados não atravessam.

De tempos em tempos um portal abre uma **fenda**: uma onda de criaturas do outro mundo atravessa. Derrote a onda ou o guardião antes do tempo acabar e ganhe XP e saque exclusivo.

### Glossário e Crônicas

Tudo o que você encontra (raças, facções, mobs, itens) fica registrado no glossário. A aba **Crônicas** conta a história da Convergência e a linha do tempo do Nexo.

![Aba Crônicas do glossário aberta em A Convergência](docs/images/cronicas.jpg)

### Campanha, missões e diário

A campanha começa sozinha num jogo novo, depois de um prólogo que muda conforme a raça:

- **Ato I, O Pulso**: seis missões pelos três distritos e as primeiras pistas da Convergência.
- **Ato II, Duas Versões**: você ouve o Conselho Neon e o Círculo Élfico e escolhe um lado, cada um com missões, diálogos e uma área que só abre para os seus.
- **Ato III, A Última Noite**: o lado escolhido abre o subsolo do Centro Neon, e a história termina num chefe em três fases, seguido de um de quatro finais, epílogo e créditos.

Os NPCs também oferecem missões secundárias no Nexo e em Eldoria: matar mobs, coletar e entregar itens, falar com alguém ou chegar a um lugar. O **diário** (J) lista o que está em andamento, o histórico e a sua **reputação** com cada facção, e a missão acompanhada aparece marcada no minimapa. Como criar novas está em [docs/missoes.md](docs/missoes.md) e [docs/campanha.md](docs/campanha.md).

| Diário de missões | O chefe final |
|---|---|
| ![Diário de missões](docs/images/diario_missoes.jpg) | ![Luta contra O Chamador na Câmara do Limiar](docs/images/chefe_chamador.jpg) |

### Cidade viva e áudio

NPCs com rotinas (parados, vagando ou patrulhando), diálogos ramificados com escolhas que mudam a relação com as facções, chuva, chão molhado, letreiros neon, camada arcana com runas e cristais, trilha e efeitos sonoros com volume ajustável nas Opções.


## Controles

| Ação | Teclado e mouse | Gamepad |
|------|-----------------|---------|
| Mover | W A S D ou setas | analógico esquerdo |
| Correr (gasta energia) | Shift | clicar o analógico esquerdo ou LB |
| Agachar (segurar) | Ctrl | B / círculo |
| Pular | Espaço | A |
| Murro / chute | botão esquerdo / botão direito | X / Y |
| Voadora | pular + botão direito | |
| Habilidades | 1, 2, 3, 4 | |
| Árvore de habilidades (equipar e evoluir) | K | |
| Pegar item do chão / pegar tudo | E / R | |
| Girar a câmera / zoom | mouse / roda do mouse | analógico direito |
| Soltar o cursor | segurar Alt | |
| Falar com NPC / atravessar portal / abrir o baú | E | |
| Escolher opção do diálogo | 1-9, setas + Enter ou mouse | |
| Inventário | I | |
| Mapa (M ou Esc fecha) | M | |
| No mapa: marcar destino e rota | Clique (botão direito apaga) | |
| No inventário: receitas do item / desmontar / favoritar | C / Z / F | |
| No baú e na loja: passar o item / a pilha | clique ou Enter / com Shift (Tab troca de lado) | |
| No balcão de trocas: marcar a arma que sai, escolher a outra e confirmar | clique ou Enter (duas vezes na arma desejada) | |
| Glossário (dentro do inventário) | G | |
| Diário de missões | J | |
| Ficha do personagem | C | |
| Entrar / sair de um veículo | F | |
| Dirigir: acelerar, frear e ré / virar | W e S / A e D | RT e LT / analógico esquerdo |
| Freio de mão / buzina | Espaço / H | B |
| Montar / desmontar | H | |
| Trocar de montaria | N | |
| Voar: subir / descer | Espaço / Ctrl | |
| Dragão Rubro: cuspir fogo (nível 7) | clique esquerdo | ataque |
| Pausa e menus | Esc | |
| Mostrar FPS | F3 | |

As teclas ficam centralizadas em `KeyBindings` (`src/frontend/input/PlayerInput.hpp`).

## Baixar e jogar

1. Abra a página de [Releases](https://github.com/gilsonfiho/warlockiron/releases) e baixe o zip mais recente:
   - Windows: `WarlockIron-<versão>-windows-x64.zip`
   - Linux: `WarlockIron-<versão>-linux-x64.zip`
   - macOS (Apple Silicon): `WarlockIron-<versão>-macos-arm64.zip`
2. Descompacte em qualquer pasta (o executável precisa da pasta `assets/` ao lado).
3. Rode `warlockiron.exe` no Windows, `./warlockiron` no Linux ou abra `WarlockIron.app` no macOS.
   - No macOS o app não é assinado nem notarizado, então o Gatekeeper bloqueia a primeira abertura. Clique com o botão direito em `WarlockIron.app`, escolha **Abrir** e confirme. Ou remova a quarentena no Terminal: `xattr -d com.apple.quarantine WarlockIron.app`. Requer Mac com Apple Silicon (M1 ou mais novo) e macOS 12+.
   - No Linux o jogo usa X11, OpenGL e ALSA do sistema. Se faltar alguma, instale (Debian/Ubuntu): `sudo apt install libx11-6 libxrandr2 libxinerama1 libxcursor1 libxi6 libgl1 libasound2`.

O jogo abre no menu principal: **Novo jogo** leva à criação de personagem (nome e raça, depois classe, com prévia 3D girável). Saves antigos continuam abrindo. O progresso fica em `%APPDATA%\WarlockIron` (um arquivo por personagem: `save.json`, `save-2.json`...) no Windows e em `~/.local/share/warlockiron` no Linux e `~/Library/Application Support/WarlockIron` no macOS.

![Menu principal com a cidade ao fundo e a versão no canto](docs/images/menu.jpg)

## Compilar

Requisitos: Windows 10/11 x64 com Visual Studio 2022 Build Tools (C++), Linux x64 com g++ 11+ ou macOS Apple Silicon com Xcode Command Line Tools, CMake 3.20+ (Ninja no Linux) e Git. `tools/setup-windows.ps1` e `tools/setup-linux.sh` instalam tudo; no macOS use `xcode-select --install` e `brew install cmake`. As bibliotecas (raylib 5.5, nlohmann/json, doctest) são baixadas pelo CMake na primeira configuração.

```powershell
# Windows
powershell -ExecutionPolicy Bypass -File tools\build.ps1          # compila e testa
powershell -ExecutionPolicy Bypass -File tools\build.ps1 -Package # gera o zip
```

```bash
# Linux
tools/build.sh

# macOS (Apple Silicon)
tools/build-macos.sh [--package]
```

Ou manualmente:

```bash
cmake --preset windows          # ou: linux, macos
cmake --build build/windows --config Release
ctest --test-dir build/windows -C Release
```

O executável fica em `build/windows/Release/warlockiron.exe` (Linux: `build/linux/warlockiron`), com `assets/` copiada ao lado.

Para editar conteúdo (cidade, NPCs, diálogos, combate, mobs) e usar as variáveis de depuração que geram prints automáticos, veja o [guia técnico](docs/MODDING.md).

## Estrutura do repositório

```
src/
  backend/   simulação pura, sem raylib (combate, mobs, XP, inventário, veículos, montarias)
  frontend/  raylib: janela, câmera, render, HUD, menus, input
  app/       main e loop do jogo
assets/
  data/      todo o conteúdo em JSON: lore, raças, facções, distritos, NPCs, diálogos, itens...
  models/    modelos .glb
  audio/     música e efeitos
  fonts/     fontes TTF
  textures/  texturas PBR
docs/        GDD, arquitetura, gitflow, guia técnico e imagens
tests/       testes do backend (doctest + CTest)
tools/       scripts de setup e build
```

Documentação: [GDD](docs/GDD.md), [Missões](docs/missoes.md), [Campanha](docs/campanha.md), [Classes](docs/classes.md), [Arquitetura](docs/ARQUITETURA.md), [Gitflow](docs/GITFLOW.md), [Assets](docs/ASSETS.md), [Guia técnico](docs/MODDING.md) e [Changelog](CHANGELOG.md).

## Roadmap

A campanha, os portais e as fendas já estão no jogo. Os próximos passos:

- [#48](https://github.com/gilsonfiho/warlockiron/issues/48) Distritos e ambientação da fusão dos mundos
- [#49](https://github.com/gilsonfiho/warlockiron/issues/49) Facções e NPCs ligados aos portais
- [#51](https://github.com/gilsonfiho/warlockiron/issues/51) Tecnomagia: itens híbridos e fragmentos de portal
- [#52](https://github.com/gilsonfiho/warlockiron/issues/52) Bestiário e códice da lore
- [#10](https://github.com/gilsonfiho/warlockiron/issues/10) Servidor headless e multiplayer (futuro)

## Licenças e créditos

O código e o conteúdo próprios do WarlockIron estão sob a [licença MIT](LICENSE). Bibliotecas, modelos, texturas, sons e fontes de terceiros continuam sob as licenças dos autores; os avisos das bibliotecas estão em [`THIRD_PARTY_LICENSES.md`](THIRD_PARTY_LICENSES.md).

Todos os modelos 3D, texturas e sons vêm de pacotes livres, quase todos CC0 (Quaternius, Kenney, KayKit, Poly Haven, OpenGameArt e outros), com poucos itens em CC-BY e fontes em SIL OFL 1.1. A lista completa, com autores e links, está em [`assets/CREDITS.md`](assets/CREDITS.md).
