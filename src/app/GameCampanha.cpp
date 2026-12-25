// [campanha] Liga o motor da campanha (backend) às missões, às flags, ao save e à
// faixa de transição de ato (issue #85).
#include "Game.hpp"

#include <algorithm>
#include <cstdlib>

namespace warlock {

void Game::initCampanha(std::vector<std::string>& erros) {
    campanha_.bind(&data_.campanha, &missoes_, &flags_);
    // As missões já foram conferidas no GameData; as flags dependem também dos diálogos.
    std::set<std::string> flags = data_.missoes.definedFlags();
    const std::set<std::string> dosDialogos = dialogos_.definedFlags();
    flags.insert(dosDialogos.begin(), dosDialogos.end());
    data_.campanha.validateFlags(flags, &erros);
}

// Chamar depois de carregar flags e missões.
void Game::resetCampanha(const Json& salvo) {
    atoBanner_.reset();
    campanha_.fromJson(salvo);  // nulo (jogo novo e saves antigos) = Ato I, com a faixa
    // WARLOCK_DEBUG_ATO=<id> vai direto a um ato.
    if (const char* id = std::getenv("WARLOCK_DEBUG_ATO"); id && !campanha_.jumpTo(id)) {
        TraceLog(LOG_WARNING, "campanha: ato inexistente: %s", id);
    }
    // WARLOCK_DEBUG_FLAGS=a,b define flags de história (para testar um ramo sem jogar até ele).
    if (const char* fs = std::getenv("WARLOCK_DEBUG_FLAGS")) {
        const std::string lista = fs;
        for (size_t i = 0; i < lista.size();) {
            const size_t f = std::min(lista.find(',', i), lista.size());
            if (f > i) flags_.insert(lista.substr(i, f - i));
            i = f + 1;
        }
    }
    // Prólogo: jogo novo e saves que ainda não o viram. Nos prints automáticos só aparece com
    // WARLOCK_DEBUG_PROLOGO=<página> (0 = a primeira).
    prologo_.close();
    epilogo_.close();  // [finais]
    const char* pagina = std::getenv("WARLOCK_DEBUG_PROLOGO");
    const Entity* p = world_.player();
    if (!p || !campanha_.prologuePending() || (!debugShot_.empty() && !pagina)) return;
    const PrologueDef& d = data_.campanha.prologo();
    prologo_.start(d.titulo, d.pages(p->racaId, p->nome), {d.dicaContinuar, d.dicaComecar, d.dicaPular});
    if (pagina) prologo_.goTo(static_cast<size_t>(std::max(0, std::atoi(pagina))));
}

void Game::updatePrologue(float dt) {
    if (prologo_.update(dt, &sons_)) flags_.insert(data_.campanha.prologo().flag);
}

void Game::updateCampanha(float dt) {
    if (!world_.player()) return;
    // A faixa espera a conversa, a ficha e a travessia terminarem para não passar escondida.
    if (campaignBannerVisible()) atoBanner_.update(dt);
    campanha_.update();
    if (const std::string inicial = campanha_.questToStart(); !inicial.empty()) missoes_.start(inicial);
    for (const CampaignEvent& ev : campanha_.takeEvents()) {
        const ActDef* a = data_.campanha.find(ev.ato);
        if (!a) continue;
        if (ev.tipo == CampaignEvent::Tipo::NovoAto) {
            atoBanner_.show(a->rotulo, a->titulo, a->faixa);
            if (a->pendente && !a->avisoPendente.empty()) atoBanner_.show(a->rotulo, a->titulo, a->avisoPendente);
            TraceLog(LOG_INFO, "campanha: entrou em %s", a->id.c_str());
        } else {
            // Falta a decisão sobre a passagem, tomada com Mira (#89).
            if (!a->avisoConclusao.empty()) atoBanner_.show(a->rotulo, a->titulo, a->avisoConclusao);
            TraceLog(LOG_INFO, "campanha: concluída em %s", a->id.c_str());
        }
    }
    startEndingIfDecided();  // [finais]
}

bool Game::campaignBannerVisible() const {
    return flow_.current() == Screen::Jogo && !conversa_.active() && !telaPersonagemAberta() && !realm_.traveling() &&
           !xpHud_.levelUpVisivel() && !historiaNaTela();  // concluir a missão que fecha o ato costuma subir de nível
}

} // namespace warlock
