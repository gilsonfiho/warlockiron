#include "item/Shop.hpp"

#include <algorithm>
#include <cmath>

namespace warlock {

namespace {
constexpr float kPesoBau = 1.0e6f;  // na prática sem limite (sem estourar a conta de quantos cabem)
}

bool ShopDef::load(const Json& j, const ItemRegistry& itens, std::string* err) {
    auto falha = [&](const std::string& m) {
        if (err) *err = "loja.json: " + m;
        return false;
    };
    try {
        vendedor = j.at("vendedor").get<std::string>();
        margem = j.value("margem", margem);
        capacidadeBau = std::max(1, j.value("capacidade_bau", capacidadeBau));
        estoque.clear();
        for (const Json& e : j.at("estoque")) {
            const std::string id = e.get<std::string>();
            const ItemDef* d = itens.find(id);
            if (!d || d->chave()) return falha("item inexistente ou de missão no estoque: " + id);
            estoque.push_back(id);
        }
    } catch (const std::exception& e) {
        return falha(e.what());
    }
    return true;
}

int ShopDef::price(const ItemDef& d) const {
    return std::max(1, static_cast<int>(std::ceil(static_cast<float>(d.valor) * margem)));
}

Inventory ShopDef::emptyChest(const ItemRegistry& itens) const { return Inventory(&itens, capacidadeBau, kPesoBau); }

const char* describe(TradeResult r) {
    switch (r) {
    case TradeResult::Ok: return "";
    case TradeResult::Vazio: return "Espaço vazio";
    case TradeResult::Missao: return "Item de missão fica com você";
    case TradeResult::SemEspaco: return "Sem espaço ou peso para isso";
    case TradeResult::SemSaldo: return "Créditos insuficientes";
    case TradeResult::NaoVendido: return "Não está à venda";
    }
    return "";
}

int transferItem(Inventory& de, int slot, int qtd, Inventory& para, TradeResult* motivo) {
    auto sai = [&](TradeResult r, int n) {
        if (motivo) *motivo = r;
        return n;
    };
    if (slot < 0 || slot >= de.capacidade() || de.slot(slot).empty() || qtd <= 0) return sai(TradeResult::Vazio, 0);
    const ItemStack st = de.slot(slot);
    const ItemDef* d = de.registry()->find(st.id);
    if (d && d->chave()) return sai(TradeResult::Missao, 0);
    const int foi = para.add(st.id, std::min(qtd, st.qtd));
    if (foi <= 0) return sai(TradeResult::SemEspaco, 0);
    de.removeAt(slot, foi);
    return sai(TradeResult::Ok, foi);
}

TradeResult buyItem(const ShopDef& loja, Inventory& mochila, const std::string& id, int qtd) {
    const ItemDef* d = mochila.registry()->find(id);
    if (!d || qtd <= 0 || std::find(loja.estoque.begin(), loja.estoque.end(), id) == loja.estoque.end()) {
        return TradeResult::NaoVendido;
    }
    const long long total = static_cast<long long>(loja.price(*d)) * qtd;
    if (total > mochila.moeda()) return TradeResult::SemSaldo;
    if (mochila.roomFor(id) < qtd) return TradeResult::SemEspaco;
    mochila.spend(static_cast<int>(total));
    mochila.add(id, qtd);
    return TradeResult::Ok;
}

ShopSpots placeShop(const CityLayout& cidade) {
    const Vec3 partida = cidade.spawnPoint();
    const int quarteirao = cidade.blockAt(partida);
    auto serve = [&](const Vec3& p) { return cidade.blockAt(p) == quarteirao && cidade.isFree(p, 0.9f); };
    // Anéis em volta do ponto de partida: o primeiro par de pontos livres e próximos entre si.
    auto procura = [&](const Vec3& centro, float rMin, float rMax, auto&& aceita, Vec3& out) {
        for (float r = rMin; r <= rMax; r += 0.5f) {
            for (int k = 0; k < 24; ++k) {
                const float a = static_cast<float>(k) * kPi / 12.0f;
                const Vec3 p{centro.x + std::cos(a) * r, partida.y, centro.z + std::sin(a) * r};
                if (serve(p) && aceita(p)) {
                    out = p;
                    return true;
                }
            }
        }
        return false;
    };
    ShopSpots s{partida, partida};
    bool achouBau = false;
    procura(partida, 4.0f, 20.0f, [&](const Vec3& v) {
        if (!procura(v, 2.8f, 4.0f, [&](const Vec3& b) { return distanceXZ(b, partida) >= 3.5f; }, s.bau)) return false;
        s.vendedor = v;
        achouBau = true;
        return true;
    }, s.vendedor);
    if (!achouBau) {
        s.vendedor = {partida.x + 4.0f, partida.y, partida.z};
        s.bau = {partida.x - 4.0f, partida.y, partida.z};
    }
    return s;
}

} // namespace warlock
