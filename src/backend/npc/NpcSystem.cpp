#include "npc/NpcSystem.hpp"

#include "world/GameData.hpp"

#include <algorithm>
#include <cmath>
#include <functional>

namespace warlock {

void turnTowards(Entity& e, float alvoYaw, float giro, float dt) {
    const float d = angleDelta(e.yaw, alvoYaw);
    const float passo = giro * dt;
    e.yaw += std::fabs(d) <= passo ? d : (d > 0.0f ? passo : -passo);
}

EntityId NpcSystem::spawn(World& world, const NpcDef& def, const Vec3& origem) {
    const EntityId id = world.spawnCharacter(def.nome, def.raca, EntityKind::Npc, origem,
                                             def.yaw, def.faccao);
    if (Entity* e = world.get(id)) {
        if (!def.modelo.empty()) e->modelo = def.modelo;
        // [roupas] Corpo-base da raça sai vestido: conjunto do NPC ou o padrão da raça no mundo dele.
        // Modelos próprios (com roupa no próprio corpo) e "roupa": "nenhuma" ficam como estão.
        if (def.modelo.empty() && def.roupa != "nenhuma" && world.data()) {
            const ItemRegistry& itens = world.data()->itens;
            if (!def.roupa.empty()) {
                if (const ItemSetDef* cj = itens.findSet(def.roupa)) {
                    for (const std::string& pid : cj->pecas) {
                        const ItemDef* d = itens.find(pid);
                        if (!d) continue;
                        if (WornPiece* w = outfitPiece(e->vestes, d->slot)) *w = wornPieceFor(*d);
                    }
                }
            } else {
                e->vestes = itens.npcOutfit(def.raca, def.mundo, std::hash<std::string>{}(def.id));
            }
        }
        e->combate.temCasa = true;  // [combate] renasce onde nasceu
        e->combate.casa = origem;
    }
    NpcState s;
    s.entity = id;
    s.def = def;
    s.origem = origem;
    // Espera inicial diferente para cada um: a cidade não "liga" toda junta.
    s.espera = rng_.range(0.0f, std::max(0.5f, def.esperaMax));
    npcs_.push_back(std::move(s));
    return id;
}

void NpcSystem::remove(EntityId id) {
    npcs_.erase(std::remove_if(npcs_.begin(), npcs_.end(), [id](const NpcState& s) { return s.entity == id; }),
                npcs_.end());
}

NpcState* NpcSystem::find(EntityId id) {
    for (auto& s : npcs_) {
        if (s.entity == id) return &s;
    }
    return nullptr;
}

const NpcState* NpcSystem::find(EntityId id) const {
    for (const auto& s : npcs_) {
        if (s.entity == id) return &s;
    }
    return nullptr;
}

void NpcSystem::setInDialogue(EntityId id, bool emDialogo) {
    if (NpcState* s = find(id)) {
        s->emDialogo = emDialogo;
        if (emDialogo) {
            s->fala.clear();
            s->falaTempo = 0.0f;
        }
    }
}

const std::string& NpcSystem::dialogueIdFor(const NpcState& s) {
    if (s.atitude == Attitude::Hostil && !s.def.dialogoHostil.empty()) return s.def.dialogoHostil;
    return s.def.dialogo;
}

void NpcSystem::update(World& world, float dt) {
    const Entity* player = world.player();
    for (auto& s : npcs_) {
        Entity* e = world.get(s.entity);
        if (!e) continue;
        think(world, s, *e, player, dt);
    }
}

void NpcSystem::stop(World& world, NpcState& s) {
    world.setInput(s.entity, MoveInput{});
    s.tempoPreso = 0.0f;
}

void NpcSystem::think(World& world, NpcState& s, Entity& e, const Entity* player, float dt) {
    if (s.def.externo) return;  // [fauna] o FaunaSystem controla este corpo
    // Atitude da facção do NPC em relação à do jogador.
    const GameData* data = world.data();
    s.atitude = (player && data) ? data->faccoes.attitude(e.faccaoId, player->faccaoId)
                                 : Attitude::Neutro;
    if (s.def.mob) s.atitude = Attitude::Hostil;  // [mobs] criaturas e máquinas atacam qualquer um

    // Balão de fala ao jogador se aproximar.
    s.falaTempo = std::max(0.0f, s.falaTempo - dt);
    s.falaRecarga = std::max(0.0f, s.falaRecarga - dt);
    if (s.falaTempo <= 0.0f) s.fala.clear();
    const float distJogador = player ? distanceXZ(e.pos, player->pos) : 1e9f;
    const bool perto = distJogador < s.def.distanciaOlhar;
    if (perto && !s.jogadorPerto && !s.emDialogo && s.falaRecarga <= 0.0f) {
        const std::string& f = s.def.falas.para(s.atitude);
        if (!f.empty()) {
            s.fala = f;
            const size_t pos = s.fala.find("{jogador}");
            if (pos != std::string::npos) s.fala.replace(pos, 9, player->nome);
            s.falaTempo = cfg_.falaDuracao;
            s.falaRecarga = cfg_.falaRecarga;
        }
    }
    s.jogadorPerto = perto;

    // [combate] morto não pensa; hostil em combate persegue, golpeia ou volta.
    if (!e.combate.vivo) {
        s.emCombate = false;
        s.voltando = false;
        s.temAlvo = false;
        return;
    }
    if (combat_ && !s.emDialogo && thinkCombat(world, s, e, player, dt)) return;

    // Em diálogo ou olhando: para e encara o jogador. Hostil não dá atenção.
    s.olhandoJogador = player && (s.emDialogo || (perto && s.def.olharJogador &&
                                                   s.atitude != Attitude::Hostil));
    if (s.olhandoJogador) {
        stop(world, s);
        turnTowards(e, yawFromDirection(player->pos - e.pos), cfg_.giroOlhar, dt);
        return;
    }

    switch (s.def.comportamento) {
    case NpcBehavior::Parado:
        stop(world, s);
        turnTowards(e, s.def.yaw, cfg_.giroDescanso, dt);
        break;

    case NpcBehavior::Vagando:
        if (s.espera > 0.0f) {
            s.espera -= dt;
            stop(world, s);
            break;
        }
        if (!s.temAlvo) {
            s.alvo = pickWanderPoint(world, s, e);
            s.temAlvo = true;
            s.tempoPreso = 0.0f;
        }
        if (moveTo(world, s, e, dt)) {
            s.temAlvo = false;
            s.espera = rng_.range(s.def.esperaMin, s.def.esperaMax);
        } else if (s.tempoPreso > cfg_.tempoPresoMax) {
            // Preso numa parede: desiste e escolhe outro ponto.
            s.temAlvo = false;
            s.pontosDescartados++;
            s.espera = 0.3f;
            stop(world, s);
        }
        break;

    case NpcBehavior::Patrulha: {
        if (s.def.patrulha.empty()) {
            stop(world, s);
            break;
        }
        if (s.espera > 0.0f) {
            s.espera -= dt;
            stop(world, s);
            break;
        }
        s.alvo = s.origem + s.def.patrulha[static_cast<size_t>(s.waypoint)];
        s.temAlvo = true;
        if (moveTo(world, s, e, dt)) {
            advanceWaypoint(s);
            s.espera = rng_.range(s.def.esperaMin, s.def.esperaMax);
        } else if (s.tempoPreso > cfg_.tempoPresoMax) {
            advanceWaypoint(s);  // pula o ponto bloqueado
            s.pontosDescartados++;
            stop(world, s);
        }
        break;
    }
    }
}

bool NpcSystem::thinkCombat(World& world, NpcState& s, Entity& e, const Entity* player, float dt) {
    const CombatDefs& defs = combat_->defs(world);
    const HostileAiDefs& ia = defs.ia;
    const bool podeLutar = player && combat_->canHarm(world, e, *player);
    const float distJogador = player ? distanceXZ(e.pos, player->pos) : 1e9f;
    const float distCasa = distanceXZ(e.pos, s.origem);

    if (s.emCombate) {
        if (!podeLutar || (!s.def.implacavel && (distCasa > ia.raioDesistir || distJogador > ia.raioPerder))) {
            s.emCombate = false;
            s.voltando = true;
            s.temAlvo = false;
            s.tempoPreso = 0.0f;
        }
    } else if (podeLutar && !s.voltando) {
        // Atingido pelo jogador: revida de qualquer distância. Senão, precisa vê-lo perto.
        const bool provocado = e.combate.desdeDano < 0.5f && e.combate.ultimoAgressor == player->id;
        const Vec3 olho{0.0f, 1.4f, 0.0f};
        const float raio = s.def.raioAgressao > 0.0f ? s.def.raioAgressao : ia.raioAgressao;  // [mobs] percepção
        const bool ve = s.def.agressivo && distJogador < raio &&
                        world.raycast(e.pos + olho, player->pos + olho) > 1.0f;
        if (provocado || ve) {
            s.emCombate = true;
            s.temAlvo = false;
            s.fala.clear();
        }
    }

    if (s.emCombate) {
        const WeaponDef& w = combat_->weaponFor(world, e);
        const float folga = distJogador - e.raio - player->raio;  // distância entre os corpos
        const float alvoYaw = yawFromDirection(player->pos - e.pos);
        if (folga > w.alcance * 0.8f) {
            MoveInput in;
            in.direcao = normalizeXZ(player->pos - e.pos);
            in.correr = ia.correr;
            world.setInput(s.entity, in);
        } else {
            stop(world, s);
            turnTowards(e, alvoYaw, cfg_.giroOlhar, dt);
            const float erro = std::fabs(angleDelta(e.yaw, alvoYaw));
            if (erro < w.angulo * 0.5f * kPi / 180.0f) combat_->attack(world, s.entity);
        }
        return true;
    }

    if (s.voltando) {
        // Na volta, um golpe do jogador reacende a briga.
        if (podeLutar && e.combate.desdeDano < 0.5f && e.combate.ultimoAgressor == player->id) {
            s.voltando = false;
            s.emCombate = true;
            return true;
        }
        s.alvo = s.origem;
        s.temAlvo = true;
        if (moveTo(world, s, e, dt) || s.tempoPreso > cfg_.tempoPresoMax * 2.0f) {
            s.voltando = false;
            s.temAlvo = false;
            s.espera = 0.5f;
            if (ia.curarAoVoltar) e.stats.vida = e.stats.vidaMax;
        }
        return true;
    }
    return false;
}

bool NpcSystem::moveTo(World& world, NpcState& s, Entity& e, float dt) {
    Vec3 d = s.alvo - e.pos;
    d.y = 0.0f;
    const float dist = lengthXZ(d);
    if (dist <= cfg_.raioChegada) {
        stop(world, s);
        return true;
    }
    // Desacelera perto do ponto para não passar dele.
    const float ritmo = std::min(s.def.ritmo, std::max(0.2f, dist / 1.5f));
    MoveInput in;
    in.direcao = normalizeXZ(d) * ritmo;
    world.setInput(s.entity, in);
    if (e.velocidadeAtual < cfg_.velocidadePreso) {
        s.tempoPreso += dt;
    } else {
        s.tempoPreso = 0.0f;
    }
    return false;
}

Vec3 NpcSystem::pickWanderPoint(const World& world, const NpcState& s, const Entity& e) {
    const float raio = std::max(0.0f, s.def.raioVagar);
    Vec3 melhor = s.origem;
    for (int tentativa = 0; tentativa < 8; ++tentativa) {
        const float ang = rng_.range(0.0f, 2.0f * kPi);
        const float r = raio * std::sqrt(rng_.nextFloat());  // uniforme no disco
        const Vec3 p = s.origem + Vec3{std::cos(ang) * r, 0.0f, std::sin(ang) * r};
        // Desvio simples: evita pontos atrás de uma parede.
        const Vec3 olho{0.0f, 0.5f, 0.0f};
        if (world.raycast(e.pos + olho, p + olho) > 1.0f) return p;
        melhor = p;
    }
    return melhor;
}

void NpcSystem::advanceWaypoint(NpcState& s) {
    const int n = static_cast<int>(s.def.patrulha.size());
    if (n <= 1) return;
    if (!s.def.patrulhaVaiEVolta) {
        s.waypoint = (s.waypoint + 1) % n;
        return;
    }
    if (s.waypoint + s.sentido < 0 || s.waypoint + s.sentido >= n) s.sentido = -s.sentido;
    s.waypoint += s.sentido;
}

std::vector<EntityId> NpcSpawner::spawnAll(const NpcDatabase& db, World& world, NpcSystem& npcs,
                                           const DistrictPointFn& escolherPonto, Random& rng,
                                           std::vector<std::string>* avisos, const std::string& mundo,
                                           const AnchorPointFn& pertoDeEstrutura,
                                           const InteriorPointFn& noInterior) {
    std::vector<EntityId> ids;
    const GameData* data = world.data();
    for (const NpcDef& def : db.all()) {
        if (def.mundo != mundo) continue;  // [eldoria] NPC de outro mundo
        if (data && !data->racas.find(def.raca)) {
            if (avisos) avisos->push_back("NPC '" + def.id + "': raça desconhecida '" + def.raca + "'");
            continue;
        }
        Vec3 pos;
        if (!def.interior.empty()) {  // [interiores] sem o prédio, o NPC não nasce na rua
            NpcDef colocado = def;
            if (noInterior && noInterior(colocado, pos)) ids.push_back(npcs.spawn(world, colocado, pos));
            else if (avisos) avisos->push_back("NPC '" + def.id + "': interior '" + def.interior + "' sem o ponto '" + def.ponto + "'");
            continue;
        }
        if (def.temPosicao) {
            pos = def.posicao;
        } else if (!def.pertoDe.empty() && pertoDeEstrutura && pertoDeEstrutura(def, rng, pos)) {
            // nasceu em volta da estrutura pedida
        } else if (escolherPonto) {
            if (!def.pertoDe.empty() && avisos) {
                avisos->push_back("NPC '" + def.id + "': estrutura '" + def.pertoDe + "' não encontrada em '" +
                                  def.distrito + "'; usando um ponto do distrito");
            }
            pos = escolherPonto(def.distrito, rng);
        } else {
            if (avisos) avisos->push_back("NPC '" + def.id + "': sem posição nem escolherPonto");
            continue;
        }
        ids.push_back(npcs.spawn(world, def, pos));
    }
    return ids;
}

} // namespace warlock
