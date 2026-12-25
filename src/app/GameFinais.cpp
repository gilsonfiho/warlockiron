// [finais] Liga a decisão sobre a passagem ao epílogo, aos créditos e à tela final (#89).
#include "Game.hpp"

#include <cstdlib>

namespace warlock {

std::vector<std::pair<std::string, bool>> Game::endingList(const std::set<std::string>& vistos) const {
    std::vector<std::pair<std::string, bool>> out;
    for (const EndingDef& e : data_.finais.all()) out.emplace_back(e.titulo, vistos.count(e.id) > 0);
    return out;
}

// Depois da conversa com Mira: escolhe o final, grava no save e abre o epílogo. Fechar o jogo
// no meio dele não perde nada: sem a flag de visto, ele abre de novo ao continuar.
void Game::startEndingIfDecided() {
    const EndingDatabase& db = data_.finais;
    // WARLOCK_DEBUG_EPILOGO=<página|creditos|fim> abre o epílogo nos prints (junto com as flags da decisão).
    const char* debug = std::getenv("WARLOCK_DEBUG_EPILOGO");
    if ((!campanha_.finished() && !debug) || flags_.count(db.flagVisto()) || !flags_.count(db.flagDecisao())) return;
    const Entity* p = world_.player();
    if (!p || conversa_.active() || telaPersonagemAberta() || realm_.traveling() || !p->combate.vivo) return;
    const EndingDef* fim = db.choose(flags_, reputacao_);
    if (!fim) return;
    campanha_.unlockEnding(fim->id);
    fe::ui::Epilogo::Conteudo c;
    c.titulo = fim->titulo;
    c.paginas = fim->pages(flags_, p->nome);
    if (!fim->imagem.empty()) c.imagem = assetsDir_ + "/" + fim->imagem;
    c.finais = endingList(campanha_.endings());
    c.creditos = db.credits();
    c.textos = db.texts();
    atoBanner_.reset();
    epilogo_.start(std::move(c));
    if (debug) epilogo_.goTo(debug);
    if (debugShot_.empty()) saveGame(nullptr);
}

void Game::updateEpilogue(float dt) {
    const auto acao = epilogo_.update(dt, &sons_);
    if (acao == fe::ui::Epilogo::Action::Nenhuma) return;
    flags_.insert(data_.finais.flagVisto());
    if (acao == fe::ui::Epilogo::Action::Menu) returnToMainMenu();  // já salva
    else saveGame(nullptr);
}

} // namespace warlock
