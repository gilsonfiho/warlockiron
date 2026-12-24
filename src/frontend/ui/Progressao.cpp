#include "ui/Progressao.hpp"

#include <algorithm>
#include <cmath>
#include <cstdio>

namespace warlock::fe::ui {

namespace {

constexpr float kToastDur = 2.8f;
constexpr float kBannerDur = 5.0f;
const Color kXp{170, 110, 255, 255};     // violeta arcano
const Color kXp2{255, 70, 200, 255};     // magenta

// "12345" -> "12.345"
std::string milhar(long long v) {
    std::string s = std::to_string(v < 0 ? -v : v);
    for (int i = static_cast<int>(s.size()) - 3; i > 0; i -= 3) s.insert(static_cast<size_t>(i), ".");
    return v < 0 ? "-" + s : s;
}

void losango(Vector2 c, float r, Color col) {
    const Vector2 p[4] = {{c.x, c.y - r}, {c.x + r, c.y}, {c.x, c.y + r}, {c.x - r, c.y}};
    fillConvex(p, 4, col);
}

void losangoLinha(Vector2 c, float r, float esp, Color col) {
    const Vector2 p[5] = {{c.x, c.y - r}, {c.x + r, c.y}, {c.x, c.y + r}, {c.x - r, c.y}, {c.x, c.y - r}};
    for (int i = 0; i < 4; ++i) DrawLineEx(p[i], p[i + 1], esp, col);
}

// Barra de XP com gradiente, marcas a cada 10% e brilho correndo.
void barraXp(Rectangle r, float frac, float tempo, float alpha) {
    const float s = uiScale();
    const float k = std::min(r.height * 0.5f, 6 * s);
    fillChamfer(r, k, withAlpha(Color{16, 14, 40, 255}, 0.92f * alpha));
    if (frac > 0.001f) {
        const Rectangle f{r.x, r.y, std::max(k * 2.0f, r.width * clamp01(frac)), r.height};
        fillChamfer(f, k, withAlpha(kXp, alpha));
        DrawRectangleGradientH(static_cast<int>(f.x + k), static_cast<int>(f.y), static_cast<int>(std::max(0.0f, f.width - 2 * k)),
                               static_cast<int>(f.height), withAlpha(kXp, 0.0f), withAlpha(kXp2, 0.8f * alpha));
        DrawRectangleRec(Rectangle{f.x + k, f.y + 1.5f * s, std::max(0.0f, f.width - 2 * k), 2 * s}, withAlpha(WHITE, 0.35f * alpha));
        // Faísca que percorre a parte cheia.
        const float px = f.x + std::fmod(tempo * 0.35f, 1.0f) * f.width;
        DrawRectangleGradientH(static_cast<int>(px - 40 * s), static_cast<int>(f.y), static_cast<int>(40 * s), static_cast<int>(f.height),
                               withAlpha(WHITE, 0.0f), withAlpha(WHITE, 0.25f * alpha));
    }
    for (int i = 1; i < 10; ++i) {
        DrawRectangleRec(Rectangle{r.x + r.width * static_cast<float>(i) / 10.0f, r.y + r.height * 0.45f, 1.0f, r.height * 0.55f},
                         withAlpha(cor::Fundo, 0.75f * alpha));
    }
    strokeChamfer(r, k, 1.0f, withAlpha(kXp, 0.7f * alpha));
}

const char* nomeAtributoCurto(int i) {
    static const char* n[] = {"1", "2", "3", "4", "5", "6"};
    return n[std::clamp(i, 0, 5)];
}

Color corAtributo(const std::string& id) {
    if (id == "forca") return Color{255, 96, 96, 255};
    if (id == "agilidade") return Color{90, 255, 170, 255};
    if (id == "intelecto") return Color{120, 170, 255, 255};
    if (id == "vigor") return Color{255, 170, 80, 255};
    if (id == "tecnologia") return cor::Ciano;
    return kXp;  // magia
}

} // namespace

// ---------------------------------------------------------------------------
// XpHud
// ---------------------------------------------------------------------------
void XpHud::reset() {
    toasts_.clear();
    vista_ = -1.0f;
    nivelVisto_ = -1;
    banner_ = -1.0f;
}

void XpHud::notifyXp(long long xp, const std::string& motivo) {
    if (xp <= 0) return;
    toasts_.push_back(Toast{"+" + milhar(xp) + " XP" + (motivo.empty() ? "" : "  ·  " + motivo), 0.0f});
    while (toasts_.size() > 4) toasts_.pop_front();
}

void XpHud::notifyLevelUp(const LevelUp& l) {
    ultimo_ = l;
    banner_ = 0.0f;
}

void XpHud::update(float dt, const Info& in) {
    tempo_ += dt;
    for (Toast& t : toasts_) t.t += dt;
    while (!toasts_.empty() && toasts_.front().t > kToastDur) toasts_.pop_front();
    if (banner_ >= 0.0f) {
        banner_ += dt;
        if (banner_ > kBannerDur) banner_ = -1.0f;
    }
    const float alvo = in.xpProximo > 0 ? static_cast<float>(in.xp) / static_cast<float>(in.xpProximo) : 1.0f;
    if (vista_ < 0.0f || nivelVisto_ < 0) {
        vista_ = alvo;
    } else if (in.nivel != nivelVisto_) {
        vista_ = 0.0f;  // subiu: a barra recomeça do zero e enche até o novo valor
    } else {
        vista_ = approach(vista_, alvo, 6.0f, dt);
    }
    nivelVisto_ = in.nivel;
}

void XpHud::draw(const Fonts& fonts, const Info& in) const {
    const float s = uiScale();
    const float W = screenW();
    const float H = screenH();

    // Barra no rodapé, centralizada, com o selo do nível à esquerda.
    const float largura = std::min(W * 0.46f, 760 * s);
    const Rectangle r{W * 0.5f - largura * 0.5f + 26 * s, H - 30 * s, largura, 11 * s};
    DrawRectangleGradientV(static_cast<int>(r.x - 80 * s), static_cast<int>(r.y - 30 * s), static_cast<int>(r.width + 160 * s),
                           static_cast<int>(64 * s), withAlpha(cor::Fundo, 0.0f), withAlpha(cor::Fundo, 0.55f));
    barraXp(r, vista_ < 0 ? 0.0f : vista_, tempo_, 1.0f);

    const Vector2 c{r.x - 30 * s, r.y + r.height * 0.5f - 2 * s};
    const bool max = in.xpProximo <= 0;
    const float pulso = banner_ >= 0.0f ? 0.5f + 0.5f * std::sin(tempo_ * 10.0f) : 0.0f;
    losango(c, 24 * s, withAlpha(cor::Painel, 0.95f));
    losangoLinha(c, 24 * s, 2.0f * s, lerpColor(max ? cor::Ambar : kXp, WHITE, pulso * 0.5f));
    losangoLinha(c, 19 * s, 1.0f, withAlpha(max ? cor::Ambar : kXp, 0.45f));
    const std::string nv = std::to_string(in.nivel);
    const float tn = (nv.size() > 1 ? 21 : 24) * s;
    textCentered(fonts.negrito, nv, c.x, c.y - tn * 0.5f, tn, cor::Texto);
    text(fonts.negrito, "NV", Vector2{c.x - 8 * s, c.y - 36 * s}, 12 * s, withAlpha(kXp, 0.9f));

    char buf[64];
    if (max) {
        std::snprintf(buf, sizeof(buf), "NÍVEL MÁXIMO");
    } else {
        std::snprintf(buf, sizeof(buf), "%s / %s XP", milhar(in.xp).c_str(), milhar(in.xpProximo).c_str());
    }
    const float t = 15 * s;
    const Vector2 m = measure(fonts.negrito, buf, t);
    text(fonts.negrito, buf, Vector2{r.x + r.width - m.x, r.y - t - 5 * s}, t, max ? cor::Ambar : cor::Texto);
    if (!max) {
        std::snprintf(buf, sizeof(buf), "%.0f%%", static_cast<double>(clamp01(vista_) * 100.0f));
        text(fonts.texto, buf, Vector2{r.x, r.y - t - 5 * s}, t, withAlpha(kXp, 0.9f));
    }

    // Pontos de atributo para distribuir.
    float xPontos = r.x + r.width + 18 * s;
    if (in.pontosLivres > 0) {
        std::snprintf(buf, sizeof(buf), "+%d %s", in.pontosLivres, in.pontosLivres == 1 ? "ponto" : "pontos");
        const float a = 0.65f + 0.35f * std::sin(tempo_ * 4.0f);
        xPontos += keyHint(fonts.texto, "C", buf, Vector2{xPontos, r.y - 5 * s}, 16 * s, a) + 16 * s;
    }
    if (in.pontosHabilidade > 0) {  // [arvore]
        const float a = 0.65f + 0.35f * std::sin(tempo_ * 4.0f);
        std::snprintf(buf, sizeof(buf), "+%d de habilidade", in.pontosHabilidade);
        keyHint(fonts.texto, "K", buf, Vector2{xPontos, r.y - 5 * s}, 16 * s, a);
    }

    // Avisos de XP subindo acima da barra.
    float y = r.y - 118 * s;  // acima da ajuda de controles
    for (auto it = toasts_.rbegin(); it != toasts_.rend(); ++it) {
        const float k = it->t / kToastDur;
        const float a = clamp01(it->t * 6.0f) * clamp01((1.0f - k) * 3.0f);
        const float ts = 19 * s;
        const Vector2 mt = measure(fonts.negrito, it->texto, ts);
        const float yy = y - easeOutCubic(clamp01(it->t * 2.0f)) * 10 * s;
        glowText(fonts.negrito, it->texto, Vector2{W * 0.5f - mt.x * 0.5f, yy}, ts, withAlpha(cor::Ambar, a), 0.6f * a);
        y -= 28 * s;
    }

    // Aviso de subida de nível.
    if (banner_ >= 0.0f) {
        const float e = banner_;
        const float a = clamp01(e * 3.0f) * clamp01((kBannerDur - e) * 1.5f);
        const float cy = H * 0.40f;  // abaixo do aviso de distrito
        const float cx = W * 0.5f;
        // Faixa escura e linhas de luz que se abrem.
        const float abre = easeOutCubic(clamp01(e * 1.6f));
        DrawRectangleGradientH(static_cast<int>(cx - 520 * s * abre), static_cast<int>(cy - 70 * s), static_cast<int>(520 * s * abre),
                               static_cast<int>(170 * s), withAlpha(cor::Fundo, 0.0f), withAlpha(cor::Fundo, 0.7f * a));
        DrawRectangleGradientH(static_cast<int>(cx), static_cast<int>(cy - 70 * s), static_cast<int>(520 * s * abre),
                               static_cast<int>(170 * s), withAlpha(cor::Fundo, 0.7f * a), withAlpha(cor::Fundo, 0.0f));
        for (int lado = -1; lado <= 1; lado += 2) {
            const float x0 = cx + static_cast<float>(lado) * 90 * s;
            const float comp = 430 * s * abre;
            const float xa = lado < 0 ? x0 - comp : x0;
            DrawRectangleGradientH(static_cast<int>(xa), static_cast<int>(cy - 46 * s), static_cast<int>(comp), static_cast<int>(2 * s),
                                   lado < 0 ? withAlpha(cor::Ambar, 0.0f) : withAlpha(cor::Ambar, 0.9f * a),
                                   lado < 0 ? withAlpha(cor::Ambar, 0.9f * a) : withAlpha(cor::Ambar, 0.0f));
            DrawRectangleGradientH(static_cast<int>(xa), static_cast<int>(cy + 62 * s), static_cast<int>(comp), static_cast<int>(1 * s),
                                   lado < 0 ? withAlpha(kXp, 0.0f) : withAlpha(kXp, 0.8f * a),
                                   lado < 0 ? withAlpha(kXp, 0.8f * a) : withAlpha(kXp, 0.0f));
        }
        // Losango que explode atrás do número.
        const float onda = clamp01(e / 1.2f);
        losangoLinha(Vector2{cx, cy + 8 * s}, (40 + 160 * easeOutCubic(onda)) * s, 2.5f * s, withAlpha(cor::Ambar, (1.0f - onda) * a));
        losangoLinha(Vector2{cx, cy + 8 * s}, (30 + 90 * easeOutCubic(onda)) * s, 1.5f * s, withAlpha(kXp, (1.0f - onda) * 0.8f * a));

        textCentered(fonts.negrito, "SUBIU DE NÍVEL", cx, cy - 66 * s, 18 * s, withAlpha(cor::Ambar, a));
        const std::string titulo = "NÍVEL " + std::to_string(ultimo_.nivel);
        const float tt = 76 * s * (1.0f + 0.25f * (1.0f - easeOutCubic(clamp01(e * 2.5f))));
        const Vector2 mt = measure(fonts.titulo, titulo, tt);
        glowText(fonts.titulo, titulo, Vector2{cx - mt.x * 0.5f, cy + 8 * s - tt * 0.5f}, tt, withAlpha(cor::Ambar, a), a);

        std::string linha;
        char b[96];
        if (ultimo_.vida > 0) {
            std::snprintf(b, sizeof(b), "+%.0f vida   ", static_cast<double>(ultimo_.vida));
            linha += b;
        }
        if (ultimo_.energia > 0) {
            std::snprintf(b, sizeof(b), "+%.0f energia   ", static_cast<double>(ultimo_.energia));
            linha += b;
        }
        if (ultimo_.pontos > 0) {
            std::snprintf(b, sizeof(b), "+%d %s de atributo [C]", ultimo_.pontos, ultimo_.pontos == 1 ? "ponto" : "pontos");
            linha += b;
        }
        if (ultimo_.pontosHabilidade > 0) {  // [arvore]
            std::snprintf(b, sizeof(b), "%s+%d de habilidade [K]", ultimo_.pontos > 0 ? "   " : "", ultimo_.pontosHabilidade);
            linha += b;
        }
        textCentered(fonts.texto, linha, cx, cy + 72 * s, 20 * s, withAlpha(cor::Texto, a));
        float yy = cy + 100 * s;
        for (const std::string& d : ultimo_.desbloqueios) {
            textCentered(fonts.negrito, "Desbloqueado: " + d, cx, yy, 20 * s, withAlpha(cor::Ciano, a));
            yy += 26 * s;
        }
    }
}

// ---------------------------------------------------------------------------
// CharacterSheet
// ---------------------------------------------------------------------------
namespace {

struct SheetLayout {
    Rectangle painel;
    Rectangle col1, col2;
    float linha0;   // y da primeira linha de atributo
    float alturaLinha;
};

SheetLayout layoutFicha(float anim) {
    const float s = uiScale();
    const float W = screenW();
    const float H = screenH();
    SheetLayout l;
    const float w = std::min(W - 80 * s, 1120 * s);
    const float h = std::min(H - 80 * s, 660 * s);
    l.painel = Rectangle{W * 0.5f - w * 0.5f, H * 0.5f - h * 0.5f + (1.0f - easeOutCubic(anim)) * 30 * s, w, h};
    l.col1 = Rectangle{l.painel.x + 40 * s, l.painel.y + 40 * s, w * 0.38f, h - 80 * s};
    l.col2 = Rectangle{l.col1.x + l.col1.width + 50 * s, l.painel.y + 40 * s, w - l.col1.width - 130 * s, h - 80 * s};
    l.linha0 = l.col2.y + 56 * s;
    l.alturaLinha = 52 * s;
    return l;
}

Rectangle botaoMais(const SheetLayout& l, int i) {
    const float s = uiScale();
    return Rectangle{l.col2.x + l.col2.width - 36 * s, l.linha0 + static_cast<float>(i) * l.alturaLinha + 2 * s, 34 * s, 30 * s};
}

} // namespace

void CharacterSheet::open() {
    aberto_ = true;
    anim_ = 0.0f;
    foco_ = -1;
}

std::string CharacterSheet::update(float dt, const Info& in, const UiSounds* sons) {
    tempo_ += dt;
    for (float& p : pulso_) p = std::max(0.0f, p - dt * 1.8f);
    if (!aberto_) return "";
    anim_ = std::min(1.0f, anim_ + dt * 5.0f);
    const SheetLayout l = layoutFicha(anim_);
    const Vector2 mouse = GetMousePosition();
    int foco = -1;
    std::string escolhido;
    const int n = static_cast<int>(std::min<size_t>(in.atributos.size(), 6));
    for (int i = 0; i < n; ++i) {
        const Rectangle b = botaoMais(l, i);
        if (CheckCollisionPointRec(mouse, b)) foco = i;
        const bool tecla = IsKeyPressed(KEY_ONE + i) || IsKeyPressed(KEY_KP_1 + i);
        const bool clique = foco == i && IsMouseButtonPressed(MOUSE_BUTTON_LEFT);
        if ((tecla || clique) && in.pontosLivres > 0 && escolhido.empty()) {
            escolhido = in.atributos[static_cast<size_t>(i)].id;
            pulso_[static_cast<size_t>(i)] = 1.0f;
            if (sons) sons->confirm();
        }
    }
    if (foco != foco_ && foco >= 0 && in.pontosLivres > 0 && sons) sons->hover();
    foco_ = foco;
    return escolhido;
}

void CharacterSheet::draw(const Fonts& fonts, const Info& in) const {
    if (!aberto_) return;
    const float s = uiScale();
    const float a = clamp01(anim_ * 1.5f);
    DrawRectangle(0, 0, GetScreenWidth(), GetScreenHeight(), withAlpha(cor::Fundo, 0.55f * a));
    const SheetLayout l = layoutFicha(anim_);
    drawPanel(l.painel, kXp, 0.97f * a, 18.0f);

    // ---- Coluna 1: identidade, nível, XP e ficha ----
    float y = l.col1.y;
    text(fonts.negrito, "PERSONAGEM", Vector2{l.col1.x, y}, 16 * s, withAlpha(kXp, a));
    y += 26 * s;
    text(fonts.titulo, in.nome, Vector2{l.col1.x, y}, 44 * s, withAlpha(cor::Texto, a));
    y += 54 * s;
    losango(Vector2{l.col1.x + 8 * s, y + 11 * s}, 8 * s, withAlpha(in.corRaca, a));
    text(fonts.negrito, in.raca, Vector2{l.col1.x + 24 * s, y}, 22 * s, withAlpha(in.corRaca, a));
    if (!in.faccao.empty()) {
        const float wr = measure(fonts.negrito, in.raca, 22 * s).x;
        text(fonts.texto, "·  " + in.faccao, Vector2{l.col1.x + 36 * s + wr, y + 2 * s}, 20 * s, withAlpha(cor::TextoFraco, a));
    }
    y += 52 * s;

    // Selo do nível.
    const Vector2 c{l.col1.x + 52 * s, y + 52 * s};
    const bool max = in.xpProximo <= 0;
    losango(c, 52 * s, withAlpha(cor::Painel, a));
    losangoLinha(c, 52 * s, 2.5f * s, withAlpha(max ? cor::Ambar : kXp, a));
    losangoLinha(c, 44 * s, 1.0f, withAlpha(max ? cor::Ambar : kXp, 0.5f * a));
    const std::string nv = std::to_string(in.nivel);
    textCentered(fonts.titulo, nv, c.x, c.y - 26 * s, 52 * s, withAlpha(cor::Texto, a));
    char buf[96];
    text(fonts.negrito, "NÍVEL", Vector2{c.x + 72 * s, y + 18 * s}, 18 * s, withAlpha(kXp, a));
    std::snprintf(buf, sizeof(buf), "%d de %d", in.nivel, in.nivelMax);
    text(fonts.negrito, buf, Vector2{c.x + 72 * s, y + 40 * s}, 30 * s, withAlpha(cor::Texto, a));
    std::snprintf(buf, sizeof(buf), "XP total: %s", milhar(in.xpTotal).c_str());
    text(fonts.texto, buf, Vector2{c.x + 72 * s, y + 76 * s}, 18 * s, withAlpha(cor::TextoFraco, a));
    y += 126 * s;

    const Rectangle bx{l.col1.x, y + 24 * s, l.col1.width, 14 * s};
    barraXp(bx, max ? 1.0f : static_cast<float>(in.xp) / static_cast<float>(std::max<long long>(1, in.xpProximo)), tempo_, a);
    if (max) {
        std::snprintf(buf, sizeof(buf), "Nível máximo");
    } else {
        std::snprintf(buf, sizeof(buf), "%s / %s XP  ·  faltam %s", milhar(in.xp).c_str(), milhar(in.xpProximo).c_str(),
                      milhar(in.xpProximo - in.xp).c_str());
    }
    text(fonts.negrito, buf, Vector2{bx.x, y}, 17 * s, withAlpha(max ? cor::Ambar : cor::Texto, a));
    y += 66 * s;

    auto stat = [&](const char* rot, const std::string& val, Color col) {
        text(fonts.texto, rot, Vector2{l.col1.x, y}, 20 * s, withAlpha(cor::TextoFraco, a));
        const Vector2 m = measure(fonts.negrito, val, 20 * s);
        text(fonts.negrito, val, Vector2{l.col1.x + l.col1.width - m.x, y}, 20 * s, withAlpha(col, a));
        DrawRectangleRec(Rectangle{l.col1.x, y + 27 * s, l.col1.width, 1}, withAlpha(cor::TextoFraco, 0.18f * a));
        y += 36 * s;
    };
    std::snprintf(buf, sizeof(buf), "%.0f", static_cast<double>(in.vidaMax));
    stat("Vida máxima", buf, cor::Vida);
    std::snprintf(buf, sizeof(buf), "%.0f", static_cast<double>(in.energiaMax));
    stat("Energia máxima", buf, cor::Energia);
    std::snprintf(buf, sizeof(buf), "%.1f m/s", static_cast<double>(in.velocidade));
    stat("Velocidade", buf, cor::Texto);

    // ---- Coluna 2: atributos ----
    text(fonts.negrito, "ATRIBUTOS", Vector2{l.col2.x, l.col2.y}, 16 * s, withAlpha(kXp, a));
    if (in.pontosLivres > 0) {
        std::snprintf(buf, sizeof(buf), "%d %s para distribuir", in.pontosLivres, in.pontosLivres == 1 ? "ponto" : "pontos");
        const float p = 0.7f + 0.3f * std::sin(tempo_ * 4.0f);
        const Vector2 m = measure(fonts.negrito, buf, 18 * s);
        text(fonts.negrito, buf, Vector2{l.col2.x + l.col2.width - m.x, l.col2.y - 2 * s}, 18 * s, withAlpha(cor::Ambar, a * p));
    }
    const int n = static_cast<int>(std::min<size_t>(in.atributos.size(), 6));
    for (int i = 0; i < n; ++i) {
        const Atributo& at = in.atributos[static_cast<size_t>(i)];
        const float ly = l.linha0 + static_cast<float>(i) * l.alturaLinha;
        const Color ca = corAtributo(at.id);
        const float pul = pulso_[static_cast<size_t>(i)];
        if (pul > 0.0f) DrawRectangleRec(Rectangle{l.col2.x - 8 * s, ly - 6 * s, l.col2.width + 8 * s, l.alturaLinha - 6 * s}, withAlpha(ca, 0.18f * pul * a));
        keyHint(fonts.texto, nomeAtributoCurto(i), "", Vector2{l.col2.x, ly + 4 * s}, 16 * s, (in.pontosLivres > 0 ? 0.9f : 0.35f) * a);
        text(fonts.negrito, at.nome, Vector2{l.col2.x + 34 * s, ly}, 22 * s, withAlpha(cor::Texto, a));
        const int total = at.base + at.racial + at.gastos;
        const Rectangle br{l.col2.x + 190 * s, ly + 6 * s, l.col2.width - 360 * s, 14 * s};
        segmentedBar(br, static_cast<float>(total), std::max(20.0f, static_cast<float>(total)), 20, ca, a);
        std::snprintf(buf, sizeof(buf), "%d", total);
        text(fonts.negrito, buf, Vector2{br.x + br.width + 14 * s, ly - 2 * s}, 26 * s, withAlpha(lerpColor(cor::Texto, ca, pul), a));
        std::string det;
        if (at.racial > 0) det += "+" + std::to_string(at.racial) + " raça ";
        if (at.gastos > 0) det += "+" + std::to_string(at.gastos) + " pontos";
        if (!det.empty()) text(fonts.texto, det, Vector2{br.x, ly + 24 * s}, 15 * s, withAlpha(cor::TextoFraco, a));
        // Botão "+".
        const Rectangle b = botaoMais(l, i);
        const bool ativo = in.pontosLivres > 0;
        const bool foco = foco_ == i && ativo;
        fillChamfer(b, 6 * s, withAlpha(ativo ? (foco ? ca : cor::Painel) : cor::Painel, (foco ? 0.55f : 0.9f) * a));
        strokeChamfer(b, 6 * s, 1.4f * s, withAlpha(ativo ? ca : cor::Desabilitado, a));
        textCentered(fonts.negrito, "+", b.x + b.width * 0.5f, b.y + 1 * s, 26 * s, withAlpha(ativo ? cor::Texto : cor::Desabilitado, a));
    }

    // ---- Desbloqueios ----
    float dy = l.linha0 + 6.0f * l.alturaLinha + 18 * s;
    text(fonts.negrito, "PROGRESSÃO", Vector2{l.col2.x, dy}, 16 * s, withAlpha(kXp, a));
    dy += 30 * s;
    float dx = l.col2.x;
    for (const Desbloqueio& d : in.desbloqueios) {
        std::snprintf(buf, sizeof(buf), "Nv %d", d.nivel);
        const float w = std::max(measure(fonts.negrito, d.nome, 17 * s).x, measure(fonts.texto, buf, 15 * s).x) + 26 * s;
        if (dx + w > l.col2.x + l.col2.width) break;
        const Rectangle cr{dx, dy, w, 54 * s};
        const Color cc = d.liberado ? cor::Ciano : cor::Desabilitado;
        fillChamfer(cr, 8 * s, withAlpha(cor::Painel, 0.9f * a));
        strokeChamfer(cr, 8 * s, 1.2f * s, withAlpha(cc, a));
        text(fonts.texto, buf, Vector2{cr.x + 13 * s, cr.y + 6 * s}, 15 * s, withAlpha(d.liberado ? cor::Ok : cor::TextoFraco, a));
        text(fonts.negrito, d.nome, Vector2{cr.x + 13 * s, cr.y + 26 * s}, 17 * s, withAlpha(d.liberado ? cor::Texto : cor::TextoFraco, a));
        dx += w + 12 * s;
    }

    // Rodapé com teclas.
    float hx = l.painel.x + 40 * s;
    const float hy = l.painel.y + l.painel.height - 34 * s;
    hx += keyHint(fonts.texto, "C", "fechar", Vector2{hx, hy}, 17 * s, a) + 22 * s;
    hx += keyHint(fonts.texto, "1-6", "distribuir ponto", Vector2{hx, hy}, 17 * s, a) + 22 * s;
    keyHint(fonts.texto, "Esc", "voltar ao jogo", Vector2{hx, hy}, 17 * s, a);
}

} // namespace warlock::fe::ui
