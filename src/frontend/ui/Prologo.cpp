#include "ui/Prologo.hpp"

#include <algorithm>

namespace warlock::fe::ui {

namespace {
constexpr float kEspera = 0.35f;  // s antes de aceitar a tecla: o clique que abriu a tela não passa a página
constexpr float kLinha = 0.22f;   // s entre uma linha e a próxima
} // namespace

void Prologo::start(const std::string& titulo, std::vector<std::string> paginas, Dicas dicas) {
    titulo_ = titulo;
    paginas_ = std::move(paginas);
    dicas_ = std::move(dicas);
    pagina_ = 0;
    t_ = 0.0f;
}

void Prologo::goTo(size_t pagina) {
    if (!paginas_.empty()) pagina_ = std::min(pagina, paginas_.size() - 1);
}

bool Prologo::update(float dt, const UiSounds* sons) {
    if (!active()) return false;
    t_ += dt;
    const bool pular = IsKeyPressed(KEY_ESCAPE);
    const bool avancar = IsKeyPressed(KEY_E) || IsKeyPressed(KEY_ENTER) || IsKeyPressed(KEY_SPACE) ||
                         IsMouseButtonPressed(MOUSE_BUTTON_LEFT);
    if (!pular && (!avancar || t_ < kEspera)) return false;
    if (sons) sons->confirm();
    if (!pular && pagina_ + 1 < paginas_.size()) {
        ++pagina_;
        t_ = 0.0f;
        return false;
    }
    close();
    return true;
}

void Prologo::draw(const Fonts& fonts) const {
    if (!active()) return;
    const float s = uiScale();
    const float W = screenW();
    const float H = screenH();
    DrawRectangle(0, 0, static_cast<int>(W), static_cast<int>(H), withAlpha(cor::Fundo, 0.86f));

    const float larg = std::min(W * 0.84f, 860 * s);
    const float tam = 27 * s;
    const float passo = 41 * s;
    const auto linhas = wrap(fonts.texto, paginas_[pagina_], tam, larg);
    const float altura = static_cast<float>(linhas.size()) * passo;
    const float x = (W - larg) * 0.5f;
    float y = (H - altura) * 0.5f;

    text(fonts.negrito, titulo_, Vector2{x, y - 62 * s}, 20 * s, cor::Ambar);
    DrawRectangleRec(Rectangle{x, y - 28 * s, larg * clamp01(t_ / 0.6f), 2 * s}, withAlpha(cor::Ambar, 0.7f));
    for (size_t i = 0; i < linhas.size(); ++i) {
        const float a = clamp01((t_ - static_cast<float>(i) * kLinha) / 0.5f);
        text(fonts.texto, linhas[i], Vector2{x, y}, tam, withAlpha(cor::Texto, a));
        y += passo;
    }

    // Página atual e teclas.
    const float yr = H - 74 * s;
    for (size_t i = 0; i < paginas_.size(); ++i) {
        const Rectangle r{x + static_cast<float>(i) * 34 * s, yr + 9 * s, 26 * s, 3 * s};
        DrawRectangleRec(r, i <= pagina_ ? cor::Ambar : withAlpha(cor::Desabilitado, 0.7f));
    }
    const std::string& acao = pagina_ + 1 < paginas_.size() ? dicas_.continuar : dicas_.comecar;
    const float tamDica = 18 * s;
    const auto largDica = [&](const std::string& tecla, const std::string& a) {  // mesma conta do keyHint
        return measure(fonts.texto, tecla, tamDica).x + measure(fonts.texto, a, tamDica).x + 22 * s;
    };
    float xk = x + larg - largDica("E", acao) - 24 * s - largDica("Esc", dicas_.pular);
    xk += keyHint(fonts.texto, "E", acao, Vector2{xk, yr}, tamDica) + 24 * s;
    keyHint(fonts.texto, "Esc", dicas_.pular, Vector2{xk, yr}, tamDica);
}

} // namespace warlock::fe::ui
