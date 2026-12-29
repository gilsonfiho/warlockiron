// [pilotar] Dirigir os veículos do tráfego: F entra/sai, W/S acelera, freia e
// dá ré, A/D vira, Espaço freio de mão, H buzina. A física é a de ride/Ride
// (a mesma que as montarias vão usar); aqui ficam o input, a câmera e o som.
#include "Game.hpp"

#include <algorithm>
#include <cmath>
#include <cstdlib>

#include "Convert.hpp"
#include "core/Controls.hpp"

namespace warlock {

void Game::resetDriving() {
    if (!conduzindo_.active()) return;
    if (conduzindo_.tipo == RideKind::Veiculo) traffic_.park(conduzindo_.id);
    if (Entity* p = world_.player()) p->pilotando = false;
    conduzindo_.clear();
    camera_.settings().distanciaInicial = camDistSalva_;
    camera_.settings().distanciaMax = camDistMaxSalva_;
    comandoVeiculo_ = RideControl{};
    audio_.setLoop("");
}

void Game::enterVehicle(uint32_t id) {
    Entity* p = world_.player();
    if (!p) return;
    if (const Vehicle* alvo = traffic_.find(id)) {  // [motorista] sintéticos não dirigem carro
        const RaceDef* r = data_.racas.find(p->racaId);
        if (r && !traffic_.type(*alvo).aceitaPiloto(r->sintetico)) {
            combatFx_.pushNotice(p->pos, traffic_.type(*alvo).nome, {r->nome + " não dirige carros"});
            audio_.play(data_.portais.sounds().negado);
            return;
        }
    }
    if (!traffic_.takeControl(id)) return;
    Vehicle* v = traffic_.find(id);
    v->vel = 0.0f;
    conduzindo_.tipo = RideKind::Veiculo;
    conduzindo_.id = id;
    p->pilotando = true;
    p->pos = v->pos;
    p->yaw = v->yaw;
    // Câmera de perseguição: mais longe e atrás do veículo.
    camDistSalva_ = camera_.settings().distanciaInicial;
    camDistMaxSalva_ = camera_.settings().distanciaMax;
    camera_.settings().distanciaInicial = 6.0f + v->meioComprimento * 1.4f;
    camera_.settings().distanciaMax = 16.0f;
    camera_.resetZoom();
    camera_.setYawPitch(v->yaw, 0.22f);
    audio_.playAt("porta_veiculo", fe::toRl(v->pos));
}

void Game::exitVehicle() {
    Entity* p = world_.player();
    const Vehicle* v = traffic_.find(conduzindo_.id);
    if (p && v) {
        p->pos = rideExitPoint(traffic_.body(*v), p->raio, world_);
        p->yaw = v->yaw;
        audio_.playAt("porta_veiculo", fe::toRl(v->pos));
    }
    resetDriving();
    camera_.resetZoom();
    if (p) camera_.reset(*p);
}

void Game::updateDriving(float dt, bool controla) {
    debugDriving();
    Entity* p = world_.player();
    if (!p) return;
    if (controla && IsKeyPressed(KEY_F)) {
        if (conduzindo_.active()) exitVehicle();
        else if (alvoVeiculo_ != 0 && p->combate.vivo) enterVehicle(alvoVeiculo_);
    }
    if (!conduzindo_.active()) return;
    const Vehicle* v = traffic_.find(conduzindo_.id);
    if (!v) {
        resetDriving();
        return;
    }
    // Comando: teclado (W/S, A/D, setas) ou gamepad (gatilhos e analógico esquerdo).
    RideControl c;
    if (controla) {
        if (IsKeyDown(KEY_W) || IsKeyDown(KEY_UP)) c.acelerar += 1.0f;
        if (IsKeyDown(KEY_S) || IsKeyDown(KEY_DOWN)) c.acelerar -= 1.0f;
        if (IsKeyDown(KEY_D) || IsKeyDown(KEY_RIGHT)) c.virar += 1.0f;
        if (IsKeyDown(KEY_A) || IsKeyDown(KEY_LEFT)) c.virar -= 1.0f;
        c.freioMao = IsKeyDown(KEY_SPACE);
        if (IsGamepadAvailable(0)) {
            const float rt = (GetGamepadAxisMovement(0, GAMEPAD_AXIS_RIGHT_TRIGGER) + 1.0f) * 0.5f;
            const float lt = (GetGamepadAxisMovement(0, GAMEPAD_AXIS_LEFT_TRIGGER) + 1.0f) * 0.5f;
            const float gx = GetGamepadAxisMovement(0, GAMEPAD_AXIS_LEFT_X);
            if (rt > 0.05f) c.acelerar = std::max(c.acelerar, rt);
            if (lt > 0.05f) c.acelerar = std::min(c.acelerar, -lt);
            if (std::fabs(gx) > 0.15f) c.virar = gx;
            c.freioMao = c.freioMao || IsGamepadButtonDown(0, GAMEPAD_BUTTON_RIGHT_FACE_RIGHT);
        }
        if (IsKeyPressed(KEY_H)) audio_.playAt("buzina", fe::toRl(v->pos));
    }
    static const bool debug = std::getenv("WARLOCK_DEBUG_DIRIGIR") != nullptr;
    if (debug) {
        static const bool anda = std::getenv("WARLOCK_DEBUG_DIRIGIR_ANDA") != nullptr;
        c.acelerar = std::getenv("WARLOCK_DEBUG_DIRIGIR_CAM") && !anda ? 0.0f : 1.0f;
        c.virar = std::fmod(elapsed_, 6.0f) > 4.5f ? 0.6f : 0.0f;
    }
    if (!p->combate.vivo) c = RideControl{};
    comandoVeiculo_ = c;
    world_.setInput(p->id, MoveInput{});

    // Câmera: segue o veículo e, andando, volta sozinha para trás dele.
    if (!flow_.simulationPaused()) {
        Entity alvo = *p;
        alvo.pos = v->pos;
        alvo.altura = 1.6f + v->meiaLargura * 0.6f;
        static const char* camPresa = std::getenv("WARLOCK_DEBUG_DIRIGIR_ANDA") ? std::getenv("WARLOCK_DEBUG_DIRIGIR_CAM") : nullptr;
        if (camPresa) {
            const Vec3 d = directionFromYaw(v->yaw + static_cast<float>(std::atof(camPresa)));
            const Vec3 alvoCam = v->pos + directionFromYaw(v->yaw) * (v->vel * dt);  // onde ele estará no desenho
            const Vec3 olho = alvoCam - d * 4.2f;
            inspecting_ = true;
            inspectView_.fovy = 60.0f;
            inspectView_.projection = CAMERA_PERSPECTIVE;
            inspectCam_.fix(inspectView_, {olho.x, v->pos.y + 0.9f, olho.z}, {alvoCam.x, v->pos.y + 0.55f, alvoCam.z});
        } else if (std::fabs(v->vel) > 2.0f) {
            const float k = smoothFactor(1.8f, dt);
            camera_.setYawPitch(lerpAngle(camera_.yaw(), v->yaw, k), camera_.pitch() + (0.2f - camera_.pitch()) * k * 0.5f);
        }
        camera_.update(dt, alvo, world_);
    }
}

void Game::fixedDriving(float dt) {
    if (!conduzindo_.active()) return;
    Entity* p = world_.player();
    const Vehicle* v = traffic_.find(conduzindo_.id);
    if (!p || !v) {
        resetDriving();
        return;
    }
    if (!p->combate.vivo) {  // caído: desce do veículo
        exitVehicle();
        return;
    }
    batidaVeiculo_ += traffic_.drive(conduzindo_.id, comandoVeiculo_, dt, world_);
    p->pos = v->pos;
    p->yaw = v->yaw;
}

// Quem está à vista em cima dos veículos: o jogador e os pilotos do tráfego.
void Game::drawRiders() {
    if (!traffic_.defs()) return;
    for (const Vehicle& v : traffic_.vehicles()) {
        const VehicleType& t = traffic_.type(v);
        if (!t.piloto.visivel) continue;
        Entity piloto;
        if (v.controle == VehicleControl::Jogador) {
            const Entity* p = world_.player();
            if (!p || !p->pilotando) continue;
            piloto = *p;
        } else {
            piloto.racaId = traffic_.pilotRace(v);
            if (piloto.racaId.empty()) continue;
            piloto.vestes = data_.itens.npcOutfit(piloto.racaId, "nexo", v.id);
        }
        piloto.pos = v.pos;
        piloto.yaw = v.yaw;
        if (!dentroDoRaio(piloto)) continue;
        const fe::RiderSeat lugar{fe::toRl(t.piloto.assento), fe::toRl(t.piloto.mao), fe::toRl(t.piloto.pe), t.piloto.tronco, t.piloto.teto, t.piloto.volante > 0.0f};
        Vector3 pos = fe::toRl(v.pos);
        pos.y += fe::TrafficRenderer::flutua(v, t, elapsed_);
        characters_.drawRider(piloto, lugar, pos, elapsed_ + static_cast<float>(v.id));
        if (t.piloto.volante > 0.0f && !t.piloto.aroNoModelo) fe::TrafficRenderer::drawWheel(pos, v.yaw, t.piloto);
    }
}

void Game::updateDrivingAudio() {
    const Vehicle* v = conduzindo_.active() ? traffic_.find(conduzindo_.id) : nullptr;
    if (!v || flow_.simulationPaused()) {
        audio_.setLoop("");
        batidaVeiculo_ = 0.0f;
        return;
    }
    const VehicleType& t = traffic_.type(*v);
    const float r = clampf(std::fabs(v->vel) / std::max(1.0f, t.conducao.velocidadeMax), 0.0f, 1.0f);
    audio_.setLoop(t.som, 0.55f + 0.45f * r, 0.75f + 0.85f * r);
    if (batidaVeiculo_ > 3.0f) audio_.playAt("batida_veiculo", fe::toRl(v->pos), clampf(batidaVeiculo_ / 10.0f, 0.4f, 1.0f));
    batidaVeiculo_ = 0.0f;
}

// WARLOCK_DEBUG_DIRIGIR=1: põe o jogador ao lado do veículo mais perto, entra
// e acelera sozinho (para prints junto com WARLOCK_DEBUG_SHOT). Prefere um
// carro estacionado no meio-fio, que também tem que dar para dirigir. Com o id
// de um tipo de veiculos.json (moto_sintetica), entra no mais perto desse tipo.
// WARLOCK_DEBUG_DIRIGIR_CAM=<rad> deixa o veículo parado e gira a câmera em volta dele;
// com WARLOCK_DEBUG_DIRIGIR_ANDA=1 ele anda e a câmera de inspeção acompanha de perto nesse ângulo, sem HUD.
void Game::debugDriving() {
    static const char* tipo = std::getenv("WARLOCK_DEBUG_DIRIGIR");
    static const bool ligado = tipo != nullptr;
    static bool feito = false;
    if (!ligado || feito || elapsed_ < 0.5f) return;
    Entity* p = world_.player();
    if (!p) return;
    feito = true;
    const Vehicle* melhor = nullptr;
    float melhorDist = 1e9f;
    const bool porTipo = traffic_.defs() && traffic_.defs()->find(tipo) != nullptr;
    for (const Vehicle& v : traffic_.vehicles()) {
        if (porTipo && traffic_.type(v).id != tipo) continue;
        const float d = distanceXZ(v.pos, p->pos) + (v.controle == VehicleControl::Estacionado ? 0.0f : 1000.0f);
        if (d < melhorDist) {
            melhorDist = d;
            melhor = &v;
        }
    }
    if (melhor) enterVehicle(melhor->id);
    if (const char* cam = std::getenv("WARLOCK_DEBUG_DIRIGIR_CAM"); cam && melhor) {
        camera_.setYawPitch(melhor->yaw + static_cast<float>(std::atof(cam)), 0.08f);
        camera_.settings().distanciaInicial = 3.0f;
        camera_.resetZoom();
    }
}

} // namespace warlock
