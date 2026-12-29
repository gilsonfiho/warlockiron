#include "traffic/Traffic.hpp"

#include <algorithm>
#include <array>
#include <cmath>

#include "city/CityLayout.hpp"
#include "world/World.hpp"

namespace warlock {

// ---------------------------------------------------------------------------
// Dados
// ---------------------------------------------------------------------------
bool TrafficDefs::loadFromFile(const std::string& path, std::string* err) {
    Json root;
    if (!loadJsonFile(path, root, err)) return false;
    return loadFromJson(root, err);
}

bool TrafficDefs::loadFromJson(const Json& root, std::string* err) {
    TrafficDefs d;
    try {
        if (root.contains("regras")) {
            const Json& r = root["regras"];
            TrafficRules& g = d.regras_;
            g.faixa = r.value("faixa", g.faixa);
            g.verde = r.value("verde", g.verde);
            g.amarelo = r.value("amarelo", g.amarelo);
            g.todosVermelhos = r.value("todos_vermelhos", g.todosVermelhos);
            g.distanciaSeguranca = r.value("distancia_seguranca", g.distanciaSeguranca);
            g.aceleracao = r.value("aceleracao", g.aceleracao);
            g.frenagem = r.value("frenagem", g.frenagem);
            g.chanceReto = r.value("chance_seguir_reto", g.chanceReto);
        }
        // [pilotar] "conducao": padrão para todos; cada tipo pode sobrescrever.
        RideParams conducaoPadrao;
        if (root.contains("conducao")) {
            conducaoPadrao = parseRideParams(root["conducao"]);
            d.alcanceEntrar_ = std::max(0.3f, root["conducao"].value("alcance_entrar", d.alcanceEntrar_));
        }
        for (const Json& j : root.at("tipos")) {
            VehicleType t;
            t.id = j.at("id").get<std::string>();
            t.nome = j.value("nome", t.id);
            t.lore = j.value("lore", std::string());
            t.modelo = j.at("modelo").get<std::string>();
            t.velocidade = j.value("velocidade", t.velocidade);
            t.levitacao = std::max(0.0f, j.value("levitacao", t.levitacao));
            if (j.contains("neon") && j["neon"].size() >= 3) {
                t.neon = Rgb{j["neon"][0].get<uint8_t>(), j["neon"][1].get<uint8_t>(), j["neon"][2].get<uint8_t>()};
            }
            t.runico = j.value("runico", t.runico);
            t.rastro = j.value("rastro", t.rastro);
            t.som = j.value("som", std::string());
            t.conducao = parseRideParams(j.value("conducao", Json::object()), conducaoPadrao);
            if (j.contains("piloto")) {
                const Json& p = j["piloto"];
                auto ponto = [&](const char* campo) {
                    const Json& a = p.at(campo);
                    return Vec3{a.at(0).get<float>(), a.at(1).get<float>(), a.at(2).get<float>()};
                };
                t.piloto.visivel = true;
                t.piloto.assento = ponto("assento");
                t.piloto.mao = ponto("mao");
                t.piloto.pe = ponto("pe");
                t.piloto.tronco = p.value("tronco", 0.0f) * kPi / 180.0f;
                t.piloto.teto = std::max(0.0f, p.value("teto", 0.0f));
                t.piloto.volante = std::max(0.0f, p.value("volante", 0.0f));
                t.piloto.aroNoModelo = p.value("volante_no_modelo", false);
                t.piloto.racas = p.at("racas").get<std::vector<std::string>>();
                if (t.piloto.racas.empty()) {
                    if (err) *err = "veiculos.json: piloto sem raças: " + t.id;
                    return false;
                }
            }
            if (t.velocidade <= 0.0f || d.find(t.id)) {
                if (err) *err = "veiculos.json: tipo inválido ou repetido: " + t.id;
                return false;
            }
            d.tipos_.push_back(std::move(t));
        }
        for (const Json& j : root.value("distritos", Json::array())) {
            TrafficDistrict td;
            td.distrito = j.at("distrito").get<std::string>();
            td.quantidade = std::max(0, j.value("quantidade", 0));
            for (const Json& e : j.at("tipos")) {
                WeightedId w{e.at("tipo").get<std::string>(), e.value("peso", 1.0f)};
                if (!d.find(w.id)) {
                    if (err) *err = "veiculos.json: distrito '" + td.distrito + "' com tipo inexistente: " + w.id;
                    return false;
                }
                if (w.peso > 0.0f) td.tipos.push_back(std::move(w));
            }
            d.distritos_.push_back(std::move(td));
        }
    } catch (const std::exception& ex) {
        if (err) *err = std::string("veiculos.json: ") + ex.what();
        return false;
    }
    *this = std::move(d);
    return true;
}

const VehicleType* TrafficDefs::find(const std::string& id) const {
    for (const VehicleType& t : tipos_) {
        if (t.id == id) return &t;
    }
    return nullptr;
}

// ---------------------------------------------------------------------------
// Tráfego
// ---------------------------------------------------------------------------
namespace {
Vec3 bezier(const Vec3& a, const Vec3& b, const Vec3& c, float t) {
    const float u = 1.0f - t;
    return a * (u * u) + b * (2.0f * u * t) + c * (t * t);
}
Vec3 bezierTan(const Vec3& a, const Vec3& b, const Vec3& c, float t) {
    return (b - a) * (2.0f * (1.0f - t)) + (c - b) * (2.0f * t);
}
// Direita da direção de movimento (mão direita).
Vec3 rightOf(const Vec3& f) { return {-f.z, 0.0f, f.x}; }
} // namespace

Vec3 TrafficSystem::forward(int dir) const {
    static const Vec3 kDirs[4] = {{1, 0, 0}, {0, 0, 1}, {-1, 0, 0}, {0, 0, -1}};
    return kDirs[dir & 3];
}

Vec3 TrafficSystem::nodePos(int i, int j) const {
    return {origem_.x + static_cast<float>(i) * cell_, 0.0f, origem_.z + static_cast<float>(j) * cell_};
}

int TrafficSystem::segmentDistrict(int i, int j, int dir) const {
    const Vec3 f = forward(dir);
    const int i2 = i + static_cast<int>(f.x);
    const int j2 = j + static_cast<int>(f.z);
    if (!inGrid(i2, j2)) return -1;
    const Vec3 meio = (nodePos(i, j) + nodePos(i2, j2)) * 0.5f;
    return city_->districtIndexAt(meio);
}

const std::string& TrafficSystem::pilotRace(const Vehicle& v) const {
    static const std::string kNinguem;
    const VehicleSeat& p = type(v).piloto;
    if (!p.visivel || v.controle != VehicleControl::Ia) return kNinguem;
    // Espalha ids vizinhos (hash multiplicativo de Knuth).
    return p.racas[((v.id * 2654435761u) >> 16) % p.racas.size()];
}

TrafficLight TrafficSystem::light(int i, int j, bool eixoX) const {
    if (!defs_) return TrafficLight::Verde;
    const TrafficRules& r = defs_->regras();
    const size_t k = static_cast<size_t>(j * (nx_ + 1) + i);
    const float fase = k < fase_.size() ? fase_[k] : 0.0f;
    float t = std::fmod(tempo_ + fase, r.ciclo());
    const float meio = r.verde + r.amarelo + r.todosVermelhos;
    // Primeira metade do ciclo: eixo X anda; segunda: eixo Z.
    if (!eixoX) t = std::fmod(t + meio, r.ciclo());
    if (t < r.verde) return TrafficLight::Verde;
    if (t < r.verde + r.amarelo) return TrafficLight::Amarelo;
    return TrafficLight::Vermelho;
}

void TrafficSystem::startStraight(Vehicle& v, int i, int j, int dir) {
    const Vec3 f = forward(dir);
    const Vec3 r = rightOf(f) * defs_->regras().faixa;
    v.dir = dir;
    v.ni = i + static_cast<int>(f.x);
    v.nj = j + static_cast<int>(f.z);
    v.naCurva = false;
    v.p0 = nodePos(i, j) + f * meiaRua_ + r;
    v.p2 = nodePos(v.ni, v.nj) - f * meiaRua_ + r;
    v.p1 = (v.p0 + v.p2) * 0.5f;
    v.comprimento = std::max(0.1f, lengthXZ(v.p2 - v.p0));
    v.s = 0.0f;
}

void TrafficSystem::startTurn(Vehicle& v) {
    // Saídas possíveis: reto, direita, esquerda (no mesmo distrito); senão, retorno.
    const int reto = v.dir, direita = (v.dir + 1) & 3, esquerda = (v.dir + 3) & 3;
    // (+X -> direita é +Z: dir 1; esquerda é -Z: dir 3)
    int opcoes[3];
    float pesos[3];
    int n = 0;
    const float pr = defs_->regras().chanceReto;
    const int candidatas[3] = {reto, direita, esquerda};
    const float pesosBase[3] = {pr, (1.0f - pr) * 0.5f, (1.0f - pr) * 0.5f};
    for (int k = 0; k < 3; ++k) {
        if (segmentDistrict(v.ni, v.nj, candidatas[k]) != v.distrito) continue;
        opcoes[n] = candidatas[k];
        pesos[n] = pesosBase[k];
        ++n;
    }
    int nova = (v.dir + 2) & 3;  // retorno
    if (n > 0) {
        float total = 0.0f;
        for (int k = 0; k < n; ++k) total += pesos[k];
        float x = rng_.nextFloat() * total;
        nova = opcoes[n - 1];
        for (int k = 0; k < n; ++k) {
            if (x < pesos[k]) {
                nova = opcoes[k];
                break;
            }
            x -= pesos[k];
        }
    }
    const float a = defs_->regras().faixa;
    const Vec3 b = nodePos(v.ni, v.nj);
    const Vec3 f = forward(v.dir), f2 = forward(nova);
    const Vec3 r = rightOf(f), r2 = rightOf(f2);
    v.p0 = b - f * meiaRua_ + r * a;
    v.p2 = b + f2 * meiaRua_ + r2 * a;
    if (nova == v.dir) v.p1 = (v.p0 + v.p2) * 0.5f;
    else if (nova == ((v.dir + 2) & 3)) v.p1 = b + f * (meiaRua_ * 0.4f);  // retorno largo
    else v.p1 = b + r * a + r2 * a;                                         // canto onde as faixas se cruzam
    float L = 0.0f;
    Vec3 ant = v.p0;
    for (int k = 1; k <= 8; ++k) {
        const Vec3 q = bezier(v.p0, v.p1, v.p2, static_cast<float>(k) / 8.0f);
        L += lengthXZ(q - ant);
        ant = q;
    }
    v.comprimento = std::max(0.1f, L);
    v.s = 0.0f;
    v.naCurva = true;
    v.dir = nova;  // depois da curva, a reta sai de (ni, nj) nessa direção
}

void TrafficSystem::place(Vehicle& v) const {
    const float t = clampf(v.s / v.comprimento, 0.0f, 1.0f);
    if (v.naCurva) {
        v.pos = bezier(v.p0, v.p1, v.p2, t);
        const Vec3 d = bezierTan(v.p0, v.p1, v.p2, t);
        if (lengthXZ(d) > 1e-4f) v.yaw = yawFromDirection(d);
    } else {
        v.pos = v.p0 + (v.p2 - v.p0) * t;
        v.yaw = yawFromDirection(forward(v.dir));
    }
}

void TrafficSystem::rolarRodas(Vehicle& v, float yawAntes, float virar, float dt) {
    if (dt <= 0.0f) return;
    constexpr float kRaio = 0.31f;        // m, o das rodas dos modelos
    constexpr float kEntreEixos = 2.7f;   // m
    constexpr float kEstercoMax = 0.55f;  // rad
    // Acima disso os raios parecem parar ou girar ao contrário na tela.
    constexpr float kGiroMax = 20.0f;     // rad/s
    constexpr float kDoisPi = 6.2831853f;
    v.giroRodas = std::fmod(v.giroRodas + clampf(v.vel / kRaio, -kGiroMax, kGiroMax) * dt, kDoisPi);

    float alvo = v.esterco;
    if (std::fabs(v.vel) > 0.5f) {
        const float dyaw = std::remainder(v.yaw - yawAntes, kDoisPi);
        alvo = std::atan(kEntreEixos * dyaw / dt / v.vel);  // de ré o sinal se inverte sozinho
    } else if (v.controle == VehicleControl::Jogador) {
        alvo = -virar * kEstercoMax;
    }
    alvo = clampf(alvo, -kEstercoMax, kEstercoMax);
    v.esterco += (alvo - v.esterco) * std::min(1.0f, 10.0f * dt);
}

namespace {
const VehicleType* typeForModel(const TrafficDefs& defs, const std::string& modelo) {
    for (const VehicleType& t : defs.tipos()) {
        if (t.modelo == modelo) return &t;
    }
    return nullptr;
}
} // namespace

std::vector<Placement> TrafficSystem::takeParked(CityLayout& city, const TrafficDefs& defs) {
    std::vector<Placement> fora;
    auto& inst = city.instancias;
    inst.erase(std::remove_if(inst.begin(), inst.end(),
                              [&](const Placement& p) {
                                  if (p.tipo != PlacementKind::Carro || !typeForModel(defs, p.modelo)) return false;
                                  fora.push_back(p);
                                  return true;
                              }),
               inst.end());
    return fora;
}

void TrafficSystem::build(const CityLayout& city, const CityDefs& cidade, const TrafficDefs& defs, uint64_t seed,
                          const std::vector<Placement>& estacionados) {
    city_ = &city;
    defs_ = &defs;
    veiculos_.clear();
    tempo_ = 0.0f;
    rng_.reseed(seed ^ 0x545241u);
    nx_ = city.config.quarteiroesX;
    nz_ = city.config.quarteiroesZ;
    cell_ = city.config.tamanhoQuarteirao;
    meiaRua_ = city.config.larguraRua * 0.5f;
    origem_ = city.origem;
    fase_.assign(static_cast<size_t>((nx_ + 1) * (nz_ + 1)), 0.0f);
    for (float& f : fase_) f = rng_.nextFloat() * defs.regras().ciclo();

    uint32_t proximoId = 1;
    for (const TrafficDistrict& td : defs.distritos()) {
        const int di = city.districtIndex(td.distrito);
        if (di < 0 || td.tipos.empty()) continue;
        // Trechos (nó, direção) dentro do distrito.
        std::vector<std::array<int, 3>> trechos;
        for (int j = 0; j <= nz_; ++j) {
            for (int i = 0; i <= nx_; ++i) {
                for (int d = 0; d < 4; ++d) {
                    if (segmentDistrict(i, j, d) == di) trechos.push_back({i, j, d});
                }
            }
        }
        if (trechos.empty()) continue;
        float total = 0.0f;
        for (const WeightedId& w : td.tipos) total += w.peso;
        for (int n = 0; n < td.quantidade; ++n) {
            Vehicle v;
            v.id = proximoId++;
            v.distrito = di;
            float x = rng_.nextFloat() * total;
            const std::string* tipo = &td.tipos.back().id;
            for (const WeightedId& w : td.tipos) {
                if (x < w.peso) {
                    tipo = &w.id;
                    break;
                }
                x -= w.peso;
            }
            const VehicleType* vt = defs.find(*tipo);
            v.tipo = static_cast<int>(vt - defs.tipos().data());
            if (const ModelDef* m = cidade.findModel(vt->modelo)) {
                const Vec3 tam = m->tamanho();
                v.meiaLargura = std::max(0.3f, tam.x * 0.5f);
                v.meioComprimento = std::max(0.5f, tam.z * 0.5f);
                v.altura = tam.y;  // [#128]
            }
            // Lugar livre num trecho do distrito (algumas tentativas).
            bool ok = false;
            for (int tent = 0; tent < 12 && !ok; ++tent) {
                const auto& tr = trechos[static_cast<size_t>(rng_.rangeInt(0, static_cast<int>(trechos.size()) - 1))];
                startStraight(v, tr[0], tr[1], tr[2]);
                v.s = rng_.range(0.0f, std::max(0.0f, v.comprimento - 4.0f));
                place(v);
                ok = true;
                for (const Vehicle& o : veiculos_) {
                    if (lengthXZ(o.pos - v.pos) < v.meioComprimento + o.meioComprimento + 3.0f) ok = false;
                }
            }
            if (!ok) continue;
            v.vel = vt->velocidade * 0.5f;
            veiculos_.push_back(v);
        }
    }
    // [pilotar] Carros estacionados no meio-fio: parados até o jogador entrar.
    for (const Placement& p : estacionados) {
        const VehicleType* vt = typeForModel(defs, p.modelo);
        if (!vt) continue;
        Vehicle v;
        v.id = proximoId++;
        v.tipo = static_cast<int>(vt - defs.tipos().data());
        v.distrito = std::max(0, p.distrito);
        v.pos = p.pos;
        v.yaw = p.yaw;
        v.controle = VehicleControl::Estacionado;
        if (const ModelDef* m = cidade.findModel(vt->modelo)) {
            const Vec3 tam = m->tamanho();
            v.meiaLargura = std::max(0.3f, tam.x * 0.5f);
            v.meioComprimento = std::max(0.5f, tam.z * 0.5f);
            v.altura = tam.y;
        }
        v.p0 = v.p1 = v.p2 = v.pos;
        veiculos_.push_back(v);
    }
}

float TrafficSystem::desiredSpeed(const Vehicle& v, const World* world) const {
    const VehicleType& t = type(v);
    const TrafficRules& r = defs_->regras();
    float alvo = t.velocidade;
    if (v.naCurva) alvo *= 0.6f;  // reduz no cruzamento
    const float frear = 1.4f;     // m/s de velocidade por metro de folga
    // Semáforo: no fim da reta, vermelho para; amarelo só passa quem já está em cima.
    if (!v.naCurva) {
        const float resta = v.comprimento - v.s;
        const TrafficLight l = light(v.ni, v.nj, v.dir == 0 || v.dir == 2);
        const bool para = l == TrafficLight::Vermelho || (l == TrafficLight::Amarelo && resta > 3.5f);
        if (para && resta < 25.0f) alvo = std::min(alvo, std::max(0.0f, resta - 0.4f) * frear);
    }
    // Veículo ou pedestre à frente, na mesma faixa.
    auto aFrente = [](const Vehicle& a, const Vec3& p, float meiaLarg, float* frente) {
        const Vec3 f = directionFromYaw(a.yaw);
        const Vec3 d = p - a.pos;
        *frente = dot(d, f);
        return *frente > 0.0f && *frente < 30.0f && std::fabs(dot(d, rightOf(f))) <= a.meiaLargura + meiaLarg + 0.3f;
    };
    auto limita = [&](float frente, float meioComp) {
        const float folga = frente - v.meioComprimento - meioComp - r.distanciaSeguranca;
        alvo = std::min(alvo, std::max(0.0f, folga) * frear);
    };
    const Vec3 fv = directionFromYaw(v.yaw);
    for (const Vehicle& o : veiculos_) {
        if (o.id == v.id) continue;
        float frente = 0.0f, deles = 0.0f;
        if (!aFrente(v, o.pos, o.meiaLargura, &frente)) continue;
        if (o.controle != VehicleControl::Jogador && dot(fv, directionFromYaw(o.yaw)) < -0.7f) continue;  // contramão (outra faixa)
        // Um vê o outro (curva cruzando a faixa): o de id menor passa primeiro.
        // [pilotar] o veículo do jogador ou estacionado nunca cede: a IA sempre espera.
        if (o.controle == VehicleControl::Ia && v.id < o.id && aFrente(o, v.pos, v.meiaLargura, &deles)) continue;
        limita(frente, o.meioComprimento);
    }
    if (world) {
        for (const Entity& e : world->entities()) {
            if (!e.combate.vivo) continue;
            float frente = 0.0f;
            if (aFrente(v, e.pos, e.raio, &frente)) limita(frente, e.raio);
        }
    }
    return alvo;
}

void TrafficSystem::update(float dt, World* world) {
    if (!defs_ || !city_ || dt <= 0.0f) return;
    tempo_ += dt;
    const TrafficRules& r = defs_->regras();
    for (Vehicle& v : veiculos_) {
        if (v.controle != VehicleControl::Ia) continue;  // [pilotar] jogador ou estacionado
        const float alvo = desiredSpeed(v, world);
        if (alvo < v.vel) {
            v.vel = std::max(alvo, v.vel - r.frenagem * dt);
            if (alvo < 0.5f) v.vel = std::min(v.vel, alvo);  // colado no obstáculo: para já
        } else {
            v.vel = std::min(alvo, v.vel + r.aceleracao * dt);
        }
        v.freando = alvo < v.vel + 0.5f && v.vel < type(v).velocidade * 0.8f;
        const float yawAntes = v.yaw;
        v.s += v.vel * dt;
        while (v.s >= v.comprimento) {
            const float sobra = v.s - v.comprimento;
            if (v.naCurva) startStraight(v, v.ni, v.nj, v.dir);
            else startTurn(v);
            v.s = sobra;
        }
        place(v);
        rolarRodas(v, yawAntes, 0.0f, dt);
    }
    // Quem encosta num veículo é empurrado para fora da caixa dele.
    if (!world) return;
    world->supports().clear();  // [#128] dá para subir nos carros
    for (const Vehicle& v : veiculos_) {
        world->supports().push_back({v.pos, v.yaw, v.meiaLargura, v.meioComprimento, v.pos.y + v.altura});
    }
    for (Entity& e : world->entities()) {
        if (e.pilotando) continue;  // [pilotar] quem está dentro anda junto
        for (const Vehicle& v : veiculos_) {
            const Vec3 d{e.pos.x - v.pos.x, 0.0f, e.pos.z - v.pos.z};
            const float alcance = v.meioComprimento + e.raio;
            if (std::fabs(d.x) > alcance + v.meiaLargura || std::fabs(d.z) > alcance + v.meiaLargura) continue;
            const Vec3 f = directionFromYaw(v.yaw);
            const Vec3 rt = rightOf(f);
            const float lf = dot(d, f), lr = dot(d, rt);
            const float pf = v.meioComprimento + e.raio - std::fabs(lf);
            const float pr = v.meiaLargura + e.raio - std::fabs(lr);
            if (pf <= 0.0f || pr <= 0.0f) continue;
            if (e.pos.y + e.alturaVoo >= v.pos.y + v.altura - 0.05f) continue;  // [#128] por cima
            if (pr < pf) e.pos = e.pos + rt * (lr >= 0.0f ? pr : -pr);
            else e.pos = e.pos + f * (lf >= 0.0f ? pf : -pf);
        }
    }
}

// ---------------------------------------------------------------------------
// [pilotar] Veículo do jogador
// ---------------------------------------------------------------------------
Vehicle* TrafficSystem::find(uint32_t id) {
    for (Vehicle& v : veiculos_) {
        if (v.id == id) return &v;
    }
    return nullptr;
}

const Vehicle* TrafficSystem::find(uint32_t id) const {
    for (const Vehicle& v : veiculos_) {
        if (v.id == id) return &v;
    }
    return nullptr;
}

const Vehicle* TrafficSystem::nearest(const Vec3& p, float alcance) const {
    const Vehicle* melhor = nullptr;
    float melhorFolga = alcance;
    for (const Vehicle& v : veiculos_) {
        // Distância até a lataria (caixa orientada), não até o centro.
        const Vec3 f = directionFromYaw(v.yaw);
        const Vec3 d{p.x - v.pos.x, 0.0f, p.z - v.pos.z};
        const float lf = std::max(0.0f, std::fabs(dot(d, f)) - v.meioComprimento);
        const float lr = std::max(0.0f, std::fabs(dot(d, rightOf(f))) - v.meiaLargura);
        const float folga = std::sqrt(lf * lf + lr * lr);
        if (folga <= melhorFolga) {
            melhorFolga = folga;
            melhor = &v;
        }
    }
    return melhor;
}

bool TrafficSystem::takeControl(uint32_t id) {
    Vehicle* v = find(id);
    if (!v || v->controle == VehicleControl::Jogador) return false;
    v->controle = VehicleControl::Jogador;
    v->naCurva = false;
    return true;
}

void TrafficSystem::park(uint32_t id) {
    if (Vehicle* v = find(id)) {
        v->controle = VehicleControl::Estacionado;
        v->vel = 0.0f;
        v->freando = false;
    }
}

RideBody TrafficSystem::body(const Vehicle& v) const {
    RideBody b;
    b.pos = v.pos;
    b.yaw = v.yaw;
    b.vel = v.vel;
    b.meiaLargura = v.meiaLargura;
    b.meioComprimento = v.meioComprimento;
    return b;
}

float TrafficSystem::drive(uint32_t id, const RideControl& c, float dt, const World& world) {
    Vehicle* v = find(id);
    if (!v || !defs_) return 0.0f;
    RideBody b = body(*v);
    float perda = stepRide(b, type(*v).conducao, c, dt, world);
    // Outros veículos: a lataria do jogador sai da caixa deles (três círculos).
    const Vec3 f = directionFromYaw(b.yaw);
    const float raio = b.meiaLargura;
    const float meio = std::max(0.0f, b.meioComprimento - raio);
    for (const Vehicle& o : veiculos_) {
        if (o.id == v->id || lengthXZ(o.pos - b.pos) > o.meioComprimento + b.meioComprimento + 1.0f) continue;
        for (int k = -1; k <= 1; ++k) {
            Vec3 q = b.pos + f * (meio * static_cast<float>(k));
            const Vec3 antes = q;
            Vec3 n;
            if (!pushOutOfBox(q, raio, o.pos, o.yaw, o.meiaLargura, o.meioComprimento, &n)) continue;
            b.pos = b.pos + (q - antes);
            const float contra = dot(f * (b.vel >= 0.0f ? 1.0f : -1.0f), n);
            if (contra < -0.3f) {
                const float v0 = b.vel;
                b.vel *= type(*v).conducao.perdaBatida;
                perda += std::fabs(v0 - b.vel);
            }
        }
    }
    v->freando = (c.acelerar < -0.05f && b.vel > 0.2f) || (c.acelerar > 0.05f && b.vel < -0.2f) || c.freioMao;
    const float yawAntes = v->yaw;
    v->pos = b.pos;
    v->yaw = b.yaw;
    v->vel = b.vel;
    rolarRodas(*v, yawAntes, c.virar, dt);
    return perda;
}

} // namespace warlock
