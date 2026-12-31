// [comercio] Baú de armazenamento e vendedor (#126). Regras em backend/item/Shop.
#include "Game.hpp"

#include <algorithm>

namespace warlock {

namespace {
constexpr float kAlcanceBau = 2.2f;
}

void Game::placeChest() {
    temComercio_ = realm_.current() == data_.mundos.initial();  // baú e vendedor ficam no Nexo
    bauAoAlcance_ = false;
    if (!temComercio_) return;
    comercio_ = placeShop(layout());
    const Vec3 b = comercio_.bau;
    TraceLog(LOG_INFO, "[comercio] baú em (%.1f, %.1f), vendedor em (%.1f, %.1f)", b.x, b.z, comercio_.vendedor.x, comercio_.vendedor.z);
    world_.addCollider(AABB{{b.x - 0.6f, b.y, b.z - 0.45f}, {b.x + 0.6f, b.y + 0.9f, b.z + 0.45f}});
}

void Game::resetChest(const Json& salvo) {
    negociando_ = false;
    bau_ = data_.lojas.emptyChest(data_.itens);
    std::string err;
    if (!salvo.is_null() && !bau_.fromJson(salvo, &err)) TraceLog(LOG_WARNING, "baú: %s", err.c_str());
}

void Game::updateComercio() {
    const Entity* p = world_.player();
    bauAoAlcance_ = false;
    if (conversa_.active()) {  // a loja que o diálogo abre é a de quem está falando
        const NpcState* n = npcs_.find(conversa_.npc());
        vendedor_ = n ? n->def.id : std::string();
    }
    if (!p || !p->combate.vivo || conversa_.active() || conduzindo_.active()) return;
    if (flags_.erase("abrir_loja")) {  // pedido no diálogo do vendedor
        openShop(vendedor_);
        return;
    }
    if (flags_.erase("abrir_forja")) {  // [forja] pedido ao ferreiro
        openForge();
        return;
    }
    bauAoAlcance_ = temComercio_ && alvoChao_ == 0 && alvoInteracao_ == kInvalidEntity && !p->montaria.ativa() &&
                    distanceXZ(p->pos, comercio_.bau) <= kAlcanceBau;
    if (bauAoAlcance_ && IsKeyPressed(KEY_E)) openTrade(fe::ui::TradeScreen::Modo::Bau);
}

void Game::openForge() {
    openInventory();
    if (flow_.current() != Screen::Inventario) return;
    forjando_ = true;
    inventarioUi_.enterForge(equipContext().racaId);
}

// NPC sem loja própria abre a primeira de loja.json.
void Game::openShop(const std::string& vendedor) {
    loja_ = data_.lojas.find(vendedor);
    if (!loja_) loja_ = &data_.lojas.lojas.front();
    openTrade(loja_->troca ? fe::ui::TradeScreen::Modo::Troca : fe::ui::TradeScreen::Modo::Loja);
}

void Game::openTrade(fe::ui::TradeScreen::Modo modo) {
    if (!flow_.handle(FlowEvent::Inventario)) return;  // usa a mesma "tela por cima" do inventário
    negociando_ = true;
    glossarioAberto_ = false;
    diarioAberto_ = false;
    tradeUi_.enter(modo);
    sons_.confirm();
}

fe::ui::TradeScreen::Context Game::tradeContext() const {
    fe::ui::TradeScreen::Context c;
    c.mochila = &inventario_;
    c.bau = &bau_;
    c.loja = loja_;
    c.combate = &data_.combate;
    c.quem = equipContext();
    c.habilidades = &data_.habilidades;
    c.icons = &itemIcons_;
    return c;
}

void Game::updateTrade(float dt) {
    using Tipo = fe::ui::TradeScreen::Action::Tipo;
    const auto a = tradeUi_.update(dt, tradeContext(), &sons_);
    auto nome = [&](const std::string& id) {
        const ItemDef* d = data_.itens.find(id);
        return d ? d->nome : id;
    };
    auto avisa = [&](const std::string& msg, bool ok) {
        tradeUi_.notify(msg, ok);
        ok ? sons_.confirm() : sons_.back();
    };
    switch (a.tipo) {
    case Tipo::Nenhuma:
        break;
    case Tipo::Fechar:
        negociando_ = false;
        flow_.handle(FlowEvent::Inventario);
        sons_.back();
        break;
    case Tipo::Guardar:
    case Tipo::Retirar: {
        const bool guarda = a.tipo == Tipo::Guardar;
        Inventory& de = guarda ? inventario_ : bau_;
        Inventory& para = guarda ? bau_ : inventario_;
        const std::string id = de.slot(a.espaco).id;
        TradeResult r = TradeResult::Ok;
        const int n = transferItem(de, a.espaco, a.qtd, para, &r);
        avisa(n > 0 ? std::to_string(n) + "x " + nome(id) + (guarda ? " no baú" : " na mochila") : describe(r), n > 0);
        break;
    }
    case Tipo::Vender: {
        const std::string id = inventario_.slot(a.espaco).id;
        DiscardResult motivo = DiscardResult::Ok;
        const int ganho = inventario_.sell(a.espaco, a.qtd, &motivo);
        const bool ok = motivo == DiscardResult::Ok;
        avisa(ok ? nome(id) + " vendido por " + std::to_string(ganho) + " cr" : describe(motivo), ok);
        break;
    }
    case Tipo::Comprar: {
        const TradeResult r = buyItem(*loja_, inventario_, a.id, a.qtd);
        const bool ok = r == TradeResult::Ok;
        avisa(ok ? std::to_string(a.qtd) + "x " + nome(a.id) + " comprado" : describe(r), ok);
        break;
    }
    case Tipo::Trocar: {  // [shopping]
        const std::string entregue = inventario_.slot(a.espaco).id;
        const TradeResult r = swapWeapon(*loja_, inventario_, a.espaco, a.id);
        const bool ok = r == TradeResult::Ok;
        if (ok) tradeUi_.clearOffer();
        avisa(ok ? nome(entregue) + " trocada por " + nome(a.id) : describe(r), ok);
        break;
    }
    }
    if (a.tipo == Tipo::Retirar || a.tipo == Tipo::Comprar || a.tipo == Tipo::Trocar) syncGlossaryInventory();
}

} // namespace warlock
