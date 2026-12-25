#include "historia.hpp"

#include <algorithm>
#include <array>
#include <cstdio>

#include "ability/AbilitySystem.hpp"
#include "ability/SkillTree.hpp"
#include "boss/Boss.hpp"
#include "item/Inventory.hpp"
#include "mob/MobSystem.hpp"
#include "npc/NpcSystem.hpp"

using namespace warlock;

namespace {

constexpr float kDt = 1.0f / 60.0f;
const std::array<const char*, 7> kRacas = {"humano", "elfo", "anao", "orc", "androide", "robo", "ia_holografica"};
const std::array<const char*, 2> kLados = {"lado_conselho", "lado_circulo"};

const GameData& dados() {
    static GameData d;
    static const bool ok = d.loadAll(WARLOCK_TEST_ASSETS);
    REQUIRE(ok);
    return d;
}

struct Resultado {
    bool venceu = false;
    float tempo = 0.0f;
    float vida = 0.0f;  // fração que sobrou
    float sofrido = 0.0f;  // dano recebido, em barras de vida (1 = uma vida inteira)
    int curas = 0;
};

// Uma luta com o combate, a IA e as habilidades de verdade. O piloto é um jogador comum: anda reto até o alvo,
// repete o golpe leve, leva um tempo para notar o aviso no chão e usa cura quando a vida cai abaixo da metade.
// Só veste o kit inicial e não gasta os pontos de atributo.
struct Piloto {
    float reacao = 0.5f;     // s entre o aviso no chão e começar a sair
    bool habilidades = true;
    bool armaDaRaca = true;  // troca a espada padrão do kit pela arma da raça
    bool desvia = true;      // sai dos golpes avisados no chão
    std::map<std::string, int> curas;  // consumíveis na mochila
    bool forte = false;      // usa o golpe forte, que atordoa
    bool distancia = false;  // com arma de longo alcance, foge do corpo a corpo
    // [#150] Classe escolhida na criação: luta com a arma e as habilidades dela. Vazio = personagem sem escolha.
    std::string classe;
    int ramo = -1;           // ramo da árvore em que gasta os pontos (-1 = guarda todos)
};

// Gasta os pontos como quem segue um ramo até o fim e só depois passa para o outro.
void gastaPontos(const GameData& d, Entity& e, int ramo) {
    const SkillTreeDef* arvore = d.arvores.find(e.classeId);
    REQUIRE(arvore);
    for (const int r : {ramo, 1 - ramo}) {
        // Do nó mais avançado para o primeiro: abre o próximo assim que pode e volta para completar.
        for (bool subiu = true; subiu;) {
            subiu = false;
            for (auto n = arvore->nos.rbegin(); n != arvore->nos.rend() && !subiu; ++n) {
                subiu = n->ramo == r && SkillTree::upgrade(d, e, n->habilidade) == SkillUpgrade::Ok;
            }
        }
    }
}

// Usa a habilidade quando ela alcança o alvo; a que só cura espera fazer falta.
bool valeUsar(const AbilityDef& a, const Entity& p, float folga, float alcanceArma) {
    const AbilityEffect& f = a.efeito;
    if (f.temAlvo()) return folga <= (f.raio > 0.0f ? f.raio : f.alcance);
    if (f.cura > 0.0f && p.stats.vida > p.stats.vidaMax * 0.75f) return false;
    return folga <= std::max(2.5f, alcanceArma);
}

Resultado luta(const std::string& raca, int nivel, const std::string& mob, const std::set<std::string>& flags,
               const Piloto& pil, uint64_t semente = 1, int quantos = 1) {
    const GameData& d = dados();
    World w(semente);
    w.setData(&d);
    CombatSystem combat;
    AbilitySystem hab;
    NpcSystem npcs(semente);
    npcs.setCombat(&combat);
    MobSystem mobs(semente);
    mobs.setData(&d.mobs, &d.drops);

    const BossDef* chefe = nullptr;
    for (const BossDef& c : d.chefes.all()) {
        if (c.mob == mob) chefe = &c;
    }
    const Vec3 centro = chefe ? chefe->centro : Vec3{};
    if (chefe) {
        const float m = chefe->raio;
        w.setBounds(AABB{{centro.x - m, 0.0f, centro.z - m}, {centro.x + m, 50.0f, centro.z + m}});
    }
    const EntityId pid = w.spawnCharacter("Rook", raca, EntityKind::Player, chefe ? chefe->entrada : Vec3{0, 0, -8}, 0.0f,
                                        "", pil.classe);
    Inventory inv(&d.itens);
    {   // Kit inicial vestido, como em Game::newInventory e Game::applyEquipment.
        Entity* p = w.get(pid);
        addXp(p->progresso, d.progressao.xpTotalAte(nivel), d.progressao, raca);
        if (pil.ramo >= 0) gastaPontos(d, *p, pil.ramo);
        const RaceDef* r = d.racas.find(raca);
        inv.giveStarterKit(raca, d.classes.find(p->classeId));
        EquipContext ctx;
        ctx.racaId = raca;
        ctx.atributos = effectiveAttributes(*r, classTraits(d.classes, *p), p->progresso);
        ctx.nivel = nivel;
        for (int i = 0; i < inv.capacidade(); ++i) {
            const ItemStack& st = inv.slot(i);
            const ItemDef* it = st.empty() ? nullptr : d.itens.find(st.id);
            if (it && it->equipavel() && inv.equipped(it->slot).empty()) inv.equip(i, ctx);
        }
        if (pil.armaDaRaca && pil.classe.empty()) {
            for (int i = inv.capacidade() - 1; i >= 0; --i) {
                const ItemStack& st = inv.slot(i);
                const ItemDef* it = st.empty() ? nullptr : d.itens.find(st.id);
                if (it && it->slot == EquipSlot::Arma && inv.equip(i, ctx) == EquipResult::Ok) break;
            }
        }
        const DerivedStats base = computeStats(*r, classTraits(d, *p), p->progresso, d.progressao);
        const ItemBonus b = inv.bonus();
        p->stats.vidaMax = p->stats.vida = base.vidaMax + b.vida;
        p->stats.energiaMax = p->stats.energia = base.energiaMax + b.energia;
        p->velocidade = base.velocidade * std::max(0.5f, 1.0f + b.velocidade);
        p->combate.bonusDano = b.dano;
        p->combate.defesa = b.defesa;
        p->combate.critico = b.critico;
        p->combate.regenEquip = b.regeneracao;
        p->combate.resFisico = b.resFisico;
        p->combate.resEnergia = b.resEnergia;
        p->combate.resArcano = b.resArcano;
        const ItemDef* arma = d.itens.find(inv.equipped(EquipSlot::Arma).id);
        p->combate.arma = arma ? arma->armaCombate : std::string();
    }
    const MobDef* def = d.mobs.find(mob);
    REQUIRE(def);
    std::vector<EntityId> inimigos;
    for (int i = 0; i < quantos; ++i) {
        inimigos.push_back(mobs.spawnMob(w, npcs, *def, chefe ? chefe->nascimento : Vec3{static_cast<float>(i) * 2.0f, 0, 0}));
    }
    BossFight briga;
    if (chefe) briga.start(*chefe, flags);

    Resultado r;
    auto curas = pil.curas;
    std::map<std::string, float> espera;  // recarga de cada consumível
    float aviso = 0.0f;   // s desde que o golpe do chefe apareceu no chão
    float vidaVista = w.get(pid)->stats.vida;
    // Soma só as quedas de vida; cura e regeneração não contam.
    auto mede = [&] {
        const Stats& st = w.get(pid)->stats;
        r.sofrido += std::max(0.0f, vidaVista - st.vida) / st.vidaMax;
        vidaVista = st.vida;
    };
    for (float t = 0.0f; t < 600.0f; t += kDt) {
        r.tempo = t;
        mede();
        npcs.update(w, kDt);
        mede();
        Entity* p = w.get(pid);
        // --- piloto ---
        const Entity* alvo = nullptr;
        for (const EntityId id : inimigos) {
            const Entity* e = w.get(id);
            if (e && e->combate.vivo && (!alvo || distanceXZ(e->pos, p->pos) < distanceXZ(alvo->pos, p->pos))) alvo = e;
        }
        // [#127] Reforço que encostou vem antes do chefe: é fraco, e agora que tem corpo não dá para ignorá-lo.
        if (chefe && pil.desvia && alvo && alvo->id == inimigos.front()) {
            const Entity* reforco = nullptr;
            for (const EntityId id : inimigos) {
                const Entity* e = id == inimigos.front() ? nullptr : w.get(id);
                if (e && e->combate.vivo && distanceXZ(e->pos, p->pos) < 4.0f &&
                    (!reforco || distanceXZ(e->pos, p->pos) < distanceXZ(reforco->pos, p->pos))) reforco = e;
            }
            if (reforco) alvo = reforco;
        }
        if (!alvo) {
            r.venceu = true;
            break;
        }
        for (auto& [id, qtd] : curas) {
            float& e = espera[id];
            e = std::max(0.0f, e - kDt);
            if (qtd <= 0 || e > 0.0f || p->stats.vida > p->stats.vidaMax * 0.5f) continue;
            const ItemEffect& ef = d.itens.find(id)->efeito;
            p->stats.vida = std::min(p->stats.vidaMax, p->stats.vida + ef.vida);
            p->stats.energia = std::min(p->stats.energiaMax, p->stats.energia + ef.energia);
            e = ef.recarga;
            --qtd;
            ++r.curas;
        }
        MoveInput in;
        const BossStrike* g = briga.pending();
        aviso = g ? aviso + kDt : 0.0f;
        const float mira = yawFromDirection(alvo->pos - p->pos);
        const float folga = distanceXZ(alvo->pos, p->pos) - alvo->raio - p->raio;
        const WeaponDef& arma = combat.weaponFor(w, *p);
        if (pil.desvia && g && aviso >= pil.reacao && g->hits(p->pos, p->raio + 0.3f)) {
            Vec3 fora = p->pos - g->centro;
            if (lengthXZ(fora) < 0.1f) fora = centro - p->pos;
            const float dist = distanceXZ(p->pos, g->centro);
            const bool paraDentro = g->ataque.tipo == BossAttackType::Anel &&
                                    dist - g->ataque.raioInterno < g->ataque.raio - dist;
            in.direcao = normalizeXZ(fora) * (paraDentro ? -1.0f : 1.0f);
            in.correr = true;
        } else if (pil.distancia && arma.alcance > 5.0f && folga < 5.0f) {
            // Recua contornando a arena, para não acabar contra a parede.
            const Vec3 f = normalizeXZ(p->pos - alvo->pos);
            const Vec3 lado{-f.z, 0.0f, f.x};
            const float borda = chefe ? distanceXZ(p->pos, centro) / chefe->raio : 0.0f;
            in.direcao = normalizeXZ(f * (1.0f - borda) + lado);
            in.correr = true;
        } else if (folga > arma.alcance * 0.7f) {
            in.direcao = normalizeXZ(alvo->pos - p->pos);
            in.correr = true;
        }
        // [#127] Mob é sólido: com um corpo no caminho, contorna pelo lado mais aberto, como um jogador faria.
        for (const EntityId id : inimigos) {
            const Entity* e = w.get(id);
            if (!e || !e->combate.vivo || distanceXZ(e->pos, p->pos) - e->raio - p->raio > 0.6f) continue;
            const Vec3 n = normalizeXZ(p->pos - e->pos);
            const float contra = dot(in.direcao, n);
            if (contra >= 0.0f) continue;
            const Vec3 lado{-n.z, 0.0f, n.x};
            in.direcao = lado * (dot(in.direcao, lado) >= 0.0f ? 1.0f : -1.0f);
        }
        w.setInput(pid, in);
        if (folga <= arma.alcance) combat.attack(w, pid, &mira, nullptr, pil.forte ? AttackInput::Forte : AttackInput::Leve);
        if (!pil.classe.empty()) {
            const auto teclas = AbilitySystem::loadout(w, *p);
            for (size_t s = 0; pil.habilidades && s < teclas.size(); ++s) {
                if (teclas[s] && valeUsar(*teclas[s], *p, folga, arma.alcance)) hab.useSlot(w, combat, pid, static_cast<int>(s), &mira);
            }
        } else if (pil.habilidades && folga <= 2.5f) {
            for (int s = 0; s < 4; ++s) hab.useSlot(w, combat, pid, s, &mira);
        }
        // --- passo do jogo ---
        hab.update(w, kDt);
        mede();
        combat.update(w, kDt);
        mede();
        w.update(kDt);
        combat.takeEvents();
        p = w.get(pid);
        if (chefe) {
            const float fora = distanceXZ(p->pos, centro);
            if (fora > chefe->raio) p->pos = centro + (p->pos - centro) * (chefe->raio / fora);
            Entity* c = w.get(inimigos.front());
            if (!c || !c->combate.vivo) {
                r.venceu = true;
                break;
            }
            for (const BossEvent& ev : briga.update(kDt, c->stats.vida / c->stats.vidaMax, c->pos, p->pos)) {
                if (ev.tipo == BossEvent::Tipo::Golpe && ev.golpe.hits(p->pos, p->raio)) {
                    combat.applyAbilityDamage(w, *c, *p, ev.golpe.ataque.dano, "arcano", ev.golpe.ataque.nome);
                    mede();
                } else if (ev.tipo == BossEvent::Tipo::Ajuda) {
                    const BossVariant& v = *briga.variant();
                    if (v.ajuda == BossAidType::Silencio) c->combate.atordoado = c->combate.travaGolpe = v.valor;
                    else p->stats.vida = std::min(p->stats.vidaMax, p->stats.vida + v.valor);
                } else if (ev.tipo == BossEvent::Tipo::Fase) {
                    const BossPhase& f = chefe->fases[static_cast<size_t>(ev.fase)];
                    c->combate.multDano = d.mobs.danoNoNivel(*def) * f.dano;
                    if (f.velocidade > 0.0f) c->velocidade = f.velocidade;
                    const std::string quem = f.reforco.mob.empty() && briga.variant() ? briga.variant()->reforco : f.reforco.mob;
                    if (const MobDef* m = d.mobs.find(quem)) {
                        const MobDef ajudante = briga.reinforcement(*m);
                        for (int i = 0; i < f.reforco.quantidade; ++i) {
                            const float lado = (i % 2 ? -1.0f : 1.0f) * (4.0f + static_cast<float>(i));
                            inimigos.push_back(mobs.spawnMob(w, npcs, ajudante, centro + Vec3{lado, 0.0f, 5.0f}));
                        }
                        c = w.get(inimigos.front());
                        p = w.get(pid);
                    }
                }
            }
        }
        if (!p->combate.vivo) break;
    }
    mede();
    const Entity* p = w.get(pid);
    r.vida = p->stats.vida / p->stats.vidaMax;
    return r;
}

Historia joga(const char* raca, const char* lado) {
    Historia h(raca);
    h.lado = lado;
    h.campanha.begin();
    h.quadro();
    for (int i = 0; i < 40 && !h.campanha.finished(); ++i) {
        if (h.ativa().empty()) h.fala("mira_santos");
        h.joga();
        h.quadro();
    }
    REQUIRE(h.campanha.finished());
    return h;
}

} // namespace

