#include "npc/DialogueUI.hpp"

#include <algorithm>
#include <cmath>

#include "Assets.hpp"

namespace warlock::fe {
namespace {

constexpr float kTamTexto = 27.0f;
constexpr float kLinhaTexto = 35.0f;
constexpr float kTamOpcao = 24.0f;
constexpr float kAltOpcao = 40.0f;
constexpr float kPad = 30.0f;
constexpr float kRodape = 34.0f;

constexpr Color kFundo{9, 10, 26, 222};
constexpr Color kCiano{0, 230, 255, 255};
constexpr Color kMagenta{255, 46, 196, 255};
constexpr Color kTexto{228, 232, 246, 255};
constexpr Color kApagado{140, 150, 180, 255};

Color alpha(Color c, float a) {
    c.a = static_cast<unsigned char>(clampf(a, 0.0f, 1.0f) * 255.0f);
    return c;
}

int utf8Len(unsigned char c) {
    if (c < 0x80) return 1;
    if ((c >> 5) == 0x6) return 2;
    if ((c >> 4) == 0xE) return 3;
    if ((c >> 3) == 0x1E) return 4;
    return 1;
}

Color corAtitude(Attitude a) {
    switch (a) {
    case Attitude::Hostil: return Color{255, 70, 90, 255};
    case Attitude::Amigavel: return Color{80, 255, 150, 255};
    default: return Color{255, 200, 80, 255};
    }
}

const char* rotuloAtitude(Attitude a) {
    switch (a) {
    case Attitude::Hostil: return "HOSTIL";
    case Attitude::Amigavel: return "AMIGÁVEL";
    default: return "NEUTRO";
    }
}

// Borda neon com brilho: linhas extras, maiores e mais transparentes.
void neonBorder(Rectangle r, float round, Color c) {
    for (int i = 3; i >= 1; --i) {
        const float g = static_cast<float>(i) * 2.5f;
        const Rectangle rr{r.x - g, r.y - g, r.width + 2 * g, r.height + 2 * g};
        DrawRectangleRoundedLinesEx(rr, round, 10, 2.0f, alpha(c, 0.10f * static_cast<float>(4 - i)));
    }
    DrawRectangleRoundedLinesEx(r, round, 10, 2.0f, c);
}

} // namespace

int countCodepoints(const std::string& s) {
    int n = 0;
    for (size_t i = 0; i < s.size(); i += static_cast<size_t>(utf8Len(static_cast<unsigned char>(s[i])))) ++n;
    return n;
}

std::string utf8Prefix(const std::string& s, int n) {
    size_t i = 0;
    for (int k = 0; k < n && i < s.size(); ++k) i += static_cast<size_t>(utf8Len(static_cast<unsigned char>(s[i])));
    return s.substr(0, std::min(i, s.size()));
}

std::vector<std::string> wrapText(const Font& font, const std::string& texto, float tamanho,
                                  float largura) {
    std::vector<std::string> linhas;
    size_t inicioParagrafo = 0;
    while (inicioParagrafo <= texto.size()) {
        size_t fimParagrafo = texto.find('\n', inicioParagrafo);
        if (fimParagrafo == std::string::npos) fimParagrafo = texto.size();
        const std::string par = texto.substr(inicioParagrafo, fimParagrafo - inicioParagrafo);

        std::string linha;
        size_t i = 0;
        while (i < par.size()) {
            size_t j = par.find(' ', i);
            if (j == std::string::npos) j = par.size();
            const std::string palavra = par.substr(i, j - i);
            const std::string teste = linha.empty() ? palavra : linha + " " + palavra;
            if (!linha.empty() && measureText(font, teste.c_str(), tamanho).x > largura) {
                linhas.push_back(linha);
                linha = palavra;
            } else {
                linha = teste;
            }
            i = j + 1;
        }
        linhas.push_back(linha);
        if (fimParagrafo >= texto.size()) break;
        inicioParagrafo = fimParagrafo + 1;
    }
    return linhas;
}

void DialogueUI::reset() {
    node_ = nullptr;
    tempo_ = 0.0f;
    revelado_ = 0;
    totalLetras_ = 0;
    selecionada_ = 0;
    espera_ = 0.0f;
}

void DialogueUI::syncNode(const DialogueSession& s) {
    if (s.node() == node_) return;
    node_ = s.node();
    tempo_ = 0.0f;
    revelado_ = 0;
    totalLetras_ = countCodepoints(s.texto());
    selecionada_ = 0;
}

DialogueUI::Layout DialogueUI::layout(const DialogueSession& s, const Font& font) const {
    Layout l;
    const float sw = static_cast<float>(GetScreenWidth());
    const float sh = static_cast<float>(GetScreenHeight());
    const float w = std::min(1180.0f, sw - 160.0f);
    l.textoW = w - 2 * kPad;
    l.linhas = wrapText(font, s.texto(), kTamTexto, l.textoW);
    const size_t nOp = s.opcoes().size();
    const float h = kPad + 10.0f + static_cast<float>(l.linhas.size()) * kLinhaTexto + 18.0f +
                    static_cast<float>(nOp) * kAltOpcao + kRodape + 12.0f;
    l.painel = Rectangle{(sw - w) * 0.5f, sh - h - 36.0f, w, h};
    l.textoX = l.painel.x + kPad;
    l.textoY = l.painel.y + kPad + 10.0f;
    float y = l.textoY + static_cast<float>(l.linhas.size()) * kLinhaTexto + 18.0f;
    for (size_t i = 0; i < nOp; ++i) {
        l.opcoes.push_back(Rectangle{l.textoX - 10.0f, y, l.textoW + 20.0f, kAltOpcao - 4.0f});
        y += kAltOpcao;
    }
    return l;
}

int DialogueUI::update(const DialogueSession& s, const Font& font, float dt) {
    if (!s.active()) return -1;
    syncNode(s);
    tempo_ += dt;
    const bool pular = IsKeyPressed(KEY_E) || IsKeyPressed(KEY_SPACE) ||
                       IsMouseButtonPressed(MOUSE_BUTTON_LEFT) || IsKeyPressed(KEY_ENTER);
    if (digitando()) {
        revelado_ = std::min(totalLetras_, static_cast<int>(tempo_ * letrasPorSegundo));
        if (pular) revelado_ = totalLetras_;
        espera_ = 0.2f;  // a mesma tecla que pulou não escolhe uma opção
        return -1;  // opções só depois do texto completo
    }
    if (espera_ > 0.0f) {
        espera_ -= dt;
        return -1;
    }

    const int n = static_cast<int>(s.opcoes().size());
    if (n == 0) return -1;
    int escolha = -1;
    for (int k = 0; k < std::min(n, 9); ++k) {
        if (IsKeyPressed(KEY_ONE + k) || IsKeyPressed(KEY_KP_1 + k)) escolha = k;
    }
    if (IsKeyPressed(KEY_DOWN) || IsKeyPressed(KEY_S)) {
        selecionada_ = (selecionada_ + 1) % n;
        mouseAtivo_ = false;
    }
    if (IsKeyPressed(KEY_UP) || IsKeyPressed(KEY_W)) {
        selecionada_ = (selecionada_ + n - 1) % n;
        mouseAtivo_ = false;
    }
    selecionada_ = std::clamp(selecionada_, 0, n - 1);

    const Vector2 m = GetMousePosition();
    if (m.x != ultimoMouse_.x || m.y != ultimoMouse_.y) mouseAtivo_ = true;
    ultimoMouse_ = m;
    const Layout l = layout(s, font);
    for (int k = 0; k < n; ++k) {
        if (!CheckCollisionPointRec(m, l.opcoes[static_cast<size_t>(k)])) continue;
        if (mouseAtivo_) selecionada_ = k;
        if (IsMouseButtonPressed(MOUSE_BUTTON_LEFT)) escolha = k;
    }
    if (IsKeyPressed(KEY_ENTER) || IsKeyPressed(KEY_KP_ENTER)) escolha = selecionada_;

    if (escolha >= 0) node_ = nullptr;  // próximo nó recomeça a digitação
    return escolha;
}

void DialogueUI::draw(const DialogueSession& s, const Font& font, const Header& h) const {
    if (!s.active()) return;
    const Layout l = layout(s, font);
    const Rectangle p = l.painel;
    const bool jogador = s.falaDoJogador();
    const Color destaque = jogador ? kCiano : kMagenta;
    const float t = static_cast<float>(GetTime());

    // Escurece o fundo da cena para destacar a conversa.
    DrawRectangleGradientV(0, static_cast<int>(p.y - 160), GetScreenWidth(), GetScreenHeight(),
                           Color{0, 0, 0, 0}, Color{0, 0, 0, 150});

    // Painel
    DrawRectangleRounded(p, 0.05f, 10, kFundo);
    BeginScissorMode(static_cast<int>(p.x), static_cast<int>(p.y), static_cast<int>(p.width),
                     static_cast<int>(p.height));
    DrawRectangleGradientV(static_cast<int>(p.x), static_cast<int>(p.y), static_cast<int>(p.width),
                           static_cast<int>(p.height * 0.5f), alpha(destaque, 0.10f), Color{0, 0, 0, 0});
    for (float y = p.y; y < p.y + p.height; y += 4.0f) {  // scanlines
        DrawLineV(Vector2{p.x, y}, Vector2{p.x + p.width, y}, Color{255, 255, 255, 7});
    }
    // Faixa de varredura descendo devagar
    const float scan = std::fmod(t * 60.0f, p.height + 40.0f) - 20.0f;
    DrawRectangleGradientV(static_cast<int>(p.x), static_cast<int>(p.y + scan), static_cast<int>(p.width), 20,
                           Color{0, 0, 0, 0}, alpha(kCiano, 0.05f));
    EndScissorMode();
    neonBorder(p, 0.05f, alpha(kCiano, 0.85f));
    // Cantos em destaque
    const float c = 18.0f;
    DrawLineEx(Vector2{p.x + 6, p.y + p.height - 6}, Vector2{p.x + 6 + c, p.y + p.height - 6}, 3, destaque);
    DrawLineEx(Vector2{p.x + p.width - 6 - c, p.y + 6}, Vector2{p.x + p.width - 6, p.y + 6}, 3, destaque);

    // Aba com nome e raça de quem fala
    const std::string nome = s.falante();
    const std::string sub = jogador ? std::string("você") : h.racaNpc;
    const Vector2 nm = measureText(font, nome.c_str(), 28.0f);
    const Vector2 sm = measureText(font, sub.c_str(), 20.0f);
    const Rectangle aba{p.x + 28.0f, p.y - 26.0f, nm.x + sm.x + 64.0f, 42.0f};
    DrawRectangleRounded(aba, 0.35f, 8, Color{14, 12, 34, 245});
    neonBorder(aba, 0.35f, destaque);
    if (!jogador) DrawCircleV(Vector2{aba.x + 16.0f, aba.y + 21.0f}, 6.0f, h.corRaca);
    else DrawCircleV(Vector2{aba.x + 16.0f, aba.y + 21.0f}, 6.0f, kCiano);
    drawText(font, nome.c_str(), aba.x + 30.0f, aba.y + 6.0f, 28.0f, destaque);
    drawText(font, sub.c_str(), aba.x + 40.0f + nm.x, aba.y + 12.0f, 20.0f, kApagado);

    // Atitude da facção (só para o NPC)
    if (!jogador) {
        const char* rot = rotuloAtitude(h.atitude);
        const Color ca = corAtitude(h.atitude);
        const Vector2 rm = measureText(font, rot, 18.0f);
        const Rectangle chip{p.x + p.width - rm.x - 52.0f, p.y + 12.0f, rm.x + 32.0f, 28.0f};
        DrawRectangleRounded(chip, 0.5f, 8, alpha(ca, 0.15f));
        DrawRectangleRoundedLinesEx(chip, 0.5f, 8, 1.5f, alpha(ca, 0.8f));
        drawText(font, rot, chip.x + 16.0f, chip.y + 4.0f, 18.0f, ca);
    }

    // Texto com digitação (as linhas já vêm quebradas do texto completo,
    // então nenhuma palavra pula de linha durante a animação).
    int restante = revelado_;
    if (node_ != s.node()) restante = 0;
    for (size_t i = 0; i < l.linhas.size() && restante > 0; ++i) {
        const int n = countCodepoints(l.linhas[i]);
        const std::string parte = n <= restante ? l.linhas[i] : utf8Prefix(l.linhas[i], restante);
        drawText(font, parte.c_str(), l.textoX, l.textoY + static_cast<float>(i) * kLinhaTexto, kTamTexto,
                 jogador ? Color{200, 245, 255, 255} : kTexto);
        restante -= n + 1;  // +1: o espaço que virou quebra de linha
    }

    if (digitando() || node_ != s.node()) {
        // Indicador piscando: pode pular
        if (std::fmod(t, 0.8f) < 0.5f) {
            const float x = p.x + p.width - 40.0f;
            const float y = p.y + p.height - 26.0f;
            DrawTriangle(Vector2{x, y}, Vector2{x + 8.0f, y + 10.0f}, Vector2{x + 16.0f, y}, kCiano);
        }
        return;
    }

    // Opções
    const auto& ops = s.opcoes();
    for (size_t i = 0; i < ops.size(); ++i) {
        const Rectangle r = l.opcoes[i];
        const bool sel = static_cast<int>(i) == selecionada_;
        if (sel) {
            DrawRectangleRounded(r, 0.3f, 8, alpha(kCiano, 0.13f));
            DrawRectangleRec(Rectangle{r.x, r.y + 6.0f, 4.0f, r.height - 12.0f}, kCiano);
        }
        const std::string num = std::to_string(i + 1) + ".";
        drawText(font, num.c_str(), r.x + 16.0f, r.y + 7.0f, kTamOpcao, sel ? kMagenta : alpha(kMagenta, 0.7f));
        drawText(font, ops[i].texto.c_str(), r.x + 52.0f, r.y + 7.0f, kTamOpcao,
                 sel ? WHITE : Color{185, 195, 220, 255});
    }

    const char* dica = "[1-9] escolher   [Setas] navegar   [Enter] confirmar   [Esc] sair";
    const Vector2 dm = measureText(font, dica, 17.0f);
    drawText(font, dica, p.x + p.width - dm.x - kPad, p.y + p.height - kRodape + 4.0f, 17.0f,
             alpha(kApagado, 0.8f));
}

} // namespace warlock::fe
