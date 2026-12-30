// [inventario] Inventário do jogador: kit inicial, save, tela (tecla I) e
// bônus do equipamento na ficha. A lógica fica em backend/item.
#include <sstream>
#include "Game.hpp"

#include <algorithm>
#include <cmath>

#include "Convert.hpp"
#include "rlgl.h"

namespace warlock {

EquipContext Game::equipContext() const {
    EquipContext ctx;
    if (const Entity* p = world_.player()) {
        ctx.racaId = p->racaId;
        if (const RaceDef* r = data_.racas.find(p->racaId)) {
            ctx.atributos = effectiveAttributes(*r, classTraits(data_.classes, *p), p->progresso);
        }
        ctx.nivel = p->progresso.nivel;
    }
    return ctx;
}

void Game::newInventory(const std::string& raca) {
    // [#94] WARLOCK_DEBUG_ARMA: mochila maior e sem limite de peso, para caber todas as armas nos prints
    negociando_ = false;
    inventario_ = std::getenv("WARLOCK_DEBUG_ARMA") ? Inventory(&data_.itens, 42, 999.0f) : Inventory(&data_.itens);
    const Entity* jogador = world_.player();
    inventario_.giveStarterKit(raca, jogador ? data_.classes.find(jogador->classeId) : nullptr);
    // Começa vestindo o que o kit trouxe.
    const EquipContext ctx = equipContext();
    inventario_.equiparVazios(ctx);
    // [#94] Depuração (prints): WARLOCK_DEBUG_ARMA=id1,id2 põe as armas na mochila e equipa a primeira;
    // =todas põe todas as armas (equipa a primeira).
    if (const char* dbg = std::getenv("WARLOCK_DEBUG_ARMA")) {
        std::vector<std::string> ids;
        if (std::string(dbg) == "todas") {
            for (const ItemDef& d : data_.itens.all()) {
                if (d.tipo == ItemType::Arma) ids.push_back(d.id);
            }
        } else {
            for (std::stringstream ss(dbg); ss.good();) {
                std::string id;
                std::getline(ss, id, ',');
                if (data_.itens.find(id)) ids.push_back(id);
            }
        }
        for (const std::string& id : ids) inventario_.add(id);
        const ItemStack& atual = inventario_.equipped(EquipSlot::Arma);
        if (!ids.empty() && !atual.empty()) inventario_.unequip(EquipSlot::Arma);
        EquipContext folgado = ctx;  // depuração: ignora raça, nível e atributos exigidos
        folgado.nivel = 99;
        folgado.atributos = Attributes{20, 20, 20, 20, 20, 20};
        if (const ItemDef* alvo = ids.empty() ? nullptr : data_.itens.find(ids.front())) {
            if (!alvo->requisitos.racas.empty()) folgado.racaId = alvo->requisitos.racas.front();
        }
        for (int i = 0; i < inventario_.capacidade() && !ids.empty(); ++i) {
            if (inventario_.slot(i).id == ids.front()) {
                inventario_.equip(i, folgado);
                break;
            }
        }
    }
    applyEquipment(true);
    syncGlossaryInventory();  // [glossario]
}

void Game::loadInventory(const Json& salvo) {
    const Entity* p = world_.player();
    if (salvo.is_null() || !p) {  // save antigo (versão 1): recebe o kit inicial
        newInventory(p ? p->racaId : ultimaRaca_);
        return;
    }
    inventario_ = Inventory(&data_.itens);
    std::string err;
    if (!inventario_.fromJson(salvo, &err)) {
        TraceLog(LOG_WARNING, "%s", err.c_str());
        newInventory(p->racaId);
        return;
    }
    applyEquipment();
    syncGlossaryInventory();  // [glossario]
}

void Game::applyEquipment(bool encher) {
    Entity* p = world_.player();
    const RaceDef* r = p ? data_.racas.find(p->racaId) : nullptr;
    if (!r) return;
    const DerivedStats base = computeStats(*r, classTraits(data_, *p), p->progresso, data_.progressao);  // raça + classe + nível
    const ItemBonus b = inventario_.bonus();
    p->stats.vidaMax = std::max(1.0f, base.vidaMax + b.vida);
    p->stats.energiaMax = std::max(0.0f, base.energiaMax + b.energia);
    p->stats.vida = encher ? p->stats.vidaMax : std::min(p->stats.vida, p->stats.vidaMax);
    p->stats.energia = encher ? p->stats.energiaMax : std::min(p->stats.energia, p->stats.energiaMax);
    p->velocidade = base.velocidade * std::max(0.5f, 1.0f + b.velocidade);
    // [armas] a arma equipada vale no combate (dano, alcance, golpes) e aparece na mão
    p->combate.bonusDano = b.dano;
    p->combate.defesa = b.defesa;
    p->combate.critico = b.critico;  // [inventario]
    p->combate.regenEquip = b.regeneracao;
    p->combate.resFisico = b.resFisico;
    p->combate.resEnergia = b.resEnergia;
    p->combate.resArcano = b.resArcano;
    const ItemStack& arma = inventario_.equipped(EquipSlot::Arma);
    const ItemDef* d = arma.empty() ? nullptr : data_.itens.find(arma.id);
    p->combate.arma = d ? d->armaCombate : std::string();
    p->empunhada = d ? d->visual : WeaponVisual{};
    if (d) {  // [#94] rastro e disparo na cor do tipo de dano, misturada com a cor da arma
        const WeaponDef* w = data_.combate.find(d->armaCombate);
        const std::array<uint8_t, 3> t = !w || w->tipo == "fisico" ? std::array<uint8_t, 3>{235, 238, 250}
                                         : w->tipo == "energia"    ? std::array<uint8_t, 3>{60, 230, 255}
                                                                   : std::array<uint8_t, 3>{175, 105, 255};
        for (size_t i = 0; i < 3; ++i) {
            p->empunhada.cor[i] = static_cast<uint8_t>((static_cast<int>(d->cor[i]) + static_cast<int>(t[i]) * 2) / 3);
        }
    }
    p->vestes = inventario_.outfit();  // [roupas] roupas e armaduras aparecem no corpo
    p->combate.comboSeq.clear();  // trocar de arma zera o combo em andamento
    p->combate.comboTempo = 0.0f;
}

void Game::openInventory() {
    if (flow_.handle(FlowEvent::Inventario)) {
        glossarioAberto_ = false;  // [glossario]
        forjando_ = false;
        syncGlossaryInventory();
        inventarioUi_.enter();
        missoes_.onOpen("inventario");  // [missoes]
        sons_.confirm();
    }
}

fe::ui::InventoryScreen::Context Game::inventoryContext() const {
    fe::ui::InventoryScreen::Context c;
    c.inv = &inventario_;
    c.racas = &data_.racas;
    c.combate = &data_.combate;  // [#94]
    c.quem = equipContext();
    c.habilidades = &data_.habilidades;
    c.icons = &itemIcons_;
    c.previa = &previaPersonagem_;  // [roupas]
    if (const Entity* p = world_.player()) c.nomeJogador = p->nome;
    return c;
}

void Game::updateInventory(float dt) {
    using Tipo = fe::ui::InventoryScreen::Action::Tipo;
    if (negociando_) {  // [comercio]
        updateTrade(dt);
        return;
    }
    if (glossarioAberto_) {  // [glossario]
        using TipoG = fe::ui::GlossaryScreen::Action::Tipo;
        const auto g = glossarioUi_.update(dt, {&glossario_, &data_}, &sons_);
        if (g.tipo == TipoG::Inventario) {
            glossarioAberto_ = false;
            forjando_ ? inventarioUi_.enterForge(equipContext().racaId) : inventarioUi_.enter();
            sons_.confirm();
        } else if (g.tipo == TipoG::Fechar) {
            glossarioAberto_ = false;
            flow_.handle(FlowEvent::Inventario);
            sons_.back();
        }
        return;
    }
    fe::ui::InventoryScreen::Context ctxInv = inventoryContext();
    ctxInv.personagens = &characters_;  // [roupas] a prévia 3D é desenhada no update
    const auto acao = inventarioUi_.update(dt, ctxInv, &sons_);
    auto nome = [&](const std::string& id) {
        const ItemDef* d = data_.itens.find(id);
        return d ? d->nome : id;
    };
    switch (acao.tipo) {
    case Tipo::Nenhuma:
        break;
    case Tipo::Fechar:
        flow_.handle(FlowEvent::Inventario);
        sons_.back();
        break;
    case Tipo::Glossario:  // [glossario]
        glossarioAberto_ = true;
        glossarioUi_.enter();
        missoes_.onOpen("glossario");  // [missoes]
        sons_.confirm();
        break;
    case Tipo::Equipar: {
        const std::string id = inventario_.slot(acao.espaco).id;
        const EquipResult r = inventario_.equip(acao.espaco, equipContext());
        const bool ok = r == EquipResult::Ok;
        inventarioUi_.notify(ok ? nome(id) + " equipado" : describe(r), ok);
        if (ok) {
            applyEquipment();
            sons_.confirm();
        } else {
            sons_.back();
        }
        break;
    }
    case Tipo::Desequipar: {
        const std::string id = inventario_.equipped(acao.slot).id;
        const bool ok = inventario_.unequip(acao.slot, acao.destino);
        const ItemDef* peca = data_.itens.find(id);  // [#189]
        const bool presa = !ok && peca && peca->espacos > 0;
        inventarioUi_.notify(ok ? nome(id) + " guardado na mochila"
                             : presa ? "Libere espaços no inventário antes de tirar " + nome(id)
                                     : describe(EquipResult::SemEspaco), ok);
        if (ok) applyEquipment();
        ok ? sons_.confirm() : sons_.back();
        break;
    }
    case Tipo::Usar: {
        const ItemStack stack = inventario_.slot(acao.espaco);
        const ItemDef* d = stack.empty() ? nullptr : data_.itens.find(stack.id);
        Entity* p = world_.player();
        if (!d || !p) break;
        const float espera = inventario_.cooldown(d->id);
        if (espera > 0.0f) {  // recarga entre usos: não gasta o item
            inventarioUi_.notify(nome(d->id) + " em recarga: " + std::to_string(static_cast<int>(std::ceil(espera))) + " s", false);
            sons_.back();
            break;
        }
        ItemEffect ef;
        if (!inventario_.use(acao.espaco, &ef)) {
            if (d->efeito.tinge || d->efeito.limpaTinta) {  // [roupas] nada vestido para pintar/limpar
                inventarioUi_.notify(d->efeito.tinge ? "Vista uma peça de armadura para tingir" : "Nenhuma peça tingida", false);
                sons_.back();
            }
            break;
        }
        p->stats.vida = std::min(p->stats.vidaMax, p->stats.vida + ef.vida);
        p->stats.energia = std::min(p->stats.energiaMax, p->stats.energia + ef.energia);
        if (ef.antidoto) {  // remove marca e atordoamento
            p->combate.marca = 0.0f;
            p->combate.marcaTempo = 0.0f;
            p->combate.atordoado = 0.0f;
            p->combate.travaGolpe = 0.0f;
        }
        if (!ef.habilidade.empty()) habilidadesItem_.push_back(ef.habilidade);  // buff, cura gradual ou granada no passo fixo
        inventarioUi_.notify(nome(d->id) + " usado", true);
        audio_.play(ef.som.empty() ? "equipar" : ef.som);
        combatFx_.pushNotice(p->pos, nome(d->id), {ef.habilidade.empty() ? "usado" : "efeito ativo"});
        break;
    }
    case Tipo::Descartar: {
        const std::string id = inventario_.slot(acao.espaco).id;
        DiscardResult motivo = DiscardResult::Ok;
        if (inventario_.discard(acao.espaco, acao.qtd, &motivo) > 0) {
            inventarioUi_.notify(nome(id) + " descartado", true);
            sons_.back();
        } else {
            inventarioUi_.notify(describe(motivo), false);
            sons_.back();
        }
        break;
    }
    case Tipo::Mover:
        if (inventario_.moveSlot(acao.espaco, acao.destino)) sons_.hover();
        break;
    case Tipo::Dividir: {
        const std::string id = inventario_.slot(acao.espaco).id;
        const int para = inventario_.splitStack(acao.espaco, acao.qtd, acao.destino);
        inventarioUi_.notify(para >= 0 ? "Pilha de " + nome(id) + " dividida" : "Sem espaço livre para dividir", para >= 0);
        para >= 0 ? sons_.confirm() : sons_.back();
        break;
    }
    case Tipo::Favoritar: {
        const bool fav = inventario_.toggleFavorite(acao.id);
        inventarioUi_.notify(nome(acao.id) + (fav ? " favoritado" : " não é mais favorito"), true);
        sons_.confirm();
        break;
    }
    case Tipo::Organizar:
        inventario_.organize();
        inventarioUi_.notify("Mochila organizada", true);
        sons_.confirm();
        break;
    case Tipo::Criar: {
        const ItemRecipe* r = data_.itens.findRecipe(acao.id);
        if (!r) break;
        const int nivel = equipContext().nivel;
        const int pedidas = acao.qtd > 0 ? acao.qtd : inventario_.craftableTimes(*r);
        CraftResult res = inventario_.craft(*r, nivel, forjando_);  // a primeira diz por que não deu
        const bool ok = res == CraftResult::Ok;
        int feitas = ok ? 1 : 0;
        while (feitas > 0 && feitas < pedidas && inventario_.craft(*r, nivel, forjando_) == CraftResult::Ok) ++feitas;
        const int total = feitas * r->saida.qtd;
        inventarioUi_.notify(ok ? (forjando_ ? "Forjado: " : "Criado: ") + (total > 1 ? std::to_string(total) + "x " : std::string()) + nome(r->saida.id) : describe(res), ok);
        if (ok) {
            glossario_.discoverItem(r->saida.id);  // [glossario]
            audio_.play("saque");
            sons_.confirm();
        } else {
            sons_.back();
        }
        break;
    }
    case Tipo::Desmontar: {  // [criacao]
        const std::string id = inventario_.slot(acao.espaco).id;
        const CraftResult res = inventario_.salvage(acao.espaco);
        const bool ok = res == CraftResult::Ok;
        inventarioUi_.notify(ok ? nome(id) + " desmontado" : describe(res), ok);
        if (ok) {
            syncGlossaryInventory();  // materiais novos entram no glossário
            audio_.play("saque");
        } else {
            sons_.back();
        }
        break;
    }
    }
}

// [roupas] Folha de conferência das roupas: WARLOCK_DEBUG_VITRINE=<conjunto>[,<item>...] grava em
// WARLOCK_DEBUG_VITRINE_ARQ (padrão vitrine.png) uma linha por raça, de frente, lado e costas, parada e correndo.
// Cada raça veste o que pode; a lista aceita conjuntos e itens soltos.
void Game::debugWardrobe() {
    const char* pedido = std::getenv("WARLOCK_DEBUG_VITRINE");
    if (!pedido) return;
    std::vector<std::string> itens;
    const std::string lista = std::string(pedido) + ",";
    for (size_t ini = 0, fim; (fim = lista.find(',', ini)) != std::string::npos; ini = fim + 1) {
        const std::string id = lista.substr(ini, fim - ini);
        if (const ItemSetDef* cj = data_.itens.findSet(id)) itens.insert(itens.end(), cj->pecas.begin(), cj->pecas.end());
        else if (!id.empty()) itens.push_back(id);
    }
    constexpr int kL = 300, kA = 400, kColunas = 6;
    const auto& racas = data_.racas.all();
    Image folha = GenImageColor(kL * kColunas, kA * static_cast<int>(racas.size()), Color{26, 30, 48, 255});
    fe::ui::CharacterPreview foto;
    for (size_t l = 0; l < racas.size(); ++l) {
        const RaceDef& r = racas[l];
        const EquipContext quem{r.id, Attributes{20, 20, 20, 20, 20, 20}, 99};
        Outfit o;
        for (const std::string& id : itens) {
            const ItemDef* d = data_.itens.find(id);
            WornPiece* w = d ? outfitPiece(o, d->slot) : nullptr;
            if (w && checkRequirements(*d, quem) == EquipResult::Ok) *w = wornPieceFor(*d);
        }
        for (int c = 0; c < kColunas; ++c) {
            const float yaw = 0.35f + static_cast<float>(c % 3) * PI * 0.5f;
            foto.render(characters_, r.id, r.corpo.altura, o, yaw, c < 3 ? 0.4f : 0.15f + 0.17f * static_cast<float>(c), kL * 2, kA * 2, c >= 3);
            if (!foto.texture()) continue;
            Image img = LoadImageFromTexture(*foto.texture());
            ImageFlipVertical(&img);
            ImageResize(&img, kL, kA);
            ImageDraw(&folha, img, Rectangle{0, 0, static_cast<float>(kL), static_cast<float>(kA)},
                      Rectangle{static_cast<float>(c * kL), static_cast<float>(static_cast<int>(l) * kA), static_cast<float>(kL), static_cast<float>(kA)}, WHITE);
            UnloadImage(img);
        }
    }
    const char* arq = std::getenv("WARLOCK_DEBUG_VITRINE_ARQ");
    ExportImage(folha, arq ? arq : "vitrine.png");
    UnloadImage(folha);
}

// [glossario] -----------------------------------------------------------------
void Game::syncGlossaryInventory() {
    for (int i = 0; i < inventario_.capacidade(); ++i) {
        if (!inventario_.slot(i).empty()) glossario_.discoverItem(inventario_.slot(i).id);
    }
    for (int i = 0; i < kEquipSlots; ++i) {
        const ItemStack& st = inventario_.equipped(static_cast<EquipSlot>(i));
        if (!st.empty()) glossario_.discoverItem(st.id);
    }
}

void Game::discoverMob(const std::string& id, const Vec3& pos) {
    if (!glossario_.discoverMob(id)) return;
    const MobDef* m = data_.mobs.find(id);
    combatFx_.pushNotice(pos, "Novo no glossário", {m ? m->nome : id});
}

// Mob visto: vivo, a poucos metros do jogador. Varre 4 vezes por segundo.
void Game::updateGlossaryDiscovery(float dt) {
    glossarioVarredura_ -= dt;
    if (glossarioVarredura_ > 0.0f) return;
    glossarioVarredura_ = 0.25f;
    const Entity* p = world_.player();
    if (!p) return;
    constexpr float kRaioVisto = 14.0f;
    for (const MobInstance& mi : mobs_.instances()) {
        if (glossario_.knowsMob(mi.mob)) continue;
        const Entity* e = world_.get(mi.entity);
        if (e && e->combate.vivo && distanceXZ(e->pos, p->pos) <= kRaioVisto) discoverMob(mi.mob, e->pos);
    }
}

// [chao] ---------------------------------------------------------------------
// [#95] Solta o saque: cada item cai com a prioridade do dono e dura mais no chão se for raro.
Game::SaqueSolto Game::soltarSaque(const std::vector<DropRoll>& itens, const Vec3& pos, EntityId dono) {
    SaqueSolto r;
    const DropRules& regras = data_.drops.regras();
    Inventory teste = inventario_;  // cabe tudo, somando o que já cai junto?
    struct Linha {
        int raridade;
        fe::LinhaSaque l;
    };
    std::vector<Linha> v;
    for (const DropRoll& s : itens) {
        const ItemDef* def = data_.itens.find(s.item);
        if (!def) continue;
        const int rar = static_cast<int>(def->raridade);
        const DropFeedback& fb = regras.feedback[static_cast<size_t>(rar)];
        chao_.drop(s.item, s.quantidade, pos, 0.8f, fb.duracaoMult, dono, regras.prioridadeDono);
        if (teste.add(s.item, s.quantidade) < s.quantidade) r.semEspaco = true;
        r.melhor = std::max(r.melhor, rar);
        v.push_back({rar, {std::to_string(s.quantidade) + "x " + def->nome, fe::ui::rarityColor(def->raridade), fb.destaque}});
    }
    std::stable_sort(v.begin(), v.end(), [](const Linha& a, const Linha& b) { return a.raridade > b.raridade; });
    for (Linha& l : v) r.linhas.push_back(std::move(l.l));
    return r;
}

// Pega `id` do chão para a mochila e acrescenta a linha do aviso. Devolve quanto coube.
int Game::coletarDoChao(uint32_t id, std::vector<fe::LinhaSaque>& linhas) {
    const GroundItem* g = chao_.find(id);
    if (!g) return 0;
    const ItemDef* d = data_.itens.find(g->item);
    const std::string nome = d ? d->nome : g->item;
    const int qtd = g->qtd;
    const std::string itemId = g->item;
    const std::string ponto = g->ponto;
    const int coube = inventario_.add(itemId, qtd);
    if (coube <= 0) return 0;
    chao_.take(id, coube);
    std::string linha = std::to_string(coube) + "x " + nome;
    if (coube < qtd) linha += " (o resto não coube)";
    if (glossario_.discoverItem(itemId)) linha += " · novo no glossário";  // [glossario]
    const bool destaque = d && d->raridade >= Rarity::Raro;
    linhas.push_back({linha, d ? fe::ui::rarityColor(d->raridade) : Color{150, 235, 255, 255}, destaque});
    if (!ponto.empty()) {  // [coletaveis] este não volta mais para o personagem
        coletados_.insert(ponto);
        linhas.push_back({"Achado escondido: " + std::to_string(coletados_.size()) + " de " +
                              std::to_string(data_.coletaveis.all().size()), fe::ui::cor::Ambar, false});
    }
    return coube;
}

void Game::pickUpLoot() {
    const GroundItem* g = chao_.find(alvoChao_);
    if (!g) return;
    const ItemDef* d = data_.itens.find(g->item);
    const std::string nome = d ? d->nome : g->item;
    const Vec3 pos = g->pos;
    std::vector<fe::LinhaSaque> linhas;
    if (coletarDoChao(alvoChao_, linhas) <= 0) {
        combatFx_.pushNotice(pos, "Mochila cheia", {nome + " ficou no chão"});
        sons_.back();
        return;
    }
    combatFx_.pushPickup(pos, "Item coletado", linhas);
    audio_.play(d ? data_.drops.regras().feedback[static_cast<size_t>(d->raridade)].som : std::string("saque"));  // [audio]
    alvoChao_ = 0;
}

// [#95] R: pega tudo o que está ao alcance, do mais perto ao mais longe, até acabar o espaço ou o peso.
void Game::pickUpAllLoot() {
    const Entity* p = world_.player();
    if (!p) return;
    const std::vector<uint32_t> ids = chao_.allNear(p->pos, data_.itens.config().raioColeta, world_.playerId());
    if (ids.empty()) return;
    std::vector<fe::LinhaSaque> linhas;
    int melhor = -1;
    int ficou = 0;
    for (uint32_t id : ids) {
        const GroundItem* g = chao_.find(id);
        const ItemDef* d = g ? data_.itens.find(g->item) : nullptr;
        if (coletarDoChao(id, linhas) > 0) {
            if (d) melhor = std::max(melhor, static_cast<int>(d->raridade));
        } else {
            ++ficou;
        }
    }
    std::stable_sort(linhas.begin(), linhas.end(), [](const fe::LinhaSaque& a, const fe::LinhaSaque& b) { return a.destaque && !b.destaque; });
    if (ficou > 0) linhas.push_back({"Mochila cheia: " + std::to_string(ficou) + (ficou > 1 ? " itens ficaram" : " item ficou") + " no chão", Color{255, 170, 80, 255}, false});
    if (linhas.empty()) return;
    combatFx_.pushPickup(p->pos, "Itens coletados", linhas);
    if (melhor >= 0) audio_.play(data_.drops.regras().feedback[static_cast<size_t>(melhor)].som);
    else sons_.back();
}

void Game::drawGroundLoot() {
    const float t = static_cast<float>(elapsed_);
    for (const GroundItem& g : chao_.all()) {
        const ItemDef* d = data_.itens.find(g.item);
        if (!d) continue;
        const Vector3 c = fe::toRl(g.pos);
        const Vector3 cam = activeCamera().position;
        if ((c.x - cam.x) * (c.x - cam.x) + (c.z - cam.z) * (c.z - cam.z) > distanciaDesenho_ * distanciaDesenho_) {
            if (!g.ponto.empty()) drawFeixeColetavel(g, fe::ui::rarityColor(d->raridade));  // só a luz, de longe
            continue;
        }
        if (!g.ponto.empty()) drawFeixeColetavel(g, fe::ui::rarityColor(d->raridade));
        const Color rc = fe::ui::rarityColor(d->raridade);
        const Color ic{d->cor[0], d->cor[1], d->cor[2], 255};
        const float fase = static_cast<float>(g.id) * 1.7f;
        const float flutua = 0.32f + 0.06f * std::sin(t * 2.2f + fase);
        const float giro = t * 1.2f + fase;
        const bool alvo = g.id == alvoChao_;
        // Arma: o próprio modelo deitado; o resto: cristal de dados na cor do item.
        if (!d->visual.modelo.empty()) {
            characters_.drawProp(d->visual.modelo, Vector3{c.x, c.y + flutua, c.z}, giro, d->visual.arco, Color{d->cor[0], d->cor[1], d->cor[2], 255});
        } else {
            const Vector3 meio{c.x, c.y + flutua, c.z};
            const float r = 0.13f;
            DrawCylinderEx(meio, Vector3{meio.x, meio.y + r * 1.3f, meio.z}, r, 0.0f, 4, ic);
            DrawCylinderEx(meio, Vector3{meio.x, meio.y - r * 1.3f, meio.z}, r, 0.0f, 4, ColorBrightness(ic, -0.3f));
        }
        // Brilho da raridade ([#95], drops.json > regras > feedback): coluna de luz, anéis no chão e halo;
        // épico e lendário ganham raios girando e o lendário uma segunda coluna mais fina e alta.
        const DropFeedback& fb = data_.drops.regras().feedback[static_cast<size_t>(d->raridade)];
        BeginBlendMode(BLEND_ADDITIVE);
        rlDisableDepthMask();
        const float pulso = 0.75f + 0.25f * std::sin(t * fb.pulso + fase);
        const float forca = (alvo ? 1.0f : 0.6f) * pulso;
        DrawCylinderEx(Vector3{c.x, c.y + 0.02f, c.z}, Vector3{c.x, c.y + fb.coluna, c.z}, 0.09f + 0.02f * static_cast<float>(fb.aneis), 0.0f, 10, Fade(rc, 0.35f * forca));
        for (int k = 0; k < fb.aneis; ++k) {
            DrawCircle3D(Vector3{c.x, c.y + 0.03f + 0.005f * static_cast<float>(k), c.z}, 0.35f + 0.08f * static_cast<float>(k),
                         Vector3{1, 0, 0}, 90.0f, Fade(rc, std::max(0.1f, 0.8f - 0.18f * static_cast<float>(k)) * forca));
        }
        DrawSphere(Vector3{c.x, c.y + flutua, c.z}, (alvo ? 0.3f : 0.22f) * (1.0f + fb.brilho * 2.0f), Fade(rc, fb.brilho * forca));
        if (d->raridade >= Rarity::Epico) {
            const int raios = d->raridade == Rarity::Lendario ? 4 : 2;
            for (int k = 0; k < raios; ++k) {
                const float ang = t * 1.4f + fase + static_cast<float>(k) * (kPi * 2.0f / static_cast<float>(raios));
                const Vector3 topo{c.x + std::cos(ang) * 0.5f, c.y + fb.coluna * 0.8f, c.z + std::sin(ang) * 0.5f};
                DrawCylinderEx(Vector3{c.x, c.y + 0.05f, c.z}, topo, 0.025f, 0.0f, 6, Fade(rc, 0.45f * forca));
            }
        }
        if (d->raridade == Rarity::Lendario) {
            DrawCylinderEx(Vector3{c.x, c.y + 0.02f, c.z}, Vector3{c.x, c.y + fb.coluna * 2.2f, c.z}, 0.03f, 0.0f, 6, Fade(WHITE, 0.30f * forca));
        }
        EndBlendMode();
        rlEnableDepthMask();
    }
}

} // namespace warlock
