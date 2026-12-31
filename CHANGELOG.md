# Changelog

## [Não lançado]

## [0.2.7] - 2026-12-30

Prédios em que dá para entrar, shopping, ferreiro, sopro de fogo do dragão, itens escondidos, rota no mapa e correção da mochila tática.

### Adicionado
- Prédios em que dá para entrar (#180): o Shopping Vértice e a Ferraria Brasa Funda têm porta (tecla E), sala própria com móveis, luz, colisão e câmera que não atravessa parede, e aparecem no mapa. Salvar lá dentro volta para o mesmo lugar.
- Destino no mapa (#190): no mapa (M), um clique marca o ponto e o jogo traça a rota até ele pelo meio das ruas, com curvas em ângulo reto, desviando de prédios e objetos, no mapa e no minimapa, com a distância em metros. Clicar num lugar com sigla leva à porta dele, o botão direito apaga e a marca some ao chegar. Cada mundo guarda o seu destino no save.
- A Mochila Tática vestida dá +8 espaços no inventário (#189). Para tirá-la, o conteúdo precisa caber sem ela. O campo `espacos` do item vale para qualquer mochila nova nos dados.
- Ferreiro na Ferraria Brasa Funda (#182): Haldor, na bigorna, e Murga, no balcão, forjam armas, armaduras e itens com os materiais do jogador. São 37 receitas só deles, com mão de obra em créditos: as armaduras próprias de cada raça, o conjunto da Convergência, a Espada de Sucata, a Clava Quebra-Montes e lotes de explosivos. As 93 receitas de sempre também funcionam lá, sem custo. A lista abre pelas peças que a sua raça veste, e o inventário e o glossário mostram quais só o ferreiro faz.
- Shopping Vértice com gente (#181): Drusa Calibre compra e vende armas, Téo Balança compra de tudo e vende consumíveis, roupas e tinturas, e Vex-9 troca armas: a sua abate três quartos do valor e você paga a diferença. Três armas épicas só saem na troca. Dois clientes também conversam, e a loja passou a mostrar dano, DPS e requisitos que faltam. Cada NPC tem o seu estoque em `assets/data/loja.json`.
- Sopro de fogo do Dragão Rubro (#178): a partir do nível 7, montado nele, o clique esquerdo solta um jato de fogo que fere e queima os inimigos na frente, no chão ou voando. O dragão recua o pescoço, abre as asas e a boca, e o chão atingido fica em chamas. Cada sopro gasta 50 de energia e recarrega em 30 s. O HUD mostra a tecla e a recarga, e um aviso aparece ao liberar. Números no bloco `sopro` de `assets/data/montarias.json`.
- Itens escondidos pelo mapa (#179): 7 no Nexo e 5 em Eldoria, quase todos armas e armaduras, em cima de prédios (com montaria voadora) ou de objetos baixos da rua (pulando). Uma coluna de luz denuncia cada um, que também aparece no minimapa e no mapa a menos de 45 m. Cada personagem pega cada item uma vez só. Lugares e itens em `assets/data/coletaveis.json`.

### Corrigido
- Mochila Tática (#189): as alças passavam na frente do rosto e ficavam soltas; agora assentam nos ombros, no peito e no flanco, a bolsa encosta nas costas e perdeu a grade de riscos.
- O aviso de item pego do chão dizia "Item coletado derrotado"; agora diz só "Item coletado".

## [0.2.6] - 2026-12-29

Mapa do mundo, agachar, personagens salvos em separado, visual por raça e classe e melhorias nos veículos.

### Adicionado
- Agachar segurando Ctrl (#168), para todas as raças: anda à metade da velocidade, não corre e a câmera baixa junto. Pular levanta. Nas montarias voadoras o Ctrl continua descendo.
- Mapa do mundo na tecla M, com distritos, jogador, pessoas e mobs, baú, portais e objetivo (#169).
- Rodas dos veículos em movimento (#167): giram conforme a velocidade e o sentido, e as da frente esterçam nas curvas, no veículo do jogador e no trânsito. Quem flutua não rola as rodas.

### Alterado
- Criação de personagem: o personagem do pedestal aparece vestido e armado como vai começar o jogo, conforme a raça e a classe escolhidas, e a diferença de altura entre as raças fica visível. O robô agora cabe inteiro entre os painéis.

### Corrigido
- Novo jogo não grava mais por cima do personagem salvo (#165): cada personagem tem o seu arquivo (`save.json`, `save-2.json`...) e, com mais de um, Continuar mostra a lista para escolher.
- Luzes dos veículos (#166): faróis e lanternas acendem nas lentes do próprio modelo, com brilho suave, no lugar das bolas soltas fora da lataria; a luz sob o carro perdeu as bordas retas e some aos poucos no asfalto; e as linhas azuis que flutuavam em volta do Levitador Rúnico saíram do modelo. Vale para todos os veículos.

## [0.2.5] - 2026-12-24

Classes por raça, com kit inicial, habilidades próprias e árvore de passivas, faróis novos e correções nos modelos das criaturas.

### Adicionado
- Itens iniciais por classe (#147): cada raça e classe começa com o seu kit (`kit_inicial` em `assets/data/classes.json`), já vestido e com a arma na mão. Magos começam com o Cajado das Sete Luas, que passa a exigir magia 5 (antes 6) para o anão mago poder usá-lo.
- Base de classes (#143): cada raça tem a sua lista de classes em `assets/data/classes.json`, com ajustes de atributos, vida, energia, velocidade, dano, resistências e crescimento por nível aplicados na ficha e no combate. O save (versão 7) guarda raça e classe, e saves antigos abrem com a classe padrão da raça, sem perder progresso. Formato em `docs/classes.md`.
- Classes das máquinas (#145): Soldado e Infiltrador (androide), Blindado e Artilheiro (robô), Generalista e Especialista (IA holográfica) ganharam números próprios na ficha e no combate.
- Classes dos humanoides (#144): Guerreiro, Mago, Arqueiro e Hacker ganharam números próprios na ficha e no combate para humano, elfo, anão e orc. A resistência da classe também vale contra os efeitos de arma.
- Escolha de classe (#146): a criação de personagem passa a ter dois passos, raça e depois classe, mostrando só as classes da raça com descrição e ficha. Quem continua um save que ainda está na classe padrão escolhe a classe uma vez antes de entrar no jogo.
- Habilidades por classe (#148): cada uma das 10 classes ganhou quatro habilidades ativas, liberadas nos níveis 1, 4, 8 e 12 (`assets/data/habilidades.json`). A tela de habilidades (tecla K) mostra as da classe e as da raça e equipa qualquer uma nas teclas 1 a 4; a escolha vai no save. As habilidades agora podem deixar os efeitos de combate nos alvos (sangramento, queimadura, choque...), têm símbolo próprio na barra e efeitos visuais novos: onda de luz nas áreas e raio nos tiros.
- Árvore de habilidades (#149): a tecla K abre a árvore da classe, com as ativas para equipar e dois ramos de passivas que evoluem com 1 ponto por nível (80 passivas novas, em `assets/data/habilidades.json` e `assets/data/arvores.json`). Elas aumentam dano, crítico, vida, energia, defesa, velocidade e regeneração, e baixam custo e recarga das habilidades. Os pontos podem ser devolvidos sem custo, e saves antigos recebem os dos níveis que já têm.

### Alterado
- Balanceamento de raças e classes (#150): as 22 combinações foram simuladas na campanha inteira e contra O Chamador. Arqueiro, Guerreiro, Generalista e Especialista ficaram mais fortes; Hacker, Infiltrador, Blindado e Artilheiro, um pouco mais fracos; o Mago causa mais dano com a Chama Rúnica e menos com o cajado; Sangue Quente (orc) passa de +10% para +5% de dano. Os golpes do Chamador avisados no chão ficaram mais fortes e frequentes, então ficar parado nos círculos deixa de funcionar. Testes automáticos conferem cada combinação.

### Corrigido
- A galhada do cervo de luz não fica mais flutuando depois da morte ou de uma pose de ataque: o modelo `cervo.glb` prende a malha da galhada ao osso da cabeça, que antes ficava parada no lugar.
- O elmo do esqueleto, o chapéu e a capa do capitão orc e do mago, a capa do bandido e os olhos da gárgula também passam a acompanhar o corpo (#82). Um teste automático barra modelo novo com peça solta.

## [0.2.4] - 2026-12-24

Campanha completa em três atos com finais, criação de itens, baú e vendedor, pular e pousar, tiro com arco, galope das montarias e motoristas nos veículos.

### Adicionado
- Baú e vendedor (#126): ao lado do ponto de partida do Nexo há um baú (tecla E) com 48 espaços sem limite de peso, que vai no save, e Nadir Troca-Tudo, que compra o que está na mochila e vende consumíveis, materiais e equipamento simples (`assets/data/loja.json`).
- Pular e ficar em cima de objetos (#128): caixas, caçambas, barreiras, pedras e carros viram apoio; no ar, andar contra uma borda pouco acima dos pés faz o personagem subir nela. O dragão pousa em cima dos prédios, com o telhado medido na malha de cada modelo (`colisao_telhado`, gerado por `tools/modelos/medir_telhados.py`) para não flutuar na altura das antenas.
- Tiro com arco (#124): o arqueiro vira de lado, encaixa a flecha, puxa a corda até o queixo, mira e solta, parado ou andando. A flecha voa de verdade, com rastro de luz e clarão no impacto, segue o alvo, pode ser barrada por quem entra na frente ou por uma parede, e o dano chega junto com ela. A besta ganhou o movimento próprio (mira e coice) e dispara virotes, e o traço de pistola e fuzil ficou mais visível.
- Marchas das montarias (#123): o cavalo ganhou passo, trote, meio galope e galope próprios, com suspensão, patas que acompanham o chão, pescoço, garupa e cauda em movimento. A velocidade escolhe a marcha (`marchas` em `assets/data/montarias.json`), o corpo inclina nas curvas e segue o arco do salto, e o cavaleiro fica preso à sela e se inclina no galope. Vale também para o hipogrifo no chão, o raptor (corrida nova) e o unicórnio. O dragão não mudou.
- Criação de itens (#125): 93 receitas em `assets/data/receitas.json` fazem armas, armaduras, implantes, acessórios, consumíveis, tinturas e materiais. Todo material passa a servir para alguma receita, e uma peça simples pode ser melhorada em outra. Receitas de peças raras em diante exigem nível.
- Desmontar equipamento (tecla Z no inventário, com confirmação): a peça vira materiais conforme o mundo e a raridade. Favoritos não são desmontados nem gastos em receitas.
- Aba Receitas refeita: lista com rolagem, o que o item faz, ingredientes que faltam, busca por item ou ingrediente, filtro por categoria e só as possíveis, e criar todas de uma vez (Shift+Enter). A tecla C num item da mochila mostra as receitas dele.
- Tooltip e glossário dizem o que cada item faz, o que ele ajuda a criar, como criá-lo e o que rende desmontado.
- Animações de golpe por tipo de arma (#94): sete clipes novos montados a partir dos quatro do esqueleto (`assets/data/animacoes.json`): estocada de lança, esmagar da arma pesada, rajada de adagas, rajada de fuzil, coice da escopeta, gesto do cajado e soltar do arco. Cada tipo de arma passou a usar o seu, com teste automático de que nenhum tipo divide o clipe de outro.
- Motor da campanha (#85): `assets/data/campanha.json` define os atos (textos, missões obrigatórias, flags de avanço e ato seguinte), com validação ao carregar. O ato avança por missões concluídas e flags dos diálogos, e uma faixa na tela apresenta cada ato novo. Formato em `docs/campanha.md`.
- Ato I da campanha, "O Pulso" (#86): prólogo curto que muda conforme a raça e seis missões encadeadas pelos três distritos (Ninguém Viu Nada, O Que os Drones Vigiam, O Turno do Reator 7, Raízes no Mesmo Ritmo, Luz sem Voz e As Duas Metades), que ensinam conversa, combate, inventário e glossário, mostram o primeiro portal pulsando e entregam as primeiras pistas do Projeto Limiar e do Rito das Sete Luas. Termina na transição para o Ato II.
- Ato II da campanha, "Duas Versões" (#87): depois de ouvir os dois lados, o jogador escolhe entre o Conselho Neon (arquivo do Projeto Limiar) e o Círculo Élfico (anais do Rito das Sete Luas). Cada ramo tem três missões principais próprias, uma secundária e diálogos que reagem à escolha, e os dois se juntam em A Mesma Noite. NPC novo: Otávio Brandt, arquivista-chefe do Conselho. As flags da escolha ficam no save para o Ato III e os finais.
- Ato III da campanha, "A Última Noite" (#88): quatro missões que abrem o subsolo do Centro Neon pelo lado escolhido, o Poço do Limiar, a revelação em diálogo com a Sentinela do Limiar e o chefe O Chamador na câmara fechada, com aviso de ponto sem volta e opção de salvar antes. A queda do chefe conclui a campanha.
- Chefes em fases (`assets/data/chefes.json`): três fases com ataques avisados no chão, reforços e uma ajuda diferente para cada facção. Morrer recomeça a luta sem perder o progresso.
- Reputação do jogador com cada facção (`assets/data/reputacao.json`), com faixas, alterada por diálogos e por missões principais e secundárias. Vale como condição de diálogo e requisito de missão, aparece numa aba nova do diário e num aviso ao mudar. Vai em `extra["reputacao"]`; saves antigos recalculam pelas missões concluídas.
- Áreas restritas (`assets/data/areas.json`): Perímetro Zero e Clareira Velada, com barreira para quem não tem acesso e recuperação de vida e energia para quem tem.
- Missões: objetivos `abrir` (tela) e `portal` (chegar perto de um portal), `cena` narrativa ao concluir um objetivo, objetivo atual marcado no minimapa e ato atual no diário. Diálogos: condição `atitude_faccao`.
- Roupas (#96, conclusão): slots de mãos, pés e costas, com luvas, manoplas, botas, capas e mochila; modelos 3D próprios de todas as peças para androide e robô e das grevas de titânio; e o personagem vestido em 3D no inventário, que gira com o mouse (ou `,` e `.`) e prova a peça ou a tintura sob o cursor antes de equipar. Cada conjunto passa a ter quatro peças (a Regalia, seis), com bônus em 2, 3 e todas.

### Alterado
- Três receitas antigas mudaram de custo (kit de reparo, antídoto e granada EMP), para criar valer a pena sem render lucro demais.
- As botas saem do slot de pernas e vão para o de pés, com bônus menor; saves antigos são convertidos sem perder o equipamento nem a tinta. O kit inicial ganha um coturno.
- As peças dos conjuntos e as luvas, botas e capas passam a cair dos mobs e chefes; antes, várias não podiam ser obtidas.
- O save passa à versão 6: `extra["campanha"]` guarda ato atual, atos concluídos e finais vistos. Saves antigos abrem no Ato I.
- Luz sem Voz virou missão principal do Ato I e só aparece depois de Raízes no Mesmo Ritmo; quem já a concluiu não precisa repetir.
- Portais estáveis pulsam de leve.
- Campanha balanceada (#90): as missões dos Atos II e III dão mais XP, e quem joga só a história chega ao Chamador no nível 7 em vez do 6. O chefe bate mais fraco no corpo a corpo, tem um pouco mais de vida e dá tempo de sair dos golpes da última fase. O reforço e a ajuda do lado do Círculo Élfico foram ajustados para as duas escolhas terem dificuldade parecida. Robô de Carga e Mutante da Ferrugem causam um pouco menos de dano.
- O Chamador foi reequilibrado para a luta de frente, agora que não dá para lutar de dentro dele (#127): 10% a mais de vida, 28% a mais de dano no corpo a corpo e reforço mais fraco no lado do Círculo Élfico.

### Corrigido
- Carros com interior (#129): piso, forro das portas, painel e bancos aparecem pelos vidros, que antes deixavam ver a rua através da cabine.
- Só humanoides (humano, elfo, anão e orc) dirigem carros. Androide, robô e IA holográfica não dirigem, nem o jogador nem o trânsito; a moto não muda. A cabeça do motorista androide não atravessa mais o teto, e o Táxi Autônomo passa a se chamar Táxi da Frota.
- O hipogrifo não levanta mais voo sozinho ao descer da calçada, e as penas das patas dianteiras não se soltam mais do corpo.
- O jogador não atravessa mais os mobs nem fica preso dentro deles na luta (#127): mobs e NPCs hostis vivos têm corpo, a pé ou montado. Quem começa sobreposto é afastado aos poucos, e quem fica cercado consegue abrir caminho. Quadrúpedes, drones e robôs ganharam um corpo do tamanho do modelo (campo `raio`).
- Carros sem motorista (#129): todo veículo do tráfego e o carro que o jogador dirige mostram quem está ao volante, e o vidro fica translúcido quando há alguém dentro. Carros estacionados continuam vazios, com vidro escuro. O Táxi Autônomo passa a ser guiado por um androide.
- O motorista dos carros deixa de usar a pose de moto (#129): senta no banco, recostado, com as duas mãos num volante visível.
- As motos do trânsito não andam mais sozinhas e o personagem não some ao subir numa (#130): quem pilota aparece sentado, com as mãos no guidão e os pés nas pedaleiras, nas sete raças. O lugar do piloto é definido no bloco `piloto` de `veiculos.json`.
- A pele não aparece mais através da roupa nas costas do anão e do orc nem nas botas ao correr.
- A faixa de ato novo não aparece mais por cima do aviso de subida de nível, e a luta contra o chefe só começa depois da faixa, que cobria os avisos no chão.
- O brilho de raridade da arma na mão não recorta mais o cenário em círculos: o brilho agora segue o formato da arma, e os efeitos de disparo, feitiço, impacto, rastro da lâmina, itens no chão e portais não gravam mais profundidade.

## [0.2.3] - 2026-12-23

Eldoria, o mundo arcano, ganha vida: portais, fendas, missões, mobs, NPCs, fauna, itens, armas, drops e roupas.

### Adicionado
- Mobs de Eldoria: 16 mobs novos com tipos fera e humanoide, defesa, voo visual, investida por arma, drops e o distrito Serra de Pedrafunda; detalhe de ataque e defesa no glossário.
- NPCs de Eldoria: 14 NPCs novos nas cinco regiões, diálogos com ramos por raça e atitude e seis missões ligadas a eles.
- Roupas (#96, primeira parte): 11 conjuntos de armadura em `assets/data/conjuntos.json` (cyberpunk e arcano para humano, elfo, anão, orc e sintéticos, mais a Regalia da Convergência lendária) com bônus acumulados aos 2 e aos 3 pedaços, mostrados e somados no inventário e perdidos ao desequipar. 23 peças novas em `assets/data/roupas.json` (variantes de cor dos modelos existentes, ao menos um épico e um lendário por slot), cinco tinturas e um solvente (consumíveis que pintam as peças vestidas; a cor vai no save e no ícone), brilho por raridade (épico brilha, lendário pulsa) e NPCs de corpo-base (humano, elfo, anão e orc) que agora saem vestidos com o conjunto da raça e do mundo (`vestes_npc`). Corrigidos os buracos de pele nas costas das roupas 3D. Falta: modelos de androide/robô, slots de luvas/botas/capa e a pré-visualização 3D no inventário.
- Drops dos mobs (#95): `drops.json` ganha grupos (materiais, consumíveis, equipamento, conjunto do chefe) com raridade por peso, escala com o nível do mob (`nivel_min`, quantidade e pesos), camadas por mundo, origem e distrito e tabela própria para cada variação (Alfa, Cavaleiro, Incendiário...). No máximo um equipamento por abate (chefe até dois, com um item do conjunto garantido). Pity em `extra["drops"]` (raro garantido em 30 abates sem ele, épico em 100; saves antigos começam em zero). Fendas têm item exclusivo por tipo e bônus de conclusão rápida. 18 itens novos em `itens_saque.json` (materiais por origem e por mundo ligados à lore, exclusivos de fenda). Feedback por raridade: coluna de luz, anéis e raios, som próprio (raro, épico, lendário), item raro dura mais no chão, aviso de abate com destaque e aviso de mochila cheia no abate. R pega tudo ao alcance; o item guarda o dono e uma janela de prioridade (preparação para o loot compartilhado da #10). `WARLOCK_DEBUG_LOOT=1` solta um item de cada raridade.
- Armas (#94): catálogo de 26 armas (12 de Vértice, 8 de Eldoria e 6 híbridas) em dez categorias (espada, adaga, lança, pesada, pistola, fuzil, escopeta, arco, cajado e punho), cada uma com comportamento próprio em `combate.json` e lore ligada a `lore.json`. Nove efeitos de arma em dados (queimadura, sangramento, choque, dreno de energia, impacto, perfurar defesa, explosão e dois únicos de armas lendárias), com chance por golpe, duração, resistência do alvo e testes. Estilos novos com golpes forte e aéreo e combos próprios (adagas, lança, fuzil em rajada, escopeta, cajado e punho). Tabela de raridades com faixa de DPS, preço, efeitos e nível. Dezesseis modelos `.glb` novos com materiais emissivos e variação por raridade, brilho da arma na mão por raridade, rastro na cor do tipo de dano, ícone por categoria no inventário e tooltip com dano, alcance, recarga, DPS, tipo de dano, golpes, efeitos e comparação com a arma equipada. Todas as armas caem de algum saque (fendas e chefes têm armas exclusivas).
- Itens e inventário (#97): tipos novos `chave` (missão, sem peso, não descartável nem vendável) e `tecnomagia`, campo `mundo`, carregador que rejeita valores inválidos com erro claro. Conteúdo novo em `assets/data/itens_inventario.json`: 8 consumíveis (cura gradual, buffs, antídoto, granadas) com recarga, itens de missão, peças de tecnomagia, 6+ épicos e 4+ lendários e 10 receitas. Inventário redesenhado: miniaturas 3D de armas e roupas, abas, busca, ordenação, Organizar, favoritos (salvos), arrastar e soltar, dividir pilha (Shift+clique), descarte com confirmação, aba Receitas e tooltip com comparação com o item equipado. Save do inventário passa ao formato 2 (saves antigos abrem). Crítico, regeneração e resistências por equipamento no combate.
- Fauna mística de Eldoria (#84): oito espécies ambientes (cervo de luz, unicórnio arisco, raposa de duas caudas, bisão da estepe, raptor selvagem, hipogrifo selvagem, cervo espectral e carneiro de pedra) com comportamento próprio: pacíficos pastam, vigiam e fogem (voando, no caso do hipogrifo), neutros revidam e a manada defende, o raptor territorial avisa antes de atacar. Habitats com limite e respawn por distrito, sete luas em vigília que fazem espécies aparecerem e dormirem, saque próprio e glossário com habitat, comportamento, luas e doma. Doma: com a isca na mochila, aproximar-se devagar e ficar calmo libera a montaria Unicórnio Lunar (`exige_doma`). Tudo em `assets/data/fauna.json`; modelos CC0 do Quaternius em `assets/models/fauna` (conversor em `tools/modelos`).
- Sistema de missões (#9): missões em `assets/data/missoes/*.json` com objetivos de falar, matar, coletar, entregar e chegar, requisitos por nível, flags e missões concluídas, recompensas de XP, itens, relações e flags, e falha por flag. Os diálogos oferecem, entregam e concluem missões (`iniciar_missao`, `concluir_missao`, condições `missao_*`). Diário de missões (J) e marcador do objetivo atual no HUD. Progresso em `extra["missoes"]` do save (saves antigos abrem sem missões). Três missões de exemplo, uma por distrito. Formato em `docs/missoes.md`.
- Eldoria, o mundo arcano (#78): os portais do Nexo levam a um mapa próprio (clareira com o portal de chegada, floresta ancestral, fortaleza anã em terraços, estepe orc e ruínas élficas) gerado por seed e dirigido por dados (`assets/data/mundos.json` e `eldoria.json`). E perto de um portal atravessa, com vórtice, tela de carregamento e clarão; o portal da clareira volta ao mesmo ponto do Nexo.
- Céu de Eldoria com sete luas, estrelas, terraços físicos e chão de relva; música, ambiente e passos por região em `audio.json`.
- Quatro mobs arcanos (lobo espectral, goblin saqueador, esqueleto rúnico, filhote de dragão) com XP e saque, três NPCs (Ilmaré, Durgan e Grushna) com diálogos, e itens novos.
- Modelos CC0 do KayKit (Medieval Hexagon e Skeletons) e a raposa da Khronos (base do lobo), com créditos em `assets/CREDITS.md`.
- O glossário marca o mundo como visitado na aba Crônicas.

- Portais como mecânica (#46): `assets/data/portais.json` dá a cada portal um estado (estável, instável ou selado, sorteado pelo seed), nome e custo. Chegar a 14 m de um portal o descobre (faixa com o nome, ícone no minimapa); E num portal com destinos descobertos abre o menu de viagem rápida (W/S, E, Esc), que gasta energia pela distância ou entre mundos. Instável treme, fica vermelho, zumbe e só atravessa para o mundo ligado (10 de energia); selado não atravessa. API reutilizável em `src/backend/portal/` para as fendas (#47).

- Fendas (#47): de tempos em tempos um portal do mundo atual (de preferência um instável) abre uma fenda: faixa "Uma fenda se abriu em <distrito>", painel com criaturas restantes, tempo e seta para o portal, ícone pulsante no minimapa, aurora e portal tingidos na cor da fenda. Uma onda de mobs do outro mundo atravessa (arcanos no Nexo, tecnológicos em Eldoria, híbridos nos dois); derrotar a onda ou o guardião fecha a fenda com XP e saque (Fragmento de Fenda), e se o tempo acabar ela se fecha sozinha. Tudo em `assets/data/eventos.json`.
- Mobs ganham `origem` (arcano, tecnológico ou híbrido), mostrada no glossário; 12 mobs novos (3 por origem mais um guardião de fenda por origem) com saque em `drops.json`.

### Alterado
- O save passa à versão 5 (portais descobertos valem para a viagem rápida; saves v4 abrem normalmente). Desde a versão 4 guarda o mundo atual, o portal de retorno, os portais descobertos e os mundos visitados em `extra["mundos"]`. Saves antigos abrem no Nexo.
- Mobs e NPCs têm o campo `mundo` (padrão `nexo`); só nascem os do mundo atual.
- Cenário do mundo arcano chama-se Eldoria em todo o repositório (antes Valdúria nos primeiros rascunhos).

### Corrigido
- A travessia entre mundos pelo portal é tratada como viagem rápida no mesmo mundo (#101).
- O renderer de Eldoria é descarregado antes de fechar a janela (#102).
- Posição do save fora do mapa ou dentro de prédio volta ao ponto de partida (#103).
- Mobs humanoides sem armas soltas; o javali virou lobo de guerra (#100).

## [0.2.2] - 2026-12-17

Visual de roupas e montarias, ajustes de combate e build para macOS.

### Adicionado
- Montarias: novo Dragão Rubro modelado no Blender e asas do Hipogrifo melhores (#74).
- Visual de qualidade para roupas e armaduras (#70): cada peça (jaqueta, manto, couraça, sobretudo, calça, botas, visor, capacete, máscara de gás e tiara) tem modelo 3D próprio em `assets/models/outfits/<item>/<raça>.glb`, ajustado ao corpo de humano, elfo, anão, orc e IA holográfica e com faixas neon que brilham. O gerador é `tools/blender/criar_roupas.py`. Androide e robô continuam com a camada colorida.
- Build para macOS Apple Silicon (arm64) (#55): preset `macos`, job `macos-14` no CI (compila, confere `arm64` e frameworks, roda os testes) e zip `WarlockIron-x.y.z-macos-arm64.zip` com `WarlockIron.app`, publicado como artefato do CI e anexado à release. Sem assinatura nem notarização: veja o README para abrir pelo Gatekeeper. `tools/build-macos.sh` faz tudo localmente.

### Alterado
- Golpes do jogador mais rápidos e animação no ritmo da recarga (#60, #71).
- Kit inicial traz a calça tática no lugar do visor.
- README com um print da cidade como imagem principal (#73).
- No macOS o save e as opções ficam em `~/Library/Application Support/WarlockIron`; o jogo também procura `assets/` em `Contents/Resources` do bundle.

### Corrigido
- Pés do personagem agora ficam sobre a calçada elevada (#59, #69).
- O robô não monta mais em montarias equinas (#68, #72).

## [0.2.1] - 2026-12-10

Correções e lore depois da 0.2.0.

### Corrigido
- Continuar restaura a raça, a roupa e a arma do personagem salvo (antes voltava com a aparência padrão).
- Zip do Linux leva só o jogo (executável, `assets/` e README), sem os `include/` e `lib/` da raylib.
- Carros estacionados no meio-fio agora são veículos de verdade: F entra e dá para dirigir (antes eram só cenário). Novos tipos Utilitário Blindado e Esportivo Cromado em `veiculos.json` para os modelos que só existiam estacionados.

### Alterado
- Montarias mais cyberpunk: `pecas` no `montarias.json` recolore peças do modelo e as faz brilhar (óptica nos olhos, implante na testa, filetes neon no arreio, cascos de liga, crista de reator no raptor, chifres incandescentes no dragão). Corcel Cibernético com corpo de liga e crina de fibra óptica; Cavalo Baio virou Cavalo Baio Biônico.

### Documentação
- Lore canônica dos dois mundos e da Convergência pelos portais (#45).
- README reescrito com a história do Nexo, imagens do jogo e as bibliotecas de sistema necessárias no Linux.

## [0.2.0] - 2026-12-10

Combate, progressão, inventário, mobs, habilidades, veículos e montarias.

### Adicionado
- Dirigir os veículos do tráfego (#38): F entra e sai, W/S acelera, freia e dá ré, A/D vira, Espaço freio de mão, H buzina. Câmera de perseguição, colisão com prédios, veículos e pedestres, motor com tom pela velocidade, porta, buzina e batida. Resposta de cada tipo em `conducao` no `veiculos.json`; a física (`ride/Ride`) é genérica para as montarias.
- Montarias (#39): Cavalo Baio, Raptor de Sela, Corcel Cibernético, Hipogrifo Dourado (asas de penas procedurais) e Dragão Rubro em `assets/data/montarias.json`, liberadas por nível. H monta e desmonta, N troca a montaria; Shift galopa; nas voadoras Espaço sobe, Ctrl desce e solto paira. Cavaleiro sentado com as pernas na sela, câmera mais alta e afastada; sem golpes montado. Modelos CC0 com créditos em `assets/CREDITS.md`.
- Nível e XP: curva em `assets/data/progressao.json` (nível máximo 30), XP por abate escalado pela diferença de nível, missões e descoberta de distritos, ganho racial automático, pontos de atributo, barra de XP, aviso de subida de nível e tela de personagem (C). Nível e XP no save (versão 2, compatível com saves antigos).
- Inventário e itens: 19 itens em `assets/data/itens.json` (armas, armaduras, implantes, consumíveis e materiais, com equipamentos exclusivos por raça), mochila com pilhas, limite de peso, equipamento por slot com requisitos de raça, atributo e nível, bônus na ficha e créditos.
- Tela de inventário (tecla I) com mouse e teclado, tooltip do item e kit inicial por raça.
- Save versão 3 com o inventário; saves anteriores continuam abrindo e recebem o kit inicial.
- Combate corpo a corpo: vida, energia, dano, morte e renascimento no ponto seguro, com armas e resistências por raça em `assets/data` (#7).
- IA hostil que persegue, ataca e volta para casa; barra de vida do alvo, números de dano e animações de golpe, dano e morte.
- Mobs do mundo aberto: 9 criaturas e máquinas (3 por distrito, níveis 2 a 8) em `assets/data/mobs.json`, spawn por área com limite, respawn longe do jogador, XP e saque sorteado de `assets/data/drops.json`, selo de nível e barra de vida (#17).
- Áudio (#11): trilha por distrito com transição suave e trilha própria no menu, chuva e zumbido da cidade em loop, passos pelo piso de cada distrito, sons de golpe, acerto por arma (lâmina, martelo, choque), chute, combo, morte, renascimento, diálogo, saque, nível e equipar. Mapa de sons em `assets/data/audio.json`, todos os arquivos CC0 com créditos em `assets/CREDITS.md`.
- Opções com volume separado de música, ambiente e efeitos, além do volume geral. Sem dispositivo de áudio o jogo segue em silêncio.

- Armas na mão: espada, katana, sabre, faca, martelo, machado, pistola e arco modelados em `tools/blender/criar_armas.py`, presos aos ossos da mão (o cabo passa por dentro do punho fechado) e com o braço na postura da arma ao andar e correr.
- Mecânica da espada: corte (clique), corte pesado (direito), corte aéreo, combos corte duplo, dança da lâmina (corte giratório), investida e corte e estocada, com rastro luminoso da lâmina. Armas pesadas esmagam e rodopiam; pistola e arco atiram de longe com clarão e traço.
- Estilos de golpe por arma em `assets/data/combate.json` (`estilos` e `armas[].estilo`); dicas do HUD mostram os golpes da arma na mão.
- 43 itens (raridade lendária nova) e drops novos para todos os mobs, incluindo espadas (#19). Toda raça começa com a Espada Neon equipada e a arma da raça na mochila.

- Saque no chão (#19): o que os mobs derrubam cai em volta do corpo com facho e anel na cor da raridade (armas aparecem deitadas, o resto como cristal); E pega o item mais perto e manda para a mochila, o que não couber fica no chão. Some depois de 3 minutos (`raio_coleta` e `duracao_chao` em `itens.json`).

- Habilidades por raça (#21): 28 habilidades em `assets/data/habilidades.json` (uma passiva e três ativas por raça, liberadas nos níveis 1, 3 e 6), como Rajada Rúnica do elfo, Armadura Reforçada do anão, Investida do orc, Análise de Alvo do androide, Blindagem do robô, Fase de Luz da IA holográfica e Adaptação humana (+15% de XP). Barra no rodapé com as teclas 1 a 4, recarga e bônus ativo visíveis, e efeitos simples (anel de área, leque de cone, aura, bolha de invulnerabilidade e marca no alvo).
- A subida de nível avisa as habilidades liberadas e a tela de personagem lista as da raça. Os desbloqueios de `progressao.json` viraram títulos.

- Veículos e tráfego (#16): 8 tipos com lore em `assets/data/veiculos.json` (levitador rúnico, moto sintética, táxi autônomo, sedã corporativo, cargueiro industrial, picape de sucata, viatura do Conselho e planador silencioso do bosque). Cada distrito tem seu tráfego e seus tipos (centro movimentado, zona industrial de cargueiros, bosque quase vazio). Os veículos andam na mão direita, viram nos cruzamentos, param no semáforo, atrás de outro veículo e diante do jogador ou de NPCs, e empurram quem encosta. Neon sob o chassi, faróis, luz de freio, anel de runas nos que levitam e rastro de luz.

- Glossário (#20): aba Glossário (tecla G) com bestiário e catálogo de itens descobertos, contador, filtro por categoria, busca por nome e progresso salvo no save.

### Corrigido
- O jogo podia fechar ao carregar os personagens (leitura fora da lista de animações em `CharacterRenderer::resolveClips`).
- Equipar uma arma ou armadura não mudava nada no jogo: o dano e a defesa do item eram ignorados no combate e a arma não aparecia. Agora a arma equipada define dano, alcance e golpes, a defesa reduz o dano recebido e a arma aparece na mão.
- Inventário: o clique direito descartava o item (que sumia em vez de ser equipado); agora clique esquerdo ou direito equipa/usa o item sob o mouse, mesmo sem mover o mouse antes, e descartar fica só no X/Delete.
- Roupas e armaduras equipadas agora aparecem no personagem (#36).
- Elfo, anão e orc agora entram no jogo iguais à prévia da criação: cabelo, orelhas, barba, presas, tiara e avental sumiam porque a raylib lia uma cor de vértice transparente nessas peças.

### Alterado
- Orelhas de elfo e orc esculpidas a partir da orelha real (sem a ponta geométrica) e rosto próprio por raça: elfo de mandíbula fina e nariz estreito, orc de mandíbula larga, arco da sobrancelha e nariz largo, anão de nariz grande.

## [0.1.0] - 2026-12-10

Primeira versão jogável (MVP offline).

### Adicionado
- Estrutura em C++17 com CMake, raylib 5.5, nlohmann/json e doctest; executável Windows com runtime estático e build Linux; CI gerando zip com exe + assets.
- Backend sem raylib: 7 raças com atributos e proporções, facções e relações, mundo com física, corrida, pulo e colisão, save/load em JSON.
- Cidade gerada por seed com Centro Neon, Zona Industrial e Bosque Sintético: prédios, letreiros neon, postes, carros realistas, chuva, névoa e iluminação noturna.
- Personagem em terceira pessoa (WASD, Shift, Espaço), câmera orbital com zoom e anti-clipping, modelos animados por raça (elfo, anão e orc realistas, androide, robô e IA holográfica).
- NPCs de todas as raças com rotinas (parado, vagando, patrulha, olhar para o jogador), interação com E e diálogos com opções, condições e ações em `assets/data`.
- Atmosfera arcana: runas holográficas, glifos, cristais, portais, partículas, auras e aurora.
- Interface: menu principal, criação de personagem com prévia 3D, HUD com vida, energia, distrito e minimapa, pausa, opções, salvar e continuar.
- Modelos, texturas e fontes livres (CC0, CC-BY e OFL) creditados em `assets/CREDITS.md`.