namespace {

constexpr int kSementes = 8;

struct Media {
    int vitorias = 0;
    float tempo = 0.0f, vida = 0.0f, curas = 0.0f, sofrido = 0.0f;
};

Media lutas(const std::string& raca, int nivel, const std::string& mob, const char* lado, Piloto p) {
    Media m;
    for (int s = 0; s < kSementes; ++s) {
        p.reacao = 0.35f + 0.3f * static_cast<float>(s) / static_cast<float>(kSementes - 1);  // ninguém reage sempre igual
        const Resultado r = luta(raca, nivel, mob, {lado}, p, static_cast<uint64_t>(s) + 1);
        m.vitorias += r.venceu;
        m.tempo += r.tempo / kSementes;
        m.vida += r.vida / kSementes;
        m.sofrido += r.sofrido / kSementes;
        m.curas += static_cast<float>(r.curas) / kSementes;
    }
    return m;
}

// Metade do que a história e o kit deram: o resto ficou pelo caminho.
std::map<std::string, int> metade(const std::map<std::string, int>& mochila) {
    std::map<std::string, int> c;
    for (const char* id : {"nanomedkit", "elixir_arcano", "kit_reparo"}) {
        const auto it = mochila.find(id);
        const int kit = std::string(id) == "nanomedkit" ? 3 : 0;
        c[id] = ((it == mochila.end() ? 0 : it->second) + kit) / 2;
    }
    return c;
}

// Como um jogador comum chega ao chefe: nível e metade das curas que a história deu.
Media chefe(const Historia& h, Piloto p = {}) {
    const Historia::Luta& l = h.lutas.back();
    REQUIRE(l.mob == "o_chamador");
    p.curas = metade(l.mochila);
    return lutas(h.raca, l.nivel, l.mob, h.lado.c_str(), p);
}

} // namespace

