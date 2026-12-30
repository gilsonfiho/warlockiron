#include "item/Shop.hpp"

#include <algorithm>
#include <cmath>

namespace warlock {

namespace {
constexpr float kPesoBau = 1.0e6f;  // na prática sem limite (sem estourar a conta de quantos cabem)
}

bool ShopDatabase::load(const Json& j, const ItemRegistry& itens, std::string* err) {
    auto falha = [&](const std::string& m) {
        if (err) *err = "loja.json: " + m;
        return false;
    };
    try {
        capacidadeBau = std::max(1, j.value("capacidade_bau", capacidadeBau));
        lojas.clear();
        for (const Json& l : j.at("lojas")) {
            ShopDef s;
            s.vendedor = l.at("vendedor").get<std::string>();
            s.titulo = l.at("titulo").get<std::string>();
            s.margem = l.value("margem", s.margem);
            s.troca = l.value("troca", s.troca);
            s.fracaoTroca = l.value("fracao_troca", s.fracaoTroca);
            if (find(s.vendedor)) return falha("vendedor repetido: " + s.vendedor);
            for (const Json& e : l.at("estoque")) {
                const std::string id = e.get<std::string>();
                const ItemDef* d = itens.find(id);
                if (!d || d->chave()) return falha("item inexistente ou de missão no estoque: " + id);
                if (s.troca && d->tipo != ItemType::Arma) return falha("só armas entram na troca: " + id);
                s.estoque.push_back(id);
            }
            lojas.push_back(std::move(s));
        }
    } catch (const std::exception& e) {
        return falha(e.what());
    }
    if (lojas.empty()) return falha("nenhuma loja");
    return true;
}

const ShopDef* ShopDatabase::find(const std::string& vendedor) const {
    const auto it = std::find_if(lojas.begin(), lojas.end(), [&](const ShopDef& s) { return s.vendedor == vendedor; });
    return it == lojas.end() ? nullptr : &*it;
}

Inventory ShopDatabase::emptyChest(const ItemRegistry& itens) const { return Inventory(&itens, capacidadeBau, kPesoBau); }

int ShopDef::price(const ItemDef& d) const {
    return std::max(1, static_cast<int>(std::ceil(static_cast<float>(d.valor) * margem)));
}

bool ShopDef::sells(const std::string& id) const { return std::find(estoque.begin(), estoque.end(), id) != estoque.end(); }

int ShopDef::tradePrice(const ItemDef& da, const ItemDef& quer) const {
    return std::max(0, price(quer) - static_cast<int>(std::floor(static_cast<float>(da.valor) * fracaoTroca)));
}

const char* describe(TradeResult r) {
    switch (r) {
    case TradeResult::Ok: return "";
    case TradeResult::Vazio: return "Espaço vazio";
    case TradeResult::Missao: return "Item de missão fica com você";
    case TradeResult::SemEspaco: return "Sem espaço ou peso para isso";
    case TradeResult::SemSaldo: return "Créditos insuficientes";
    case TradeResult::NaoVendido: return "Não está à venda";
    case TradeResult::NaoArma: return "Aqui só se trocam armas";
    case TradeResult::Favorito: return "Item favorito: tire a estrela no inventário";
    case TradeResult::MesmoItem: return "Você já está entregando essa arma";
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
    if (!d || qtd <= 0 || loja.troca || !loja.sells(id)) return TradeResult::NaoVendido;
    const long long total = static_cast<long long>(loja.price(*d)) * qtd;
    if (total > mochila.moeda()) return TradeResult::SemSaldo;
    if (mochila.roomFor(id) < qtd) return TradeResult::SemEspaco;
    mochila.spend(static_cast<int>(total));
    mochila.add(id, qtd);
    return TradeResult::Ok;
}

TradeResult canOffer(const Inventory& mochila, int slot) {
    if (slot < 0 || slot >= mochila.capacidade() || mochila.slot(slot).empty()) return TradeResult::Vazio;
    const ItemDef* d = mochila.registry()->find(mochila.slot(slot).id);
    if (!d || d->tipo != ItemType::Arma) return TradeResult::NaoArma;
    return mochila.isFavorite(d->id) ? TradeResult::Favorito : TradeResult::Ok;
}

TradeResult swapWeapon(const ShopDef& loja, Inventory& mochila, int slot, const std::string& id) {
    if (const TradeResult r = canOffer(mochila, slot); r != TradeResult::Ok) return r;
    const ItemDef* quer = mochila.registry()->find(id);
    if (!quer || !loja.troca || !loja.sells(id)) return TradeResult::NaoVendido;
    const ItemDef& da = *mochila.registry()->find(mochila.slot(slot).id);
    if (da.id == id) return TradeResult::MesmoItem;
    Inventory depois = mochila;  // a arma entregue libera espaço e peso antes de a nova entrar
    depois.removeAt(slot, 1);
    if (!depois.spend(loja.tradePrice(da, *quer))) return TradeResult::SemSaldo;
    if (depois.add(id) != 1) return TradeResult::SemEspaco;
    mochila = std::move(depois);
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
