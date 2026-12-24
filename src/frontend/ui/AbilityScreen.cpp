#include "ui/AbilityScreen.hpp"

#include <algorithm>
#include <cmath>
#include <cstdio>

namespace warlock::fe::ui {

void drawAbilityIcon(AbilityIcon icone, Vector2 c, float r, Color col) {
    const float e = std::max(1.5f, r * 0.17f);  // espessura do traço
    const auto p = [&](float x, float y) { return Vector2{c.x + x * r, c.y + y * r}; };
    const auto linha = [&](Vector2 a, Vector2 b) {
        DrawLineEx(a, b, e, col);
        DrawCircleV(a, e * 0.5f, col);
        DrawCircleV(b, e * 0.5f, col);
    };
    switch (icone) {
    case AbilityIcon::Passiva: {
        const Vector2 lz[4] = {p(0, -0.85f), p(0.85f, 0), p(0, 0.85f), p(-0.85f, 0)};
        for (int i = 0; i < 4; ++i) linha(lz[i], lz[(i + 1) % 4]);
        DrawCircleV(c, r * 0.24f, col);
        break;
    }
    case AbilityIcon::Golpe:  // três cortes
        for (int i = -1; i <= 1; ++i) {
            const float d = static_cast<float>(i) * 0.5f;
            const float k = i == 0 ? 0.8f : 0.55f;
            linha(p(d + k * 0.6f, -k), p(d - k * 0.6f, k));
        }
        break;
    case AbilityIcon::Tiro:  // projétil com rastro
        linha(p(-0.85f, 0), p(0.8f, 0));
        linha(p(0.8f, 0), p(0.25f, -0.5f));
        linha(p(0.8f, 0), p(0.25f, 0.5f));
        linha(p(-0.75f, -0.42f), p(-0.2f, -0.42f));
        linha(p(-0.75f, 0.42f), p(-0.2f, 0.42f));
        break;
    case AbilityIcon::Area:  // explosão em volta
        DrawCircleV(c, r * 0.28f, col);
        for (int i = 0; i < 8; ++i) {
            const float a = static_cast<float>(i) * PI / 4.0f;
            const float k = i % 2 == 0 ? 0.95f : 0.72f;
            linha(p(std::cos(a) * 0.5f, std::sin(a) * 0.5f), p(std::cos(a) * k, std::sin(a) * k));
        }
        break;
    case AbilityIcon::Avanco:  // setas duplas para a frente
        for (float x : {-0.65f, 0.05f}) {
            linha(p(x, -0.65f), p(x + 0.6f, 0));
            linha(p(x + 0.6f, 0), p(x, 0.65f));
        }
        break;
    case AbilityIcon::Defesa: {  // escudo
        const Vector2 e6[6] = {p(0, -0.9f), p(0.72f, -0.6f), p(0.66f, 0.2f), p(0, 0.9f), p(-0.66f, 0.2f), p(-0.72f, -0.6f)};
        for (int i = 0; i < 6; ++i) linha(e6[i], e6[(i + 1) % 6]);
        linha(p(0, -0.45f), p(0, 0.4f));
        break;
    }
    case AbilityIcon::Bonus:  // setas para cima
        for (float y : {-0.05f, 0.6f}) {
            linha(p(-0.65f, y), p(0, y - 0.6f));
            linha(p(0, y - 0.6f), p(0.65f, y));
        }
        break;
    case AbilityIcon::Cura:
        DrawRectangleRec(Rectangle{c.x - r * 0.22f, c.y - r * 0.8f, r * 0.44f, r * 1.6f}, col);
        DrawRectangleRec(Rectangle{c.x - r * 0.8f, c.y - r * 0.22f, r * 1.6f, r * 0.44f}, col);
        break;
    case AbilityIcon::Marca:  // mira
        DrawRing(c, r * 0.55f, r * 0.55f + e, 0, 360, 32, col);
        DrawCircleV(c, e * 0.8f, col);
        linha(p(0, -0.95f), p(0, -0.4f));
        linha(p(0, 0.95f), p(0, 0.4f));
        linha(p(-0.95f, 0), p(-0.4f, 0));
        linha(p(0.95f, 0), p(0.4f, 0));
        break;
    }
}

namespace {

struct Layout {
    Rectangle painel;
    float xLista = 0, wLista = 0;
    float yClasse = 0, yRaca = 0;  // títulos dos grupos
    std::vector<Rectangle> cartoes;  // classe e depois raça
    Rectangle detalhe{};
    std::vector<Rectangle> teclas;
};

Layout layout(const AbilityScreen::Info& in, float anim) {
    const float s = uiScale();
    const float W = screenW();
    const float H = screenH();
    Layout l;
    const float w = std::min(W - 60 * s, 1240 * s);
    const float h = std::min(H - 60 * s, 760 * s);
    l.painel = Rectangle{W * 0.5f - w * 0.5f, H * 0.5f - h * 0.5f + (1.0f - easeOutCubic(anim)) * 30 * s, w, h};
    l.xLista = l.painel.x + 40 * s;
    l.wLista = w * 0.56f;
    const float gap = 14 * s;
    const float cw = (l.wLista - gap) * 0.5f;
    const float ch = 74 * s;
    float y = l.painel.y + 104 * s;
    const auto grupo = [&](size_t n) {
        for (size_t i = 0; i < n; ++i) {
            l.cartoes.push_back(Rectangle{l.xLista + static_cast<float>(i % 2) * (cw + gap),
                                          y + static_cast<float>(i / 2) * (ch + gap), cw, ch});
        }
        y += static_cast<float>((n + 1) / 2) * (ch + gap);
    };
    l.yClasse = y;
    y += 30 * s;
    grupo(in.daClasse.size());
    y += 12 * s;
    l.yRaca = y;
    y += 30 * s;
    grupo(in.daRaca.size());
    const float xd = l.xLista + l.wLista + 34 * s;
    const float yTeclas = l.painel.y + h - 178 * s;
    l.detalhe = Rectangle{xd, l.painel.y + 104 * s, l.painel.x + w - 40 * s - xd, yTeclas - l.painel.y - 124 * s};
    const int n = std::max(1, in.teclas);
    const float tw = (w - 80 * s - static_cast<float>(n - 1) * gap) / static_cast<float>(n);
    for (int i = 0; i < n; ++i) {
        l.teclas.push_back(Rectangle{l.xLista + static_cast<float>(i) * (tw + gap), yTeclas + 30 * s, tw, 76 * s});
    }
    return l;
}

const AbilityScreen::Habilidade* item(const AbilityScreen::Info& in, int i) {
    const int nc = static_cast<int>(in.daClasse.size());
    if (i < 0 || i >= nc + static_cast<int>(in.daRaca.size())) return nullptr;
    return i < nc ? &in.daClasse[static_cast<size_t>(i)] : &in.daRaca[static_cast<size_t>(i - nc)];
}

const AbilityScreen::Habilidade* naTecla(const AbilityScreen::Info& in, int tecla) {
    for (const auto* lista : {&in.daClasse, &in.daRaca}) {
        for (const AbilityScreen::Habilidade& h : *lista) {
            if (h.tecla == tecla) return &h;
        }
    }
    return nullptr;
}

} // namespace

void AbilityScreen::open() {
    aberto_ = true;
    anim_ = 0.0f;
    sel_ = 0;
    focoTecla_ = -1;
    aviso_ = 0.0f;
}

AbilityScreen::Pedido AbilityScreen::update(float dt, const Info& in, const UiSounds* sons) {
    Pedido out;
    tempo_ += dt;
    aviso_ = std::max(0.0f, aviso_ - dt * 1.5f);
    if (!aberto_) return out;
    anim_ = std::min(1.0f, anim_ + dt * 5.0f);
    const Layout l = layout(in, anim_);
    const int total = static_cast<int>(l.cartoes.size());
    const Vector2 mouse = GetMousePosition();
    const int antes = sel_;

    // Setas andam na grade: duas colunas dentro de cada grupo.
    if (total > 0) {
        int passo = 0;
        if (IsKeyPressed(KEY_RIGHT)) passo = 1;
        if (IsKeyPressed(KEY_LEFT)) passo = -1;
        if (passo) sel_ = (sel_ + passo + total) % total;
        const int dy = (IsKeyPressed(KEY_DOWN) ? 1 : 0) - (IsKeyPressed(KEY_UP) ? 1 : 0);
        if (dy) {  // o cartão mais próximo na mesma coluna, na linha seguinte
            const Rectangle& a = l.cartoes[static_cast<size_t>(std::clamp(sel_, 0, total - 1))];
            int melhor = -1;
            float dist = 1e9f;
            for (int i = 0; i < total; ++i) {
                const Rectangle& b = l.cartoes[static_cast<size_t>(i)];
                const float d = (b.y - a.y) * static_cast<float>(dy);
                if (d <= 1.0f) continue;
                const float custo = d * 4.0f + std::fabs(b.x - a.x);
                if (custo < dist) {
                    dist = custo;
                    melhor = i;
                }
            }
            if (melhor >= 0) sel_ = melhor;
        }
    }
    const bool clique = IsMouseButtonPressed(MOUSE_BUTTON_LEFT);
    for (int i = 0; i < total; ++i) {
        if (clique && CheckCollisionPointRec(mouse, l.cartoes[static_cast<size_t>(i)])) sel_ = i;
    }
    sel_ = std::clamp(sel_, 0, std::max(0, total - 1));
    if (sel_ != antes && sons) sons->hover();

    focoTecla_ = -1;
    for (int i = 0; i < static_cast<int>(l.teclas.size()); ++i) {
        if (CheckCollisionPointRec(mouse, l.teclas[static_cast<size_t>(i)])) focoTecla_ = i;
    }
    int tecla = clique ? focoTecla_ : -1;
    for (int i = 0; i < in.teclas && i < 9; ++i) {
        if (IsKeyPressed(KEY_ONE + i) || IsKeyPressed(KEY_KP_1 + i)) tecla = i;
    }
    const Habilidade* h = item(in, sel_);
    if (tecla >= 0 && h && h->tecla != tecla) {
        if (h->liberada && !h->passiva) {
            out = {Pedido::Tipo::Equipar, h->id, tecla};
            if (sons) sons->confirm();
        } else {
            aviso_ = 1.0f;
            if (sons) sons->back();
        }
    }
    int esvaziar = IsMouseButtonPressed(MOUSE_BUTTON_RIGHT) ? focoTecla_ : -1;
    if (IsKeyPressed(KEY_DELETE) && h) esvaziar = h->tecla;
    if (out.tipo == Pedido::Tipo::Nenhum && esvaziar >= 0 && naTecla(in, esvaziar)) {
        out = {Pedido::Tipo::Esvaziar, "", esvaziar};
        if (sons) sons->back();
    }
    return out;
}

void AbilityScreen::draw(const Fonts& fonts, const Info& in) const {
    if (!aberto_) return;
    const float s = uiScale();
    const float a = clamp01(anim_ * 1.5f);
    DrawRectangle(0, 0, GetScreenWidth(), GetScreenHeight(), withAlpha(cor::Fundo, 0.55f * a));
    const Layout l = layout(in, anim_);
    drawPanel(l.painel, cor::Ciano, 0.97f * a, 18.0f);
    text(fonts.titulo, "HABILIDADES", Vector2{l.xLista, l.painel.y + 32 * s}, 42 * s, withAlpha(cor::Texto, a));

    const auto cabecalho = [&](const char* rot, const std::string& nome, float y, Color c) {
        text(fonts.negrito, rot, Vector2{l.xLista, y}, 17 * s, withAlpha(cor::TextoFraco, a));
        text(fonts.negrito, nome, Vector2{l.xLista + measure(fonts.negrito, rot, 17 * s).x + 10 * s, y}, 17 * s, withAlpha(c, a));
    };
    if (!in.daClasse.empty()) cabecalho("DA CLASSE", in.classe, l.yClasse, cor::Ambar);
    cabecalho("DA RAÇA", in.raca, l.yRaca, in.corRaca);

    for (int i = 0; i < static_cast<int>(l.cartoes.size()); ++i) {
        const Habilidade& h = *item(in, i);
        const Rectangle r = l.cartoes[static_cast<size_t>(i)];
        const bool sel = i == sel_;
        const Color c = h.liberada ? h.cor : cor::Desabilitado;
        fillChamfer(r, 9 * s, withAlpha(sel ? lerpColor(cor::Painel, h.cor, 0.18f) : Color{16, 19, 42, 255}, 0.95f * a));
        strokeChamfer(r, 9 * s, (sel ? 2.4f : 1.2f) * s, withAlpha(c, (sel ? 1.0f : 0.45f) * a));
        const Vector2 ci{r.x + 38 * s, r.y + r.height * 0.5f};
        drawAbilityIcon(h.icone, ci, 19 * s, withAlpha(c, a));
        const float xt = r.x + 74 * s;
        const float wt = r.x + r.width - xt - (h.tecla >= 0 ? 42 : 10) * s;
        float tn = 20 * s;
        while (tn > 13 * s && measure(fonts.negrito, h.nome, tn).x > wt) tn -= 1.0f;
        text(fonts.negrito, h.nome, Vector2{xt, r.y + 14 * s}, tn, withAlpha(h.liberada ? cor::Texto : cor::TextoFraco, a));
        const std::string sub = !h.liberada ? "Libera no nível " + std::to_string(h.nivel)
                                : h.passiva ? "Passiva, sempre ligada"
                                            : "Nível " + std::to_string(h.nivel);
        text(fonts.texto, sub, Vector2{xt, r.y + 41 * s}, 16 * s, withAlpha(h.liberada ? cor::TextoFraco : cor::Ambar, a));
        if (h.tecla >= 0) {
            const Rectangle k{r.x + r.width - 38 * s, r.y + r.height * 0.5f - 14 * s, 26 * s, 28 * s};
            fillChamfer(k, 5 * s, withAlpha(c, 0.9f * a));
            textCentered(fonts.negrito, std::to_string(h.tecla + 1), k.x + k.width * 0.5f, k.y + 4 * s, 20 * s, withAlpha(cor::Fundo, a));
        }
    }

    // ---- Detalhe da habilidade escolhida ----
    const Habilidade* h = item(in, sel_);
    if (h) {
        const Rectangle d = l.detalhe;
        fillChamfer(d, 12 * s, withAlpha(Color{13, 16, 36, 255}, 0.95f * a));
        strokeChamfer(d, 12 * s, 1.2f * s, withAlpha(h->cor, 0.5f * a));
        const float x = d.x + 24 * s;
        const float w = d.width - 48 * s;
        float y = d.y + 24 * s;
        drawAbilityIcon(h->icone, Vector2{x + 26 * s, y + 26 * s}, 26 * s, withAlpha(h->cor, a));
        float yn = y;
        for (const std::string& t : wrap(fonts.negrito, h->nome, 25 * s, w - 72 * s)) {
            text(fonts.negrito, t, Vector2{x + 72 * s, yn}, 25 * s, withAlpha(cor::Texto, a));
            yn += 29 * s;
        }
        char buf[96];
        if (h->passiva) std::snprintf(buf, sizeof(buf), "Passiva");
        else std::snprintf(buf, sizeof(buf), "%.0f de energia  ·  recarga %.0f s", static_cast<double>(h->custo), static_cast<double>(h->recarga));
        text(fonts.texto, buf, Vector2{x + 72 * s, yn}, 17 * s, withAlpha(h->cor, a));
        y = std::max(y + 66 * s, yn + 34 * s);
        for (const std::string& t : wrap(fonts.texto, h->descricao, 18 * s, w)) {
            text(fonts.texto, t, Vector2{x, y}, 18 * s, withAlpha(cor::TextoFraco, a));
            y += 23 * s;
        }
        y += 12 * s;
        for (const std::string& linha : h->linhas) {
            DrawRectangleRec(Rectangle{x, y + 8 * s, 6 * s, 6 * s}, withAlpha(h->cor, a));
            for (const std::string& t : wrap(fonts.texto, linha, 18 * s, w - 18 * s)) {
                text(fonts.texto, t, Vector2{x + 18 * s, y}, 18 * s, withAlpha(cor::Texto, a));
                y += 24 * s;
            }
        }
        std::string pe;
        Color cp = cor::Ciano;
        if (!h->liberada) {
            pe = "Libera no nível " + std::to_string(h->nivel);
            cp = cor::Ambar;
        } else if (h->passiva) {
            pe = "Sempre ligada: não ocupa tecla";
        } else if (h->tecla >= 0) {
            pe = "Equipada na tecla " + std::to_string(h->tecla + 1);
        } else {
            pe = "Aperte 1 a " + std::to_string(in.teclas) + " ou clique numa tecla para equipar";
        }
        text(fonts.negrito, pe, Vector2{x, d.y + d.height - 32 * s}, 16 * s,
             withAlpha(lerpColor(cp, cor::Erro, clamp01(aviso_ * 1.5f)), a));
    }

    // ---- Teclas ----
    text(fonts.negrito, "TECLAS", Vector2{l.xLista, l.teclas.front().y - 26 * s}, 17 * s, withAlpha(cor::TextoFraco, a));
    const bool pode = h && h->liberada && !h->passiva;
    for (int i = 0; i < static_cast<int>(l.teclas.size()); ++i) {
        const Rectangle r = l.teclas[static_cast<size_t>(i)];
        const Habilidade* e = naTecla(in, i);
        const Color c = !e ? cor::TextoFraco : e->liberada ? e->cor : cor::Desabilitado;
        const bool foco = i == focoTecla_ && pode;
        fillChamfer(r, 9 * s, withAlpha(e ? lerpColor(cor::Painel, c, 0.12f) : cor::Painel, 0.95f * a));
        strokeChamfer(r, 9 * s, (foco ? 2.6f : 1.4f) * s, withAlpha(foco ? cor::Ciano : c, (e || foco ? 0.9f : 0.35f) * a));
        text(fonts.titulo, std::to_string(i + 1), Vector2{r.x + 14 * s, r.y + 20 * s}, 34 * s, withAlpha(cor::Texto, (e ? 0.9f : 0.4f) * a));
        if (!e) {
            text(fonts.texto, "Vazia", Vector2{r.x + 52 * s, r.y + 28 * s}, 18 * s, withAlpha(cor::TextoFraco, 0.7f * a));
            continue;
        }
        drawAbilityIcon(e->icone, Vector2{r.x + 68 * s, r.y + r.height * 0.5f}, 17 * s, withAlpha(c, a));
        const std::vector<std::string> nome = wrap(fonts.negrito, e->nome, 18 * s, r.width - 108 * s);
        const size_t n = std::min<size_t>(2, nome.size());
        float yy = r.y + r.height * 0.5f - static_cast<float>(n) * 10.5f * s;
        for (size_t k = 0; k < n; ++k, yy += 21 * s) {
            text(fonts.negrito, nome[k], Vector2{r.x + 98 * s, yy}, 18 * s, withAlpha(e->liberada ? cor::Texto : cor::TextoFraco, a));
        }
    }
    float x = l.xLista;
    const float yd = l.painel.y + l.painel.height - 42 * s;
    const std::string faixa = "1-" + std::to_string(in.teclas);
    for (const auto& [t, acao] : std::vector<std::pair<std::string, std::string>>{
             {"Setas", "escolher"}, {faixa, "equipar"}, {"Del", "esvaziar tecla"}, {"K", "fechar"}}) {
        x += keyHint(fonts.texto, t, acao, Vector2{x, yd}, 16 * s, a) + 22 * s;
    }
}

} // namespace warlock::fe::ui