// [#150] Raça x classe.
namespace {

struct Combo {
    std::string raca, classe;
};

std::vector<Combo> combos() {
    std::vector<Combo> v;
    for (const char* raca : kRacas) {
        for (const ClassDef* c : dados().classes.forRace(raca)) v.push_back({raca, c->id});
    }
    return v;
}

// Lutas da história, jogada uma vez só por raça e lado (a classe não muda o caminho).
const std::vector<Historia::Luta>& lutasDaHistoria(const std::string& raca, const std::string& lado) {
    static std::map<std::string, std::vector<Historia::Luta>> feitas;
    const auto it = feitas.find(raca + lado);
    return it != feitas.end() ? it->second : feitas.emplace(raca + lado, joga(raca.c_str(), lado.c_str()).lutas).first->second;
}

// Metade das curas da história mais as do kit da classe.
std::map<std::string, int> curasDaClasse(const Combo& c, const std::map<std::string, int>& mochila) {
    std::map<std::string, int> total = mochila;
    Inventory inv(&dados().itens);
    inv.giveStarterKit(c.raca, dados().classes.find(c.classe));
    for (int i = 0; i < inv.capacidade(); ++i) {
        if (!inv.slot(i).empty()) total[inv.slot(i).id] += inv.slot(i).qtd;
    }
    std::map<std::string, int> curas;
    for (const auto& [id, qtd] : total) {
        const ItemDef* it = dados().itens.find(id);
        if (it && it->efeito.vida > 0.0f) curas[id] = qtd / 2;
    }
    return curas;
}

Media chefeComClasse(const std::string& raca, const char* lado, Piloto p) {
    const Historia::Luta l = lutasDaHistoria(raca, lado).back();
    p.curas = curasDaClasse({raca, p.classe}, l.mochila);
    return lutas(raca, l.nivel, l.mob, lado, p);
}

// Com as quatro habilidades da classe e boa parte da árvore, só com o kit inicial e as mesmas curas para todos.
Media nivelAlto(const Combo& c, int nivel, int ramo) {
    Piloto p;
    p.classe = c.classe;
    p.ramo = ramo;
    p.curas = {{"nanomedkit", 5}};
    return lutas(c.raca, nivel, "o_chamador", "lado_conselho", p);
}

// A luta comum da história em que a combinação mais sofre, sem usar cura.
Media piorDaHistoria(const Combo& c, const char* lado, Piloto p) {
    p.classe = c.classe;
    Media pior;
    pior.vitorias = kSementes;
    std::set<std::string> vistas;
    const std::vector<Historia::Luta> daHistoria = lutasDaHistoria(c.raca, lado);
    for (const Historia::Luta& l : daHistoria) {
        if (l.mob == "o_chamador" || !vistas.insert(l.mob + std::to_string(l.nivel)).second) continue;
        const Media m = lutas(c.raca, l.nivel, l.mob, lado, p);
        if (m.vitorias < pior.vitorias || (m.vitorias == pior.vitorias && m.sofrido > pior.sofrido)) pior = m;
    }
    return pior;
}

} // namespace

