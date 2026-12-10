// [inventario] Inventário do jogador: kit inicial, save, tela (tecla I) e
// bônus do equipamento na ficha. A lógica fica em backend/item.
#include "Game.hpp"

#include <algorithm>

namespace warlock {

EquipContext Game::equipContext() const {
    EquipContext ctx;
    if (const Entity* p = world_.player()) {
        ctx.racaId = p->racaId;
        if (const RaceDef* r = data_.racas.find(p->racaId)) ctx.atributos = effectiveAttributes(*r, p->progresso);
        ctx.nivel = p->progresso.nivel;
    }
    return ctx;
}

void Game::newInventory(const std::string& raca) {
    inventario_ = Inventory(&data_.itens);
    inventario_.giveStarterKit(raca);
    // Começa vestindo o que o kit trouxe.
    const EquipContext ctx = equipContext();
    for (int i = 0; i < inventario_.capacidade(); ++i) {
        const ItemStack& st = inventario_.slot(i);
        const ItemDef* d = st.empty() ? nullptr : data_.itens.find(st.id);
        if (d && d->equipavel() && inventario_.equipped(d->slot).empty()) inventario_.equip(i, ctx);
    }
    applyEquipment(true);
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
}

void Game::applyEquipment(bool encher) {
    Entity* p = world_.player();
    const RaceDef* r = p ? data_.racas.find(p->racaId) : nullptr;
    if (!r) return;
    const DerivedStats base = computeStats(*r, p->progresso, data_.progressao);  // raça + nível
    const ItemBonus b = inventario_.bonus();
    p->stats.vidaMax = std::max(1.0f, base.vidaMax + b.vida);
    p->stats.energiaMax = std::max(0.0f, base.energiaMax + b.energia);
    p->stats.vida = encher ? p->stats.vidaMax : std::min(p->stats.vida, p->stats.vidaMax);
    p->stats.energia = encher ? p->stats.energiaMax : std::min(p->stats.energia, p->stats.energiaMax);
    p->velocidade = base.velocidade * std::max(0.5f, 1.0f + b.velocidade);
    // [armas] a arma equipada vale no combate (dano, alcance, golpes) e aparece na mão
    p->combate.bonusDano = b.dano;
    p->combate.defesa = b.defesa;
    const ItemStack& arma = inventario_.equipped(EquipSlot::Arma);
    const ItemDef* d = arma.empty() ? nullptr : data_.itens.find(arma.id);
    p->combate.arma = d ? d->armaCombate : std::string();
    p->empunhada = d ? d->visual : WeaponVisual{};
    p->combate.comboSeq.clear();  // trocar de arma zera o combo em andamento
    p->combate.comboTempo = 0.0f;
}

void Game::openInventory() {
    if (flow_.handle(FlowEvent::Inventario)) {
        inventarioUi_.enter();
        sons_.confirm();
    }
}

fe::ui::InventoryScreen::Context Game::inventoryContext() const {
    fe::ui::InventoryScreen::Context c;
    c.inv = &inventario_;
    c.racas = &data_.racas;
    c.quem = equipContext();
    if (const Entity* p = world_.player()) c.nomeJogador = p->nome;
    return c;
}

void Game::updateInventory(float dt) {
    using Tipo = fe::ui::InventoryScreen::Action::Tipo;
    const auto acao = inventarioUi_.update(dt, inventoryContext(), &sons_);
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
        const bool ok = inventario_.unequip(acao.slot);
        inventarioUi_.notify(ok ? nome(id) + " guardado na mochila" : describe(EquipResult::SemEspaco), ok);
        if (ok) applyEquipment();
        ok ? sons_.confirm() : sons_.back();
        break;
    }
    case Tipo::Usar: {
        const std::string id = inventario_.slot(acao.espaco).id;
        ItemEffect ef;
        Entity* p = world_.player();
        if (p && inventario_.use(acao.espaco, &ef)) {
            p->stats.vida = std::min(p->stats.vidaMax, p->stats.vida + ef.vida);
            p->stats.energia = std::min(p->stats.energiaMax, p->stats.energia + ef.energia);
            inventarioUi_.notify(nome(id) + " usado", true);
            sons_.confirm();
        }
        break;
    }
    case Tipo::Descartar: {
        const std::string id = inventario_.slot(acao.espaco).id;
        if (inventario_.removeAt(acao.espaco, 1) > 0) {
            inventarioUi_.notify(nome(id) + " descartado", true);
            sons_.back();
        }
        break;
    }
    }
}

} // namespace warlock
