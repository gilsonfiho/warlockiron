#pragma once

#include <string>
#include <vector>

#include "raylib.h"

// Kit visual da interface: paleta neon, fontes, painéis chanfrados
// translúcidos, texto com brilho e utilidades de animação. Todas as medidas
// são pensadas para 1600x900 e multiplicadas por uiScale(), então a UI
// acompanha qualquer resolução.
namespace warlock::fe::ui {

namespace cor {
constexpr Color Ciano{0, 236, 255, 255};
constexpr Color Magenta{255, 46, 196, 255};
constexpr Color Violeta{140, 80, 255, 255};
constexpr Color Ambar{255, 196, 70, 255};
constexpr Color Fundo{5, 6, 16, 255};
constexpr Color Painel{9, 11, 26, 255};
constexpr Color Texto{226, 236, 255, 255};
constexpr Color TextoFraco{138, 152, 190, 255};
constexpr Color Desabilitado{112, 120, 154, 255};
constexpr Color Vida{255, 50, 98, 255};
constexpr Color Energia{0, 214, 255, 255};
constexpr Color Erro{255, 90, 90, 255};
constexpr Color Ok{80, 255, 170, 255};
constexpr Color Rota{120, 255, 90, 255};  // [rota] destino marcado no mapa
} // namespace cor

Color withAlpha(Color c, float a);  // multiplica o alfa (0..1)
Color lerpColor(Color a, Color b, float t);
Color brighten(Color c, float t);   // mistura com branco
// Suavização exponencial independente do FPS.
float approach(float atual, float alvo, float taxa, float dt);
float easeOutCubic(float t);
float clamp01(float t);

struct Fonts {
    Font titulo{};   // assets/fonts/title.ttf
    Font texto{};    // assets/fonts/ui.ttf
    Font negrito{};  // assets/fonts/ui_bold.ttf

    void load(const std::string& assetsDir);
    void unload();

private:
    bool owns_[3] = {false, false, false};
};

// Escala da UI: 1.0 em 1600x900.
float uiScale();
float screenW();
float screenH();

// Triângulo em qualquer ordem de vértices (a raylib descarta o sentido horário).
void drawTri(Vector2 a, Vector2 b, Vector2 c, Color col);
// Polígono convexo preenchido (leque).
void fillConvex(const Vector2* pts, int n, Color col);

// Retângulo com dois cantos chanfrados (superior esquerdo e inferior direito).
void fillChamfer(Rectangle r, float corte, Color col);
void strokeChamfer(Rectangle r, float corte, float espessura, Color col);
// Painel translúcido escuro com borda neon, cantos de destaque e linhas de varredura.
void drawPanel(Rectangle r, Color destaque, float alpha = 1.0f, float corte = 16.0f);
void drawScanlines(Rectangle r, float alpha);
// Gradiente lateral para escurecer parte da tela (legibilidade sobre o 3D).
void drawVignette(float alpha);

// Texto UTF-8. size em pixels já escalados.
Vector2 measure(const Font& f, const std::string& t, float size);
void text(const Font& f, const std::string& t, Vector2 pos, float size, Color c);
void textCentered(const Font& f, const std::string& t, float cx, float y, float size, Color c);
// Texto com halo neon (várias cópias deslocadas e translúcidas).
void glowText(const Font& f, const std::string& t, Vector2 pos, float size, Color c, float brilho = 1.0f);

// Quebra texto UTF-8 em linhas que cabem em `largura`.
std::vector<std::string> wrap(const Font& f, const std::string& t, float size, float largura);

// Rótulo de tecla estilo "[Esc]".
// Devolve a largura total desenhada.
float keyHint(const Font& f, const std::string& tecla, const std::string& acao, Vector2 pos, float size,
              float alpha = 1.0f);

} // namespace warlock::fe::ui