TEST_CASE("Balanceamento: só a história leva ao nível esperado de cada ato") {
    // Faixa de nível dos abates obrigatórios de cada ato, sem nenhuma missão secundária nem luta extra.
    const std::map<std::string, std::pair<int, int>> faixas = {{"ato_1", {2, 5}}, {"ato_2", {5, 7}}, {"ato_3", {6, 8}}};
    for (const char* lado : kLados) {
        for (const char* raca : kRacas) {
            CAPTURE(lado);
            CAPTURE(raca);
            const Historia h = joga(raca, lado);
            int anterior = 1;
            for (const Historia::Luta& l : h.lutas) {
                CAPTURE(l.missao);
                CHECK(l.nivel >= faixas.at(l.ato).first);
                CHECK(l.nivel <= faixas.at(l.ato).second);
                CHECK(l.nivel >= anterior);
                anterior = l.nivel;
                CHECK(dados().mobs.find(l.mob)->nivel <= l.nivel + 2);  // nada muito acima de quem chega
            }
            CHECK(h.lutas.back().nivel >= 7);  // o chefe é nível 9
            CHECK(h.progresso.nivel >= 8);
        }
    }
}

TEST_CASE("Balanceamento: toda luta obrigatória é vencível no nível em que se chega, com qualquer raça") {
    for (const char* lado : kLados) {
        for (const char* raca : kRacas) {
            std::set<std::string> vistas;
            const Historia h = joga(raca, lado);
            for (const Historia::Luta& l : h.lutas) {
                if (l.mob == "o_chamador" || !vistas.insert(l.missao + l.mob).second) continue;
                CAPTURE(raca);
                CAPTURE(l.missao);
                CHECK(lutas(raca, l.nivel, l.mob, lado, {}).vitorias >= 6);  // sem gastar nenhuma cura
            }
        }
    }
}

