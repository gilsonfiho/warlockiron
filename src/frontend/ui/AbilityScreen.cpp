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
    case AbilityIcon::Fogo: {  // labareda
        const Vector2 f[8] = {p(0.1f, -1.0f), p(0.62f, -0.2f), p(0.66f, 0.42f), p(0.3f, 0.86f), p(-0.3f, 0.86f), p(-0.66f, 0.42f), p(-0.55f, -0.12f), p(-0.2f, 0.05f)};
        for (int i = 0; i < 8; ++i) linha(f[i], f[(i + 1) % 8]);
        DrawCircleV(p(0, 0.45f), r * 0.24f, col);
        break;
    }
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
    float cw = 0, gap = 0;         // colunas da árvore
    float yClasse = 0, yRaca = 0;  // títulos dos grupos
    std::vector<Rectangle> cartoes;  // classe e depois raça
    Rectangle detalhe{};
    Rectangle evoluir{};  // botão no detalhe
    std::vector<Rectangle> teclas;
    float colunaX(int c) const { return xLista + static_cast<float>(c) * (cw + gap); }
};

Layout layout(const AbilityScreen::Info& in, float anim) {
    const float s = uiScale();
    const float W = screenW();
    const float H = screenH();
    Layout l;
    const float w = std::min(W - 60 * s, 1400 * s);
    const float h = std::min(H - 40 * s, 836 * s);
    l.painel = Rectangle{W * 0.5f - w * 0.5f, H * 0.5f - h * 0.5f + (1.0f - easeOutCubic(anim)) * 30 * s, w, h};
    l.xLista = l.painel.x + 40 * s;
    l.wLista = (w - 80 * s) * 0.66f;
    l.gap = 22 * s;
    l.cw = (l.wLista - 2 * l.gap) / 3.0f;
    const float ch = 78 * s;
    const float passo = ch + 24 * s;
    l.yClasse = l.painel.y + 96 * s;
    const float y0 = l.yClasse + 28 * s;
    int linhas = 0;
    for (const AbilityScreen::Habilidade& x : in.daClasse) {
        l.cartoes.push_back(Rectangle{l.colunaX(x.coluna), y0 + static_cast<float>(x.linha) * passo, l.cw, ch});
        linhas = std::max(linhas, x.linha + 1);
    }
    l.yRaca = y0 + static_cast<float>(linhas) * passo + 2 * s;
    const float gr = 12 * s;
    const int nr = std::max(1, static_cast<int>(in.daRaca.size()));
    const float rw = (l.wLista - static_cast<float>(nr - 1) * gr) / static_cast<float>(nr);
    for (int i = 0; i < static_cast<int>(in.daRaca.size()); ++i) {
        l.cartoes.push_back(Rectangle{l.xLista + static_cast<float>(i) * (rw + gr), l.yRaca + 28 * s, rw, 70 * s});
    }
    const float xd = l.xLista + l.wLista + 28 * s;
    const float yTeclas = l.painel.y + h - 158 * s;
    l.detalhe = Rectangle{xd, l.painel.y + 96 * s, l.painel.x + w - 40 * s - xd, yTeclas - l.painel.y - 110 * s};
    l.evoluir = Rectangle{xd + 20 * s, l.detalhe.y + l.detalhe.height - 58 * s, l.detalhe.width - 40 * s, 42 * s};
    const float gt = 14 * s;
    const int n = std::max(1, in.teclas);
    const float tw = (w - 80 * s - static_cast<float>(n - 1) * gt) / static_cast<float>(n);
    for (int i = 0; i < n; ++i) {
        l.teclas.push_back(Rectangle{l.xLista + static_cast<float>(i) * (tw + gt), yTeclas + 28 * s, tw, 66 * s});
    }
    return l;
}

// O cartão mais próximo na direção pedida (setas); `de` se não houver.
int vizinho(const std::vector<Rectangle>& c, int de, int dx, int dy) {
    const Rectangle& a = c[static_cast<size_t>(de)];
    const float ax = a.x + a.width * 0.5f;
    const float ay = a.y + a.height * 0.5f;
    int melhor = de;
    float menor = 1e9f;
    for (int i = 0; i < static_cast<int>(c.size()); ++i) {
        const Rectangle& b = c[static_cast<size_t>(i)];
        const float x = b.x + b.width * 0.5f - ax;
        const float y = b.y + b.height * 0.5f - ay;
        const float frente = x * static_cast<float>(dx) + y * static_cast<float>(dy);
        const float lado = std::fabs(dx ? y : x);
        if (frente <= 1.0f || (dx && lado > a.height * 0.5f)) continue;
        const float custo = dx ? frente : frente * 4.0f + lado;
        if (custo < menor) {
            menor = custo;
            melhor = i;
        }
    }
    return melhor;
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
    evoluiu_ = 0.0f;
    devolver_ = 0.0f;
}

