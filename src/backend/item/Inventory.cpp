#include "item/Inventory.hpp"

#include <algorithm>
#include <cmath>

namespace warlock {

namespace {
constexpr float kEps = 1e-4f;
const ItemStack kVazio{};
} // namespace

const char* describe(EquipResult r) {
    switch (r) {
    case EquipResult::Ok: return "Equipado";
    case EquipResult::EspacoVazio: return "Espaço vazio";
    case EquipResult::NaoEquipavel: return "Este item não pode ser equipado";
    case EquipResult::RacaIncompativel: return "Sua raça não pode usar este item";
    case EquipResult::NivelInsuficiente: return "Nível insuficiente";
    case EquipResult::AtributoInsuficiente: return "Atributos insuficientes";
    case EquipResult::SemEspaco: return "Mochila cheia";
    }
    return "";
}

EquipResult checkRequirements(const ItemDef& d, const EquipContext& ctx) {
    if (!d.equipavel()) return EquipResult::NaoEquipavel;
    const auto& racas = d.requisitos.racas;
    if (!racas.empty() && std::find(racas.begin(), racas.end(), ctx.racaId) == racas.end()) {
        return EquipResult::RacaIncompativel;
    }
    if (ctx.nivel < d.requisitos.nivel) return EquipResult::NivelInsuficiente;
    const Attributes& m = d.requisitos.minimo;
    const Attributes& a = ctx.atributos;
    if (a.forca < m.forca || a.agilidade < m.agilidade || a.intelecto < m.intelecto || a.vigor < m.vigor ||
        a.tecnologia < m.tecnologia || a.magia < m.magia) {
        return EquipResult::AtributoInsuficiente;
    }
    return EquipResult::Ok;
}

Inventory::Inventory(const ItemRegistry* itens, int capacidade, float pesoMax)
    : itens_(itens), espacos_(static_cast<size_t>(std::max(1, capacidade))), pesoMax_(pesoMax) {}

Inventory::Inventory(const ItemRegistry* itens)
    : Inventory(itens, itens ? itens->config().capacidade : 24, itens ? itens->config().pesoMax : 45.0f) {}

const ItemDef* Inventory::def(const std::string& id) const { return itens_ ? itens_->find(id) : nullptr; }

float Inventory::unitWeight(const std::string& id) const {
    const ItemDef* d = def(id);
    return d ? d->peso : 0.0f;
}

int Inventory::stackLimit(const std::string& id) const {
    const ItemDef* d = def(id);
    return d ? d->pilha : 1;
}

float Inventory::peso() const {
    float total = 0.0f;
    for (const ItemStack& s : espacos_) {
        if (!s.empty()) total += unitWeight(s.id) * static_cast<float>(s.qtd);
    }
    for (const ItemStack& s : equipado_) {
        if (!s.empty()) total += unitWeight(s.id);
    }
    return total;
}

const ItemStack& Inventory::slot(int i) const {
    if (i < 0 || i >= capacidade()) return kVazio;
    return espacos_[static_cast<size_t>(i)];
}

int Inventory::freeSlots() const {
    return static_cast<int>(std::count_if(espacos_.begin(), espacos_.end(), [](const ItemStack& s) { return s.empty(); }));
}

void Inventory::clear() {
    for (ItemStack& s : espacos_) s = {};
    for (ItemStack& s : equipado_) s = {};
    moeda_ = 0;
}

int Inventory::roomFor(const std::string& id) const {
    if (!def(id)) return 0;
    const int limite = stackLimit(id);
    int espaco = 0;
    for (const ItemStack& s : espacos_) {
        if (s.empty()) espaco += limite;
        else if (s.id == id) espaco += std::max(0, limite - s.qtd);
    }
    const float w = unitWeight(id);
    if (w > 0.0f) {
        const int porPeso = static_cast<int>(std::floor((pesoMax_ - peso() + kEps) / w));
        espaco = std::min(espaco, std::max(0, porPeso));
    }
    return espaco;
}

int Inventory::add(const std::string& id, int qtd) {
    int resta = std::min(std::max(0, qtd), roomFor(id));
    const int total = resta;
    const int limite = stackLimit(id);
    for (ItemStack& s : espacos_) {  // completa pilhas existentes
        if (resta == 0) break;
        if (!s.empty() && s.id == id && s.qtd < limite) {
            const int n = std::min(resta, limite - s.qtd);
            s.qtd += n;
            resta -= n;
        }
    }
    for (ItemStack& s : espacos_) {  // depois ocupa espaços vazios
        if (resta == 0) break;
        if (s.empty()) {
            const int n = std::min(resta, limite);
            s = {id, n};
            resta -= n;
        }
    }
    return total - resta;
}

int Inventory::remove(const std::string& id, int qtd) {
    int resta = std::max(0, qtd);
    for (int i = capacidade() - 1; i >= 0 && resta > 0; --i) {
        if (espacos_[static_cast<size_t>(i)].id == id) resta -= removeAt(i, resta);
    }
    return std::max(0, qtd) - resta;
}

int Inventory::removeAt(int slot, int qtd) {
    if (slot < 0 || slot >= capacidade()) return 0;
    ItemStack& s = espacos_[static_cast<size_t>(slot)];
    if (s.empty()) return 0;
    const int n = std::min(std::max(0, qtd), s.qtd);
    s.qtd -= n;
    if (s.qtd <= 0) s = {};
    return n;
}

int Inventory::count(const std::string& id) const {
    int n = 0;
    for (const ItemStack& s : espacos_) {
        if (!s.empty() && s.id == id) n += s.qtd;
    }
    return n;
}

EquipResult Inventory::equip(int slot, const EquipContext& ctx) {
    if (slot < 0 || slot >= capacidade() || espacos_[static_cast<size_t>(slot)].empty()) {
        return EquipResult::EspacoVazio;
    }
    ItemStack& origem = espacos_[static_cast<size_t>(slot)];
    const ItemDef* d = def(origem.id);
    if (!d) return EquipResult::NaoEquipavel;
    const EquipResult r = checkRequirements(*d, ctx);
    if (r != EquipResult::Ok) return r;

    ItemStack& alvo = equipado_[static_cast<size_t>(d->slot)];
    const ItemStack anterior = alvo;
    // O item anterior volta para o espaço liberado; se a origem era uma pilha,
    // precisa de outro espaço livre.
    if (!anterior.empty() && origem.qtd > 1 && freeSlots() == 0) return EquipResult::SemEspaco;
    const std::string id = origem.id;
    removeAt(slot, 1);
    alvo = {id, 1};
    if (!anterior.empty()) {
        ItemStack& destino = espacos_[static_cast<size_t>(slot)];
        if (destino.empty()) {
            destino = anterior;
        } else {
            for (ItemStack& s : espacos_) {
                if (s.empty()) {
                    s = anterior;
                    break;
                }
            }
        }
    }
    return EquipResult::Ok;
}

bool Inventory::unequip(EquipSlot es) {
    if (es == EquipSlot::Nenhum) return false;
    ItemStack& e = equipado_[static_cast<size_t>(es)];
    if (e.empty()) return false;
    for (ItemStack& s : espacos_) {
        if (s.empty()) {
            s = e;
            e = {};
            return true;
        }
    }
    return false;
}

ItemBonus Inventory::bonus() const {
    ItemBonus b;
    for (const ItemStack& s : equipado_) {
        if (const ItemDef* d = s.empty() ? nullptr : def(s.id)) b += d->bonus;
    }
    return b;
}

Outfit Inventory::outfit() const {
    auto peca = [&](EquipSlot es) {
        WornPiece w;
        const ItemStack& s = equipped(es);
        if (const ItemDef* d = s.empty() ? nullptr : def(s.id)) {
            w.item = d->id;
            w.cor = d->cor;
        }
        return w;
    };
    Outfit o;
    o.cabeca = peca(EquipSlot::Cabeca);
    o.torso = peca(EquipSlot::Torso);
    o.pernas = peca(EquipSlot::Pernas);
    return o;
}

bool Inventory::use(int slot, ItemEffect* efeito) {
    const ItemStack& s = this->slot(slot);
    if (s.empty()) return false;
    const ItemDef* d = def(s.id);
    if (!d || !d->consumivel()) return false;
    if (efeito) *efeito = d->efeito;
    removeAt(slot, 1);
    return true;
}

void Inventory::earn(int creditos) { moeda_ += std::max(0, creditos); }

bool Inventory::spend(int creditos) {
    if (creditos < 0 || creditos > moeda_) return false;
    moeda_ -= creditos;
    return true;
}

void Inventory::giveStarterKit(const std::string& racaId) {
    if (!itens_) return;
    const InventoryConfig& cfg = itens_->config();
    for (const ItemQuantity& k : cfg.kitInicial(racaId)) add(k.id, k.qtd);
    earn(cfg.moedaInicial);
}

Json Inventory::toJson() const {
    Json mochila = Json::array();
    for (size_t i = 0; i < espacos_.size(); ++i) {
        const ItemStack& s = espacos_[i];
        if (!s.empty()) mochila.push_back({{"espaco", i}, {"id", s.id}, {"qtd", s.qtd}});
    }
    Json equip = Json::object();
    for (int i = 0; i < kEquipSlots; ++i) {
        const ItemStack& s = equipado_[static_cast<size_t>(i)];
        if (!s.empty()) equip[equipSlotId(static_cast<EquipSlot>(i))] = s.id;
    }
    return Json{{"formato", kFormato}, {"moeda", moeda_}, {"mochila", mochila}, {"equipado", equip}};
}

bool Inventory::fromJson(const Json& j, std::string* err) {
    try {
        clear();
        moeda_ = std::max(0, j.value("moeda", 0));
        if (j.contains("equipado") && j["equipado"].is_object()) {
            for (const auto& [chave, valor] : j["equipado"].items()) {
                const EquipSlot es = equipSlotFromId(chave);
                if (es == EquipSlot::Nenhum || !valor.is_string()) continue;
                const ItemDef* d = def(valor.get<std::string>());
                if (d && d->slot == es) equipado_[static_cast<size_t>(es)] = {d->id, 1};
            }
        }
        std::vector<ItemStack> sobras;
        for (const Json& e : j.value("mochila", Json::array())) {
            const std::string id = e.value("id", "");
            const int qtd = std::min(e.value("qtd", 0), stackLimit(id));
            if (!def(id) || qtd <= 0) continue;  // item removido dos dados
            const int i = e.value("espaco", -1);
            if (i >= 0 && i < capacidade() && espacos_[static_cast<size_t>(i)].empty()) {
                espacos_[static_cast<size_t>(i)] = {id, qtd};
            } else {
                sobras.push_back({id, qtd});
            }
        }
        for (const ItemStack& s : sobras) add(s.id, s.qtd);
        return true;
    } catch (const std::exception& e) {
        if (err) *err = std::string("inventário: ") + e.what();
        clear();
        return false;
    }
}

} // namespace warlock
