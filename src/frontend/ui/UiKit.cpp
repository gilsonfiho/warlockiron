#include "ui/UiKit.hpp"

#include <algorithm>
#include <cmath>

#include "Assets.hpp"

namespace warlock::fe::ui {

Color withAlpha(Color c, float a) {
    c.a = static_cast<unsigned char>(std::clamp(static_cast<float>(c.a) * a, 0.0f, 255.0f));
    return c;
}

Color lerpColor(Color a, Color b, float t) {
    t = clamp01(t);
    auto l = [t](unsigned char x, unsigned char y) {
        return static_cast<unsigned char>(static_cast<float>(x) + (static_cast<float>(y) - static_cast<float>(x)) * t);
    };
    return Color{l(a.r, b.r), l(a.g, b.g), l(a.b, b.b), l(a.a, b.a)};
}

Color brighten(Color c, float t) {
    Color w{255, 255, 255, c.a};
    return lerpColor(c, w, t);
}

float approach(float atual, float alvo, float taxa, float dt) {
    return atual + (alvo - atual) * (1.0f - std::exp(-taxa * dt));
}

float clamp01(float t) { return std::clamp(t, 0.0f, 1.0f); }

float easeOutCubic(float t) {
    t = clamp01(t);
    const float u = 1.0f - t;
    return 1.0f - u * u * u;
}

void Fonts::load(const std::string& assetsDir) {
    titulo = loadUiFont(assetsDir + "/fonts/title.ttf", 96);
    texto = loadUiFont(assetsDir + "/fonts/ui.ttf", 64);
    negrito = loadUiFont(assetsDir + "/fonts/ui_bold.ttf", 64);
    const unsigned def = GetFontDefault().texture.id;
    owns_[0] = titulo.texture.id != def;
    owns_[1] = texto.texture.id != def;
    owns_[2] = negrito.texture.id != def;
}

void Fonts::unload() {
    Font* fs[3] = {&titulo, &texto, &negrito};
    for (int i = 0; i < 3; ++i) {
        if (owns_[i]) UnloadFont(*fs[i]);
        owns_[i] = false;
        *fs[i] = Font{};
    }
}

float screenW() { return static_cast<float>(GetScreenWidth()); }
float screenH() { return static_cast<float>(GetScreenHeight()); }

float uiScale() {
    const float s = std::min(screenW() / 1600.0f, screenH() / 900.0f);
    return std::max(s, 0.45f);
}

void drawTri(Vector2 a, Vector2 b, Vector2 c, Color col) {
    // A raylib desenha só o sentido anti-horário (em coordenadas de tela,
    // produto vetorial negativo). Ajusta a ordem conforme o sinal.
    const float cross = (b.x - a.x) * (c.y - a.y) - (b.y - a.y) * (c.x - a.x);
    if (cross < 0.0f) DrawTriangle(a, b, c, col);
    else DrawTriangle(a, c, b, col);
}

void fillConvex(const Vector2* pts, int n, Color col) {
    if (n < 3) return;
    Vector2 c{0, 0};
    for (int i = 0; i < n; ++i) {
        c.x += pts[i].x;
        c.y += pts[i].y;
    }
    c.x /= static_cast<float>(n);
    c.y /= static_cast<float>(n);
    for (int i = 0; i < n; ++i) drawTri(c, pts[i], pts[(i + 1) % n], col);
}

namespace {
int chamferPoints(Rectangle r, float k, Vector2* out) {
    k = std::min({k, r.width * 0.5f, r.height * 0.5f});
    out[0] = {r.x + k, r.y};
    out[1] = {r.x + r.width, r.y};
    out[2] = {r.x + r.width, r.y + r.height - k};
    out[3] = {r.x + r.width - k, r.y + r.height};
    out[4] = {r.x, r.y + r.height};
    out[5] = {r.x, r.y + k};
    return 6;
}
} // namespace

void fillChamfer(Rectangle r, float corte, Color col) {
    Vector2 p[6];
    const int n = chamferPoints(r, corte, p);
    fillConvex(p, n, col);
}

void strokeChamfer(Rectangle r, float corte, float espessura, Color col) {
    Vector2 p[6];
    const int n = chamferPoints(r, corte, p);
    for (int i = 0; i < n; ++i) DrawLineEx(p[i], p[(i + 1) % n], espessura, col);
}

void drawScanlines(Rectangle r, float alpha) {
    const float passo = std::max(3.0f, 4.0f * uiScale());
    const Color c = withAlpha(Color{0, 0, 0, 255}, 0.18f * alpha);
    for (float y = r.y; y < r.y + r.height; y += passo) {
        DrawRectangle(static_cast<int>(r.x), static_cast<int>(y), static_cast<int>(r.width), 1, c);
    }
}

void drawPanel(Rectangle r, Color destaque, float alpha, float corte) {
    const float s = uiScale();
    const float k = corte * s;
    // Sombra deslocada, fundo em duas camadas (gradiente simulado) e borda.
    fillChamfer(Rectangle{r.x + 6 * s, r.y + 8 * s, r.width, r.height}, k, withAlpha(Color{0, 0, 0, 255}, 0.35f * alpha));
    fillChamfer(r, k, withAlpha(cor::Painel, 0.80f * alpha));
    fillChamfer(Rectangle{r.x, r.y, r.width, r.height * 0.35f}, k, withAlpha(destaque, 0.045f * alpha));
    strokeChamfer(r, k, std::max(1.0f, 1.4f * s), withAlpha(destaque, 0.55f * alpha));
    // Cantos de destaque mais fortes.
    const float t = std::max(2.0f, 3.0f * s);
    const float L = 34.0f * s;
    DrawRectangleRec(Rectangle{r.x + r.width - L, r.y - t * 0.5f, L, t}, withAlpha(destaque, alpha));
    DrawRectangleRec(Rectangle{r.x + r.width - t * 0.5f, r.y, t, L * 0.6f}, withAlpha(destaque, alpha));
    DrawRectangleRec(Rectangle{r.x, r.y + r.height - t * 0.5f, L, t}, withAlpha(destaque, alpha));
    DrawRectangleRec(Rectangle{r.x - t * 0.5f, r.y + r.height - L * 0.6f, t, L * 0.6f}, withAlpha(destaque, alpha));
    drawScanlines(r, alpha * 0.6f);
}

void drawVignette(float alpha) {
    const int w = GetScreenWidth();
    const int h = GetScreenHeight();
    const Color escuro = withAlpha(cor::Fundo, alpha);
    const Color nada = withAlpha(cor::Fundo, 0.0f);
    DrawRectangleGradientH(0, 0, w / 2, h, escuro, nada);
    DrawRectangleGradientV(0, h * 2 / 3, w, h / 3 + 1, nada, withAlpha(cor::Fundo, alpha * 0.9f));
    DrawRectangleGradientV(0, 0, w, h / 6, withAlpha(cor::Fundo, alpha * 0.6f), nada);
}

Vector2 measure(const Font& f, const std::string& t, float size) {
    return MeasureTextEx(f, t.c_str(), size, size * 0.04f);
}

void text(const Font& f, const std::string& t, Vector2 pos, float size, Color c) {
    DrawTextEx(f, t.c_str(), Vector2{std::round(pos.x), std::round(pos.y)}, size, size * 0.04f, c);
}

void textCentered(const Font& f, const std::string& t, float cx, float y, float size, Color c) {
    const Vector2 m = measure(f, t, size);
    text(f, t, Vector2{cx - m.x * 0.5f, y}, size, c);
}

void glowText(const Font& f, const std::string& t, Vector2 pos, float size, Color c, float brilho) {
    if (brilho > 0.0f) {
        const float raios[2] = {size * 0.035f, size * 0.075f};
        const float alfas[2] = {0.22f, 0.09f};
        for (int k = 0; k < 2; ++k) {
            for (int i = 0; i < 8; ++i) {
                const float a = static_cast<float>(i) * (2.0f * PI / 8.0f);
                const Vector2 p{pos.x + std::cos(a) * raios[k], pos.y + std::sin(a) * raios[k]};
                DrawTextEx(f, t.c_str(), p, size, size * 0.04f, withAlpha(c, alfas[k] * brilho));
            }
        }
    }
    text(f, t, pos, size, brighten(c, 0.35f));
}

std::vector<std::string> wrap(const Font& f, const std::string& t, float size, float largura) {
    std::vector<std::string> linhas;
    std::string linha;
    std::string palavra;
    auto flushPalavra = [&]() {
        if (palavra.empty()) return;
        const std::string tentativa = linha.empty() ? palavra : linha + " " + palavra;
        if (!linha.empty() && measure(f, tentativa, size).x > largura) {
            linhas.push_back(linha);
            linha = palavra;
        } else {
            linha = tentativa;
        }
        palavra.clear();
    };
    for (char ch : t) {
        if (ch == ' ') {
            flushPalavra();
        } else if (ch == '\n') {
            flushPalavra();
            linhas.push_back(linha);
            linha.clear();
        } else {
            palavra += ch;
        }
    }
    flushPalavra();
    if (!linha.empty()) linhas.push_back(linha);
    return linhas;
}

float keyHint(const Font& f, const std::string& tecla, const std::string& acao, Vector2 pos, float size,
              float alpha) {
    const float s = uiScale();
    const Vector2 mk = measure(f, tecla, size);
    const Rectangle caixa{pos.x, pos.y - 2 * s, mk.x + 14 * s, size + 4 * s};
    DrawRectangleRec(caixa, withAlpha(cor::Ciano, 0.12f * alpha));
    DrawRectangleLinesEx(caixa, 1.0f, withAlpha(cor::Ciano, 0.6f * alpha));
    text(f, tecla, Vector2{pos.x + 7 * s, pos.y}, size, withAlpha(cor::Ciano, alpha));
    text(f, acao, Vector2{caixa.x + caixa.width + 8 * s, pos.y}, size, withAlpha(cor::TextoFraco, alpha));
    return caixa.width + 8 * s + measure(f, acao, size).x;
}

} // namespace warlock::fe::ui
