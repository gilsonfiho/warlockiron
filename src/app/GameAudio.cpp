// [audio] Som do jogo (issue #11): trilha por distrito, chuva e ambiente,
// passos pelo piso, golpes, acertos, mortes, diálogo, saque e nível.
// O mapa de sons fica em assets/data/audio.json.
#include "Game.hpp"

#include "Convert.hpp"

namespace warlock {

void Game::initAudio() {
    AudioDefs defs;
    std::string err;
    if (!defs.loadFromFile(data_.dataPath("audio.json"), &err)) TraceLog(LOG_WARNING, "[audio] %s", err.c_str());
    audio_.load(defs, assetsDir_);
    applyAudioVolumes();
}

void Game::applyAudioVolumes() {
    audio_.setVolumes({settings_.volumeMusica, settings_.volumeAmbiente, settings_.volumeEfeitos});
    sons_.setVolume(settings_.volumeEfeitos);
}

void Game::updateAudio(float dt) {
    if (!audio_.ready()) return;
    const Camera3D& cam = activeCamera();
    audio_.setListener(cam.position, Vector3{cam.target.x - cam.position.x, 0.0f, cam.target.z - cam.position.z});

    const bool emJogo = flow_.inGame() && world_.player();
    const AudioDefs& d = audio_.defs();
    audio_.playMusic(emJogo ? d.musicaDoDistrito(distritoAtual_) : d.musicaMenu);
    audio_.setAmbience(emJogo && interior_ < 0 ? distritoAtual_ : std::string{}, true);

    // Diálogo abrindo e fechando.
    if (conversa_.active() != conversaSom_) {
        conversaSom_ = conversa_.active();
        audio_.play(conversaSom_ ? "dialogo_abrir" : "dialogo_fechar");
    }

    if (emJogo && !flow_.simulationPaused()) {
        const Entity* p = world_.player();
        // Passos: um a cada passada, mais longa correndo; o piso vem do distrito.
        if (p->noChao && p->combate.vivo && p->velocidadeAtual > 0.4f) {
            passoDist_ += p->velocidadeAtual * dt;
            const float passada = p->velocidadeAtual > p->velocidade * 1.2f ? 2.1f : 1.45f;
            if (passoDist_ >= passada) {
                passoDist_ = 0.0f;
                audio_.playAt(d.passos.pick(distritoAtual_), fe::toRl(p->pos));
            }
        } else if (p->velocidadeAtual <= 0.4f) {
            passoDist_ = 0.9f;  // o primeiro passo sai logo ao andar
        }
        // Aterrissagem depois de um pulo ou queda.
        if (!p->noChao) tempoNoAr_ += dt;
        else {
            if (tempoNoAr_ > 0.25f) audio_.playAt("aterrissar", fe::toRl(p->pos));
            tempoNoAr_ = 0.0f;
        }
        // Equipou outra arma: som de sacar (a lâmina tem o seu).
        if (p->combate.arma != armaSom_) {
            if (armaSomValida_ && !p->combate.arma.empty()) audio_.play(d.equipar.pick(p->combate.arma));
            armaSom_ = p->combate.arma;
            armaSomValida_ = true;
        }
    } else if (!emJogo) {
        armaSomValida_ = false;  // novo jogo / carregar não toca "equipar"
    }
    updateDrivingAudio();  // [pilotar] motor, batidas
    audio_.update(dt);
}

void Game::audioSwing(EntityId atacante) {
    const Entity* e = world_.get(atacante);
    if (!e) return;
    const std::string& arma = combat_.weaponFor(world_, *e).id;
    audio_.playAt(audio_.defs().golpeNoAr.pick(arma), fe::toRl(e->pos), 0.9f);
}

void Game::audioCombatEvent(const CombatEvent& ev) {
    const AudioDefs& d = audio_.defs();
    const Vector3 pos = fe::toRl(ev.pos);
    switch (ev.tipo) {
    case CombatEventType::Acerto: {
        if (const Entity* a = world_.get(ev.atacante); a && a->montaria.ativa()) {
            const BreathDef* b = MountBreath::defFor(world_, *a);
            if (b && ev.golpe == b->nome) break;  // [sopro] o rugido do fogo já cobre os acertos
        }
        std::string arma;
        if (const Entity* a = world_.get(ev.atacante)) arma = combat_.weaponFor(world_, *a).id;
        // Golpes contra o jogador soam um pouco mais altos (feedback de dano).
        audio_.playAt(d.somDoAcerto(arma, ev.golpe), pos, ev.alvo == world_.playerId() ? 1.0f : 0.85f);
        break;
    }
    case CombatEventType::Morte: {
        const Entity* alvo = world_.get(ev.alvo);
        audio_.playAt(d.morte.pick(alvo ? alvo->racaId : std::string{}), pos);
        break;
    }
    case CombatEventType::Combo:
        if (ev.atacante == world_.playerId()) audio_.play("combo", 0.8f);
        break;
    case CombatEventType::Disparo:  // [#124]
        audioSwing(ev.atacante);
        break;
    case CombatEventType::Renascer:
        if (ev.alvo == world_.playerId()) audio_.play("renascer");
        break;
    }
}

} // namespace warlock
