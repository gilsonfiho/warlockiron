#include "ui/MapScreen.hpp"

#include <algorithm>
#include <cmath>

#include "core/Utf8.hpp"

namespace warlock::fe::ui {
namespace {

void losango(Vector2 p, float r, Color c) {
    const Vector2 pts[4] = {{p.x, p.y - r}, {p.x + r, p.y}, {p.x, p.y + r}, {p.x - r, p.y}};
    fillConvex(pts, 4, c);
}

void anelPortal(Vector2 p, float e, Color c) {
    DrawCircleV(p, 6.2f * e, withAlpha(BLACK, 0.6f));
    DrawRing(p, 3.6f * e, 5.2f * e, 0.0f, 360.0f, 24, c);
    DrawCircleV(p, 1.6f * e, c);
}

void ponto(Vector2 p, float e, Color c) {
    DrawCircleV(p, 3.2f * e, withAlpha(BLACK, 0.6f));
    DrawCircleV(p, 2.4f * e, c);
}

void porta(Vector2 p, float e, Color c) {  // [interiores]
    const float r = 4.0f * e;
    DrawRectangleRec(Rectangle{p.x - r - e, p.y - r - e, 2 * (r + e), 2 * (r + e)}, withAlpha(BLACK, 0.7f));
    DrawRectangleRec(Rectangle{p.x - r, p.y - r, 2 * r, 2 * r}, c);
    DrawRectangleRec(Rectangle{p.x - r * 0.35f, p.y - r * 0.3f, r * 0.7f, r * 1.3f}, withAlpha(BLACK, 0.8f));
}

// Onde o mapa fica na tela e a conversão entre mundo e tela.
// Mesma orientação do minimapa com a câmera virada para o norte (+Z): direita = -X.
struct Vista {
    Rectangle area;
    float x1, z1, escala, margem;
    Vector2 toScreen(float x, float z) const {
        return Vector2{area.x + margem + (x1 - x) * escala, area.y + margem + (z1 - z) * escala};
    }
    Vector2 toWorld(Vector2 p) const {
        return Vector2{x1 - (p.x - area.x - margem) / escala, z1 - (p.y - area.y - margem) / escala};
    }
};

Vista vista(const Minimap& mapa) {
    const float s = uiScale();
    const float W = screenW();
    const float H = screenH();
    const float topo = 92 * s;
    const float rodape = 96 * s;
    // Limites do mundo, tirados das próprias formas do mapa.
    float x0 = 1e9f, z0 = 1e9f, x1 = -1e9f, z1 = -1e9f;
    for (const Minimap::Shape& f : mapa.formas()) {
        x0 = std::min(x0, f.x0);
        z0 = std::min(z0, f.z0);
        x1 = std::max(x1, f.x1);
        z1 = std::max(z1, f.z1);
    }
    const float margem = 16 * s;
    const float escala = std::min((W - 2 * margem - 60 * s) / std::max(1.0f, x1 - x0),
                                  (H - topo - rodape - 2 * margem) / std::max(1.0f, z1 - z0));
    const float largura = (x1 - x0) * escala + 2 * margem;
    const float altura = (z1 - z0) * escala + 2 * margem;
    return Vista{{(W - largura) * 0.5f, topo + (H - topo - rodape - altura) * 0.5f, largura, altura}, x1, z1, escala, margem};
}

// Caixa da sigla centrada em cx, com o topo em y.
Rectangle caixaSigla(const Fonts& fonts, const std::string& nome, float cx, float y, float t) {
    const float s = uiScale();
    const Vector2 m = measure(fonts.negrito, initials(nome).c_str(), t);
    return Rectangle{cx - m.x * 0.5f - 6 * s, y, m.x + 12 * s, t + 6 * s};
}

} // namespace

bool MapScreen::pointAt(const Fonts& fonts, const Info& in, Vector2 cursor, Vector2& mundo) const {
    if (!in.mapa || in.mapa->empty()) return false;
    const float s = uiScale();
    const Vista v = vista(*in.mapa);
    for (const Rotulo& r : in.lugares) {
        const Vector2 p = v.toScreen(r.x, r.z);
        if (CheckCollisionPointCircle(cursor, p, 10 * s) ||
            CheckCollisionPointRec(cursor, caixaSigla(fonts, r.nome, p.x, p.y - 32 * s, 16 * s))) {
            mundo = Vector2{r.x, r.z};
            return true;
        }
    }
    if (!CheckCollisionPointRec(cursor, v.area)) return false;
    mundo = v.toWorld(cursor);
    return true;
}

void MapScreen::draw(const Fonts& fonts, const Info& in, float tempo) const {
    if (!in.mapa || in.mapa->empty()) return;
    const float s = uiScale();
    const float W = screenW();
    const float H = screenH();
    DrawRectangle(0, 0, static_cast<int>(W) + 1, static_cast<int>(H) + 1, withAlpha(cor::Fundo, 0.86f));

    const float rodape = 96 * s;
    const Vista v = vista(*in.mapa);
    const Rectangle area = v.area;
    auto toScreen = [&](float x, float z) { return v.toScreen(x, z); };

    fillChamfer(area, 14 * s, Color{4, 6, 16, 245});
    for (const Minimap::Shape& f : in.mapa->formas()) {
        const Vector2 q[4] = {toScreen(f.x0, f.z0), toScreen(f.x1, f.z0), toScreen(f.x1, f.z1), toScreen(f.x0, f.z1)};
        fillConvex(q, 4, f.cor);
    }
    strokeChamfer(area, 14 * s, std::max(1.0f, 1.6f * s), withAlpha(cor::Ciano, 0.75f));

    // Só a sigla fica no mapa; o nome inteiro aparece com o mouse em cima dela (ou do ícone).
    const Vector2 mouse = GetMousePosition();
    const Rotulo* alvo = nullptr;
    Rectangle caixaAlvo{};
    auto sigla = [&](const Rotulo& r, float cx, float y, float t) {
        const std::string curto = initials(r.nome);
        const Rectangle tag = caixaSigla(fonts, r.nome, cx, y, t);
        const bool sobre = CheckCollisionPointRec(mouse, tag);
        fillChamfer(tag, 4 * s, withAlpha(cor::Painel, sobre ? 1.0f : 0.82f));
        text(fonts.negrito, curto, Vector2{tag.x + 6 * s, tag.y + 3 * s}, t, r.cor);
        if (sobre) {
            alvo = &r;
            caixaAlvo = tag;
        }
        return tag;
    };
    if (in.mapa->rota.size() > 1) {  // [rota] por baixo das siglas e marcadores
        std::vector<Vector2> tela;
        tela.reserve(in.mapa->rota.size());
        for (const Vector2& p : in.mapa->rota) tela.push_back(toScreen(p.x, p.y));
        drawRoute(tela, 4.0f * s);
    }
    // O centro do distrito costuma ter portal ou jogador: a sigla fica um pouco acima.
    for (const Rotulo& r : in.distritos) {
        const Vector2 p = toScreen(r.x, r.z);
        sigla(r, p.x, p.y - 54 * s, 20 * s);
    }

    const float e = 1.5f * s;
    for (const Minimap::Dot& d : in.pontos) {
        const Vector2 p = toScreen(d.x, d.z);
        if (d.destino) {  // [rota] desenhado por último
            continue;
        }
        if (d.objetivo) {
            const float r = (5.0f + 0.8f * std::sin(tempo * 4.0f)) * e * d.raio;
            losango(p, r + 2.0f * e, withAlpha(BLACK, 0.7f));
            losango(p, r, d.cor);
        } else if (d.portal) {
            anelPortal(p, e * d.raio, d.cor);
        } else if (d.porta) {
            porta(p, e * d.raio, d.cor);
        } else {
            ponto(p, e * d.raio, d.cor);
        }
    }

    for (const Rotulo& r : in.lugares) {  // [interiores] sigla em cima do ícone
        const Vector2 p = toScreen(r.x, r.z);
        const Rectangle tag = sigla(r, p.x, p.y - 32 * s, 16 * s);
        if (CheckCollisionPointCircle(mouse, p, 10 * s)) {
            alvo = &r;
            caixaAlvo = tag;
        }
    }

    for (const Minimap::Dot& d : in.pontos) {  // [rota] alfinete do destino
        if (d.destino) drawPin(toScreen(d.x, d.z), 9 * s, d.cor);
    }

    // Jogador: halo pulsante e seta.
    const Vector2 c = toScreen(in.px, in.pz);
    const float dirX = -std::sin(in.playerYaw);
    const float dirY = -std::cos(in.playerYaw);
    const float L = 14.0f * s;
    const Vector2 ponta{c.x + dirX * L, c.y + dirY * L};
    const Vector2 lado{-dirY, dirX};
    const Vector2 a{c.x - dirX * L * 0.6f + lado.x * L * 0.7f, c.y - dirY * L * 0.6f + lado.y * L * 0.7f};
    const Vector2 b{c.x - dirX * L * 0.6f - lado.x * L * 0.7f, c.y - dirY * L * 0.6f - lado.y * L * 0.7f};
    const Vector2 meio{c.x - dirX * L * 0.2f, c.y - dirY * L * 0.2f};
    DrawCircleV(c, (19.0f + 3.0f * std::sin(tempo * 3.0f)) * s, withAlpha(cor::Ciano, 0.25f));
    drawTri(ponta, a, meio, WHITE);
    drawTri(ponta, meio, b, brighten(cor::Ciano, 0.5f));

    // Norte.
    const Vector2 n{area.x + area.width - 20 * s, area.y + 20 * s};
    DrawCircleV(n, 12 * s, withAlpha(cor::Painel, 0.95f));
    textCentered(fonts.negrito, "N", n.x, n.y - 10 * s, 20 * s, cor::Magenta);

    if (!in.titulo.empty()) textCentered(fonts.titulo, in.titulo.c_str(), W * 0.5f, 26 * s, 46 * s, cor::Texto);

    if (in.distancia >= 0.0f) {  // [rota]
        const std::string d = "Destino a " + std::to_string(static_cast<int>(std::lround(in.distancia))) + " m";
        textCentered(fonts.negrito, d.c_str(), W * 0.5f, 70 * s, 20 * s, cor::Rota);  // embaixo do título
    }

    // Legenda e dica de fechar.
    const char* nomes[] = {"Você", "Pessoas e mobs", "Portal", "Baú", "Objetivo", "Porta", "Destino"};
    const float t = 19 * s;
    const float icone = 26 * s;
    const float vao = 30 * s;
    float total = 0.0f;
    for (const char* nome : nomes) total += icone + measure(fonts.texto, nome, t).x + vao;
    float x = (W - total + vao) * 0.5f;
    const float y = H - 72 * s;
    for (int i = 0; i < 7; ++i) {
        const Vector2 p{x + 8 * s, y + t * 0.5f};
        if (i == 0) drawTri(Vector2{p.x, p.y - 9 * s}, Vector2{p.x - 7 * s, p.y + 7 * s}, Vector2{p.x + 7 * s, p.y + 7 * s}, WHITE);
        else if (i == 1) ponto(p, e, cor::Magenta);
        else if (i == 2) anelPortal(p, e, Color{155, 107, 255, 255});
        else if (i == 3) ponto(p, e * 1.3f, cor::Ambar);
        else if (i == 5) porta(p, e, cor::Ciano);
        else if (i == 6) drawPin(Vector2{p.x, p.y + 10 * s}, 6 * s, cor::Rota);
        else losango(p, 8 * s, cor::Ambar);
        text(fonts.texto, nomes[i], Vector2{x + icone, y}, t, cor::TextoFraco);
        x += icone + measure(fonts.texto, nomes[i], t).x + vao;
    }
    textCentered(fonts.texto, "Clique para marcar o destino  ·  Botão direito apaga  ·  Passe o mouse numa sigla para ver o nome  ·  M ou Esc fecha", W * 0.5f, H - 40 * s, 18 * s,
                 cor::TextoFraco);

    if (alvo) {  // por cima de tudo, sem sair da tela
        const float tn = 22 * s;
        const Vector2 m = measure(fonts.negrito, alvo->nome, tn);
        Rectangle dica{caixaAlvo.x + (caixaAlvo.width - m.x) * 0.5f - 12 * s, caixaAlvo.y + caixaAlvo.height + 6 * s,
                       m.x + 24 * s, tn + 14 * s};
        dica.x = std::clamp(dica.x, 4 * s, std::max(4 * s, W - dica.width - 4 * s));
        fillChamfer(dica, 6 * s, withAlpha(cor::Painel, 0.98f));
        strokeChamfer(dica, 6 * s, std::max(1.0f, 1.4f * s), alvo->cor);
        text(fonts.negrito, alvo->nome, Vector2{dica.x + 12 * s, dica.y + 7 * s}, tn, cor::Texto);
    }
}

} // namespace warlock::fe::ui
