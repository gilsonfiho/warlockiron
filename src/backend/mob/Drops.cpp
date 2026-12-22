#include "mob/Drops.hpp"

#include <algorithm>
#include <cmath>
#include <stdexcept>

namespace warlock {

namespace {
constexpr const char* kRarId[5] = {"comum", "incomum", "raro", "epico", "lendario"};

int rarIndex(Rarity r) { return static_cast<int>(r); }

bool parseRar(const std::string& s, Rarity& out) {
    for (int i = 0; i < 5; ++i) {
        if (s == kRarId[i]) {
            out = static_cast<Rarity>(i);
            return true;
        }
    }
    return false;
}

[[noreturn]] void fail(const std::string& msg) { throw std::runtime_error(msg); }

std::vector<std::string> stringList(const Json& j, const char* chave) {
    std::vector<std::string> out;
    if (!j.contains(chave)) return out;
    const Json& v = j.at(chave);
    if (v.is_string()) out.push_back(v.get<std::string>());
    else for (const Json& s : v) out.push_back(s.get<std::string>());
    return out;
}

bool contains(const std::vector<std::string>& v, const std::string& s) {
    return std::find(v.begin(), v.end(), s) != v.end();
}

DropLine parseLine(const Json& j, const std::string& onde) {
    DropLine l;
    l.item = j.at("item").get<std::string>();
    l.peso = j.value("peso", l.peso);
    l.min = j.value("min", l.min);
    l.max = j.value("max", std::max(l.min, l.max));
    l.nivelMin = j.value("nivel_min", l.nivelMin);
    l.nivelMax = j.value("nivel_max", l.nivelMax);
    if (l.peso <= 0.0f || l.min < 1 || l.max < l.min || l.nivelMin < 0 || l.nivelMax < 0 ||
        (l.nivelMax > 0 && l.nivelMax < l.nivelMin)) {
        fail(onde + ": item '" + l.item + "' com peso, quantidade ou nível inválido");
    }
    return l;
}

DropGroup parseGroup(const Json& j, const std::string& tabela) {
    DropGroup g;
    g.id = j.at("id").get<std::string>();
    const std::string onde = "tabela '" + tabela + "', grupo '" + g.id + "'";
    g.chance = j.value("chance", g.chance);
    if (j.contains("rolagens")) {
        const Json& r = j.at("rolagens");
        if (r.is_array()) {
            g.rolagensMin = r.at(0).get<int>();
            g.rolagensMax = r.at(1).get<int>();
        } else {
            g.rolagensMin = g.rolagensMax = r.get<int>();
        }
    }
    g.porRaridade = j.value("por_raridade", false);
    g.garantido = j.value("garantido", false);
    g.impulso = j.value("impulso_raridade", g.impulso);
    if (g.chance < 0.0f || g.chance > 1.0f || g.rolagensMin < 1 || g.rolagensMax < g.rolagensMin || g.impulso <= 0.0f) {
        fail(onde + ": chance ou rolagens inválidas");
    }
    for (const Json& l : j.at("linhas")) g.linhas.push_back(parseLine(l, onde));
    if (g.linhas.empty()) fail(onde + ": sem linhas");
    return g;
}

DropCondition parseCondition(const Json& j) {
    DropCondition c;
    c.mundos = stringList(j, "mundo");
    c.origens = stringList(j, "origem");
    c.distritos = stringList(j, "distrito");
    c.nivelMin = j.value("nivel_min", 0);
    c.nivelMax = j.value("nivel_max", 0);
    c.tempoRestanteMin = j.value("tempo_restante_min", -1.0f);
    return c;
}

DropLayer parseLayer(const Json& j, const std::string& tabela) {
    DropLayer l;
    l.id = j.value("id", std::string());
    if (j.contains("quando")) l.quando = parseCondition(j.at("quando"));
    const std::string modo = j.value("modo", std::string("soma"));
    if (modo != "soma" && modo != "substitui") fail("tabela '" + tabela + "': camada com modo '" + modo + "' inválido");
    l.substitui = modo == "substitui";
    for (const Json& g : j.at("grupos")) l.grupos.push_back(parseGroup(g, tabela));
    return l;
}

void mergeGroup(std::vector<DropGroup>& dst, const DropGroup& g) {
    for (DropGroup& x : dst) {
        if (x.id == g.id) {
            x = g;
            return;
        }
    }
    dst.push_back(g);
}

// Marca raridade e tipo de cada linha de um grupo (e confere que o item existe).
bool bindGroups(std::vector<DropGroup>& gs, const ItemRegistry& itens, const std::string& onde, std::string* err) {
    for (DropGroup& g : gs) {
        for (DropLine& l : g.linhas) {
            const ItemDef* d = itens.find(l.item);
            if (!d) {
                if (err) *err = "drops.json: " + onde + " aponta para item inexistente: " + l.item;
                return false;
            }
            l.raridade = d->raridade;
            l.equipamento = d->equipavel();
        }
    }
    return true;
}

bool levelOk(const DropLine& l, int nivel) {
    return nivel >= l.nivelMin && (l.nivelMax <= 0 || nivel <= l.nivelMax);
}
} // namespace

// ---------------------------------------------------------------------------

DropRules::DropRules() {
    feedback[0] = {1.0f, 0.9f, 1, 0.05f, 2.5f, "saque", false};
    feedback[1] = {1.0f, 1.3f, 2, 0.08f, 3.0f, "saque", false};
    feedback[2] = {2.0f, 2.0f, 3, 0.12f, 3.6f, "saque_raro", true};
    feedback[3] = {3.0f, 2.8f, 4, 0.16f, 4.2f, "saque_epico", true};
    feedback[4] = {5.0f, 4.0f, 5, 0.22f, 5.0f, "saque_lendario", true};
}

bool DropCondition::matches(const DropContext& c) const {
    if (!mundos.empty() && !contains(mundos, c.mundo)) return false;
    if (!origens.empty() && !contains(origens, c.origem)) return false;
    if (!distritos.empty() && !contains(distritos, c.distrito)) return false;
    if (nivelMin > 0 && c.nivel < nivelMin) return false;
    if (nivelMax > 0 && c.nivel > nivelMax) return false;
    if (tempoRestanteMin >= 0.0f && c.tempoRestante < tempoRestanteMin) return false;
    return true;
}

// ---------------------------------------------------------------------------

int DropPity::get(Rarity r) const {
    auto it = contadores_.find(kRarId[rarIndex(r)]);
    return it == contadores_.end() ? 0 : it->second;
}

void DropPity::set(Rarity r, int v) { contadores_[kRarId[rarIndex(r)]] = std::max(0, v); }

Json DropPity::toJson() const {
    Json j = Json::object();
    for (const auto& kv : contadores_) {
        if (kv.second > 0) j[kv.first] = kv.second;
    }
    return j;
}

void DropPity::fromJson(const Json& j) {
    contadores_.clear();
    if (!j.is_object()) return;
    for (auto it = j.begin(); it != j.end(); ++it) {
        Rarity r;
        if (parseRar(it.key(), r) && it.value().is_number_integer()) set(r, it.value().get<int>());
    }
}

// ---------------------------------------------------------------------------

bool DropDatabase::loadFromFile(const std::string& path, std::string* err) {
    Json root;
    if (!loadJsonFile(path, root, err)) return false;
    return loadFromJson(root, err);
}

bool DropDatabase::parseTables(const Json& root, std::vector<DropTable>& out, std::string* err) const {
    try {
        for (const Json& j : root.at("tabelas")) {
            DropTable t;
            t.id = j.at("id").get<std::string>();
            const DropTable* base = nullptr;
            t.herda = j.value("herda", std::string());
            if (!t.herda.empty()) {
                for (const DropTable& x : out) {
                    if (x.id == t.herda) base = &x;
                }
                if (!base) fail("tabela '" + t.id + "' herda de '" + t.herda + "', que não vem antes dela");
                t.grupos = base->grupos;
                t.camadas = base->camadas;
                t.itens = base->itens;
                t.maxEquipamento = base->maxEquipamento;
                t.semCamadasGlobais = base->semCamadasGlobais;
            }
            t.chefe = j.value("chefe", false);
            t.maxEquipamento = j.value("max_equipamento", t.maxEquipamento);
            t.semCamadasGlobais = j.value("sem_camadas_globais", t.semCamadasGlobais);
            if (t.maxEquipamento < 0 || (!t.chefe && t.maxEquipamento > 1)) {
                fail("tabela '" + t.id + "': só chefe pode soltar mais de um equipamento por abate");
            }
            if (j.contains("itens")) {
                t.itens.clear();
                for (const Json& i : j.at("itens")) {
                    DropEntry e;
                    e.item = i.at("item").get<std::string>();
                    e.chance = i.value("chance", e.chance);
                    e.min = i.value("min", e.min);
                    e.max = i.value("max", std::max(e.min, e.max));
                    if (e.chance < 0.0f || e.chance > 1.0f || e.min < 1 || e.max < e.min) {
                        fail("tabela '" + t.id + "': item '" + e.item + "' com chance ou quantidade inválida");
                    }
                    t.itens.push_back(std::move(e));
                }
            }
            if (j.contains("grupos")) {
                for (const Json& g : j.at("grupos")) mergeGroup(t.grupos, parseGroup(g, t.id));
            }
            if (j.contains("camadas")) {
                for (const Json& c : j.at("camadas")) {
                    DropLayer l = parseLayer(c, t.id);
                    bool achou = false;
                    for (DropLayer& x : t.camadas) {
                        if (!l.id.empty() && x.id == l.id) {
                            x = l;
                            achou = true;
                        }
                    }
                    if (!achou) t.camadas.push_back(std::move(l));
                }
            }
            for (const DropTable& x : out) {
                if (x.id == t.id) fail("tabela duplicada: " + t.id);
            }
            out.push_back(std::move(t));
        }
    } catch (const std::exception& e) {
        if (err) *err = std::string("drops.json inválido: ") + e.what();
        return false;
    }
    return true;
}

bool DropDatabase::loadFromJson(const Json& root, std::string* err) {
    DropDatabase d;
    if (!d.parseTables(root, d.tabelas_, err)) return false;
    try {
        if (root.contains("camadas")) {
            for (const Json& c : root.at("camadas")) d.camadas_.push_back(parseLayer(c, "(globais)"));
        }
        if (root.contains("regras")) {
            const Json& r = root.at("regras");
            DropRules& g = d.regras_;
            if (r.contains("raridade")) {
                const Json& ra = r.at("raridade");
                for (int i = 0; i < 5; ++i) {
                    if (ra.contains("pesos")) g.pesoRaridade[static_cast<size_t>(i)] = ra.at("pesos").value(kRarId[i], g.pesoRaridade[static_cast<size_t>(i)]);
                    if (ra.contains("por_nivel")) g.pesoPorNivel[static_cast<size_t>(i)] = ra.at("por_nivel").value(kRarId[i], g.pesoPorNivel[static_cast<size_t>(i)]);
                }
            }
            g.quantidadePorNivel = r.value("quantidade_por_nivel", g.quantidadePorNivel);
            if (r.contains("pity")) {
                for (const Json& p : r.at("pity")) {
                    DropPityTier t;
                    if (!parseRar(p.at("raridade").get<std::string>(), t.raridade)) fail("pity com raridade desconhecida");
                    t.inicio = p.value("inicio", t.inicio);
                    t.garantia = p.value("garantia", t.garantia);
                    if (t.inicio < 0 || t.garantia <= t.inicio) fail("pity: 'garantia' precisa ser maior que 'inicio'");
                    g.pity.push_back(t);
                }
                std::sort(g.pity.begin(), g.pity.end(),
                          [](const DropPityTier& a, const DropPityTier& b) { return a.raridade > b.raridade; });
            }
            if (r.contains("coleta")) g.prioridadeDono = r.at("coleta").value("prioridade_dono", g.prioridadeDono);
            if (r.contains("feedback")) {
                const Json& f = r.at("feedback");
                for (int i = 0; i < 5; ++i) {
                    if (!f.contains(kRarId[i])) continue;
                    const Json& x = f.at(kRarId[i]);
                    DropFeedback& d2 = g.feedback[static_cast<size_t>(i)];
                    d2.duracaoMult = x.value("duracao_mult", d2.duracaoMult);
                    d2.coluna = x.value("coluna", d2.coluna);
                    d2.aneis = x.value("aneis", d2.aneis);
                    d2.brilho = x.value("brilho", d2.brilho);
                    d2.pulso = x.value("pulso", d2.pulso);
                    d2.som = x.value("som", d2.som);
                    d2.destaque = x.value("destaque", d2.destaque);
                }
            }
            for (float w : g.pesoRaridade) {
                if (w < 0.0f) fail("regras.raridade.pesos não pode ser negativo");
            }
        }
    } catch (const std::exception& e) {
        if (err) *err = std::string("drops.json inválido: ") + e.what();
        return false;
    }
    *this = std::move(d);
    return true;
}

bool DropDatabase::appendFromJson(const Json& root, std::string* err) {
    if (!root.contains("tabelas")) return true;
    std::vector<DropTable> extra;
    if (!parseTables(root, extra, err)) return false;
    for (const DropTable& t : extra) {
        if (find(t.id)) {
            if (err) *err = "drops extras: tabela duplicada: " + t.id;
            return false;
        }
    }
    for (DropTable& t : extra) tabelas_.push_back(std::move(t));
    return true;
}

bool DropDatabase::bind(const ItemRegistry& itens, std::string* err) {
    for (DropTable& t : tabelas_) {
        for (const DropEntry& e : t.itens) {
            if (!itens.find(e.item)) {
                if (err) *err = "drops.json: tabela '" + t.id + "' aponta para item inexistente: " + e.item;
                return false;
            }
        }
        if (!bindGroups(t.grupos, itens, "tabela '" + t.id + "'", err)) return false;
        for (DropLayer& l : t.camadas) {
            if (!bindGroups(l.grupos, itens, "tabela '" + t.id + "', camada '" + l.id + "'", err)) return false;
        }
    }
    for (DropLayer& l : camadas_) {
        if (!bindGroups(l.grupos, itens, "camada global '" + l.id + "'", err)) return false;
    }
    return true;
}

const DropTable* DropDatabase::find(const std::string& id) const {
    for (const auto& t : tabelas_) {
        if (t.id == id) return &t;
    }
    return nullptr;
}

std::array<float, 5> DropDatabase::pesosRaridade(int nivel, float impulso) const {
    std::array<float, 5> w{};
    const float n = static_cast<float>(std::max(0, nivel - 1));
    for (size_t i = 0; i < 5; ++i) {
        w[i] = std::max(0.0f, regras_.pesoRaridade[i] + regras_.pesoPorNivel[i] * n);
        if (i > 0) w[i] *= impulso;
    }
    return w;
}

std::vector<DropGroup> DropDatabase::resolve(const DropTable& t, const DropContext& ctx) const {
    std::vector<DropGroup> gs = t.grupos;
    auto aplicar = [&](const DropLayer& l) {
        if (!l.quando.matches(ctx)) return;
        for (const DropGroup& g : l.grupos) {
            if (l.substitui) mergeGroup(gs, g);
            else gs.push_back(g);
        }
    };
    if (!t.grupos.empty() && !t.semCamadasGlobais) {
        for (const DropLayer& l : camadas_) aplicar(l);
    }
    for (const DropLayer& l : t.camadas) aplicar(l);
    return gs;
}

std::vector<std::string> DropDatabase::possibleItems(const std::string& tabela, const std::string& origem) const {
    std::vector<std::string> out;
    const DropTable* t = find(tabela);
    if (!t) return out;
    auto add = [&](const std::string& id) {
        if (std::find(out.begin(), out.end(), id) == out.end()) out.push_back(id);
    };
    for (const DropEntry& e : t->itens) add(e.item);
    for (const DropGroup& g : t->grupos) {
        for (const DropLine& l : g.linhas) add(l.item);
    }
    for (const DropLayer& l : t->camadas) {
        for (const DropGroup& g : l.grupos) {
            for (const DropLine& x : g.linhas) add(x.item);
        }
    }
    if (!t->grupos.empty() && !t->semCamadasGlobais) {
        for (const DropLayer& l : camadas_) {
            if (!origem.empty() && !l.quando.origens.empty() && !contains(l.quando.origens, origem)) continue;
            for (const DropGroup& g : l.grupos) {
                for (const DropLine& x : g.linhas) add(x.item);
            }
        }
    }
    return out;
}

std::vector<DropRoll> DropDatabase::roll(const std::string& tabela, Random& rng) const {
    return roll(tabela, DropContext{}, rng, nullptr);
}

std::vector<DropRoll> DropDatabase::roll(const std::string& tabela, const DropContext& ctx, Random& rng,
                                         DropPity* pity) const {
    std::vector<DropRoll> out;
    const DropTable* t = find(tabela);
    if (!t) return out;
    auto somar = [&](const std::string& item, int q) {
        for (DropRoll& r : out) {
            if (r.item == item) {
                r.quantidade += q;
                return;
            }
        }
        out.push_back({item, q});
    };

    // Formato antigo: cada linha rola a própria chance.
    for (const DropEntry& e : t->itens) {
        if (!rng.chance(e.chance)) continue;
        somar(e.item, rng.rangeInt(e.min, e.max));
    }

    const std::vector<DropGroup> grupos = resolve(*t, ctx);
    if (grupos.empty()) return out;

    // Pity: faixas em que esta tabela ainda pode soltar algo (grupo por raridade com linha dessa faixa).
    auto podeSoltar = [&](Rarity r) {
        for (const DropGroup& g : grupos) {
            if (!g.porRaridade) continue;
            for (const DropLine& l : g.linhas) {
                if (levelOk(l, ctx.nivel) && l.raridade >= r) return true;
            }
        }
        return false;
    };
    Rarity minimo = Rarity::Comum;
    if (pity) {
        for (const DropPityTier& p : regras_.pity) {  // da faixa mais alta para a mais baixa
            if (!podeSoltar(p.raridade)) continue;
            const int c = pity->get(p.raridade);
            if (c >= p.garantia) {
                minimo = p.raridade;
                break;
            }
            if (c > p.inicio) {
                const float chance = static_cast<float>(c - p.inicio) / static_cast<float>(p.garantia - p.inicio);
                if (rng.chance(chance)) {
                    minimo = p.raridade;
                    break;
                }
            }
        }
    }

    int equipRestante = t->maxEquipamento;
    bool minimoCumprido = minimo == Rarity::Comum;
    int melhor = -1;  // maior raridade que caiu
    for (const DropGroup& g : grupos) {
        const bool forcar = g.porRaridade && !minimoCumprido;
        if (!g.garantido && !forcar && !rng.chance(g.chance)) continue;
        const int n = rng.rangeInt(g.rolagensMin, g.rolagensMax);
        for (int k = 0; k < n; ++k) {
            // Linhas possíveis agora (nível, e equipamento só se ainda houver vaga).
            std::vector<const DropLine*> pool;
            for (const DropLine& l : g.linhas) {
                if (!levelOk(l, ctx.nivel)) continue;
                if (l.equipamento && equipRestante <= 0) continue;
                pool.push_back(&l);
            }
            if (pool.empty()) continue;
            const DropLine* escolha = nullptr;
            if (g.porRaridade) {
                const std::array<float, 5> pesos = pesosRaridade(ctx.nivel, g.impulso);
                const Rarity piso = (forcar && !minimoCumprido) ? minimo : Rarity::Comum;
                float soma[5] = {0, 0, 0, 0, 0};
                bool tem[5] = {false, false, false, false, false};
                for (const DropLine* l : pool) tem[rarIndex(l->raridade)] = true;
                bool algumAcima = false;
                for (int r = rarIndex(piso); r < 5; ++r) algumAcima = algumAcima || tem[r];
                const int de = algumAcima ? rarIndex(piso) : 0;  // piso impossível: sorteia sem ele
                float total = 0.0f;
                for (int r = de; r < 5; ++r) {
                    if (!tem[r]) continue;
                    soma[r] = std::max(pesos[static_cast<size_t>(r)], 0.0001f);
                    total += soma[r];
                }
                float x = rng.nextFloat() * total;
                int rar = de;
                for (int r = de; r < 5; ++r) {
                    if (!tem[r]) continue;
                    rar = r;
                    if (x < soma[r]) break;
                    x -= soma[r];
                }
                float totalLinhas = 0.0f;
                for (const DropLine* l : pool) {
                    if (rarIndex(l->raridade) == rar) totalLinhas += l->peso;
                }
                float y = rng.nextFloat() * totalLinhas;
                for (const DropLine* l : pool) {
                    if (rarIndex(l->raridade) != rar) continue;
                    escolha = l;
                    if (y < l->peso) break;
                    y -= l->peso;
                }
            } else {
                float total = 0.0f;
                for (const DropLine* l : pool) total += l->peso;
                float y = rng.nextFloat() * total;
                for (const DropLine* l : pool) {
                    escolha = l;
                    if (y < l->peso) break;
                    y -= l->peso;
                }
            }
            if (!escolha) continue;
            int q = 1;
            if (!escolha->equipamento) {
                const float escala = 1.0f + regras_.quantidadePorNivel * static_cast<float>(std::max(0, ctx.nivel - 1));
                q = std::max(1, static_cast<int>(std::floor(static_cast<float>(rng.rangeInt(escolha->min, escolha->max)) * escala + rng.nextFloat())));
            } else {
                --equipRestante;
            }
            somar(escolha->item, q);
            melhor = std::max(melhor, rarIndex(escolha->raridade));
            if (g.porRaridade && escolha->raridade >= minimo) minimoCumprido = true;
        }
    }

    if (pity) {
        for (const DropPityTier& p : regras_.pity) {
            if (!podeSoltar(p.raridade)) continue;
            pity->set(p.raridade, melhor >= rarIndex(p.raridade) ? 0 : pity->get(p.raridade) + 1);
        }
    }
    return out;
}

} // namespace warlock
