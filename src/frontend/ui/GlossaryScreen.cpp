#include "ui/GlossaryScreen.hpp"

#include <algorithm>
#include <cmath>

#include "core/Utf8.hpp"
#include "ui/InventoryScreen.hpp"
#include "world/GameData.hpp"

namespace warlock::fe::ui {

namespace {
bool keyPressedAny(std::initializer_list<int> teclas) {
    for (int k : teclas) {
        if (IsKeyPressed(k) || IsKeyPressedRepeat(k)) return true;
    }
    return false;
}

Color mobColor(MobType t) {
    switch (t) {
    case MobType::CriaturaMagica: return cor::Violeta;
    case MobType::Drone: return cor::Ciano;
    case MobType::Robo: return cor::Ambar;
    case MobType::Mutante: return cor::Ok;
    case MobType::Fera: return cor::Ambar;
    case MobType::Humanoide: return cor::Ciano;
    }
    return cor::Texto;
}

// Emblema vetorial da família do mob (drone, robô, mutante, criatura mágica).
void drawMobIcon(const MobDef& m, Rectangle r, float alpha, float t) {
    const float cx = r.x + r.width * 0.5f;
    const float cy = r.y + r.height * 0.5f;
    const float k = std::min(r.width, r.height) * 0.5f;
    const Color base = withAlpha(mobColor(m.tipo), alpha);
    const Color claro = withAlpha(brighten(mobColor(m.tipo), 0.55f), alpha);
    const Color escuro = withAlpha(lerpColor(mobColor(m.tipo), Color{10, 10, 20, 255}, 0.6f), alpha);
    DrawCircleV(Vector2{cx, cy}, k * 0.95f, withAlpha(mobColor(m.tipo), 0.15f * alpha));
    auto P = [&](float x, float y) { return Vector2{cx + x * k, cy + y * k}; };
    switch (m.tipo) {
    case MobType::Drone: {
        const float h = 0.05f * std::sin(t * 4.0f);
        for (float lado : {-1.0f, 1.0f}) {
            DrawLineEx(P(0, h), P(lado * 0.62f, -0.3f + h), k * 0.08f, escuro);
            DrawEllipse(static_cast<int>(cx + lado * 0.62f * k), static_cast<int>(cy + (-0.34f + h) * k),
                        0.3f * k, 0.07f * k, claro);
        }
        DrawCircleV(P(0, h), k * 0.34f, base);
        DrawCircleV(P(0, 0.04f + h), k * 0.14f, escuro);
        DrawCircleV(P(0, 0.04f + h), k * 0.07f, withAlpha(cor::Vida, alpha));
        break;
    }
    case MobType::Robo:
        DrawRectangleRounded(Rectangle{cx - 0.5f * k, cy - 0.55f * k, 1.0f * k, 0.8f * k}, 0.2f, 6, base);
        DrawRectangleRec(Rectangle{cx - 0.36f * k, cy - 0.3f * k, 0.72f * k, 0.2f * k}, escuro);
        DrawCircleV(P(-0.18f, -0.2f), k * 0.07f, claro);
        DrawCircleV(P(0.18f, -0.2f), k * 0.07f, claro);
        DrawLineEx(P(0, -0.55f), P(0, -0.78f), k * 0.05f, base);
        DrawCircleV(P(0, -0.8f), k * 0.07f, withAlpha(cor::Vida, alpha));
        for (int i = -1; i <= 1; ++i) {
            DrawRectangleRec(Rectangle{cx + (static_cast<float>(i) * 0.22f - 0.07f) * k, cy + 0.05f * k, 0.14f * k, 0.08f * k},
                             escuro);
        }
        DrawRectangleRec(Rectangle{cx - 0.3f * k, cy + 0.3f * k, 0.6f * k, 0.4f * k}, escuro);
        break;
    case MobType::Mutante: {
        const Vector2 corpo[] = {P(-0.2f, -0.7f), P(0.35f, -0.55f), P(0.6f, 0.0f), P(0.4f, 0.62f),
                                 P(-0.35f, 0.62f), P(-0.62f, 0.05f)};
        fillConvex(corpo, 6, base);
        DrawCircleV(P(-0.2f, -0.18f), k * 0.12f, claro);
        DrawCircleV(P(0.22f, -0.1f), k * 0.08f, claro);
        DrawLineEx(P(-0.3f, 0.25f), P(0.3f, 0.3f), k * 0.07f, escuro);
        for (float x : {-0.18f, 0.0f, 0.18f}) DrawLineEx(P(x, 0.22f), P(x + 0.03f, 0.36f), k * 0.04f, claro);
        break;
    }
    case MobType::Fera: {  // [#82] pata com três garras
        DrawCircleV(P(0, 0.22f), k * 0.34f, base);
        for (float x : {-0.5f, -0.18f, 0.18f, 0.5f}) {
            const float y = (x < -0.3f || x > 0.3f) ? -0.12f : -0.38f;
            DrawCircleV(P(x, y), k * 0.15f, base);
        }
        for (float x : {-0.12f, 0.0f, 0.12f}) DrawLineEx(P(x, 0.1f), P(x * 1.6f, 0.45f), k * 0.045f, escuro);
        break;
    }
    case MobType::Humanoide: {  // [#82] elmo com viseira
        const Vector2 elmo[] = {P(-0.5f, 0.55f), P(-0.55f, -0.15f), P(-0.25f, -0.65f), P(0.25f, -0.65f),
                                P(0.55f, -0.15f), P(0.5f, 0.55f)};
        fillConvex(elmo, 6, base);
        DrawRectangleRec(Rectangle{cx - 0.4f * k, cy - 0.18f * k, 0.8f * k, 0.14f * k}, escuro);
        DrawLineEx(P(0, -0.65f), P(0, -0.2f), k * 0.06f, claro);
        DrawLineEx(P(0, 0.0f), P(0, 0.5f), k * 0.06f, claro);
        break;
    }
    case MobType::CriaturaMagica: {
        const float g = t * 0.8f;
        DrawRing(Vector2{cx, cy}, 0.62f * k, 0.7f * k, g * 57.3f, g * 57.3f + 300.0f, 32, base);
        const Vector2 gema[] = {P(0, -0.55f), P(0.32f, 0), P(0, 0.55f), P(-0.32f, 0)};
        fillConvex(gema, 4, base);
        const Vector2 nucleo[] = {P(0, -0.28f), P(0.15f, 0), P(0, 0.28f), P(-0.15f, 0)};
        fillConvex(nucleo, 4, claro);
        break;
    }
    }
}

const char* nomeCategoria(GlossaryCategory c) {
    if (c == GlossaryCategory::Cronicas) return "CRÔNICAS";
    return c == GlossaryCategory::Mobs ? "MOBS" : "ITENS";
}

// [lore] Cor e ícone das crônicas pelo lado do cânone.
Color loreColor(const std::string& lado) {
    if (lado == "tecnologico") return cor::Ciano;
    if (lado == "arcano") return cor::Violeta;
    return cor::Ambar;
}

void drawLoreIcon(const std::string& lado, Rectangle r, float t) {
    const Color c = loreColor(lado);
    const float cx = r.x + r.width * 0.5f;
    const float cy = r.y + r.height * 0.5f;
    const float k = std::min(r.width, r.height) * 0.5f;
    const float g = t * 30.0f;
    DrawRing(Vector2{cx, cy}, 0.72f * k, 0.8f * k, g, g + 360.0f, 40, withAlpha(c, 0.9f));
    if (lado == "tecnologico") {
        DrawRectangleLinesEx(Rectangle{cx - 0.34f * k, cy - 0.34f * k, 0.68f * k, 0.68f * k}, 0.08f * k, c);
        DrawCircleV(Vector2{cx, cy}, 0.12f * k, c);
    } else if (lado == "arcano") {
        DrawPoly(Vector2{cx, cy}, 3, 0.42f * k, -g, withAlpha(c, 0.85f));
        DrawPolyLinesEx(Vector2{cx, cy}, 3, 0.42f * k, 180.0f - g, 0.07f * k, c);
    } else {
        DrawCircleV(Vector2{cx - 0.18f * k, cy}, 0.3f * k, withAlpha(cor::Ciano, 0.7f));
        DrawCircleV(Vector2{cx + 0.18f * k, cy}, 0.3f * k, withAlpha(cor::Violeta, 0.7f));
        DrawCircleV(Vector2{cx, cy}, 0.1f * k, c);
    }
}
} // namespace

void GlossaryScreen::enter() {
    tempo_ = 0.0f;
    digitando_ = false;
    ultimoMouse_ = GetMousePosition();
}

GlossaryScreen::Layout GlossaryScreen::layout() const {
    Layout l;
    const float s = uiScale();
    l.s = s;
    const float W = 1000.0f * s;
    const float H = 700.0f * s;
    l.painel = Rectangle{(screenW() - W) * 0.5f, (screenH() - H) * 0.5f, W, H};
    const float x = l.painel.x;
    const float y = l.painel.y;
    l.abaInventario = Rectangle{x + 30 * s, y + 24 * s, 190 * s, 40 * s};
    l.abaGlossario = Rectangle{x + 230 * s, y + 24 * s, 190 * s, 40 * s};
    l.abaMobs = Rectangle{x + 30 * s, y + 96 * s, 110 * s, 34 * s};
    l.abaItens = Rectangle{x + 150 * s, y + 96 * s, 110 * s, 34 * s};
    l.abaCronicas = Rectangle{x + 270 * s, y + 96 * s, 110 * s, 34 * s};
    l.busca = Rectangle{x + 30 * s, y + 140 * s, 350 * s, 36 * s};
    l.lista = Rectangle{x + 30 * s, y + 188 * s, 350 * s, H - 188 * s - 64 * s};
    l.detalhe = Rectangle{x + 400 * s, y + 96 * s, W - 430 * s, H - 96 * s - 64 * s};
    l.linha = 42 * s;
    return l;
}

int GlossaryScreen::visibleRows(const Layout& l) const {
    return std::max(1, static_cast<int>(l.lista.height / l.linha));
}

GlossaryScreen::Action GlossaryScreen::update(float dt, const Context& c, const UiSounds* sons) {
    tempo_ += dt;
    if (!c.glossario || !c.data) return {};
    const Layout l = layout();
    const auto lista = c.glossario->entries(*c.data, cat_, busca_);
    const int n = static_cast<int>(lista.size());
    const int antes = sel_;
    const GlossaryCategory catAntes = cat_;
    const Vector2 mouse = GetMousePosition();
    const bool moveu = std::fabs(mouse.x - ultimoMouse_.x) + std::fabs(mouse.y - ultimoMouse_.y) > 0.5f;
    ultimoMouse_ = mouse;
    const bool clique = IsMouseButtonPressed(MOUSE_BUTTON_LEFT);

    if (clique) {
        if (CheckCollisionPointRec(mouse, l.abaInventario)) return Action{Action::Tipo::Inventario};
        digitando_ = CheckCollisionPointRec(mouse, l.busca);
        if (CheckCollisionPointRec(mouse, l.abaMobs)) cat_ = GlossaryCategory::Mobs;
        if (CheckCollisionPointRec(mouse, l.abaItens)) cat_ = GlossaryCategory::Itens;
        if (CheckCollisionPointRec(mouse, l.abaCronicas)) cat_ = GlossaryCategory::Cronicas;
    }

    if (digitando_) {
        // Busca: letras entram no texto; Enter/Esc saem (o Esc é tratado no Game).
        for (int ch = GetCharPressed(); ch > 0; ch = GetCharPressed()) {
            if (ch >= 32 && utf8Length(busca_) < 24) {
                busca_ += utf8Encode(static_cast<uint32_t>(ch));
                if (sons) sons->type();
            }
        }
        if (keyPressedAny({KEY_BACKSPACE}) && utf8PopBack(busca_) && sons) sons->type();
        if (IsKeyPressed(KEY_ENTER) || IsKeyPressed(KEY_KP_ENTER)) digitando_ = false;
        if (keyPressedAny({KEY_UP})) sel_ = std::max(0, sel_ - 1);
        if (keyPressedAny({KEY_DOWN})) sel_ = std::min(n - 1, sel_ + 1);
    } else {
        while (GetCharPressed() > 0) {}
        if (IsKeyPressed(KEY_I)) return Action{Action::Tipo::Fechar};
        if (IsKeyPressed(KEY_G)) return Action{Action::Tipo::Inventario};
        if (IsKeyPressed(KEY_F) || IsKeyPressed(KEY_SLASH)) digitando_ = true;
        // Mobs -> Itens -> Crônicas (Tab, direita, D); esquerda/A volta.
        const int c = static_cast<int>(cat_);
        if (IsKeyPressed(KEY_TAB) || keyPressedAny({KEY_RIGHT, KEY_D})) cat_ = static_cast<GlossaryCategory>((c + 1) % 3);
        else if (keyPressedAny({KEY_LEFT, KEY_A})) cat_ = static_cast<GlossaryCategory>((c + 2) % 3);
        if (keyPressedAny({KEY_UP, KEY_W})) sel_ = std::max(0, sel_ - 1);
        if (keyPressedAny({KEY_DOWN, KEY_S})) sel_ = std::min(n - 1, sel_ + 1);
        if (keyPressedAny({KEY_PAGE_UP})) sel_ = std::max(0, sel_ - visibleRows(l));
        if (keyPressedAny({KEY_PAGE_DOWN})) sel_ = std::min(n - 1, sel_ + visibleRows(l));
    }

    if (cat_ != catAntes) {
        sel_ = 0;
        topo_ = 0;
        if (sons) sons->confirm();
        return {};
    }

    // Mouse na lista: passar por cima seleciona; roda rola.
    const int linhas = visibleRows(l);
    if (CheckCollisionPointRec(mouse, l.lista)) {
        const float roda = GetMouseWheelMove();
        if (roda != 0.0f) topo_ -= static_cast<int>(roda * 3.0f);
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
    return {};
}

void GlossaryScreen::draw(const Fonts& fonts, const Context& c) const {
    if (!c.glossario || !c.data) return;
    const GameData& data = *c.data;
    const Glossary& g = *c.glossario;
    const Layout l = layout();
    const float s = l.s;
    const float a = easeOutCubic(clamp01(tempo_ / 0.2f));

    DrawRectangle(0, 0, static_cast<int>(screenW()), static_cast<int>(screenH()), withAlpha(cor::Fundo, 0.62f));
    drawVignette(0.6f);
    const Rectangle p = l.painel;
    drawPanel(p, cor::Violeta, 1.0f, 20.0f * s);

    // Abas do topo: Inventário | Glossário.
    auto aba = [&](Rectangle r, const std::string& rotulo, bool ativa, Color destaque, float tam) {
        fillChamfer(r, 8 * s, withAlpha(ativa ? Color{30, 22, 64, 255} : cor::Painel, 0.9f));
        strokeChamfer(r, 8 * s, ativa ? 2.2f * s : 1.0f * s, withAlpha(ativa ? destaque : cor::Desabilitado, ativa ? 1.0f : 0.6f));
        const Vector2 m = measure(fonts.negrito, rotulo, tam);
        text(fonts.negrito, rotulo, Vector2{r.x + (r.width - m.x) * 0.5f, r.y + (r.height - m.y) * 0.5f}, tam,
             ativa ? destaque : cor::TextoFraco);
    };
    aba(l.abaInventario, "INVENTÁRIO", false, cor::Ciano, 18 * s);
    aba(l.abaGlossario, "GLOSSÁRIO", true, cor::Violeta, 18 * s);

    // Contador geral à direita do cabeçalho.
    const int kMobs = g.known(data, GlossaryCategory::Mobs);
    const int tMobs = g.total(data, GlossaryCategory::Mobs);
    const int kItens = g.known(data, GlossaryCategory::Itens);
    const int tItens = g.total(data, GlossaryCategory::Itens);
    {
        const std::string t = "Descobertas " + std::to_string(kMobs + kItens) + "/" + std::to_string(tMobs + tItens);
        const Vector2 m = measure(fonts.negrito, t, 22 * s);
        const float x = p.x + p.width - 30 * s - m.x;
        text(fonts.negrito, t, Vector2{x, p.y + 30 * s}, 22 * s, cor::Ambar);
        const float frac = tMobs + tItens > 0 ? static_cast<float>(kMobs + kItens) / static_cast<float>(tMobs + tItens) : 0.0f;
        segmentedBar(Rectangle{x, p.y + 60 * s, m.x, 6 * s}, frac, 1.0f, 12, cor::Ambar, a);
    }
    DrawLineEx(Vector2{p.x + 30 * s, p.y + 80 * s}, Vector2{p.x + p.width - 30 * s, p.y + 80 * s}, 1.5f * s,
               withAlpha(cor::Violeta, 0.3f));

    // Categorias com contador (por exemplo MOBS 3/5).
    aba(l.abaMobs, std::string(nomeCategoria(GlossaryCategory::Mobs)) + " " + std::to_string(kMobs) + "/" + std::to_string(tMobs),
        cat_ == GlossaryCategory::Mobs, cor::Magenta, 14 * s);
    aba(l.abaItens, std::string(nomeCategoria(GlossaryCategory::Itens)) + " " + std::to_string(kItens) + "/" + std::to_string(tItens),
        cat_ == GlossaryCategory::Itens, cor::Ciano, 14 * s);
    aba(l.abaCronicas, nomeCategoria(GlossaryCategory::Cronicas), cat_ == GlossaryCategory::Cronicas, cor::Ambar, 14 * s);

    // Caixa de busca.
    {
        const Rectangle b = l.busca;
        fillChamfer(b, 6 * s, withAlpha(Color{8, 10, 24, 255}, 0.95f));
        strokeChamfer(b, 6 * s, digitando_ ? 2.0f * s : 1.0f * s, digitando_ ? cor::Ciano : withAlpha(cor::Desabilitado, 0.8f));
        DrawCircleLines(static_cast<int>(b.x + 18 * s), static_cast<int>(b.y + 16 * s), 7 * s, cor::TextoFraco);
        DrawLineEx(Vector2{b.x + 23 * s, b.y + 21 * s}, Vector2{b.x + 29 * s, b.y + 27 * s}, 2 * s, cor::TextoFraco);
        const bool vazio = busca_.empty();
        std::string t = vazio && !digitando_ ? "Buscar por nome  [F]" : busca_;
        if (digitando_ && std::fmod(tempo_, 1.0f) < 0.55f) t += "|";
        text(fonts.texto, t, Vector2{b.x + 40 * s, b.y + 8 * s}, 18 * s, vazio && !digitando_ ? cor::Desabilitado : cor::Texto);
    }

    // Lista.
    const auto lista = g.entries(data, cat_, busca_);
    const int n = static_cast<int>(lista.size());
    const int linhas = visibleRows(l);
    if (n == 0) {
        text(fonts.texto, busca_.empty() ? "Nada por aqui ainda." : "Nenhuma descoberta com esse nome.",
             Vector2{l.lista.x + 8 * s, l.lista.y + 12 * s}, 17 * s, cor::TextoFraco);
    }
    for (int i = topo_; i < std::min(n, topo_ + linhas); ++i) {
        const GlossaryEntry& e = lista[static_cast<size_t>(i)];
        const Rectangle r{l.lista.x, l.lista.y + static_cast<float>(i - topo_) * l.linha, l.lista.width - 10 * s, l.linha - 4 * s};
        const bool foco = i == sel_;
        fillChamfer(r, 6 * s, withAlpha(foco ? Color{30, 26, 64, 255} : Color{12, 14, 32, 255}, 0.9f));
        Color destaque = cor::Desabilitado;
        const Rectangle ic{r.x + 6 * s, r.y + 3 * s, r.height - 6 * s, r.height - 6 * s};
        if (e.categoria == GlossaryCategory::Cronicas) {
            destaque = loreColor(e.lado);
            drawLoreIcon(e.lado, ic, tempo_);
        } else if (e.revelado && e.categoria == GlossaryCategory::Itens) {
            if (const ItemDef* d = data.itens.find(e.id)) {
                destaque = rarityColor(d->raridade);
                drawItemIcon(*d, ic, 1.0f);
            }
        } else if (e.revelado) {
            if (const MobDef* m = data.mobs.find(e.id)) {
                destaque = mobColor(m->tipo);
                drawMobIcon(*m, ic, 1.0f, tempo_);
            }
        } else {
            textCentered(fonts.negrito, "?", ic.x + ic.width * 0.5f, ic.y + 4 * s, 22 * s, cor::Desabilitado);
        }
        strokeChamfer(r, 6 * s, foco ? 2.0f * s : 1.0f * s, withAlpha(foco ? cor::Ciano : destaque, foco ? 1.0f : 0.5f));
        text(e.revelado ? fonts.negrito : fonts.texto, e.nome, Vector2{ic.x + ic.width + 10 * s, r.y + 10 * s}, 18 * s,
             e.revelado ? cor::Texto : cor::Desabilitado);
    }
    // Barra de rolagem.
    if (n > linhas) {
        const float h = l.lista.height * static_cast<float>(linhas) / static_cast<float>(n);
        const float y = l.lista.y + (l.lista.height - h) * static_cast<float>(topo_) / static_cast<float>(n - linhas);
        DrawRectangleRec(Rectangle{l.lista.x + l.lista.width - 4 * s, l.lista.y, 3 * s, l.lista.height}, withAlpha(cor::Painel, 0.9f));
        DrawRectangleRec(Rectangle{l.lista.x + l.lista.width - 4 * s, y, 3 * s, h}, cor::Violeta);
    }

    // Detalhe da entrada em foco.
    const Rectangle d = l.detalhe;
    fillChamfer(d, 14 * s, withAlpha(Color{8, 10, 24, 255}, 0.85f));
    strokeChamfer(d, 14 * s, 1.2f * s, withAlpha(cor::Violeta, 0.45f));
    if (sel_ >= 0 && sel_ < n) {
        const GlossaryEntry& e = lista[static_cast<size_t>(sel_)];
        const Rectangle ic{d.x + 24 * s, d.y + 24 * s, 150 * s, 150 * s};
        DrawRectangleRec(ic, withAlpha(Color{0, 0, 0, 255}, 0.35f));
        Color destaque = cor::Desabilitado;
        std::string sub;
        if (e.categoria == GlossaryCategory::Cronicas) {
            destaque = loreColor(e.lado);
            drawLoreIcon(e.lado, Rectangle{ic.x + 14 * s, ic.y + 14 * s, ic.width - 28 * s, ic.height - 28 * s}, tempo_);
            sub = e.subtitulo;
        } else if (!e.revelado) {
            textCentered(fonts.titulo, "?", ic.x + ic.width * 0.5f, ic.y + 30 * s, 90 * s, cor::Desabilitado);
        } else if (e.categoria == GlossaryCategory::Itens) {
            if (const ItemDef* it = data.itens.find(e.id)) {
                destaque = rarityColor(it->raridade);
                drawItemIcon(*it, Rectangle{ic.x + 14 * s, ic.y + 14 * s, ic.width - 28 * s, ic.height - 28 * s}, 1.0f);
                sub = std::string(itemTypeName(it->tipo)) + " · " + rarityName(it->raridade);
            }
        } else if (const MobDef* m = data.mobs.find(e.id)) {
            destaque = mobColor(m->tipo);
            drawMobIcon(*m, Rectangle{ic.x + 14 * s, ic.y + 14 * s, ic.width - 28 * s, ic.height - 28 * s}, 1.0f, tempo_);
            sub = std::string(mobTypeLabel(m->tipo)) + " · nível " + std::to_string(m->nivel);
        }
        strokeChamfer(ic, 8 * s, 1.5f * s, withAlpha(destaque, 0.8f));
        const float xt = ic.x + ic.width + 24 * s;
        const float larg = d.x + d.width - 24 * s - xt;
        glowText(fonts.titulo, e.nome, Vector2{xt, ic.y + 4 * s}, 34 * s, e.revelado ? destaque : cor::Desabilitado, 0.6f);
        float y = ic.y + 52 * s;
        if (!sub.empty()) {
            text(fonts.texto, sub, Vector2{xt, y}, 17 * s, cor::TextoFraco);
            y += 28 * s;
        }
        const std::string desc = e.revelado ? e.descricao
                                            : (cat_ == GlossaryCategory::Mobs ? "Derrote ou aviste este mob para revelar a entrada."
                                                                              : "Obtenha este item para revelar a entrada.");
        for (const std::string& ln : wrap(fonts.texto, desc, 17 * s, larg)) {
            text(fonts.texto, ln, Vector2{xt, y}, 17 * s, e.revelado ? cor::Texto : cor::TextoFraco);
            y += 22 * s;
        }
        y = std::max(y, ic.y + ic.height) + 24 * s;
        for (const auto& [rotulo, valor] : e.detalhes) {
            text(fonts.negrito, rotulo, Vector2{d.x + 24 * s, y}, 16 * s, cor::Violeta);
            float yy = y;
            for (const std::string& ln : wrap(fonts.texto, valor, 16 * s, d.width - 220 * s)) {
                text(fonts.texto, ln, Vector2{d.x + 190 * s, yy}, 16 * s, cor::Texto);
                yy += 21 * s;
            }
            y = std::max(y + 26 * s, yy + 5 * s);
        }
    }

    // Rodapé.
    float x = p.x + 30 * s;
    const float y = p.y + p.height - 44 * s;
    const char* pares[][2] = {{"Tab", "categorias"}, {"F", "buscar"}, {"G", "inventário"}, {"I/Esc", "fechar"}};
    for (const auto& par : pares) x += keyHint(fonts.texto, par[0], par[1], Vector2{x, y}, 16 * s, 1.0f) + 18 * s;
}

} // namespace warlock::fe::ui
