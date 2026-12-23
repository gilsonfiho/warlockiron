// [fauna] Animais místicos de Eldoria (issue #84): população, ciclo lunar e doma.
#include <algorithm>
#include <cmath>
#include <cstdlib>
#include <string>
#include <vector>

#include "Game.hpp"
#include "Convert.hpp"

namespace warlock {

namespace {
constexpr const char* kFlagDomado = "domado:";

std::string substituir(std::string txt, const std::string& chave, const std::string& valor) {
    const size_t i = txt.find(chave);
    if (i != std::string::npos) txt.replace(i, chave.size(), valor);
    return txt;
}
}  // namespace

std::set<std::string> Game::montariasDomadas() const {
    std::set<std::string> r;
    const std::string prefixo = kFlagDomado;
    for (const std::string& f : flags_) {
        if (f.compare(0, prefixo.size(), prefixo) == 0) r.insert(f.substr(prefixo.size()));
    }
    return r;
}

void Game::initFauna() {
    fauna_.clear();
    alvoDoma_ = kInvalidEntity;
    if (domaFx_) {
        arcano_.endCast();
        domaFx_ = false;
    }
    fauna_.setData(&data_.fauna, &data_.mobs);
    fauna_.setCombat(&combat_);
    fauna_.setRealm(realm_.current());
    fauna_.reseed(world_.seed() ^ 0xFA07Au);
    fauna_.setSafePoint(layout().spawnPoint());
    fauna_.setPointFn([this](const std::string& d, Random& r) { return layout().randomWalkablePoint(d, r); });
    fauna_.setInsideFn([this](const Vec3& p) { return layout().districtAt(p) != nullptr; });
    fauna_.setItemCountFn([this](const std::string& id) { return inventario_.count(id); });
    fauna_.populate(world_, npcs_, mobs_);
    // WARLOCK_DEBUG_FAUNA: todas as espécies em fila, paradas, de frente para a câmera (prints).
    if (std::getenv("WARLOCK_DEBUG_FAUNA")) {
        const Vec3 c = layout().spawnPoint();
        TraceLog(LOG_INFO, "[fauna] fila em x=%.1f z=%.1f", c.x, c.z + 10.0f);
        float x = c.x - 2.2f * static_cast<float>(data_.fauna.all().size() - 1);
        for (const FaunaSpec& sp : data_.fauna.all()) {
            const EntityId id = fauna_.spawn(world_, npcs_, mobs_, sp, {x, 0.0f, c.z + 10.0f});
            if (Entity* e = world_.get(id)) {
                e->yaw = 3.14159265f;
                e->pastando = (static_cast<int>(x) % 2) == 0;
            }
            x += 4.4f;
        }
    }
    TraceLog(LOG_INFO, "[fauna] %d animais em %s", static_cast<int>(fauna_.instances().size()), realm_.current().c_str());
}

void Game::updateFauna(float dt) {
    static const bool congelar = std::getenv("WARLOCK_DEBUG_FAUNA") != nullptr;
    if (!congelar) fauna_.update(world_, npcs_, mobs_, dt);
    const Entity* p = world_.player();
    if (!p) return;

    // Troca de lua: aviso em tela e o que passa a aparecer.
    for (const FaunaLunarEvent& ev : fauna_.takeLunarEvents()) {
        if (!emEldoria() || ev.lua < 0 || ev.lua >= static_cast<int>(fauna_.ciclo().luas.size())) continue;
        const LunarMoon& lua = fauna_.ciclo().luas[static_cast<size_t>(ev.lua)];
        std::vector<std::string> linhas;
        if (!lua.descricao.empty()) linhas.push_back(lua.descricao);
        for (const std::string& id : ev.acordam) {
            const FaunaSpec* s = data_.fauna.find(id);
            if (s && !s->aviso_aparece.empty() && linhas.size() < 3) linhas.push_back(s->aviso_aparece);
        }
        combatFx_.pushNotice(p->pos, substituir(fauna_.ciclo().aviso, "{lua}", lua.nome), linhas);
    }

    // Doma: alvo do prompt e eventos.
    alvoDoma_ = kInvalidEntity;
    if (p->combate.vivo && !conversa_.active() && !p->montaria.ativa() && !conduzindo_.active()) {
        const EntityId t = fauna_.tameTarget(world_);
        if (t != kInvalidEntity && !fauna_.tame().ativa) alvoDoma_ = t;
    }
    for (const TameEvent& ev : fauna_.takeTameEvents()) {
        const FaunaSpec* s = data_.fauna.find(ev.especie);
        const MobDef* m = data_.mobs.find(ev.especie);
        const std::string nome = m ? m->nome : ev.especie;
        switch (ev.tipo) {
            case TameEventType::Iniciou:
                combatFx_.pushNotice(ev.pos, "Domando " + nome,
                                     {s && !s->doma.fraseInicio.empty() ? s->doma.fraseInicio : "Fique perto e calmo"});
                if (!domaFx_) {
                    domaFx_ = true;
                    arcano_.beginCast(fe::toRl(ev.pos), Color{200, 185, 255, 255}, Color{255, 236, 190, 255});
                }
                break;
            case TameEventType::Sucesso: {
                if (domaFx_) {
                    arcano_.endCast();
                    domaFx_ = false;
                }
                inventario_.remove(ev.isca, ev.iscaQtd);
                flags_.insert(std::string(kFlagDomado) + ev.montaria);
                const MountDef* mont = data_.montarias.find(ev.montaria);
                if (mont) montariaEscolhida_ = mont->id;
                std::vector<std::string> linhas;
                if (s && !s->doma.fraseSucesso.empty()) linhas.push_back(s->doma.fraseSucesso);
                linhas.push_back(mont ? "Montaria liberada: " + mont->nome : "Montaria liberada");
                linhas.push_back("H monta · N troca");
                combatFx_.pushNotice(ev.pos, nome + " confiou em você", linhas);
                audio_.play("saque");
                break;
            }
            case TameEventType::Falhou: {
                if (domaFx_) {
                    arcano_.endCast();
                    domaFx_ = false;
                }
                std::string motivo;
                switch (ev.motivo) {
                    case TameFail::Longe: motivo = "Você se afastou demais"; break;
                    case TameFail::Assustou: motivo = "Movimento brusco: fique em passo lento"; break;
                    case TameFail::Atacou: motivo = "Ele não confia em quem ataca"; break;
                    case TameFail::Perdeu: motivo = "A confiança se perdeu"; break;
                }
                std::vector<std::string> linhas{motivo};
                if (s && !s->doma.fraseFalha.empty()) linhas.push_back(s->doma.fraseFalha);
                combatFx_.pushNotice(ev.pos, nome + " fugiu", linhas);
                break;
            }
        }
    }
}

void Game::handleTameKey() {
    Entity* p = world_.player();
    if (!p || alvoDoma_ == kInvalidEntity) return;
    const Entity* alvo = world_.get(alvoDoma_);
    const FaunaInstance* f = fauna_.find(alvoDoma_);
    if (!alvo || !f || !f->spec) return;
    const FaunaSpec& s = *f->spec;
    switch (fauna_.canTame(world_, alvoDoma_, p->progresso.nivel)) {
        case TameReason::Ok:
            fauna_.startTame(world_, alvoDoma_, p->progresso.nivel);
            break;
        case TameReason::NivelBaixo:
            combatFx_.pushNotice(alvo->pos, alvo->nome, {"Precisa do nível " + std::to_string(s.doma.nivelMin) + " para domar"});
            break;
        case TameReason::SemIsca: {
            const ItemDef* isca = data_.itens.find(s.doma.isca);
            combatFx_.pushNotice(alvo->pos, alvo->nome,
                                 {"Leve " + (isca ? isca->nome : s.doma.isca) + " na mochila e chegue devagar"});
            break;
        }
        case TameReason::Longe:
            combatFx_.pushNotice(alvo->pos, alvo->nome, {"Chegue mais perto, devagar"});
            break;
        case TameReason::Esperando:
            combatFx_.pushNotice(alvo->pos, alvo->nome, {"Ainda assustado: dê um tempo"});
            break;
        default:
            break;
    }
}

}  // namespace warlock
