#include "ui/WeaponIcon.hpp"

#include <algorithm>
#include <cmath>
#include <cstring>

#include "ui/UiKit.hpp"

namespace warlock::fe::ui {

namespace {
Color rgb(const std::array<uint8_t, 3>& c) { return Color{c[0], c[1], c[2], 255}; }

int nivelRaridade(Rarity r) {
    switch (r) {
    case Rarity::Comum: return 0;
    case Rarity::Incomum: return 1;
    case Rarity::Raro: return 2;
    case Rarity::Epico: return 3;
    case Rarity::Lendario: return 4;
    }
    return 0;
}

struct Paleta {
    Color base, claro, escuro, aco;
};
} // namespace

bool drawWeaponIcon(const ItemDef& d, Rectangle r, float alpha, float tempo) {
    static const char* const kCategorias[] = {"espada", "adaga", "lanca", "pesada", "pistola",
                                              "fuzil",  "escopeta", "arco", "cajado", "punho"};
    bool conhecida = false;
    for (const char* c : kCategorias) conhecida = conhecida || d.categoria == c;
    if (!conhecida) return false;

    const float cx = r.x + r.width * 0.5f;
    const float cy = r.y + r.height * 0.5f;
    const float m = std::min(r.width, r.height) * 0.5f;
    const Paleta p{withAlpha(rgb(d.cor), alpha), withAlpha(brighten(rgb(d.cor), 0.6f), alpha),
                   withAlpha(lerpColor(rgb(d.cor), Color{10, 10, 20, 255}, 0.6f), alpha),
                   withAlpha(Color{196, 204, 222, 255}, alpha)};
    auto P = [&](float x, float y) { return Vector2{cx + x * m, cy + y * m}; };
    auto linha = [&](Vector2 a, Vector2 b, float larg, Color c) { DrawLineEx(a, b, larg * m, c); };
    const int rar = nivelRaridade(d.raridade);
    const Color rc = withAlpha(d.raridade == Rarity::Lendario ? cor::Ambar : d.raridade == Rarity::Epico ? cor::Magenta
                               : d.raridade == Rarity::Raro ? cor::Ciano : cor::Ok, alpha);

    // Halo e, nas raridades altas, o anel de brilho que pulsa.
    DrawCircleV(Vector2{cx, cy}, m * 0.95f, withAlpha(rgb(d.cor), 0.16f * alpha));
    if (rar >= 1) {
        const float pulso = rar >= 4 ? 0.65f + 0.35f * std::sin(tempo * 3.0f) : 1.0f;
        DrawRing(Vector2{cx, cy}, m * 0.9f, m * (0.9f + 0.05f * static_cast<float>(rar)), 0.0f, 360.0f, 40,
                 withAlpha(rc, (0.25f + 0.1f * static_cast<float>(rar)) * pulso));
    }

    const std::string& c = d.categoria;
    if (c == "espada") {  // lâmina larga em diagonal, guarda e cabo
        const Vector2 ponta = P(0.66f, -0.66f);
        linha(P(-0.2f, 0.2f), ponta, 0.2f, p.aco);
        linha(P(-0.12f, 0.12f), P(0.6f, -0.6f), 0.06f, p.claro);
        linha(P(-0.42f, 0.0f), P(0.0f, 0.42f), 0.12f, p.claro);
        linha(P(-0.2f, 0.2f), P(-0.62f, 0.62f), 0.13f, p.escuro);
        DrawCircleV(P(-0.64f, 0.64f), m * 0.09f, p.claro);
    } else if (c == "adaga") {  // duas lâminas curtas cruzadas
        for (float lado : {-1.0f, 1.0f}) {
            const Vector2 a = P(-0.1f * lado - 0.3f, 0.55f);
            const Vector2 b = P(0.45f * lado, -0.55f);
            linha(P(-0.2f * lado, 0.2f), b, 0.15f, p.aco);
            linha(P(-0.2f * lado, 0.25f), P(0.4f * lado, -0.45f), 0.045f, p.base);
            linha(a, P(-0.2f * lado, 0.2f), 0.11f, p.escuro);
        }
        linha(P(-0.3f, 0.2f), P(0.3f, 0.2f), 0.1f, p.claro);
    } else if (c == "lanca") {  // haste longa com ponta em losango e fita
        linha(P(-0.7f, 0.7f), P(0.35f, -0.35f), 0.07f, p.escuro);
        const Vector2 ponta[] = {P(0.35f, -0.25f), P(0.52f, -0.35f), P(0.78f, -0.78f), P(0.35f, -0.52f)};
        fillConvex(ponta, 4, p.aco);
        linha(P(0.4f, -0.4f), P(0.68f, -0.68f), 0.04f, p.base);
        linha(P(0.3f, -0.3f), P(0.18f, -0.1f), 0.06f, p.base);
        DrawCircleV(P(-0.1f, 0.1f), m * 0.07f, p.claro);
    } else if (c == "pesada") {  // martelo/machado: cabeça larga num cabo
        linha(P(-0.62f, 0.66f), P(0.34f, -0.3f), 0.1f, p.escuro);
        const Vector2 cabeca[] = {P(0.1f, -0.6f), P(0.62f, -0.12f), P(0.4f, 0.04f), P(0.34f, -0.04f), P(-0.04f, -0.42f)};
        fillConvex(cabeca, 5, p.aco);
        linha(P(0.14f, -0.5f), P(0.56f, -0.12f), 0.05f, p.base);
        linha(P(-0.5f, 0.52f), P(-0.3f, 0.32f), 0.15f, p.claro);
    } else if (c == "pistola") {
        DrawRectangleRounded(Rectangle{cx - 0.62f * m, cy - 0.3f * m, 1.1f * m, 0.3f * m}, 0.3f, 6, p.aco);
        DrawRectangleRec(Rectangle{cx + 0.44f * m, cy - 0.24f * m, 0.2f * m, 0.14f * m}, p.escuro);
        const Vector2 cabo[] = {P(-0.3f, 0.0f), P(0.0f, 0.0f), P(-0.08f, 0.62f), P(-0.4f, 0.62f)};
        fillConvex(cabo, 4, p.escuro);
        DrawRectangleRec(Rectangle{cx - 0.4f * m, cy - 0.22f * m, 0.8f * m, 0.06f * m}, p.base);
        DrawCircleV(P(0.5f, -0.17f), m * 0.05f, p.claro);
    } else if (c == "fuzil") {  // corpo longo, carregador, coronha e mira
        DrawRectangleRounded(Rectangle{cx - 0.4f * m, cy - 0.22f * m, 1.1f * m, 0.24f * m}, 0.3f, 6, p.aco);
        DrawRectangleRec(Rectangle{cx + 0.5f * m, cy - 0.15f * m, 0.4f * m, 0.08f * m}, p.escuro);
        const Vector2 coronha[] = {P(-0.4f, -0.2f), P(-0.4f, 0.04f), P(-0.9f, 0.18f), P(-0.9f, -0.12f)};
        fillConvex(coronha, 4, p.escuro);
        DrawRectangleRec(Rectangle{cx - 0.05f * m, cy + 0.02f * m, 0.14f * m, 0.46f * m}, p.escuro);
        DrawRectangleRec(Rectangle{cx - 0.2f * m, cy - 0.34f * m, 0.4f * m, 0.12f * m}, p.base);
        DrawRectangleRec(Rectangle{cx + 0.1f * m, cy - 0.18f * m, 0.32f * m, 0.05f * m}, p.claro);
    } else if (c == "escopeta") {  // cano duplo grosso e coronha de madeira
        for (float dy : {-0.2f, -0.02f}) DrawRectangleRounded(Rectangle{cx - 0.2f * m, cy + dy * m, 0.95f * m, 0.17f * m}, 0.5f, 6, p.aco);
        DrawRectangleRounded(Rectangle{cx - 0.3f * m, cy - 0.12f * m, 0.4f * m, 0.3f * m}, 0.25f, 6, p.escuro);
        const Vector2 coronha[] = {P(-0.3f, -0.1f), P(-0.3f, 0.16f), P(-0.9f, 0.34f), P(-0.9f, 0.0f)};
        fillConvex(coronha, 4, withAlpha(Color{120, 76, 40, 255}, alpha));
        DrawCircleV(P(0.72f, -0.115f), m * 0.06f, p.claro);
    } else if (c == "arco") {  // arco curvo com corda e flecha
        DrawRing(P(-0.15f, 0.0f), m * 0.68f, m * 0.78f, -62.0f, 62.0f, 24, p.base);
        linha(P(0.12f, -0.62f), P(0.12f, 0.62f), 0.03f, p.claro);
        linha(P(-0.65f, 0.0f), P(0.5f, 0.0f), 0.04f, p.aco);
        drawTri(P(0.5f, -0.1f), P(0.5f, 0.1f), P(0.72f, 0.0f), p.claro);
        DrawCircleV(P(-0.62f, 0.0f), m * 0.05f, p.claro);
    } else if (c == "cajado") {  // haste com orbe luminoso e garras
        linha(P(-0.6f, 0.7f), P(0.28f, -0.2f), 0.09f, p.escuro);
        const Vector2 orbe = P(0.46f, -0.42f);
        DrawCircleV(orbe, m * 0.3f, withAlpha(rgb(d.cor), 0.35f * alpha));
        DrawCircleV(orbe, m * 0.2f, p.claro);
        DrawRing(orbe, m * 0.3f, m * 0.34f, 0.0f, 360.0f, 24, p.base);
        for (float a : {-0.6f, 0.6f}) linha(P(0.28f, -0.2f), Vector2{orbe.x + std::cos(a - 2.4f) * m * 0.3f, orbe.y + std::sin(a - 2.4f) * m * 0.3f}, 0.05f, p.aco);
        DrawCircleV(P(-0.1f, 0.2f), m * 0.06f, p.claro);
    } else {  // punho: luva/soqueira com cravos
        DrawRectangleRounded(Rectangle{cx - 0.5f * m, cy - 0.34f * m, 1.0f * m, 0.8f * m}, 0.3f, 8, p.escuro);
        DrawRectangleRounded(Rectangle{cx - 0.5f * m, cy - 0.34f * m, 1.0f * m, 0.34f * m}, 0.4f, 8, p.aco);
        for (int i = 0; i < 4; ++i) {
            const float x = -0.36f + 0.24f * static_cast<float>(i);
            drawTri(P(x - 0.07f, -0.34f), P(x + 0.07f, -0.34f), P(x, -0.55f), p.claro);
        }
        DrawRectangleRec(Rectangle{cx - 0.45f * m, cy + 0.1f * m, 0.9f * m, 0.08f * m}, p.base);
        DrawCircleV(P(0.0f, 0.2f), m * 0.1f, p.claro);
    }

    // Marcas da raridade: cantos (raro+) e faíscas em volta (épico+).
    if (rar >= 2) {
        const float t = 0.16f * m;
        for (float sx : {-1.0f, 1.0f}) {
            for (float sy : {-1.0f, 1.0f}) {
                const Vector2 q = P(0.9f * sx, 0.9f * sy);
                linha(q, Vector2{q.x - sx * t, q.y}, 0.04f, rc);
                linha(q, Vector2{q.x, q.y - sy * t}, 0.04f, rc);
            }
        }
    }
    if (rar >= 3) {
        for (int i = 0; i < 4 + (rar - 3) * 2; ++i) {
            const float a = tempo * 0.8f + static_cast<float>(i) * 6.2832f / (4.0f + (rar - 3) * 2.0f);
            const float rr = m * (0.78f + 0.08f * std::sin(tempo * 2.0f + static_cast<float>(i)));
            DrawCircleV(Vector2{cx + std::cos(a) * rr, cy + std::sin(a) * rr}, m * 0.035f, withAlpha(rc, 0.9f));
        }
    }
    return true;
}

} // namespace warlock::fe::ui
