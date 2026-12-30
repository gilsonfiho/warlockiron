// [fendas] Eventos de fenda (issue #47): de tempos em tempos um portal do mundo atual fica
// instável, abre uma fenda e uma onda de mobs do outro mundo atravessa. Lógica no backend
// (RiftSystem); aqui ficam a ligação com os portais do arcano, o aviso na tela, o céu e a
// recompensa. Dados em assets/data/eventos.json.
#include <algorithm>
#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <string>
#include <vector>

#include "Game.hpp"

namespace warlock {
namespace ui = fe::ui;

namespace {
Color corDaFenda(const RiftDef& d) { return Color{d.cor[0], d.cor[1], d.cor[2], 255}; }

std::string tempoTexto(float s) {
    const int t = std::max(0, static_cast<int>(std::ceil(s)));
    char buf[16];
    std::snprintf(buf, sizeof buf, "%d:%02d", t / 60, t % 60);
    return buf;
}
} // namespace

// Chamado a cada mundo novo (buildWorld). Os portais (estado, nome, distrito) vêm da rede da #46
// (portalNet_), que só fica pronta no primeiro quadro do mundo: os pontos entram em updateRifts.
void Game::initRifts() {
    rift_.setData(&data_.eventos, &data_.mobs, &data_.drops);
    rift_.setPity(&dropPity_);  // [#95]
    rift_.setRealm(realm_.current());
    rift_.setSites({});
    riftSitesProntos_ = false;
    riftLooks_.clear();  // o arcano foi recarregado junto: aparência original de volta
    rift_.reset(world_.seed() ^ 0xF3DA0u);
    riftBlend_ = 0.0f;
    riftFaixaT_ = -1.0f;
    env_.setAurora(arcanoDefs_.aurora, arcanoDefs_.ativo);
    // WARLOCK_DEBUG_FENDA liga a fenda à mão (debugRifts): o sorteio fica desligado.
    rift_.setEnabled(std::getenv("WARLOCK_DEBUG_FENDA") == nullptr);
}

// Pontos onde uma fenda pode abrir = portais do mundo atual (PortalNetwork da #46). Portal instável é
// o preferido; selado nunca abre fenda.
static std::vector<RiftSite> sitesFromPortals(const std::vector<PortalInfo>& portais) {
    std::vector<RiftSite> sites;
    for (const PortalInfo& info : portais) {
        RiftSite s;
        s.pos = info.pos;
        s.portal = info.indice;
        s.distrito = info.distrito.empty() ? std::string("uma região distante") : info.distrito;
        s.instavel = info.estado == PortalState::Instavel;
        s.selado = info.estado == PortalState::Selado;
        sites.push_back(std::move(s));
    }
    return sites;
}

// O portal da fenda aberta tinge de cor da fenda e treme (Portal::instavel da #46); ao fechar, volta ao normal.
void Game::updateRiftPortals() {
    auto& visuais = arcano_.layoutMutavel().portais;
    for (size_t i = 0; i < riftLooks_.size();) {
        bool ativa = false;
        for (const ActiveRift& a : rift_.ativas()) ativa = ativa || a.site.portal == riftLooks_[i].portal;
        if (ativa) {
            ++i;
            continue;
        }
        const RiftLook& l = riftLooks_[i];
        if (l.portal >= 0 && l.portal < static_cast<int>(visuais.size())) {
            Portal& v = visuais[static_cast<size_t>(l.portal)];
            v.corA = l.corA;
            v.corB = l.corB;
            v.instavel = l.instavel;
        }
        riftLooks_.erase(riftLooks_.begin() + static_cast<std::ptrdiff_t>(i));
    }
    for (const ActiveRift& a : rift_.ativas()) {
        if (a.site.portal < 0 || a.site.portal >= static_cast<int>(visuais.size())) continue;
        Portal& v = visuais[static_cast<size_t>(a.site.portal)];
        const bool novo = std::none_of(riftLooks_.begin(), riftLooks_.end(), [&](const RiftLook& l) { return l.portal == a.site.portal; });
        if (novo) riftLooks_.push_back({a.site.portal, v.corA, v.corB, v.instavel});
        const Rgb cor{a.def->cor[0], a.def->cor[1], a.def->cor[2]};
        v.corA = cor;
        v.corB = Rgb{static_cast<uint8_t>(cor.r / 2 + 100), static_cast<uint8_t>(cor.g / 2 + 100), static_cast<uint8_t>(cor.b / 2 + 100)};
        v.instavel = std::max(v.instavel, 0.7f);
    }
}

void Game::updateRifts(float dt) {
    const RiftTexts& tx = data_.eventos.textos();
    if (!riftSitesProntos_ && portalNet_.hasRealm(realm_.current())) {
        rift_.setSites(sitesFromPortals(portalNet_.realm(realm_.current())));
        riftSitesProntos_ = true;
    }
    rift_.update(world_, mobs_, npcs_, dt);
    for (const RiftEvent& ev : rift_.takeEvents()) {
        const Color cor = corDaFenda(*ev.def);
        riftFaixaT_ = 0.0f;
        riftFaixaCor_ = cor;
        switch (ev.tipo) {
        case RiftEvent::Tipo::Abriu:
            riftCor_ = cor;
            riftFaixaTitulo_ = riftFormat(tx.aviso, "distrito", ev.site.distrito);
            riftFaixaDetalhe_ = riftFormat(tx.avisoDetalhe, "origem", data_.eventos.origemTexto(ev.def->origem));
            if (ev.temGuardiao && !tx.guardiao.empty()) riftFaixaDetalhe_ += "  " + tx.guardiao + ".";
            audio_.play("fenda_abre");
            TraceLog(LOG_INFO, "[fendas] %s aberta em %s", ev.def->id.c_str(), ev.site.distrito.c_str());
            break;
        case RiftEvent::Tipo::Fechou: {
            riftFaixaTitulo_ = tx.fechada;
            riftFaixaDetalhe_ = tx.fechadaDetalhe;
            grantXp(ev.xp, tx.fechada);
            const Vec3 pos{ev.site.pos.x, world_.groundHeight(ev.site.pos), ev.site.pos.z + 2.0f};
            SaqueSolto saque = soltarSaque(ev.itens, pos, world_.playerId());  // [#95]
            if (saque.semEspaco) saque.linhas.push_back({"Mochila cheia: libere espaço para pegar tudo", Color{255, 170, 80, 255}, false});
            combatFx_.pushReward(pos, ev.def->nome, ev.xp, saque.linhas);
            audio_.play("fenda_fecha");
            if (saque.melhor >= 0) audio_.play(data_.drops.regras().feedback[static_cast<size_t>(saque.melhor)].som);
            break;
        }
        case RiftEvent::Tipo::Expirou:
            riftFaixaTitulo_ = tx.expirou;
            riftFaixaDetalhe_ = tx.expirouDetalhe;
            break;
        }
    }
    if (riftFaixaT_ >= 0.0f) {
        riftFaixaT_ += dt;
        if (riftFaixaT_ > 5.0f) riftFaixaT_ = -1.0f;
    }

    // O céu reage: a aurora fica mais forte e na cor da fenda enquanto ela está aberta.
    const float alvo = rift_.aberta() ? 1.0f : 0.0f;
    const float antes = riftBlend_;
    riftBlend_ += (alvo - riftBlend_) * std::min(1.0f, dt * 1.2f);
    if (std::fabs(riftBlend_ - alvo) < 0.01f) riftBlend_ = alvo;
    if (riftBlend_ > 0.0f) {
        AuroraDefs a = arcanoDefs_.aurora;
        a.ativa = true;
        a.intensidade = a.intensidade * (1.0f + 1.2f * riftBlend_) + 0.25f * riftBlend_;
        a.cores = {Rgb{riftCor_.r, riftCor_.g, riftCor_.b},
                   Rgb{static_cast<uint8_t>(std::min(255, riftCor_.r + 60)), static_cast<uint8_t>(riftCor_.g / 2),
                       static_cast<uint8_t>(std::min(255, riftCor_.b + 40))}};
        env_.setAurora(a, arcanoDefs_.ativo);
    } else if (antes > 0.0f) {
        env_.setAurora(arcanoDefs_.aurora, arcanoDefs_.ativo);  // fechou: volta ao céu normal
    }
    debugRifts();
}

// Depuração (prints, WARLOCK_DEBUG_SHOT): WARLOCK_DEBUG_FENDA=<id da fenda | 1 = qualquer do mundo> abre uma fenda
// no último portal do mundo e leva o jogador a 14 m dele (WARLOCK_DEBUG_FENDA_DIST muda), olhando para o portal.
void Game::debugRifts() {
    static const char* alvo = std::getenv("WARLOCK_DEBUG_FENDA");
    static bool feito = false;
    if (!alvo || feito || elapsed_ < 0.4f || !world_.player() || realm_.traveling()) return;
    const auto& sites = rift_.sites();
    if (sites.empty()) return;
    feito = true;
    const int idx = static_cast<int>(sites.size()) - 1;
    std::string id = alvo;
    if (id == "1") {
        for (const RiftDef& f : data_.eventos.all()) {
            if (f.mundo == realm_.current()) { id = f.id; break; }
        }
    }
    if (!rift_.open(world_, mobs_, npcs_, id, idx)) {
        TraceLog(LOG_WARNING, "[fendas] debug: não abriu '%s'", id.c_str());
        return;
    }
    Entity* p = world_.player();
    const Vec3 s = sites[static_cast<size_t>(idx)].pos;
    const char* dist = std::getenv("WARLOCK_DEBUG_FENDA_DIST");  // m do portal (padrão 14)
    const float d = dist ? static_cast<float>(std::atof(dist)) : 14.0f;
    const bool lado = std::getenv("WARLOCK_DEBUG_FENDA_LADO") != nullptr;  // vê o portal de frente (de lado do anel)
    p->pos = lado ? Vec3{s.x + d, p->pos.y, s.z} : Vec3{s.x, p->pos.y, s.z + d};
    p->pos.y = world_.groundHeight(p->pos);
    p->yaw = lado ? -1.5707963f : 3.14159265f;  // olha para o portal
    camera_.setYawPitch(p->yaw, 0.2f);
}

ui::RiftHud::Info Game::riftHudInfo() const {
    ui::RiftHud::Info in;
    const RiftTexts& tx = data_.eventos.textos();
    if (riftFaixaT_ >= 0.0f) {
        in.faixaT = riftFaixaT_;
        in.faixaTitulo = riftFaixaTitulo_;
        in.faixaDetalhe = riftFaixaDetalhe_;
        in.faixaCor = riftFaixaCor_;
    }
    const Entity* p = world_.player();
    if (!p || rift_.ativas().empty()) return in;
    const ActiveRift& a = rift_.ativas().front();
    in.ativa = true;
    in.cor = corDaFenda(*a.def);
    in.titulo = tx.hudTitulo;
    in.nome = a.def->nome + " · " + a.site.distrito;
    in.restantes = riftFormat(tx.hudRestantes, "n", std::to_string(rift_.restantes(world_, a)));
    const Entity* boss = a.guardiao != kInvalidEntity ? world_.get(a.guardiao) : nullptr;
    if (boss && boss->combate.vivo) in.guardiao = tx.hudGuardiao;
    in.tempo = tempoTexto(a.restante);
    in.fracaoTempo = a.restante / std::max(1.0f, data_.eventos.regras().duracao);
    const Vec3 aqui = posNoMapa(p->pos);  // [interiores]
    const float dx = a.site.pos.x - aqui.x;
    const float dz = a.site.pos.z - aqui.z;
    in.distancia = std::sqrt(dx * dx + dz * dz);
    in.anguloRel = std::atan2(dx, dz) - camera_.yaw();
    return in;
}

} // namespace warlock