TEST_CASE("Balanceamento: o Chamador é vencível pelos dois lados, mas cobra") {
    float mediaLado[2] = {0.0f, 0.0f};
    for (size_t i = 0; i < kLados.size(); ++i) {
        for (const char* raca : kRacas) {
            CAPTURE(kLados[i]);
            CAPTURE(raca);
            const Historia h = joga(raca, kLados[i]);
            const Media m = chefe(h);
            CHECK(m.vitorias >= 6);
            CHECK(m.curas >= 1.0f);
            CHECK(m.tempo >= 20.0f);
            CHECK(m.tempo <= 90.0f);
            mediaLado[i] += static_cast<float>(m.vitorias) / kRacas.size();
        }
    }
    CHECK(std::fabs(mediaLado[0] - mediaLado[1]) <= 1.5f);  // a escolha do Ato II não decide a luta

    // Sem cura nenhuma e parado nos círculos, a luta se perde.
    int vitorias = 0;
    for (const char* raca : kRacas) {
        Piloto p;
        p.desvia = false;
        vitorias += lutas(raca, 7, "o_chamador", "lado_conselho", p).vitorias;
    }
    CHECK(vitorias <= kSementes);
}

TEST_CASE("Balanceamento: toda raça e classe vence a história sem cura") {
    REQUIRE(combos().size() == 22);
    for (const Combo& c : combos()) {
        for (const char* lado : kLados) {
            CAPTURE(c.raca);
            CAPTURE(c.classe);
            CAPTURE(lado);
            CHECK(piorDaHistoria(c, lado, {}).vitorias >= 6);
        }
    }
}

