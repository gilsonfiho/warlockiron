#include "item/Inventory.hpp"

#include <algorithm>
#include <cmath>
#include <tuple>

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

const char* describe(DiscardResult r) {
    switch (r) {
    case DiscardResult::Ok: return "Ok";
    case DiscardResult::Vazio: return "Espaço vazio";
    case DiscardResult::Missao: return "Item de missão: não pode ser descartado nem vendido";
    case DiscardResult::Favorito: return "Item favorito: tire a marca antes";
    }
    return "";
}

const char* describe(CraftResult r) {
    switch (r) {
    case CraftResult::Ok: return "Criado";
    case CraftResult::SemMateriais: return "Faltam materiais";
    case CraftResult::SemEspaco: return "Mochila cheia";
    case CraftResult::NivelInsuficiente: return "Nível insuficiente para esta receita";
    case CraftResult::Favorito: return "Item favorito: tire a marca antes";
    case CraftResult::NaoDesmonta: return "Só equipamento pode ser desmontado";
    case CraftResult::SoNoFerreiro: return "Só o ferreiro faz esta peça";
    case CraftResult::SemCreditos: return "Créditos insuficientes para a mão de obra";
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
    : itens_(itens), espacos_(static_cast<size_t>(std::max(1, capacidade))), capacidadeBase_(std::max(1, capacidade)),
      pesoMax_(pesoMax) {}

bool Inventory::ajustarCapacidade() {
    int alvo = capacidadeBase_;
    for (const ItemStack& s : equipado_) {
        if (const ItemDef* d = s.empty() ? nullptr : def(s.id)) alvo += d->espacos;
    }
    if (alvo >= capacidade()) {
        espacos_.resize(static_cast<size_t>(alvo));
        return true;
    }
    std::vector<ItemStack> novos(espacos_.begin(), espacos_.begin() + alvo);
    auto vago = novos.begin();
    for (size_t i = static_cast<size_t>(alvo); i < espacos_.size(); ++i) {
        if (espacos_[i].empty()) continue;
        vago = std::find_if(vago, novos.end(), [](const ItemStack& s) { return s.empty(); });
        if (vago == novos.end()) return false;
        *vago = espacos_[i];
    }
    espacos_ = std::move(novos);
    return true;
}

Inventory::Inventory(const ItemRegistry* itens)
    : Inventory(itens, itens ? itens->config().capacidade : 24, itens ? itens->config().pesoMax : 45.0f) {}

const ItemDef* Inventory::def(const std::string& id) const { return itens_ ? itens_->find(id) : nullptr; }

float Inventory::unitWeight(const std::string& id) const {
    const ItemDef* d = def(id);
    return d ? d->pesoEfetivo() : 0.0f;  // item de missão não pesa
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
    for (auto& t : tinta_) t = {};  // [roupas]
    favoritos_.clear();
    chegada_.clear();
    recargas_.clear();
    contador_ = 0;
    moeda_ = 0;
    ajustarCapacidade();  // [#189] sem nada vestido: volta à capacidade base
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
    if (total > 0) chegada_[id] = ++contador_;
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
    const Inventory antes = *this;  // [#189] para desfazer se a troca de mochila não couber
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
    tinta_[static_cast<size_t>(d->slot)] = {};  // [roupas] peça nova vem sem tinta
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
    if (!ajustarCapacidade()) {
        *this = antes;
        return EquipResult::SemEspaco;
    }
    return EquipResult::Ok;
}

bool Inventory::unequip(EquipSlot es, int destino) {
    if (es == EquipSlot::Nenhum) return false;
    const Inventory antes = *this;  // [#189]
    ItemStack& e = equipado_[static_cast<size_t>(es)];
    if (e.empty()) return false;
    ItemStack* alvo = nullptr;
    if (destino >= 0 && destino < capacidade() && espacos_[static_cast<size_t>(destino)].empty()) {
        alvo = &espacos_[static_cast<size_t>(destino)];
    } else {
        for (ItemStack& s : espacos_) {
            if (s.empty()) {
                alvo = &s;
                break;
            }
        }
    }
    if (!alvo) return false;
    *alvo = e;
    e = {};
    tinta_[static_cast<size_t>(es)] = {};  // [roupas]
    if (ajustarCapacidade()) return true;
    *this = antes;  // o conteúdo não cabe sem a mochila
    return false;
}

ItemBonus Inventory::bonus() const {
    ItemBonus b;
    for (const ItemStack& s : equipado_) {
        if (const ItemDef* d = s.empty() ? nullptr : def(s.id)) b += d->bonus;
    }
    b += setBonus();
    return b;
}

int Inventory::setCount(const std::string& conjunto) const {
    int n = 0;
    if (conjunto.empty()) return 0;
    for (const ItemStack& s : equipado_) {
        const ItemDef* d = s.empty() ? nullptr : def(s.id);
        if (d && d->conjunto == conjunto) ++n;
    }
    return n;
}

ItemBonus Inventory::setBonus() const {
    ItemBonus b;
    if (!itens_) return b;
    for (const ItemSetDef& s : itens_->sets()) b += itemSetBonus(s, setCount(s.id));
    return b;
}

bool Inventory::dye(const std::array<uint8_t, 3>& cor) {
    bool algum = false;
    for (EquipSlot es : kBodySlots) {
        const size_t i = static_cast<size_t>(es);
        if (equipado_[i].empty()) continue;
        tinta_[i] = {true, cor};
        algum = true;
    }
    return algum;
}

bool Inventory::clearDye() {
    bool algum = false;
    for (auto& t : tinta_) {
        algum = algum || t.first;
        t = {};
    }
    return algum;
}

Outfit Inventory::outfit() const {
    auto peca = [&](EquipSlot es) {
        WornPiece w;
        const ItemStack& s = equipped(es);
        if (const ItemDef* d = s.empty() ? nullptr : def(s.id)) {
            w = wornPieceFor(*d);
            const auto& t = tinta_[static_cast<size_t>(es)];
            if (t.first) {  // tintura do jogador vence a tinta de fábrica
                w.tingida = true;
                w.tinta = t.second;
            }
        }
        return w;
    };
    Outfit o;
    for (EquipSlot es : kBodySlots) *outfitPiece(o, es) = peca(es);
    return o;
}

bool Inventory::use(int slot, ItemEffect* efeito) {
    const ItemStack& s = this->slot(slot);
    if (s.empty()) return false;
    const ItemDef* d = def(s.id);
    if (!d || !d->consumivel()) return false;
    if (cooldown(d->id) > 0.0f) return false;  // ainda em recarga: não gasta o item
    if (d->efeito.tinge && !dye(d->efeito.tinta)) return false;  // [roupas] nada vestido: não gasta
    if (d->efeito.limpaTinta && !clearDye()) return false;
    if (efeito) *efeito = d->efeito;
    if (d->efeito.recarga > 0.0f) recargas_[d->id] = d->efeito.recarga;
    removeAt(slot, 1);
    return true;
}

float Inventory::cooldown(const std::string& id) const {
    auto it = recargas_.find(id);
    return it == recargas_.end() ? 0.0f : it->second;
}

void Inventory::tick(float dt) {
    for (auto it = recargas_.begin(); it != recargas_.end();) {
        it->second -= dt;
        it = it->second <= 0.0f ? recargas_.erase(it) : std::next(it);
    }
}

// --- Descartar, vender, favoritar --------------------------------------------------
DiscardResult Inventory::canDiscard(int slot) const {
    const ItemStack& s = this->slot(slot);
    if (s.empty()) return DiscardResult::Vazio;
    const ItemDef* d = def(s.id);
    if (d && !d->descartavel()) return DiscardResult::Missao;
    if (isFavorite(s.id)) return DiscardResult::Favorito;
    return DiscardResult::Ok;
}

int Inventory::discard(int slot, int qtd, DiscardResult* motivo) {
    const DiscardResult r = canDiscard(slot);
    if (motivo) *motivo = r;
    return r == DiscardResult::Ok ? removeAt(slot, qtd) : 0;
}

DiscardResult Inventory::canSell(int slot) const { return canDiscard(slot); }  // mesmas travas

int Inventory::sellValue(int slot, int qtd) const {
    const ItemStack& s = this->slot(slot);
    const ItemDef* d = s.empty() ? nullptr : def(s.id);
    if (!d || !itens_) return 0;
    const int n = std::min(std::max(0, qtd), s.qtd);
    return static_cast<int>(std::floor(static_cast<float>(d->valor * n) * itens_->config().fracaoVenda));
}

int Inventory::sell(int slot, int qtd, DiscardResult* motivo) {
    const DiscardResult r = canSell(slot);
    if (motivo) *motivo = r;
    if (r != DiscardResult::Ok) return 0;
    const int ganho = sellValue(slot, qtd);
    removeAt(slot, qtd);
    earn(ganho);
    return ganho;
}

void Inventory::setFavorite(const std::string& id, bool fav) {
    if (!def(id)) return;
    if (fav) favoritos_.insert(id);
    else favoritos_.erase(id);
}

bool Inventory::toggleFavorite(const std::string& id) {
    setFavorite(id, !isFavorite(id));
    return isFavorite(id);
}

uint32_t Inventory::acquired(const std::string& id) const {
    auto it = chegada_.find(id);
    return it == chegada_.end() ? 0u : it->second;
}

// --- Arrastar, dividir, organizar ----------------------------------------------------
bool Inventory::moveSlot(int de, int para) {
    if (de == para || de < 0 || para < 0 || de >= capacidade() || para >= capacidade()) return false;
    ItemStack& a = espacos_[static_cast<size_t>(de)];
    ItemStack& b = espacos_[static_cast<size_t>(para)];
    if (a.empty()) return false;
    if (b.empty()) {
        b = a;
        a = {};
    } else if (a.id == b.id) {
        const int n = std::min(a.qtd, std::max(0, stackLimit(a.id) - b.qtd));
        if (n <= 0) return false;
        b.qtd += n;
        a.qtd -= n;
        if (a.qtd <= 0) a = {};
    } else {
        std::swap(a, b);
    }
    return true;
}

int Inventory::splitStack(int de, int qtd, int para) {
    if (de < 0 || de >= capacidade()) return -1;
    ItemStack& a = espacos_[static_cast<size_t>(de)];
    if (a.empty() || qtd <= 0 || qtd >= a.qtd) return -1;  // precisa sobrar pelo menos 1 na origem
    if (para < 0) {
        for (int i = 0; i < capacidade(); ++i) {
            if (espacos_[static_cast<size_t>(i)].empty()) {
                para = i;
                break;
            }
        }
    }
    if (para < 0 || para >= capacidade() || !espacos_[static_cast<size_t>(para)].empty()) return -1;
    espacos_[static_cast<size_t>(para)] = {a.id, qtd};
    a.qtd -= qtd;
    return para;
}

void Inventory::organize() {
    std::vector<ItemStack> todos;
    for (const ItemStack& s : espacos_) {
        if (s.empty()) continue;
        const int limite = stackLimit(s.id);
        int resta = s.qtd;
        for (ItemStack& t : todos) {  // completa pilhas já vistas
            if (resta > 0 && t.id == s.id && t.qtd < limite) {
                const int n = std::min(resta, limite - t.qtd);
                t.qtd += n;
                resta -= n;
            }
        }
        if (resta > 0) todos.push_back({s.id, resta});
    }
    auto chave = [&](const ItemStack& s) {
        const ItemDef* d = def(s.id);
        return std::make_tuple(d ? static_cast<int>(d->tipo) : 99, isFavorite(s.id) ? 0 : 1,
                               d ? -static_cast<int>(d->raridade) : 0, d ? d->nome : s.id);
    };
    std::stable_sort(todos.begin(), todos.end(), [&](const ItemStack& x, const ItemStack& y) { return chave(x) < chave(y); });
    for (ItemStack& s : espacos_) s = {};
    for (size_t i = 0; i < todos.size() && i < espacos_.size(); ++i) espacos_[i] = todos[i];
}

// --- Criação ---------------------------------------------------------------------------
CraftResult Inventory::checkCraft(const ItemRecipe& r, int nivel, bool forja) const {
    if (r.ferreiro && !forja) return CraftResult::SoNoFerreiro;
    if (nivel < r.nivel) return CraftResult::NivelInsuficiente;
    if (r.entradas.empty()) return CraftResult::SemMateriais;
    for (const ItemQuantity& q : r.entradas) {
        if (!has(q.id, q.qtd)) return CraftResult::SemMateriais;
    }
    for (const ItemQuantity& q : r.entradas) {
        const ItemDef* d = def(q.id);
        if (d && d->equipavel() && isFavorite(q.id)) return CraftResult::Favorito;
    }
    return r.creditos > moeda_ ? CraftResult::SemCreditos : CraftResult::Ok;
}

int Inventory::craftableTimes(const ItemRecipe& r) const {
    int vezes = r.entradas.empty() ? 0 : count(r.entradas.front().id) / r.entradas.front().qtd;
    for (const ItemQuantity& q : r.entradas) vezes = std::min(vezes, count(q.id) / q.qtd);
    if (r.creditos > 0) vezes = std::min(vezes, moeda_ / r.creditos);
    return vezes;
}

CraftResult Inventory::canSalvage(int slot) const {
    const ItemStack& s = this->slot(slot);
    const ItemDef* d = s.empty() ? nullptr : def(s.id);
    if (!d || itens_->salvage(*d).empty()) return CraftResult::NaoDesmonta;
    return isFavorite(d->id) ? CraftResult::Favorito : CraftResult::Ok;
}

CraftResult Inventory::salvage(int slot) {
    const CraftResult r = canSalvage(slot);
    if (r != CraftResult::Ok) return r;
    Inventory teste = *this;  // ensaia: ou cabe tudo, ou nada muda
    const std::vector<ItemQuantity>& rende = itens_->salvage(*def(this->slot(slot).id));
    teste.removeAt(slot, 1);
    for (const ItemQuantity& q : rende) {
        if (teste.add(q.id, q.qtd) < q.qtd) return CraftResult::SemEspaco;
    }
    *this = std::move(teste);
    return CraftResult::Ok;
}

CraftResult Inventory::craft(const ItemRecipe& r, int nivel, bool forja) {
    if (const CraftResult c = checkCraft(r, nivel, forja); c != CraftResult::Ok) return c;
    Inventory teste = *this;  // ensaia: só vale se a saída couber depois de gastar as entradas
    for (const ItemQuantity& q : r.entradas) teste.remove(q.id, q.qtd);
    if (teste.add(r.saida.id, r.saida.qtd) < r.saida.qtd) return CraftResult::SemEspaco;
    teste.spend(r.creditos);
    *this = std::move(teste);
    return CraftResult::Ok;
}

void Inventory::earn(int creditos) { moeda_ += std::max(0, creditos); }

bool Inventory::spend(int creditos) {
    if (creditos < 0 || creditos > moeda_) return false;
    moeda_ -= creditos;
    return true;
}

void Inventory::giveStarterKit(const std::string& racaId, const ClassDef* classe) {
    if (!itens_) return;
    const InventoryConfig& cfg = itens_->config();
    std::vector<ItemQuantity> kit = classe ? classe->kitInicial(racaId) : std::vector<ItemQuantity>{};
    if (kit.empty()) kit = cfg.kitInicial(racaId);
    for (const ItemQuantity& k : kit) add(k.id, k.qtd);
    earn(cfg.moedaInicial);
}

void Inventory::equiparVazios(const EquipContext& ctx) {
    for (int i = 0; i < capacidade(); ++i) {
        const ItemStack& st = slot(i);
        const ItemDef* d = st.empty() ? nullptr : def(st.id);
        if (d && d->equipavel() && equipped(d->slot).empty()) equip(i, ctx);
    }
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
    Json tintas = Json::object();  // [roupas] saves antigos não têm; leitura trata como sem tinta
    for (int i = 0; i < kEquipSlots; ++i) {
        const auto& t = tinta_[static_cast<size_t>(i)];
        if (t.first && !equipado_[static_cast<size_t>(i)].empty()) {
            tintas[equipSlotId(static_cast<EquipSlot>(i))] = Json::array({t.second[0], t.second[1], t.second[2]});
        }
    }
    Json fav = Json::array();
    for (const std::string& id : favoritos_) fav.push_back(id);
    Json out{{"formato", kFormato}, {"moeda", moeda_}, {"mochila", mochila}, {"equipado", equip}, {"favoritos", fav}};
    if (!tintas.empty()) out["tintas"] = tintas;
    return out;
}

bool Inventory::fromJson(const Json& j, std::string* err) {
    try {
        clear();
        moeda_ = std::max(0, j.value("moeda", 0));
        const int formato = j.value("formato", 1);
        std::vector<std::pair<EquipSlot, std::string>> migradas;
        if (j.contains("equipado") && j["equipado"].is_object()) {
            for (const auto& [chave, valor] : j["equipado"].items()) {
                const EquipSlot es = equipSlotFromId(chave);
                if (es == EquipSlot::Nenhum || !valor.is_string()) continue;
                const ItemDef* d = def(valor.get<std::string>());
                if (!d || !d->equipavel()) continue;
                if (d->slot == es) equipado_[static_cast<size_t>(es)] = {d->id, 1};
                else if (formato < 3 && es == EquipSlot::Pernas) migradas.push_back({d->slot, d->id});  // botas eram "pernas"
            }
        }
        // [roupas] Save de antes dos slots novos: a peça vai para o slot dela e, para ninguém voltar descalço ou
        // sem calça (o modelo antigo cobria as duas coisas), a outra metade recebe uma peça comum.
        const bool tinhaPernas = formato < 3 && j.contains("equipado") && j["equipado"].contains("pernas");
        for (const auto& [es, id] : migradas) {
            if (equipado_[static_cast<size_t>(es)].empty()) equipado_[static_cast<size_t>(es)] = {id, 1};
        }
        if (tinhaPernas && itens_) {
            for (const std::string& id : itens_->config().roupaSaveAntigo) {
                const ItemDef* d = def(id);
                if (d && d->equipavel() && equipado_[static_cast<size_t>(d->slot)].empty()) equipado_[static_cast<size_t>(d->slot)] = {id, 1};
            }
        }
        if (j.contains("tintas") && j["tintas"].is_object()) {  // [roupas]
            for (const auto& [chave, valor] : j["tintas"].items()) {
                EquipSlot es = equipSlotFromId(chave);
                if (es == EquipSlot::Pernas && !migradas.empty()) es = migradas.front().first;  // a tinta acompanha a peça
                if (es == EquipSlot::Nenhum || !valor.is_array() || valor.size() < 3 || equipado_[static_cast<size_t>(es)].empty()) continue;
                tinta_[static_cast<size_t>(es)] = {true, {static_cast<uint8_t>(valor[0].get<int>()), static_cast<uint8_t>(valor[1].get<int>()),
                                                         static_cast<uint8_t>(valor[2].get<int>())}};
            }
        }
        // formato 1 não tinha favoritos; itens que sumiram dos dados saem da lista.
        if (j.contains("favoritos") && j["favoritos"].is_array()) {
            for (const Json& f : j["favoritos"]) {
                if (f.is_string() && def(f.get<std::string>())) favoritos_.insert(f.get<std::string>());
            }
        }
        ajustarCapacidade();  // [#189] os espaços da mochila vestida existem antes de ler o conteúdo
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
