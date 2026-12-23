#include "ui/Missoes.hpp"

#include <algorithm>
#include <cmath>

#include "world/GameData.hpp"

namespace warlock::fe::ui {

namespace {

constexpr float kToastDur = 4.0f;

Color avisoCor(QuestHud::Aviso a) {
    switch (a) {
    case QuestHud::Aviso::Iniciada: return cor::Ciano;
    case QuestHud::Aviso::Objetivo: return cor::Ok;
    case QuestHud::Aviso::Pronta: return cor::Ambar;
    case QuestHud::Aviso::Concluida: return cor::Violeta;
    case QuestHud::Aviso::Falha: return cor::Erro;
    case QuestHud::Aviso::Reputacao: return cor::Magenta;
    }
    return cor::Ciano;
}

const char* avisoRotulo(QuestHud::Aviso a) {
    switch (a) {
    case QuestHud::Aviso::Iniciada: return "MISSÃO INICIADA";
    case QuestHud::Aviso::Objetivo: return "OBJETIVO CUMPRIDO";
    case QuestHud::Aviso::Pronta: return "PRONTA PARA ENTREGA";
    case QuestHud::Aviso::Concluida: return "MISSÃO CONCLUÍDA";
    case QuestHud::Aviso::Falha: return "MISSÃO FALHOU";
    case QuestHud::Aviso::Reputacao: return "REPUTAÇÃO";
    }
    return "";
}

bool keyPressedAny(std::initializer_list<int> teclas) {
    for (int k : teclas) {
        if (IsKeyPressed(k) || IsKeyPressedRepeat(k)) return true;
    }
    return false;
}

// Losango de tipo: dourado para principal, ciano para secundária.
void marcaTipo(Vector2 c, float r, bool principal, float alpha) {
    const Color col = withAlpha(principal ? cor::Ambar : cor::Ciano, alpha);
    const Vector2 p[4] = {{c.x, c.y - r}, {c.x + r, c.y}, {c.x, c.y + r}, {c.x - r, c.y}};
    fillConvex(p, 4, col);
}

std::string contagem(const QuestObjective& o, int prog) {
    return o.quantidade > 1 ? std::to_string(std::min(prog, o.quantidade)) + "/" + std::to_string(o.quantidade) : std::string();
}

} // namespace

// --- QuestHud --------------------------------------------------------------------

void QuestHud::reset() {
    toasts_.clear();
}

void QuestHud::notify(Aviso tipo, const std::string& titulo, const std::string& detalhe) {
    toasts_.push_back(Toast{tipo, titulo, detalhe, 0.0f});
    while (toasts_.size() > 4) toasts_.pop_front();
}

void QuestHud::update(float dt) {
    tempo_ += dt;
    for (Toast& t : toasts_) t.t += dt;
    while (!toasts_.empty() && toasts_.front().t > kToastDur) toasts_.pop_front();
}

void QuestHud::draw(const Fonts& fonts, const Info& in) const {
    const float s = uiScale();
    const float W = screenW();

    // Marcador: coluna da direita, abaixo do minimapa.
    if (!in.titulo.empty()) {
        const float larg = 300 * s;
        const float x = W - larg - 28 * s;
        float y = (26 + 230 + 74) * s;
        const Color destaque = in.principal ? cor::Ambar : cor::Ciano;
        std::vector<std::string> linhas;
        float alturaObj = 0.0f;
        std::vector<std::vector<std::string>> quebras;
        for (const Linha& l : in.objetivos) {
            auto q = wrap(fonts.texto, l.texto + (l.contagem.empty() ? "" : "  " + l.contagem), 16 * s, larg - 44 * s);
            alturaObj += static_cast<float>(q.size()) * 20 * s + 4 * s;
            quebras.push_back(std::move(q));
        }
        std::vector<std::string> dica;
        if (!in.dica.empty()) dica = wrap(fonts.negrito, in.dica, 16 * s, larg - 44 * s);
        const float h = 52 * s + alturaObj + (dica.empty() ? 0.0f : static_cast<float>(dica.size()) * 20 * s + 8 * s);
        const Rectangle r{x, y, larg, h};
        fillChamfer(r, 10 * s, withAlpha(cor::Painel, 0.78f));
        strokeChamfer(r, 10 * s, 1.2f * s, withAlpha(destaque, 0.7f));
        marcaTipo(Vector2{r.x + 20 * s, r.y + 24 * s}, 6 * s, in.principal, 1.0f);
        text(fonts.negrito, in.titulo, Vector2{r.x + 36 * s, r.y + 13 * s}, 18 * s, destaque);
        float yy = r.y + 46 * s;
        for (size_t i = 0; i < in.objetivos.size(); ++i) {
            const Linha& l = in.objetivos[i];
            DrawRectangleLinesEx(Rectangle{r.x + 16 * s, yy + 4 * s, 12 * s, 12 * s}, 1.5f, withAlpha(cor::TextoFraco, 0.9f));
            if (l.feito) DrawRectangleRec(Rectangle{r.x + 19 * s, yy + 7 * s, 6 * s, 6 * s}, cor::Ok);
            for (const std::string& ln : quebras[i]) {
                text(fonts.texto, ln, Vector2{r.x + 36 * s, yy}, 16 * s, l.feito ? cor::TextoFraco : cor::Texto);
                yy += 20 * s;
            }
            yy += 4 * s;
        }
        for (const std::string& ln : dica) {
            text(fonts.negrito, ln, Vector2{r.x + 36 * s, yy + 4 * s}, 16 * s, cor::Ambar);
            yy += 20 * s;
        }
        text(fonts.texto, "J diário", Vector2{r.x + larg - 70 * s, r.y + h - 20 * s}, 13 * s, withAlpha(cor::TextoFraco, 0.8f));
    }

    // Avisos: pílulas empilhadas no canto superior esquerdo.
    float y = 215 * s;
    for (const Toast& t : toasts_) {
        const float a = clamp01(std::min(t.t / 0.25f, (kToastDur - t.t) / 0.5f));
        const Color c = avisoCor(t.tipo);
        const float larg = 380 * s;
        const auto detalhe = wrap(fonts.texto, t.detalhe, 14 * s, larg - 36 * s);
        const float alt = (t.detalhe.empty() ? 56.0f : 56.0f + 17.0f * static_cast<float>(detalhe.size())) * s;
        const Rectangle r{28 * s - (1.0f - a) * 40 * s, y, larg, alt};
        fillChamfer(r, 10 * s, withAlpha(cor::Painel, 0.88f * a));
        strokeChamfer(r, 10 * s, 1.4f * s, withAlpha(c, 0.9f * a));
        DrawRectangleRec(Rectangle{r.x, r.y + 10 * s, 4 * s, r.height - 20 * s}, withAlpha(c, a));
        text(fonts.negrito, avisoRotulo(t.tipo), Vector2{r.x + 18 * s, r.y + 8 * s}, 14 * s, withAlpha(c, a));
        text(fonts.negrito, t.titulo, Vector2{r.x + 18 * s, r.y + 26 * s}, 19 * s, withAlpha(cor::Texto, a));
        float yd = r.y + 48 * s;
        if (!t.detalhe.empty()) {
            for (const std::string& ln : detalhe) {
                text(fonts.texto, ln, Vector2{r.x + 18 * s, yd}, 14 * s, withAlpha(cor::TextoFraco, a));
                yd += 17 * s;
            }
        }
        y += alt + 10 * s;
    }
}

// --- QuestScreen -----------------------------------------------------------------

void QuestScreen::enter() {
    tempo_ = 0.0f;
    ultimoMouse_ = GetMousePosition();
}

QuestScreen::Layout QuestScreen::layout() const {
    Layout l;
    const float s = uiScale();
    l.s = s;
    const float W = 1000.0f * s;
    const float H = 700.0f * s;
    l.painel = Rectangle{(screenW() - W) * 0.5f, (screenH() - H) * 0.5f, W, H};
    const float x = l.painel.x;
    const float y = l.painel.y;
    l.abas[0] = Rectangle{x + 30 * s, y + 70 * s, 136 * s, 34 * s};
    l.abas[1] = Rectangle{x + 172 * s, y + 70 * s, 104 * s, 34 * s};
    l.abas[2] = Rectangle{x + 282 * s, y + 70 * s, 98 * s, 34 * s};
    l.lista = Rectangle{x + 30 * s, y + 118 * s, 350 * s, H - 118 * s - 64 * s};
    l.detalhe = Rectangle{x + 400 * s, y + 70 * s, W - 430 * s, H - 70 * s - 64 * s};
    l.linha = 54 * s;
    return l;
}

int QuestScreen::visibleRows(const Layout& l) const {
    return std::max(1, static_cast<int>(l.lista.height / l.linha));
}

std::vector<const QuestDef*> QuestScreen::items(const Context& c) const {
    std::vector<const QuestDef*> out;
    if (!c.db || !c.log || aba_ == kReputacao) return out;
    for (const QuestDef& d : c.db->all()) {
        const QuestStatus st = c.log->status(d.id);
        const bool ativa = st == QuestStatus::Ativa;
        const bool fim = st == QuestStatus::Concluida || st == QuestStatus::Falha;
        if (aba_ == kHistorico ? fim : ativa) out.push_back(&d);
    }
    // Principais primeiro, depois a ordem dos arquivos.
    std::stable_sort(out.begin(), out.end(), [](const QuestDef* a, const QuestDef* b) {
        return (a->tipo == MissionKind::Principal) > (b->tipo == MissionKind::Principal);
    });
    return out;
}

QuestScreen::Action QuestScreen::update(float dt, const Context& c, const UiSounds* sons) {
    tempo_ += dt;
    if (!c.log || !c.db) return {};
    const Layout l = layout();
    const auto lista = items(c);
    const int n = aba_ == kReputacao && c.data ? static_cast<int>(c.data->faccoes.all().size()) : static_cast<int>(lista.size());
    const int antes = sel_;
    const int tabAntes = aba_;
    const Vector2 mouse = GetMousePosition();
    const bool moveu = std::fabs(mouse.x - ultimoMouse_.x) + std::fabs(mouse.y - ultimoMouse_.y) > 0.5f;
    ultimoMouse_ = mouse;
    const bool clique = IsMouseButtonPressed(MOUSE_BUTTON_LEFT);

    if (IsKeyPressed(KEY_J) || IsKeyPressed(KEY_I)) return Action{Action::Tipo::Fechar, {}};
    if (clique) {
        for (int i = 0; i < kAbas; ++i) {
            if (CheckCollisionPointRec(mouse, l.abas[i])) aba_ = i;
        }
    }
    if (IsKeyPressed(KEY_TAB) || keyPressedAny({KEY_RIGHT, KEY_D})) aba_ = (aba_ + 1) % kAbas;
    if (keyPressedAny({KEY_LEFT, KEY_A})) aba_ = (aba_ + kAbas - 1) % kAbas;
    if (keyPressedAny({KEY_UP, KEY_W})) sel_ = std::max(0, sel_ - 1);
    if (keyPressedAny({KEY_DOWN, KEY_S})) sel_ = std::min(n - 1, sel_ + 1);
    if (aba_ != tabAntes) {
        sel_ = 0;
        topo_ = 0;
        if (sons) sons->confirm();
        return {};
    }
    const int linhas = visibleRows(l);
    if (CheckCollisionPointRec(mouse, l.lista)) {
        const float roda = GetMouseWheelMove();
        if (roda != 0.0f) topo_ -= static_cast<int>(roda * 2.0f);
        if (moveu || clique) {
            const int i = topo_ + static_cast<int>((mouse.y - l.lista.y) / l.linha);
            if (i >= 0 && i < n) sel_ = i;
        }
    }
    sel_ = std::clamp(sel_, 0, std::max(0, n - 1));
    if (sel_ < topo_) topo_ = sel_;
    if (sel_ >= topo_ + linhas) topo_ = sel_ - linhas + 1;
    topo_ = std::clamp(topo_, 0, std::max(0, n - linhas));
    if (sel_ != antes && sons) sons->hover();

    if (IsKeyPressed(KEY_T) && aba_ == 0 && sel_ < n) {
        if (sons) sons->confirm();
        return Action{Action::Tipo::Acompanhar, lista[static_cast<size_t>(sel_)]->id};
    }
    return {};
}

void QuestScreen::draw(const Fonts& fonts, const Context& c) const {
    if (!c.log || !c.db || !c.data) return;
    const Layout l = layout();
    const float s = l.s;

    DrawRectangle(0, 0, static_cast<int>(screenW()), static_cast<int>(screenH()), withAlpha(cor::Fundo, 0.62f));
    drawVignette(0.6f);
    const Rectangle p = l.painel;
    drawPanel(p, cor::Ambar, 1.0f, 20.0f * s);
    glowText(fonts.titulo, "DIÁRIO DE MISSÕES", Vector2{p.x + 30 * s, p.y + 18 * s}, 34 * s, cor::Ambar, 0.6f);
    if (!c.ato.empty()) {
        const Vector2 m = measure(fonts.negrito, c.ato, 18 * s);
        text(fonts.negrito, c.ato, Vector2{p.x + p.width - 34 * s - m.x, p.y + 30 * s}, 18 * s, cor::Texto);
    }
    DrawLineEx(Vector2{p.x + 30 * s, p.y + 62 * s}, Vector2{p.x + p.width - 30 * s, p.y + 62 * s}, 1.5f * s,
               withAlpha(cor::Ambar, 0.3f));

    int nAtivas = 0, nHist = 0;
    for (const QuestDef& d : c.db->all()) {
        const QuestStatus st = c.log->status(d.id);
        if (st == QuestStatus::Ativa) ++nAtivas;
        else if (st == QuestStatus::Concluida || st == QuestStatus::Falha) ++nHist;
    }
    auto aba = [&](Rectangle r, const std::string& rotulo, bool ativa, Color destaque) {
        fillChamfer(r, 8 * s, withAlpha(ativa ? Color{30, 22, 64, 255} : cor::Painel, 0.9f));
        strokeChamfer(r, 8 * s, ativa ? 2.2f * s : 1.0f * s, withAlpha(ativa ? destaque : cor::Desabilitado, ativa ? 1.0f : 0.6f));
        const Vector2 m = measure(fonts.negrito, rotulo, 14 * s);
        text(fonts.negrito, rotulo, Vector2{r.x + (r.width - m.x) * 0.5f, r.y + (r.height - m.y) * 0.5f}, 14 * s,
             ativa ? destaque : cor::TextoFraco);
    };
    aba(l.abas[0], "EM ANDAMENTO " + std::to_string(nAtivas), aba_ == 0, cor::Ciano);
    aba(l.abas[1], "HISTÓRICO " + std::to_string(nHist), aba_ == kHistorico, cor::Violeta);
    aba(l.abas[2], "REPUTAÇÃO", aba_ == kReputacao, cor::Magenta);
    if (aba_ == kReputacao) drawReputation(fonts, c, l);

    const auto lista = items(c);
    const int n = static_cast<int>(lista.size());
    const int linhas = visibleRows(l);
    if (n == 0 && aba_ != kReputacao) {
        float y = l.lista.y + 12 * s;
        text(fonts.texto, aba_ == kHistorico ? "Nenhuma missão encerrada ainda." : "Nenhuma missão ativa. Converse com o povo do Nexo.",
             Vector2{l.lista.x + 8 * s, y}, 17 * s, cor::TextoFraco);
        y += 38 * s;
        if (aba_ == 0) {
            for (const std::string& ln : wrap(fonts.texto, c.semMissoes, 17 * s, l.lista.width - 24 * s)) {
                text(fonts.texto, ln, Vector2{l.lista.x + 8 * s, y}, 17 * s, cor::Texto);
                y += 23 * s;
            }
        }
    }
    for (int i = topo_; i < std::min(n, topo_ + linhas); ++i) {
        const QuestDef& d = *lista[static_cast<size_t>(i)];
        const QuestStatus st = c.log->status(d.id);
        const bool foco = i == sel_;
        const Rectangle r{l.lista.x, l.lista.y + static_cast<float>(i - topo_) * l.linha, l.lista.width - 10 * s, l.linha - 4 * s};
        const bool principal = d.tipo == MissionKind::Principal;
        fillChamfer(r, 6 * s, withAlpha(foco ? Color{30, 26, 64, 255} : Color{12, 14, 32, 255}, 0.9f));
        strokeChamfer(r, 6 * s, foco ? 2.0f * s : 1.0f * s, withAlpha(foco ? cor::Ciano : cor::Desabilitado, foco ? 1.0f : 0.6f));
        marcaTipo(Vector2{r.x + 18 * s, r.y + r.height * 0.5f}, 6 * s, principal, 1.0f);
        text(fonts.negrito, d.titulo, Vector2{r.x + 36 * s, r.y + 8 * s}, 18 * s, cor::Texto);
        std::string sub = c.nomeDistrito ? c.nomeDistrito(d.distrito) : d.distrito;
        if (st == QuestStatus::Concluida) sub += "  ·  concluída";
        else if (st == QuestStatus::Falha) sub += "  ·  falhou";
        else if (c.log->ready(d.id)) sub += "  ·  pronta para entrega";
        const Color cs = st == QuestStatus::Falha ? cor::Erro : (st == QuestStatus::Concluida || c.log->ready(d.id) ? cor::Ok : cor::TextoFraco);
        text(fonts.texto, sub, Vector2{r.x + 36 * s, r.y + 29 * s}, 14 * s, cs);
        if (c.log->tracked() == d.id) {
            const Vector2 c{r.x + r.width - 20 * s, r.y + r.height * 0.5f};
            const Vector2 pts[4] = {{c.x, c.y - 6 * s}, {c.x + 6 * s, c.y}, {c.x, c.y + 6 * s}, {c.x - 6 * s, c.y}};
            DrawLineEx(pts[0], pts[1], 1.5f * s, cor::Ciano);
            DrawLineEx(pts[1], pts[2], 1.5f * s, cor::Ciano);
            DrawLineEx(pts[2], pts[3], 1.5f * s, cor::Ciano);
            DrawLineEx(pts[3], pts[0], 1.5f * s, cor::Ciano);
        }
    }

    // Detalhe.
    const Rectangle d = l.detalhe;
    if (aba_ != kReputacao) {
        fillChamfer(d, 14 * s, withAlpha(Color{8, 10, 24, 255}, 0.85f));
        strokeChamfer(d, 14 * s, 1.2f * s, withAlpha(cor::Ambar, 0.45f));
    }
    if (sel_ >= 0 && sel_ < n) {
        const QuestDef& q = *lista[static_cast<size_t>(sel_)];
        const QuestState* st = c.log->state(q.id);
        const QuestStatus status = c.log->status(q.id);
        const bool principal = q.tipo == MissionKind::Principal;
        const Color destaque = principal ? cor::Ambar : cor::Ciano;
        const float x = d.x + 26 * s;
        const float larg = d.width - 52 * s;
        float y = d.y + 22 * s;
        glowText(fonts.titulo, q.titulo, Vector2{x, y}, 30 * s, destaque, 0.6f);
        y += 42 * s;
        std::string sub = principal ? "Missão principal" : "Missão secundária";
        sub += "  ·  " + (c.nomeDistrito ? c.nomeDistrito(q.distrito) : q.distrito);
        text(fonts.texto, sub, Vector2{x, y}, 16 * s, cor::TextoFraco);
        y += 30 * s;
        for (const std::string& ln : wrap(fonts.texto, q.descricao, 17 * s, larg)) {
            text(fonts.texto, ln, Vector2{x, y}, 17 * s, cor::Texto);
            y += 22 * s;
        }
        y += 14 * s;
        text(fonts.negrito, "OBJETIVOS", Vector2{x, y}, 15 * s, cor::Violeta);
        y += 26 * s;
        for (size_t i = 0; i < q.objetivos.size(); ++i) {
            const QuestObjective& o = q.objetivos[i];
            const int prog = st && i < st->progresso.size() ? st->progresso[i] : 0;
            const bool feito = prog >= o.quantidade || status == QuestStatus::Concluida;
            DrawRectangleLinesEx(Rectangle{x, y + 4 * s, 14 * s, 14 * s}, 1.5f, withAlpha(feito ? cor::Ok : cor::TextoFraco, 0.9f));
            if (feito) DrawRectangleRec(Rectangle{x + 3.5f * s, y + 7.5f * s, 7 * s, 7 * s}, cor::Ok);
            const std::string t = o.descricao + (o.quantidade > 1 && !feito ? "  (" + contagem(o, prog) + ")" : "") +
                                  (o.opcional ? "  [opcional]" : "");
            for (const std::string& ln : wrap(fonts.texto, t, 16 * s, larg - 28 * s)) {
                text(fonts.texto, ln, Vector2{x + 26 * s, y}, 16 * s, feito ? cor::TextoFraco : cor::Texto);
                y += 21 * s;
            }
            y += 4 * s;
        }
        if (c.log->ready(q.id) && !q.entrega.empty()) {
            const std::string nome = c.nomeNpc ? c.nomeNpc(q.entrega) : q.entrega;
            text(fonts.negrito, "Volte a " + nome + " para concluir.", Vector2{x, y + 4 * s}, 17 * s, cor::Ambar);
            y += 30 * s;
        }
        if (status == QuestStatus::Concluida && !q.textoConclusao.empty()) {
            y += 6 * s;
            for (const std::string& ln : wrap(fonts.texto, q.textoConclusao, 16 * s, larg)) {
                text(fonts.texto, ln, Vector2{x, y}, 16 * s, cor::TextoFraco);
                y += 21 * s;
            }
        }
        // Recompensa no rodapé do painel.
        std::string rec = "XP " + std::to_string(q.recompensa.xp >= 0 ? q.recompensa.xp
                                                                       : c.data->progressao.xpMissao(q.tipo, c.nivelJogador));
        for (const QuestItemReward& it : q.recompensa.itens) {
            const ItemDef* def = c.data->itens.find(it.item);
            rec += "  ·  " + std::to_string(it.quantidade) + "x " + (def ? def->nome : it.item);
        }
        const float yr = d.y + d.height - 36 * s;
        DrawLineEx(Vector2{d.x + 20 * s, yr - 10 * s}, Vector2{d.x + d.width - 20 * s, yr - 10 * s}, 1.0f * s, withAlpha(cor::Ambar, 0.3f));
        text(fonts.negrito, "RECOMPENSA", Vector2{x, yr}, 14 * s, cor::Ambar);
        text(fonts.texto, rec, Vector2{x + 120 * s, yr - 1 * s}, 16 * s, cor::Texto);
    }

    float x = p.x + 30 * s;
    const float y = p.y + p.height - 44 * s;
    const char* pares[][2] = {{"Tab", "abas"}, {"W/S", "navegar"}, {"T", "acompanhar"}, {"J/Esc", "fechar"}};
    for (const auto& par : pares) x += keyHint(fonts.texto, par[0], par[1], Vector2{x, y}, 16 * s, 1.0f) + 18 * s;
}

// Uma linha por facção com o valor e a barra (centro = 0); à direita, quem ela é e o que a faixa quer dizer.
void QuestScreen::drawReputation(const Fonts& fonts, const Context& c, const Layout& l) const {
    if (!c.reputacao) return;
    const float s = l.s;
    const auto& faccoes = c.data->faccoes.all();
    const int n = static_cast<int>(faccoes.size());
    auto corDe = [](int v) { return v > 0 ? cor::Ok : (v < 0 ? cor::Erro : cor::TextoFraco); };
    auto barra = [&](Rectangle r, int v) {
        DrawRectangleRec(r, withAlpha(cor::Desabilitado, 0.45f));
        const float meio = r.x + r.width * 0.5f;
        const float larg = r.width * 0.5f * std::fabs(static_cast<float>(v)) / static_cast<float>(Reputation::kMax);
        DrawRectangleRec(Rectangle{v < 0 ? meio - larg : meio, r.y, larg, r.height}, corDe(v));
        DrawRectangleRec(Rectangle{meio - 1 * s, r.y - 2 * s, 2 * s, r.height + 4 * s}, cor::Texto);
    };
    auto comSinal = [](int v) { return (v > 0 ? "+" : "") + std::to_string(v); };
    for (int i = topo_; i < std::min(n, topo_ + visibleRows(l)); ++i) {
        const FactionDef& f = faccoes[static_cast<size_t>(i)];
        const int v = c.reputacao->value(f.id);
        const bool foco = i == sel_;
        const Rectangle r{l.lista.x, l.lista.y + static_cast<float>(i - topo_) * l.linha, l.lista.width - 10 * s, l.linha - 4 * s};
        fillChamfer(r, 6 * s, withAlpha(foco ? Color{30, 26, 64, 255} : Color{12, 14, 32, 255}, 0.9f));
        strokeChamfer(r, 6 * s, foco ? 2.0f * s : 1.0f * s, withAlpha(foco ? cor::Magenta : cor::Desabilitado, foco ? 1.0f : 0.6f));
        text(fonts.negrito, f.nome, Vector2{r.x + 14 * s, r.y + 8 * s}, 17 * s, cor::Texto);
        const std::string valor = comSinal(v);
        const Vector2 m = measure(fonts.negrito, valor, 17 * s);
        text(fonts.negrito, valor, Vector2{r.x + r.width - 14 * s - m.x, r.y + 8 * s}, 17 * s, corDe(v));
        barra(Rectangle{r.x + 14 * s, r.y + 34 * s, r.width - 28 * s, 5 * s}, v);
    }

    const Rectangle d = l.detalhe;
    fillChamfer(d, 14 * s, withAlpha(Color{8, 10, 24, 255}, 0.85f));
    strokeChamfer(d, 14 * s, 1.2f * s, withAlpha(cor::Magenta, 0.45f));
    if (sel_ < 0 || sel_ >= n) return;
    const FactionDef& f = faccoes[static_cast<size_t>(sel_)];
    const int v = c.reputacao->value(f.id);
    const float x = d.x + 26 * s;
    const float larg = d.width - 52 * s;
    float y = d.y + 22 * s;
    glowText(fonts.titulo, f.nome, Vector2{x, y}, 30 * s, cor::Magenta, 0.6f);
    y += 48 * s;
    auto paragrafo = [&](const std::string& t, Color cr) {
        for (const std::string& ln : wrap(fonts.texto, t, 17 * s, larg)) {
            text(fonts.texto, ln, Vector2{x, y}, 17 * s, cr);
            y += 23 * s;
        }
    };
    paragrafo(f.descricao, cor::Texto);
    y += 22 * s;
    if (const ReputationTier* t = c.data->reputacao.tier(v)) {
        text(fonts.negrito, t->nome + "  ·  " + comSinal(v), Vector2{x, y}, 20 * s, corDe(v));
        y += 32 * s;
        barra(Rectangle{x, y, larg, 8 * s}, v);
        y += 26 * s;
        paragrafo(t->descricao, cor::TextoFraco);
    }
}

} // namespace warlock::fe::ui