TEST_CASE("Balanceamento: nenhuma raça e classe foge da média contra o Chamador") {
    std::vector<float> sofridos, tempos;
    for (const Combo& c : combos()) {
        CAPTURE(c.raca);
        CAPTURE(c.classe);
        Piloto p;
        p.classe = c.classe;
        float sofrido = 0.0f, tempo = 0.0f;
        for (const char* lado : kLados) {
            CAPTURE(lado);
            const Media m = chefeComClasse(c.raca, lado, p);
            CHECK(m.vitorias >= 6);
            CHECK(m.curas >= 1.0f);
            sofrido += m.sofrido / kLados.size();
            tempo += m.tempo / kLados.size();
        }
        sofridos.push_back(sofrido);
        tempos.push_back(tempo);
    }
    const auto mediana = [](std::vector<float> v) {
        std::sort(v.begin(), v.end());
        return v[v.size() / 2];
    };
    const float sofridoMeio = mediana(sofridos), tempoMeio = mediana(tempos);
    for (size_t i = 0; i < sofridos.size(); ++i) {
        CAPTURE(combos()[i].raca);
        CAPTURE(combos()[i].classe);
        CHECK(sofridos[i] >= sofridoMeio * 0.55f);  // forte demais
        CHECK(sofridos[i] <= sofridoMeio * 1.75f);  // fraca demais
        CHECK(tempos[i] >= tempoMeio * 0.55f);
        CHECK(tempos[i] <= tempoMeio * 1.65f);
    }
}

TEST_CASE("Balanceamento: ninguém vence o Chamador sempre, parado nos círculos e sem cura") {
    int total = 0;
    for (const Combo& c : combos()) {
        CAPTURE(c.raca);
        CAPTURE(c.classe);
        Piloto p;
        p.classe = c.classe;
        p.desvia = false;
        const int v = lutas(c.raca, 7, "o_chamador", "lado_conselho", p).vitorias;
        CHECK(v < kSementes);
        total += v;
    }
    CHECK(total <= static_cast<int>(combos().size()));  // em média, no máximo 1 de 8
}

