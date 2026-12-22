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

// Chamado a cada mundo novo (buildWorld): os portais do arcano viram os pontos onde uma fenda pode abrir.
void Game::initRifts() {
    rift_.setData(&data_.eventos, &data_.mobs, &data_.drops);
    rift_.setRealm(realm_.current());
    std::vector<RiftSite> sites;
    const auto& portais = arcano_.layout().portais;
    for (size_t i = 0; i < portais.size(); ++i) {
        RiftSite s;
        s.pos = portais[i].pos;
        s.portal = static_cast<int>(i);
        const District* d = layout().districtAt(portais[i].pos);
        s.distrito = d ? d->nome : std::string("uma região distante");
        sites.push_back(std::move(s));
    }
    rift_.setSites(std::move(sites));
    rift_.reset(world_.seed() ^ 0xF3DA0u);
    riftBlend_ = 0.0f;
    riftFaixaT_ = -1.0f;
    env_.setAurora(arcanoDefs_.aurora, arcanoDefs_.ativo);
    // WARLOCK_DEBUG_FENDA liga a fenda à mão (debugRifts): o sorteio fica desligado.
    rift_.setEnabled(std::getenv("WARLOCK_DEBUG_FENDA") == nullptr);
}

void Game::updateRifts(float dt) {
    const RiftTexts& tx = data_.eventos.textos();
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
            std::vector<std::string> itens;
            for (const DropRoll& s : ev.itens) {
                const ItemDef* def = data_.itens.find(s.item);
                if (!def) continue;
                chao_.drop(s.item, s.quantidade, pos);
                itens.push_back(std::to_string(s.quantidade) + "x " + def->nome);
            }
            combatFx_.pushReward(pos, ev.def->nome, ev.xp, itens);
            audio_.play("fenda_fecha");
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
    const float dx = a.site.pos.x - p->pos.x;
    const float dz = a.site.pos.z - p->pos.z;
    in.distancia = std::sqrt(dx * dx + dz * dz);
    in.anguloRel = std::atan2(dx, dz) - camera_.yaw();
    return in;
}

} // namespace warlock
