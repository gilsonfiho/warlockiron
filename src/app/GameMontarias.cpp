// [montarias] Montar, desmontar, trocar de montaria e desenhar o cavaleiro (issue #39).
#include <algorithm>
#include <cmath>
#include <string>
#include <vector>

#include "Game.hpp"
#include "rlgl.h"

namespace warlock {

void Game::updateMontarias(float dt, bool controla, MoveInput* in) {
    (void)dt;
    Entity* p = world_.player();
    if (!p) return;
    const std::set<std::string> domadas = montariasDomadas();  // [fauna]
    const auto liberadas = data_.montarias.unlocked(p->progresso.nivel, p->racaId, &domadas);
    const MountDef* escolhida = data_.montarias.find(montariaEscolhida_);
    if (!escolhida || !escolhida->permiteRaca(p->racaId)) {  // [montarias] ex.: robô não monta cavalo
        montariaEscolhida_ = liberadas.empty() ? std::string() : liberadas.front()->id;
    }

    // Depuração: já entra montado (e voando, se pedido)
    if (!debugMontaria_.empty() && !debugMontariaFeita_ && flow_.gameplayActive()) {
        debugMontariaFeita_ = true;
        TraceLog(LOG_INFO, "MONTARIA: jogador em %.1f,%.1f,%.1f yaw=%.2f", p->pos.x, p->pos.y, p->pos.z, p->yaw);
        if (const MountDef* m = data_.montarias.find(debugMontaria_)) {
            p->progresso.nivel = std::max(p->progresso.nivel, m->nivel);
            montariaEscolhida_ = m->id;
            mountUp(world_, *p, *m);
            if (m->voa && debugVoo_ > 0.0f) {
                p->pos.y = debugVoo_;
                p->montaria.voando = true;
                p->noChao = false;
            }
        }
    }

    if (controla && p->combate.vivo && !p->pilotando) {  // [pilotar] no veículo, H é a buzina
        if (!dicaMontaria_ && !liberadas.empty()) {
            dicaMontaria_ = true;
            combatFx_.pushNotice(p->pos, "Montarias", {"H monta e desmonta", "N troca a montaria"});
        }
        if (playerInput_.nextMountPressed() && !p->montaria.ativa() && !liberadas.empty()) {
            size_t i = 0;
            while (i < liberadas.size() && liberadas[i]->id != montariaEscolhida_) ++i;
            const MountDef* prox = liberadas[(i + 1) % liberadas.size()];
            montariaEscolhida_ = prox->id;
            std::vector<std::string> linhas{prox->voa ? "Voadora: Espaço sobe, Ctrl desce" : "Terrestre", "H para montar"};
            const auto& todas = data_.montarias.all();
            for (const MountDef& m : todas) {
                if (m.exigeDoma && !domadas.count(m.id) && m.permiteRaca(p->racaId)) {  // [fauna]
                    linhas.push_back(m.nome + ": doma uma criatura em Eldoria");
                    break;
                }
                if (!m.exigeDoma && m.nivel > p->progresso.nivel && m.permiteRaca(p->racaId)) {
                    linhas.push_back(m.nome + " libera no nível " + std::to_string(m.nivel));
                    break;
                }
            }
            combatFx_.pushNotice(p->pos, prox->nome, linhas);
        }
        if (playerInput_.mountPressed()) {
            if (p->montaria.ativa()) {
                if (dismount(world_, *p) == MountResult::NoAr) {
                    combatFx_.pushNotice(p->pos, "Pouse antes de desmontar", {"Segure Ctrl para descer"});
                }
            } else if (const MountDef* m = data_.montarias.find(montariaEscolhida_)) {
                switch (mountUp(world_, *p, *m)) {
                case MountResult::Ok:
                {
                    std::vector<std::string> dicas{m->voa ? "Espaço sobe, Ctrl desce" : "Shift galopa"};
                    if (m->sopro.ativo()) {  // [sopro]
                        dicas.push_back(MountBreath::unlocked(*p, m->sopro)
                                            ? "Clique esquerdo: " + m->sopro.nome + " (" + std::to_string(static_cast<int>(m->sopro.energia)) + " de energia)"
                                            : m->sopro.nome + " libera no nível " + std::to_string(m->sopro.nivel));
                    }
                    combatFx_.pushNotice(p->pos, m->nome, dicas);
                }
                    break;
                case MountResult::NoAr:
                    combatFx_.pushNotice(p->pos, "Toque o chão para montar", {});
                    break;
                case MountResult::RacaIncompativel:
                    combatFx_.pushNotice(p->pos, m->nome + " não aguenta você", {"N troca a montaria"});
                    break;
                default:
                    break;
                }
            } else {
                combatFx_.pushNotice(p->pos, "Nenhuma montaria liberada", {});
            }
        }
        if (p->montaria.ativa() && (playerInput_.heavyPressed() ||
                                    (playerInput_.attackPressed() && !MountBreath::defFor(world_, *p)))) {  // [sopro] o clique é do dragão
            combatFx_.pushNotice(p->pos, "Desmonte para lutar", {"H desmonta"});
        }
    }
    (void)in;

    // Câmera: foco na altura do cavaleiro e mais distância (mais ainda voando)
    if (p->pilotando) {
        // a câmera de perseguição do veículo manda
    } else if (p->montaria.ativa()) {
        const MountDef* m = data_.montarias.find(p->montaria.id);
        const float alto = montariasFx_.seatPosition(*p).y - p->pos.y;
        const float longe = m ? m->comprimento * 0.9f + (p->montaria.voando ? 3.0f : 0.0f) : 2.0f;
        // [sopro] soprando, a câmera sobe e recua para o jato aparecer por cima do dragão
        const bool soprando = p->montaria.sopro.fase != BreathPhase::Nenhuma;
        camera_.setMountOffset(alto * 0.8f + (soprando ? 1.7f : 0.0f), longe + (soprando ? 2.0f : 0.0f));
    }
    if (!p->montaria.ativa() || p->pilotando) camera_.setMountOffset(0.0f, 0.0f);
}

void Game::drawMounted(const Entity& e) {
    montariasFx_.draw(e, &env_);
    const Vector3 sela = montariasFx_.seatPosition(e);
    Entity cavaleiro = e;
    cavaleiro.pos = Vec3{sela.x, sela.y - characters_.mountedHipHeight(e), sela.z};
    const Vector2 inclina = montariasFx_.riderLean(e);  // galope e curvas, girando em torno do quadril
    rlPushMatrix();
    rlTranslatef(sela.x, sela.y, sela.z);
    rlRotatef(e.yaw * RAD2DEG, 0.0f, 1.0f, 0.0f);
    rlRotatef(inclina.y * RAD2DEG, 0.0f, 0.0f, 1.0f);
    rlRotatef(inclina.x * RAD2DEG, 1.0f, 0.0f, 0.0f);
    rlRotatef(-e.yaw * RAD2DEG, 0.0f, 1.0f, 0.0f);
    rlTranslatef(-sela.x, -sela.y, -sela.z);
    characters_.draw(cavaleiro);
    rlPopMatrix();
}

// WARLOCK_DEBUG_MONTARIAS: todas as montarias paradas lado a lado à frente
// do jogador (prints de conferência).
void Game::drawMountLineup() {
    if (!debugLineup_ || !flow_.inGame()) return;
    const Entity* p = world_.player();
    if (!p) return;
    const auto& todas = data_.montarias.all();
    const float passo = 3.2f;
    const float inicio = -passo * (static_cast<float>(todas.size()) - 1.0f) * 0.5f;
    const float c = std::cos(p->yaw), s = std::sin(p->yaw);
    for (size_t i = 0; i < todas.size(); ++i) {
        const float x = inicio + passo * static_cast<float>(i);
        const float z = 7.0f;
        const Vector3 pos{p->pos.x + x * c + z * s, 0.0f, p->pos.z - x * s + z * c};
        montariasFx_.drawStatic(todas[i].id, pos, p->yaw + PI * 0.5f, elapsed_, &env_);
    }
}

} // namespace warlock