AbilityScreen::Pedido AbilityScreen::update(float dt, const Info& in, const UiSounds* sons) {
    Pedido out;
    tempo_ += dt;
    aviso_ = std::max(0.0f, aviso_ - dt * 1.5f);
    evoluiu_ = std::max(0.0f, evoluiu_ - dt * 1.8f);
    devolver_ = std::max(0.0f, devolver_ - dt);
    if (!aberto_) return out;
    anim_ = std::min(1.0f, anim_ + dt * 5.0f);
    const Layout l = layout(in, anim_);
    const int total = static_cast<int>(l.cartoes.size());
    const Vector2 mouse = GetMousePosition();
    const int antes = sel_;

    if (total > 0) {
        sel_ = std::clamp(sel_, 0, total - 1);
        const int dx = (IsKeyPressed(KEY_RIGHT) ? 1 : 0) - (IsKeyPressed(KEY_LEFT) ? 1 : 0);
        const int dy = (IsKeyPressed(KEY_DOWN) ? 1 : 0) - (IsKeyPressed(KEY_UP) ? 1 : 0);
        if (dx) sel_ = vizinho(l.cartoes, sel_, dx, 0);
        if (dy) sel_ = vizinho(l.cartoes, sel_, 0, dy);
    }
    const bool clique = IsMouseButtonPressed(MOUSE_BUTTON_LEFT);
    for (int i = 0; i < total; ++i) {
        if (clique && CheckCollisionPointRec(mouse, l.cartoes[static_cast<size_t>(i)])) sel_ = i;
    }
    sel_ = std::clamp(sel_, 0, std::max(0, total - 1));
    if (sel_ != antes) {
        evoluiu_ = 0.0f;
        if (sons) sons->hover();
    }

    focoTecla_ = -1;
    for (int i = 0; i < static_cast<int>(l.teclas.size()); ++i) {
        if (CheckCollisionPointRec(mouse, l.teclas[static_cast<size_t>(i)])) focoTecla_ = i;
    }
    int tecla = clique ? focoTecla_ : -1;
    for (int i = 0; i < in.teclas && i < 9; ++i) {
        if (IsKeyPressed(KEY_ONE + i) || IsKeyPressed(KEY_KP_1 + i)) tecla = i;
    }
    const Habilidade* h = item(in, sel_);
    // [arvore] evoluir a passiva escolhida e devolver os pontos
    const bool evoluir = IsKeyPressed(KEY_ENTER) || IsKeyPressed(KEY_KP_ENTER) || (clique && CheckCollisionPointRec(mouse, l.evoluir));
    if (h && h->graus > 0 && evoluir) {
        if (h->podeEvoluir) {
            evoluiu_ = 1.0f;
            if (sons) sons->confirm();
            return {Pedido::Tipo::Evoluir, h->id, -1};
        }
        aviso_ = 1.0f;
        if (sons) sons->back();
    }
    if (IsKeyPressed(KEY_R) && in.gastos > 0) {
        if (sons) sons->back();
        if (devolver_ > 0.0f) {
            devolver_ = 0.0f;
            return {Pedido::Tipo::Devolver, "", -1};
        }
        devolver_ = 4.0f;
    }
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
    text(fonts.titulo, "ÁRVORE DE HABILIDADES", Vector2{l.xLista, l.painel.y + 28 * s}, 42 * s, withAlpha(cor::Texto, a));

    if (!in.daClasse.empty()) {  // pontos, à direita do título
        const std::string t = in.pontos == 1 ? "1 ponto para evoluir" : std::to_string(in.pontos) + " pontos para evoluir";
        const float pulso = in.pontos > 0 ? 0.75f + 0.25f * std::sin(tempo_ * 4.0f) : 0.7f;
        const float tw = measure(fonts.negrito, t, 22 * s).x;
        text(fonts.negrito, t, Vector2{l.painel.x + l.painel.width - 40 * s - tw, l.painel.y + 44 * s}, 22 * s,
             withAlpha(in.pontos > 0 ? cor::Ambar : cor::TextoFraco, pulso * a));
    }

    const auto cabecalho = [&](const std::string& t, int coluna, Color c) {
        textCentered(fonts.negrito, t, l.colunaX(coluna) + l.cw * 0.5f, l.yClasse, 18 * s, withAlpha(c, a));
    };
    if (!in.daClasse.empty()) {
        cabecalho(in.classe, 1, cor::Ambar);
        for (int i = 0; i < 2 && i < static_cast<int>(in.ramos.size()); ++i) {
            Color c = cor::TextoFraco;
            for (const Habilidade& h : in.daClasse) {
                if (h.graus > 0 && h.coluna == i * 2) c = h.cor;
            }
            cabecalho(in.ramos[static_cast<size_t>(i)], i * 2, c);
        }
    }
    text(fonts.negrito, "DA RAÇA", Vector2{l.xLista, l.yRaca}, 17 * s, withAlpha(cor::TextoFraco, a));
    text(fonts.negrito, in.raca, Vector2{l.xLista + measure(fonts.negrito, "DA RAÇA", 17 * s).x + 10 * s, l.yRaca}, 17 * s,
         withAlpha(in.corRaca, a));

    // Ligações entre as passivas: acesas quando o requisito já foi cumprido.
    for (size_t i = 0; i < in.daClasse.size(); ++i) {
        const Habilidade& h = in.daClasse[i];
        const Rectangle& r = l.cartoes[i];
        for (int q : h.requer) {
            const Rectangle& b = l.cartoes[static_cast<size_t>(q)];
            const bool aceso = h.liberada || h.grau > 0;
            DrawLineEx(Vector2{b.x + b.width * 0.5f, b.y + b.height}, Vector2{r.x + r.width * 0.5f, r.y},
                       (aceso ? 3.5f : 2.0f) * s, withAlpha(aceso ? h.cor : cor::Desabilitado, (aceso ? 0.9f : 0.4f) * a));
        }
    }

    for (int i = 0; i < static_cast<int>(l.cartoes.size()); ++i) {
        const Habilidade& h = *item(in, i);
        const Rectangle r = l.cartoes[static_cast<size_t>(i)];
        const bool sel = i == sel_;
        const bool evolui = h.graus > 0;
        const bool viva = evolui ? h.grau > 0 : h.liberada;  // já faz efeito ou já pode ser usada
        const Color c = h.liberada ? h.cor : cor::Desabilitado;
        fillChamfer(r, 9 * s, withAlpha(sel    ? lerpColor(cor::Painel, h.cor, 0.22f)
                                        : viva ? lerpColor(cor::Painel, h.cor, 0.10f)
                                               : Color{16, 19, 42, 255}, 0.97f * a));
        strokeChamfer(r, 9 * s, (sel ? 2.4f : 1.2f) * s, withAlpha(c, (sel ? 1.0f : viva ? 0.7f : 0.4f) * a));
        if (sel && evoluiu_ > 0.0f) {
            const float k = (1.0f - evoluiu_) * 9 * s;
            strokeChamfer(Rectangle{r.x - k, r.y - k, r.width + 2 * k, r.height + 2 * k}, 9 * s, 3 * s, withAlpha(h.cor, evoluiu_ * a));
        }
        const float ri = std::min(17 * s, r.width * 0.09f);
        drawAbilityIcon(h.icone, Vector2{r.x + ri + 14 * s, r.y + r.height * 0.5f}, ri, withAlpha(c, (viva ? 1.0f : 0.6f) * a));
        const float xt = r.x + ri * 2 + 28 * s;
        const float wt = r.x + r.width - xt - (h.tecla >= 0 || h.podeEvoluir ? 42 : 10) * s;
        float tn = 19 * s;
        while (tn > 12 * s && measure(fonts.negrito, h.nome, tn).x > wt) tn -= 0.5f;
        text(fonts.negrito, h.nome, Vector2{xt, r.y + r.height * 0.5f - 23 * s}, tn, withAlpha(h.liberada ? cor::Texto : cor::TextoFraco, a));
        const float y2 = r.y + r.height * 0.5f + 4 * s;
        if (evolui && h.liberada) {  // um traço por grau
            const float lp = 17 * s;
            for (int g = 0; g < h.graus; ++g) {
                const Rectangle p{xt + static_cast<float>(g) * (lp + 4 * s), y2 + 5 * s, lp, 7 * s};
                DrawRectangleRec(p, g < h.grau ? withAlpha(h.cor, a) : withAlpha(cor::Desabilitado, 0.35f * a));
            }
            text(fonts.texto, std::to_string(h.grau) + "/" + std::to_string(h.graus),
                 Vector2{xt + static_cast<float>(h.graus) * (lp + 4 * s) + 4 * s, y2}, 15 * s, withAlpha(cor::TextoFraco, a));
        } else {
            const std::string sub = evolui       ? h.motivo
                                    : !h.liberada ? "Libera no nível " + std::to_string(h.nivel)
                                    : h.passiva   ? "Sempre ligada"
                                                  : "Nível " + std::to_string(h.nivel);
            float ts = 15 * s;
            while (ts > 11 * s && measure(fonts.texto, sub, ts).x > r.x + r.width - xt - 8 * s) ts -= 0.5f;
            text(fonts.texto, sub, Vector2{xt, y2}, ts, withAlpha(h.liberada ? cor::TextoFraco : cor::Ambar, a));
        }
        if (h.tecla >= 0) {
            const Rectangle k{r.x + r.width - 36 * s, r.y + r.height * 0.5f - 14 * s, 26 * s, 28 * s};
            fillChamfer(k, 5 * s, withAlpha(c, 0.9f * a));
            textCentered(fonts.negrito, std::to_string(h.tecla + 1), k.x + k.width * 0.5f, k.y + 4 * s, 20 * s, withAlpha(cor::Fundo, a));
        } else if (h.podeEvoluir) {
            const Vector2 m{r.x + r.width - 23 * s, r.y + r.height * 0.5f};
            const Color cm = withAlpha(cor::Ambar, (0.7f + 0.3f * std::sin(tempo_ * 4.0f)) * a);
            DrawRectangleRec(Rectangle{m.x - 9 * s, m.y - 2 * s, 18 * s, 4 * s}, cm);
            DrawRectangleRec(Rectangle{m.x - 2 * s, m.y - 9 * s, 4 * s, 18 * s}, cm);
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
        if (h->graus > 0) std::snprintf(buf, sizeof(buf), "Passiva  ·  grau %d de %d", h->grau, h->graus);
        else if (h->passiva) std::snprintf(buf, sizeof(buf), "Passiva");
        else std::snprintf(buf, sizeof(buf), "%.0f de energia  ·  recarga %.0f s", static_cast<double>(h->custo), static_cast<double>(h->recarga));
        text(fonts.texto, buf, Vector2{x + 72 * s, yn}, 17 * s, withAlpha(h->cor, a));
        y = std::max(y + 66 * s, yn + 34 * s);
        for (const std::string& t : wrap(fonts.texto, h->descricao, 18 * s, w)) {
            text(fonts.texto, t, Vector2{x, y}, 18 * s, withAlpha(cor::TextoFraco, a));
            y += 23 * s;
        }
        y += 12 * s;
        const auto lista = [&](const std::vector<std::string>& linhas, Color marca, Color letra) {
            for (const std::string& linha : linhas) {
                DrawRectangleRec(Rectangle{x, y + 8 * s, 6 * s, 6 * s}, withAlpha(marca, a));
                for (const std::string& t : wrap(fonts.texto, linha, 18 * s, w - 18 * s)) {
                    text(fonts.texto, t, Vector2{x + 18 * s, y}, 18 * s, withAlpha(letra, a));
                    y += 24 * s;
                }
            }
        };
        const auto titulo = [&](const char* t) {
            text(fonts.negrito, t, Vector2{x, y}, 15 * s, withAlpha(cor::TextoFraco, a));
            y += 23 * s;
        };
        if (h->graus > 0) {
            if (h->grau > 0) {
                titulo("AGORA");
                lista(h->linhas, h->cor, cor::Texto);
                y += 8 * s;
            }
            if (!h->proximo.empty()) {
                titulo(h->grau > 0 ? "PRÓXIMO GRAU" : "PRIMEIRO GRAU");
                lista(h->proximo, cor::Ambar, h->podeEvoluir ? cor::Texto : cor::TextoFraco);
            }
        } else {
            lista(h->linhas, h->cor, cor::Texto);
        }
        std::string pe;
        Color cp = cor::Ciano;
        if (h->graus > 0 && h->podeEvoluir) {
            const bool foco = CheckCollisionPointRec(GetMousePosition(), l.evoluir);
            drawButton(fonts, l.evoluir, "Evoluir por 1 ponto", foco ? 1.0f : 0.35f, true, cor::Ambar, a);
        } else if (h->graus > 0) {
            pe = h->motivo;
            cp = h->grau >= h->graus ? cor::Ok : cor::Ambar;
        } else if (!h->liberada) {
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
        text(fonts.titulo, std::to_string(i + 1), Vector2{r.x + 14 * s, r.y + 15 * s}, 34 * s, withAlpha(cor::Texto, (e ? 0.9f : 0.4f) * a));
        if (!e) {
            text(fonts.texto, "Vazia", Vector2{r.x + 52 * s, r.y + 23 * s}, 18 * s, withAlpha(cor::TextoFraco, 0.7f * a));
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
    if (devolver_ > 0.0f) {
        const std::string t = "Aperte R de novo para devolver " + std::to_string(in.gastos) + (in.gastos == 1 ? " ponto" : " pontos");
        text(fonts.negrito, t, Vector2{l.xLista, yd}, 18 * s, withAlpha(cor::Ambar, a));
        return;
    }
    const std::string faixa = "1-" + std::to_string(in.teclas);
    for (const auto& [t, acao] : std::vector<std::pair<std::string, std::string>>{
             {"Setas", "escolher"}, {"Enter", "evoluir"}, {faixa, "equipar"}, {"Del", "esvaziar tecla"},
             {"R", "devolver pontos"}, {"K", "fechar"}}) {
        x += keyHint(fonts.texto, t, acao, Vector2{x, yd}, 16 * s, a) + 22 * s;
    }
}

} // namespace warlock::fe::ui