TEST_CASE("Balanceamento: os dois ramos da árvore ajudam sem decidir a luta, com qualquer raça e classe") {
    for (const Combo& c : combos()) {
        CAPTURE(c.raca);
        CAPTURE(c.classe);
        Piloto p;
        p.classe = c.classe;
        const Media semPontos = chefeComClasse(c.raca, "lado_conselho", p);
        for (const int ramo : {0, 1}) {
            CAPTURE(ramo);
            p.ramo = ramo;
            const Media m = chefeComClasse(c.raca, "lado_conselho", p);
            CHECK(m.vitorias >= 6);
            CHECK(m.sofrido >= semPontos.sofrido * 0.6f);
            CHECK(m.sofrido <= semPontos.sofrido * 1.25f);
            // Com as quatro habilidades da classe, o mesmo chefe fica mais fácil, mas não cai num instante.
            for (const int nivel : {12, 20}) {
                CAPTURE(nivel);
                const Media alto = nivelAlto(c, nivel, ramo);
                CHECK(alto.vitorias >= 7);
                CHECK(alto.tempo >= 10.0f);
            }
        }
    }
}

// Tabela para ajustar números: warlock_tests -ns -tc="Balanceamento: relatório"
TEST_CASE("Balanceamento: relatório" * doctest::skip()) {
    for (const char* lado : kLados) {
        for (const char* raca : kRacas) {
            const Historia h = joga(raca, lado);
            std::printf("\n%s, %s (termina no nível %d)\n", raca, lado, h.progresso.nivel);
            std::set<std::string> vistas;
            for (const Historia::Luta& l : h.lutas) {
                if (!vistas.insert(l.missao + l.mob).second) continue;
                auto linha = [&](const char* piloto, const Media& m) {
                    std::printf("  %-22s %-18s nível %d x %d  %-12s vitórias %d/%d  %5.1f s  vida %3.0f%%  curas %.1f\n",
                                l.missao.c_str(), l.mob.c_str(), l.nivel, dados().mobs.find(l.mob)->nivel, piloto, m.vitorias,
                                kSementes, static_cast<double>(m.tempo), static_cast<double>(m.vida) * 100.0,
                                static_cast<double>(m.curas));
                };
                if (l.mob != "o_chamador") {
                    linha("sem cura", lutas(raca, l.nivel, l.mob, lado, {}));
                    continue;
                }
                Piloto espada, forte, longe, parado;
                espada.armaDaRaca = false;
                forte.forte = true;
                longe.distancia = true;
                parado.desvia = false;
                linha("comum", chefe(h));
                linha("com espada", chefe(h, espada));
                linha("golpe forte", chefe(h, forte));
                linha("a distância", chefe(h, longe));
                linha("sem desviar", chefe(h, parado));
                linha("sem cura", lutas(raca, l.nivel, l.mob, lado, {}));
            }
        }
    }
}

// Tabela de raça x classe: warlock_tests -ns -tc="Balanceamento: relatório das classes"
// Por luta: vitórias, segundos, dano sofrido (em barras de vida) e curas usadas.
TEST_CASE("Balanceamento: relatório das classes" * doctest::skip()) {
    auto coluna = [](const Media& m) {
        std::printf(" | %d %4.1fs %4.2f %3.1fc", m.vitorias, static_cast<double>(m.tempo), static_cast<double>(m.sofrido),
                    static_cast<double>(m.curas));
    };
    std::printf("%-28s | chefe, conselho    | conselho, ramo 1   | conselho, ramo 2   | chefe, círculo     | parado, sem cura   | "
                "história, sem cura | nível 12, ramo 1   | nível 20, ramo 2\n", "");
    for (const Combo& c : combos()) {
        std::printf("%-14s %-13s", c.raca.c_str(), c.classe.c_str());
        Piloto p;
        p.classe = c.classe;
        for (const int ramo : {-1, 0, 1}) {
            p.ramo = ramo;
            coluna(chefeComClasse(c.raca, "lado_conselho", p));
        }
        p.ramo = -1;
        coluna(chefeComClasse(c.raca, "lado_circulo", p));
        Piloto parado = p;
        parado.desvia = false;
        coluna(lutas(c.raca, 7, "o_chamador", "lado_conselho", parado));
        coluna(piorDaHistoria(c, "lado_conselho", p));
        coluna(nivelAlto(c, 12, 0));
        coluna(nivelAlto(c, 20, 1));
        std::printf("\n");
    }
}
