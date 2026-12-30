// [progressao] Nível e XP no jogo (issue #18): ganho de XP, aviso de subida,
// barra no rodapé, descoberta de distritos e a tela de personagem (C).
#include "Game.hpp"

#include <algorithm>
#include <cmath>
#include <cstdlib>
#include <iterator>
#include <set>
#include <sstream>

#include "save/SaveGame.hpp"

namespace warlock {

namespace ui = fe::ui;

void Game::grantXp(int64_t xp, const std::string& motivo) {
    Entity* p = world_.player();
    if (!p || xp <= 0) return;
    const float vidaAntes = p->stats.vidaMax;
    const float energiaAntes = p->stats.energiaMax;
    // [habilidades] passiva (Adaptação humana) multiplica o XP
    xp = static_cast<int64_t>(std::llround(static_cast<double>(xp) * AbilitySystem::mods(world_, *p).multXp));
    const XpGain g = addXp(p->progresso, xp, data_.progressao, p->racaId);
    if (g.xpAplicado > 0) xpHud_.notifyXp(g.xpAplicado, motivo);
    if (g.niveisGanhos() <= 0) return;
    if (const RaceDef* r = data_.racas.find(p->racaId)) {
        applyProgressionStats(*p, *r, classTraits(data_, *p), data_.progressao, true);
    }
    applyEquipment(true);  // [inventario] devolve os bônus do equipamento
    ui::XpHud::LevelUp l;
    l.nivel = g.nivelNovo;
    l.vida = p->stats.vidaMax - vidaAntes;
    l.energia = p->stats.energiaMax - energiaAntes;
    l.pontos = g.pontosGanhos;
    for (const AbilityDef* a : data_.habilidades.unlockedBetween(p->racaId, g.nivelAnterior, g.nivelNovo, p->classeId)) {
        // [habilidades] quem não coube nas teclas precisa ser equipada
        const auto teclas = AbilitySystem::loadout(world_, *p);
        const bool equipar = a->tipo == AbilityKind::Ativa && std::find(teclas.begin(), teclas.end(), a) == teclas.end();
        l.desbloqueios.push_back(a->nome + (equipar ? "  ·  equipe com K" : ""));
    }
    if (data_.arvores.find(p->classeId)) {  // [arvore] pontos para evoluir passivas
        l.pontosHabilidade = data_.arvores.pontosGanhos(g.nivelNovo) - data_.arvores.pontosGanhos(g.nivelAnterior);
    }
    for (const MountDef& m : data_.montarias.all()) {  // [sopro] fogo do dragão
        if (!m.sopro.ativo() || m.sopro.nivel <= g.nivelAnterior || m.sopro.nivel > g.nivelNovo) continue;
        l.desbloqueios.push_back(m.nome + ": " + m.sopro.nome + "  ·  clique esquerdo montado");
    }
    for (const LevelUnlock& u : g.desbloqueios) l.desbloqueios.push_back(u.nome);
    xpHud_.notifyLevelUp(l);
    audio_.play("nivel");  // [audio]
    TraceLog(LOG_INFO, "progressao: nível %d -> %d", g.nivelAnterior, g.nivelNovo);
}

void Game::resetProgressao(const std::vector<std::string>& descobertas) {
    descobertas_ = std::set<std::string>(descobertas.begin(), descobertas.end());
    xpHud_.reset();
    ficha_.close();
    habilidadesUi_.close();
}

void Game::updateProgressao(float dt) {
    // Descoberta: o primeiro distrito (onde o jogo começa) não dá XP.
    if (!distritoAtual_.empty() && !descobertas_.count(distritoAtual_)) {
        const bool primeiro = descobertas_.empty();
        descobertas_.insert(distritoAtual_);
        if (!primeiro) {
            std::string nome = distritoAtual_;
            for (const District& d : layout().distritos) {
                if (d.id == distritoAtual_) nome = d.nome;
            }
            const Entity* p = world_.player();
            grantXp(data_.progressao.xpDescoberta(DiscoveryKind::Distrito, p ? p->progresso.nivel : 1),
                    "Descoberto: " + nome);
        }
    }
    // WARLOCK_DEBUG_XP=N: soma N de XP logo depois de entrar (prints e testes).
    if (!debugXpFeito_ && elapsed_ > 1.5f) {
        debugXpFeito_ = true;
        if (const char* v = std::getenv("WARLOCK_DEBUG_XP")) grantXp(std::atoll(v), "Depuração");
        debugWardrobe();
        // [roupas] WARLOCK_DEBUG_ROUPAS=<conjunto> veste as peças dele; WARLOCK_DEBUG_TINTA=<item de tintura> pinta.
        if (const char* cj = std::getenv("WARLOCK_DEBUG_ROUPAS")) {
            if (const ItemSetDef* set = data_.itens.findSet(cj)) {
                EquipContext ctx = equipContext();
                ctx.nivel = 99;
                ctx.atributos = Attributes{20, 20, 20, 20, 20, 20};
                for (const std::string& id : set->pecas) {
                    if (inventario_.add(id) < 1) continue;
                    for (int i = 0; i < inventario_.capacidade(); ++i) {
                        if (inventario_.slot(i).id == id && inventario_.equip(i, ctx) == EquipResult::Ok) break;
                    }
                }
                if (const char* t = std::getenv("WARLOCK_DEBUG_TINTA")) {
                    inventario_.add(t);
                    for (int i = 0; i < inventario_.capacidade(); ++i) {
                        ItemEffect ef;
                        if (inventario_.slot(i).id == t && inventario_.use(i, &ef)) break;
                    }
                }
                applyEquipment();
            }
        }
        if (std::getenv("WARLOCK_DEBUG_FICHA") && !ficha_.isOpen()) ficha_.open();
        // [habilidades] WARLOCK_DEBUG_EQUIPAR=<id>[,<id>...] equipa a partir da tecla 1;
        // WARLOCK_DEBUG_TELA_HAB=N abre a tela com a N-ésima habilidade escolhida.
        if (const char* v = std::getenv("WARLOCK_DEBUG_EQUIPAR")) {
            std::stringstream ids(v);
            std::string id;
            Entity* p = world_.player();
            for (int k = 0; p && std::getline(ids, id, ','); ++k) AbilitySystem::equip(world_, *p, id, k);
        }
        // [arvore] WARLOCK_DEBUG_ARVORE=<id>[,<id>...] gasta um ponto em cada passiva, na ordem.
        if (const char* v = std::getenv("WARLOCK_DEBUG_ARVORE")) {
            std::stringstream ids(v);
            std::string id;
            Entity* p = world_.player();
            while (p && std::getline(ids, id, ',')) SkillTree::upgrade(data_, *p, id);
            applyEquipment();
        }
        if (const char* v = std::getenv("WARLOCK_DEBUG_TELA_HAB")) {
            habilidadesUi_.open();
            habilidadesUi_.select(std::max(0, std::atoi(v) - 1));
        }
    }

    const ui::CharacterSheet::Info info = fichaInfo();
    const std::string attr = ficha_.update(dt, info, &sons_);
    if (!attr.empty()) {
        if (Entity* p = world_.player(); p && spendAttributePoint(p->progresso, attr)) {
            if (const RaceDef* r = data_.racas.find(p->racaId)) {
                applyProgressionStats(*p, *r, classTraits(data_, *p), data_.progressao, false);
            }
            applyEquipment();  // [inventario]
        }
    }
    updateHabilidades(dt);
    xpHud_.update(dt, xpHudInfo());
}

// [habilidades] Árvore de habilidades: aplica o pedido no jogador (vai no save com a progressão).
void Game::updateHabilidades(float dt) {
    if (!habilidadesUi_.isOpen()) return;
    Entity* p = world_.player();
    if (!p) return;
    using Tipo = ui::AbilityScreen::Pedido::Tipo;
    const ui::AbilityScreen::Pedido r = habilidadesUi_.update(dt, habilidadesInfo(), &sons_);
    if (r.tipo == Tipo::Equipar) AbilitySystem::equip(world_, *p, r.id, r.tecla);
    else if (r.tipo == Tipo::Esvaziar) AbilitySystem::unequip(world_, *p, r.tecla);
    else if (r.tipo == Tipo::Evoluir && SkillTree::upgrade(data_, *p, r.id) == SkillUpgrade::Ok) applyEquipment();  // refaz a ficha
    else if (r.tipo == Tipo::Devolver && SkillTree::reset(data_, *p)) applyEquipment();
}

ui::AbilityScreen::Info Game::habilidadesInfo() const {
    ui::AbilityScreen::Info in;
    const Entity* p = world_.player();
    if (!p) return in;
    const AbilityDatabase& db = data_.habilidades;
    const int nivel = p->progresso.nivel;
    in.teclas = db.regras().teclas;
    if (const RaceDef* r = data_.racas.find(p->racaId)) {
        in.raca = r->nome;
        in.corRaca = Color{r->cor[0], r->cor[1], r->cor[2], 255};
    }
    if (const ClassDef* c = data_.classes.find(p->classeId)) in.classe = c->nome;
    const auto teclas = AbilitySystem::loadout(world_, *p);
    const float multHabilidade = AbilitySystem::mods(world_, *p).multHabilidade;
    const auto monta = [&](const AbilityDef& a) {
        ui::AbilityScreen::Habilidade h;
        h.id = a.id;
        h.nome = a.nome;
        h.descricao = a.descricao;
        h.linhas = abilityLines(a, db.regras(), data_.combate, nivel, multHabilidade);
        h.icone = abilityIcon(a);
        h.cor = Color{a.cor[0], a.cor[1], a.cor[2], 255};
        h.nivel = a.nivel;
        h.custo = AbilitySystem::cost(world_, *p, a);
        h.recarga = AbilitySystem::recharge(world_, *p, a);
        h.passiva = a.tipo == AbilityKind::Passiva;
        h.liberada = nivel >= a.nivel;
        const auto it = std::find(teclas.begin(), teclas.end(), &a);
        if (it != teclas.end()) h.tecla = static_cast<int>(it - teclas.begin());
        return h;
    };
    // [arvore] uma linha por nível de liberação; ativas no meio e um ramo de passivas de cada lado
    if (const SkillTreeDef* arvore = data_.arvores.find(p->classeId)) {
        in.ramos = arvore->ramos;
        in.pontos = SkillTree::freePoints(data_, *p);
        in.gastos = data_.arvores.pontosGanhos(nivel) - in.pontos;
        const SkillGrades graus = SkillTree::grades(data_, *p);
        std::vector<const SkillNode*> nos;
        std::set<int> niveis;
        for (const SkillNode& n : arvore->nos) {
            const AbilityDef* a = db.find(n.habilidade);
            if (!a || !a->permite(p->racaId, p->classeId)) continue;
            nos.push_back(&n);
            niveis.insert(a->nivel);
        }
        for (const SkillNode* n : nos) {
            const AbilityDef& a = *db.find(n->habilidade);
            ui::AbilityScreen::Habilidade h = monta(a);
            h.linha = static_cast<int>(std::distance(niveis.begin(), niveis.find(a.nivel)));
            if (h.passiva) {
                h.coluna = n->ramo * 2;
                h.graus = n->graus;
                const auto g = graus.find(a.id);
                h.grau = g == graus.end() ? 0 : g->second;
                const auto efeito = [&](int grau) {
                    AbilityDef x = a;
                    x.efeito = effectAtGrade(a.efeito, grau);
                    return abilityLines(x, db.regras(), data_.combate, nivel);
                };
                h.linhas = efeito(h.grau);
                if (h.grau < h.graus) h.proximo = efeito(h.grau + 1);
                const SkillUpgrade r = SkillTree::check(data_, *p, a.id);
                h.podeEvoluir = r == SkillUpgrade::Ok;
                h.liberada = r != SkillUpgrade::Nivel && r != SkillUpgrade::Requisito;
                if (r == SkillUpgrade::Nivel) h.motivo = "Libera no nível " + std::to_string(a.nivel);
                else if (r == SkillUpgrade::SemPontos) h.motivo = "Suba de nível para ganhar pontos";
                else if (r == SkillUpgrade::Maximo) h.motivo = "Grau máximo";
                for (const std::string& q : n->requer) {
                    for (size_t i = 0; i < nos.size(); ++i) {
                        if (nos[i]->habilidade != q) continue;
                        h.requer.push_back(static_cast<int>(i));
                        const int precisa = data_.arvores.grausExigidos(*nos[i]);
                        const auto tem = graus.find(q);
                        if (r == SkillUpgrade::Requisito && h.motivo.empty() && (tem == graus.end() || tem->second < precisa)) {
                            h.motivo = "Pede " + db.find(q)->nome + " no grau " + std::to_string(precisa);
                        }
                    }
                }
            }
            in.daClasse.push_back(std::move(h));
        }
    }
    for (const AbilityDef* a : db.forRace(p->racaId)) in.daRaca.push_back(monta(*a));
    return in;
}

ui::XpHud::Info Game::xpHudInfo() const {
    ui::XpHud::Info in;
    const Entity* p = world_.player();
    if (!p) return in;
    in.nivel = p->progresso.nivel;
    in.nivelMax = data_.progressao.nivelMaximo();
    in.xp = p->progresso.xp;
    in.xpProximo = data_.progressao.xpParaProximo(p->progresso.nivel);
    in.pontosLivres = p->progresso.pontosLivres;
    in.pontosHabilidade = SkillTree::freePoints(data_, *p);
    return in;
}

ui::CharacterSheet::Info Game::fichaInfo() const {
    ui::CharacterSheet::Info in;
    const Entity* p = world_.player();
    if (!p) return in;
    const Progress& pr = p->progresso;
    in.nome = p->nome;
    const RaceDef* r = data_.racas.find(p->racaId);
    if (r) {
        in.raca = r->nome;
        in.corRaca = Color{r->cor[0], r->cor[1], r->cor[2], 255};
    }
    if (const FactionDef* f = data_.faccoes.find(p->faccaoId)) in.faccao = f->nome;
    in.nivel = pr.nivel;
    in.nivelMax = data_.progressao.nivelMaximo();
    in.xp = pr.xp;
    in.xpProximo = data_.progressao.xpParaProximo(pr.nivel);
    in.xpTotal = data_.progressao.xpTotalAte(pr.nivel) + pr.xp;
    in.pontosLivres = pr.pontosLivres;
    in.vidaMax = p->stats.vidaMax;
    in.energiaMax = p->stats.energiaMax;
    in.velocidade = p->velocidade;
    static const char* nomes[] = {"Força", "Agilidade", "Intelecto", "Vigor", "Tecnologia", "Magia"};
    const auto& ids = attributeNames();
    const ClassTraits classe = classTraits(data_.classes, *p);  // [classes] entra na base
    for (size_t i = 0; i < ids.size(); ++i) {
        ui::CharacterSheet::Atributo a;
        a.id = ids[i];
        a.nome = nomes[i];
        a.base = std::max(0, (r ? attributeValue(r->atributos, a.id) : 0) + attributeValue(classe.atributos, a.id));
        a.racial = attributeValue(pr.racial, a.id);
        a.gastos = attributeValue(pr.gastos, a.id);
        in.atributos.push_back(std::move(a));
    }
    // Os desbloqueios mais recentes já liberados e os próximos.
    // [habilidades] as habilidades da raça e da classe entram junto com os títulos.
    std::vector<LevelUnlock> todos = data_.progressao.desbloqueios();
    for (const AbilityDef* a : data_.habilidades.unlockedBetween(p->racaId, 0, in.nivelMax, p->classeId)) {
        todos.push_back({a->nivel, "habilidade", a->id, a->nome});
    }
    std::stable_sort(todos.begin(), todos.end(), [](const LevelUnlock& a, const LevelUnlock& b) { return a.nivel < b.nivel; });
    size_t inicio = 0;
    for (size_t i = 0; i < todos.size(); ++i) {
        if (todos[i].nivel <= pr.nivel) inicio = i;
    }
    inicio = inicio >= 1 ? inicio - 1 : 0;
    for (size_t i = inicio; i < todos.size() && in.desbloqueios.size() < 5; ++i) {
        in.desbloqueios.push_back({todos[i].nivel, todos[i].nome, todos[i].tipo, todos[i].nivel <= pr.nivel});
    }
    return in;
}

} // namespace warlock
