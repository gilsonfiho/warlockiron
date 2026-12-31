#include "ui/InventoryScreen.hpp"

#include <algorithm>
#include <cctype>
#include <cmath>
#include <cstdio>
#include <cstdlib>

#include "progression/Progression.hpp"
#include "ui/WeaponIcon.hpp"

namespace warlock::fe::ui {

float weaponDps(const CombatDefs& cd, const ItemDef& d) {
    const WeaponDef* w = cd.find(d.armaCombate);
    return w && w->recarga > 0.0f ? (w->dano + d.bonus.dano) / w->recarga : 0.0f;
}

namespace {
Color rgb(const std::array<uint8_t, 3>& c) { return Color{c[0], c[1], c[2], 255}; }

std::string num(float v) {
    char buf[32];
    if (std::fabs(v - std::round(v)) < 0.05f) std::snprintf(buf, sizeof(buf), "%d", static_cast<int>(std::round(v)));
    else std::snprintf(buf, sizeof(buf), "%.1f", static_cast<double>(v));
    return buf;
}

bool keyPressedAny(std::initializer_list<int> teclas) {
    for (int k : teclas) {
        if (IsKeyPressed(k) || IsKeyPressedRepeat(k)) return true;
    }
    return false;
}

Color worldColor(ItemWorld w) {
    switch (w) {
    case ItemWorld::Vertice: return cor::Ciano;
    case ItemWorld::Eldoria: return Color{150, 120, 255, 255};
    case ItemWorld::Hibrido: return Color{255, 110, 200, 255};
    case ItemWorld::Nenhum: break;
    }
    return cor::TextoFraco;
}

const char* worldLine(ItemWorld w) {
    switch (w) {
    case ItemWorld::Vertice: return "Vértice (tecnologia)";
    case ItemWorld::Eldoria: return "Eldoria (magia)";
    case ItemWorld::Hibrido: return "Híbrido (Vértice + Eldoria)";
    case ItemWorld::Nenhum: break;
    }
    return "";
}

// UTF-8: tira o último caractere.
void popUtf8(std::string& s) {
    if (s.empty()) return;
    size_t i = s.size() - 1;
    while (i > 0 && (static_cast<unsigned char>(s[i]) & 0xC0) == 0x80) --i;
    s.erase(i);
}

// Corta com reticências o texto que não cabe em `largura`.
std::string fitText(const Font& f, std::string t, float tam, float largura) {
    if (measure(f, t, tam).x <= largura) return t;
    while (!t.empty() && measure(f, t + "...", tam).x > largura) popUtf8(t);
    return t + "...";
}

struct Linha {
    const Font* f;
    std::string t;
    float tam;
    Color c;
    float depois;  // espaço extra abaixo
    // Linha de comparação: a direita mostra seta e delta (0 = linha comum).
    int seta = 0;  // +1 sobe (bom), -1 desce (ruim)
    std::string delta;
    std::string valor;
};

// [#94] Bloco de arma do tooltip: categoria e mundo, dano, alcance, recarga, DPS (com a diferença para
// a arma equipada), tipo de dano, golpes do estilo e efeitos com a chance de cada um.
std::string cap(std::string t) {
    if (!t.empty()) t[0] = static_cast<char>(std::toupper(static_cast<unsigned char>(t[0])));
    return t;
}

void weaponLines(const Fonts& fonts, const CombatDefs& cd, const ItemDef& d, const ItemDef* equipada, float s, float largura,
                 std::vector<Linha>& out) {
    const WeaponDef* w = cd.find(d.armaCombate);
    if (!w) return;
    std::string quem = cap(d.categoria);
    if (d.mundo == ItemWorld::Vertice) quem += "  ·  Vértice";
    else if (d.mundo == ItemWorld::Eldoria) quem += "  ·  Eldoria";
    else if (d.mundo == ItemWorld::Hibrido) quem += "  ·  Híbrida";
    out.push_back({&fonts.negrito, quem, 16 * s, cor::Texto, 3 * s});
    out.push_back({&fonts.texto, "Dano " + num(w->dano + d.bonus.dano) + "  ·  Alcance " + num(w->alcance) + " m  ·  Recarga " +
                                     num(std::round(w->recarga * 100.0f) / 100.0f) + " s",
                   15 * s, cor::Texto, 2 * s});
    const float dps = weaponDps(cd, d);
    std::string linhaDps = "DPS " + num(std::round(dps * 10.0f) / 10.0f);
    Color cdps = cor::Texto;
    if (equipada && equipada != &d) {
        const float delta = dps - weaponDps(cd, *equipada);
        linhaDps += std::string("  (") + (delta >= 0 ? "+" : "") + num(std::round(delta * 10.0f) / 10.0f) + " em relação à equipada)";
        cdps = delta >= 0.05f ? cor::Ok : delta <= -0.05f ? cor::Erro : cor::TextoFraco;
    }
    out.push_back({&fonts.negrito, linhaDps, 17 * s, cdps, 2 * s});
    const Color ct = w->tipo == "energia" ? cor::Ciano : w->tipo == "arcano" ? cor::Violeta : cor::Texto;
    out.push_back({&fonts.texto, "Dano " + w->tipo, 15 * s, ct, 2 * s});
    if (const StrikeStyle* st = cd.findStyle(w->estilo)) {
        const StrikeDef* leve = cd.findStrike(st->regras.leve);
        const StrikeDef* forte = cd.findStrike(st->regras.forte);
        out.push_back({&fonts.texto, "Golpes: " + (leve ? leve->nome : std::string("-")) + " / " + (forte ? forte->nome : std::string("-")),
                       15 * s, cor::TextoFraco, 2 * s});
    }
    for (const WeaponEffect& we : w->efeitos) {
        const EffectDef* e = cd.findEffect(we.id);
        if (!e) continue;
        out.push_back({&fonts.negrito, e->nome + "  " + std::to_string(static_cast<int>(std::round(we.chance * 100.0f))) + "%", 16 * s,
                       Color{e->cor[0], e->cor[1], e->cor[2], 255}, 1 * s});
        for (const std::string& t : wrap(fonts.texto, e->descricao, 14 * s, largura)) {
            out.push_back({&fonts.texto, t, 14 * s, cor::TextoFraco, 1 * s});
        }
    }
    out.back().depois = 10 * s;
}
Color deltaColor(float d) { return d > 0.0f ? cor::Ok : d < 0.0f ? cor::Erro : cor::TextoFraco; }
} // namespace

Color rarityColor(Rarity r) {
    switch (r) {
    case Rarity::Comum: return Color{160, 172, 200, 255};
    case Rarity::Incomum: return cor::Ok;
    case Rarity::Raro: return cor::Ciano;
    case Rarity::Epico: return cor::Magenta;
    case Rarity::Lendario: return cor::Ambar;
    }
    return cor::Texto;
}

void drawRaritySymbol(Rarity r, Vector2 c, float raio, Color col) {
    switch (r) {
    case Rarity::Comum: DrawCircleV(c, raio * 0.8f, col); break;
    case Rarity::Incomum: {
        const Vector2 p[] = {{c.x, c.y - raio}, {c.x + raio, c.y}, {c.x, c.y + raio}, {c.x - raio, c.y}};
        fillConvex(p, 4, col);
        break;
    }
    case Rarity::Raro: {
        drawTri({c.x, c.y - raio}, {c.x + raio, c.y + raio * 0.8f}, {c.x - raio, c.y + raio * 0.8f}, col);
        break;
    }
    case Rarity::Epico: {
        Vector2 p[6];
        for (int i = 0; i < 6; ++i) {
            const float a = 3.14159265f / 3.0f * static_cast<float>(i) + 3.14159265f / 6.0f;
            p[i] = {c.x + std::cos(a) * raio, c.y + std::sin(a) * raio};
        }
        fillConvex(p, 6, col);
        break;
    }
    case Rarity::Lendario: {  // estrela de 5 pontas
        Vector2 p[10];
        for (int i = 0; i < 10; ++i) {
            const float a = -3.14159265f / 2.0f + 3.14159265f / 5.0f * static_cast<float>(i);
            const float rr = i % 2 == 0 ? raio * 1.15f : raio * 0.5f;
            p[i] = {c.x + std::cos(a) * rr, c.y + std::sin(a) * rr};
        }
        for (int i = 0; i < 10; ++i) drawTri(c, p[i], p[(i + 1) % 10], col);
        break;
    }
    }
}

// --- Ícones ----------------------------------------------------------------------
void drawItemIcon(const ItemDef& d, Rectangle r, float alpha) {
    const float cx = r.x + r.width * 0.5f;
    const float cy = r.y + r.height * 0.5f;
    const float m = std::min(r.width, r.height) * 0.5f;
    const Color base = withAlpha(rgb(d.cor), alpha);
    const Color claro = withAlpha(brighten(rgb(d.cor), 0.55f), alpha);
    const Color escuro = withAlpha(lerpColor(rgb(d.cor), Color{10, 10, 20, 255}, 0.55f), alpha);
    const Color brilho = withAlpha(rgb(d.cor), 0.18f * alpha);
    DrawCircleV(Vector2{cx, cy}, m * 0.95f, brilho);  // halo

    auto P = [&](float x, float y) { return Vector2{cx + x * m, cy + y * m}; };

    switch (d.tipo) {
    case ItemType::Arma: {
        if (drawWeaponIcon(d, r, alpha, static_cast<float>(GetTime()))) break;  // [#94] ícone por categoria
        const Vector2 a = P(-0.62f, 0.62f);
        const Vector2 b = P(0.62f, -0.62f);
        const Vector2 guarda = P(-0.28f, 0.28f);
        DrawLineEx(P(-0.28f, 0.28f), b, m * 0.2f, base);
        DrawLineEx(P(-0.2f, 0.2f), P(0.6f, -0.6f), m * 0.05f, claro);  // fio
        DrawLineEx(Vector2{guarda.x - 0.26f * m, guarda.y - 0.26f * m}, Vector2{guarda.x + 0.26f * m, guarda.y + 0.26f * m},
                   m * 0.12f, claro);
        DrawLineEx(a, guarda, m * 0.13f, escuro);  // cabo
        DrawCircleV(a, m * 0.09f, claro);
        break;
    }
    case ItemType::Armadura:
        if (d.slot == EquipSlot::Cabeca) {
            DrawCircleSector(P(0, 0.18f), m * 0.66f, 180.0f, 360.0f, 24, base);
            DrawRectangleRec(Rectangle{cx - 0.66f * m, cy + 0.12f * m, 1.32f * m, 0.3f * m}, base);
            DrawRectangleRounded(Rectangle{cx - 0.56f * m, cy - 0.08f * m, 1.12f * m, 0.22f * m}, 0.6f, 6, claro);
            DrawRectangleRec(Rectangle{cx - 0.5f * m, cy - 0.02f * m, 1.0f * m, 0.06f * m}, withAlpha(WHITE, alpha));
        } else if (d.slot == EquipSlot::Pernas || d.slot == EquipSlot::Pes) {
            for (float lado : {-1.0f, 1.0f}) {
                const float x = cx + lado * 0.3f * m;
                DrawRectangleRec(Rectangle{x - 0.18f * m, cy - 0.65f * m, 0.36f * m, 0.95f * m}, base);
                DrawRectangleRounded(Rectangle{lado < 0 ? x - 0.42f * m : x - 0.18f * m, cy + 0.3f * m, 0.6f * m, 0.3f * m},
                                     0.5f, 6, claro);
                DrawRectangleRec(Rectangle{x - 0.18f * m, cy - 0.1f * m, 0.36f * m, 0.08f * m}, escuro);
            }
        } else {  // torso
            const Vector2 colete[] = {P(-0.62f, -0.42f), P(-0.25f, -0.62f), P(0.25f, -0.62f),
                                      P(0.62f, -0.42f), P(0.46f, 0.66f), P(-0.46f, 0.66f)};
            fillConvex(colete, 6, base);
            drawTri(P(-0.25f, -0.62f), P(0.25f, -0.62f), P(0, -0.2f), escuro);  // gola
            DrawLineEx(P(0, -0.2f), P(0, 0.66f), m * 0.05f, escuro);
            DrawLineEx(P(-0.42f, 0.1f), P(0.42f, 0.1f), m * 0.07f, claro);   // faixa neon
            DrawLineEx(P(-0.44f, 0.38f), P(0.44f, 0.38f), m * 0.04f, claro);
        }
        break;
    case ItemType::Implante: {
        const Rectangle chip{cx - 0.45f * m, cy - 0.45f * m, 0.9f * m, 0.9f * m};
        for (int i = -1; i <= 1; ++i) {
            const float o = static_cast<float>(i) * 0.28f * m;
            DrawLineEx(Vector2{cx + o, cy - 0.7f * m}, Vector2{cx + o, cy + 0.7f * m}, m * 0.07f, escuro);
            DrawLineEx(Vector2{cx - 0.7f * m, cy + o}, Vector2{cx + 0.7f * m, cy + o}, m * 0.07f, escuro);
        }
        DrawRectangleRounded(chip, 0.25f, 6, base);
        DrawRectangleRec(Rectangle{cx - 0.2f * m, cy - 0.2f * m, 0.4f * m, 0.4f * m}, claro);
        break;
    }
    case ItemType::Acessorio:
        DrawRing(P(0, 0.12f), 0.36f * m, 0.52f * m, 0.0f, 360.0f, 32, base);
        DrawRing(P(0, 0.12f), 0.46f * m, 0.52f * m, 200.0f, 340.0f, 16, claro);
        {
            const Vector2 gema[] = {P(0, -0.82f), P(0.2f, -0.5f), P(0, -0.3f), P(-0.2f, -0.5f)};
            fillConvex(gema, 4, claro);
        }
        break;
    case ItemType::Consumivel: {
        const Rectangle corpo{cx - 0.36f * m, cy - 0.22f * m, 0.72f * m, 0.86f * m};
        DrawRectangleRounded(corpo, 0.35f, 8, withAlpha(Color{200, 220, 255, 255}, 0.25f * alpha));
        DrawRectangleRounded(Rectangle{corpo.x, cy + 0.12f * m, corpo.width, 0.52f * m}, 0.35f, 8, base);
        DrawRectangleRec(Rectangle{cx - 0.14f * m, cy - 0.55f * m, 0.28f * m, 0.34f * m},
                         withAlpha(Color{200, 220, 255, 255}, 0.3f * alpha));
        DrawRectangleRec(Rectangle{cx - 0.2f * m, cy - 0.72f * m, 0.4f * m, 0.18f * m}, escuro);
        DrawLineEx(P(-0.22f, -0.1f), P(-0.22f, 0.45f), m * 0.06f, withAlpha(WHITE, 0.5f * alpha));
        break;
    }
    case ItemType::Chave: {  // cartão/chave: placa com furo e faixa
        const Rectangle placa{cx - 0.62f * m, cy - 0.38f * m, 1.24f * m, 0.76f * m};
        DrawRectangleRounded(placa, 0.2f, 6, base);
        DrawRectangleRec(Rectangle{placa.x, placa.y + 0.14f * m, placa.width, 0.14f * m}, escuro);
        DrawCircleV(P(-0.38f, -0.1f), m * 0.12f, claro);
        DrawLineEx(P(-0.1f, 0.15f), P(0.46f, 0.15f), m * 0.07f, claro);
        DrawLineEx(P(-0.1f, 0.27f), P(0.3f, 0.27f), m * 0.05f, claro);
        break;
    }
    case ItemType::Tecnomagia: {  // chip com runa: losango dentro de um anel
        DrawRing(P(0, 0), 0.5f * m, 0.64f * m, 0.0f, 360.0f, 32, base);
        const Vector2 runa[] = {P(0, -0.42f), P(0.3f, 0), P(0, 0.42f), P(-0.3f, 0)};
        fillConvex(runa, 4, claro);
        DrawLineEx(P(0, -0.8f), P(0, -0.64f), m * 0.06f, escuro);
        DrawLineEx(P(0, 0.64f), P(0, 0.8f), m * 0.06f, escuro);
        DrawLineEx(P(-0.8f, 0), P(-0.64f, 0), m * 0.06f, escuro);
        DrawLineEx(P(0.64f, 0), P(0.8f, 0), m * 0.06f, escuro);
        break;
    }
    case ItemType::Material: {
        const Vector2 cristal[] = {P(0, -0.78f), P(0.42f, -0.2f), P(0.3f, 0.66f), P(-0.3f, 0.66f), P(-0.42f, -0.2f)};
        fillConvex(cristal, 5, base);
        drawTri(P(0, -0.78f), P(0.42f, -0.2f), P(0.05f, 0.1f), claro);
        DrawLineEx(P(0.05f, 0.1f), P(0.3f, 0.66f), m * 0.04f, escuro);
        DrawLineEx(P(0.05f, 0.1f), P(-0.42f, -0.2f), m * 0.04f, escuro);
        break;
    }
    }
}

// --- Estado ------------------------------------------------------------------------
void InventoryScreen::enter() {
    tempo_ = 0.0f;
    aviso_ = 0.0f;
    ultimoMouse_ = GetMousePosition();
    // Depuração (prints): WARLOCK_DEBUG_INV_SEL=<espaço da mochila> abre o inventário já com o tooltip dele.
    if (const char* sel = std::getenv("WARLOCK_DEBUG_INV_SEL")) {
        sel_ = std::max(0, std::atoi(sel));
        focoEquip_ = false;
        mostrarTooltip_ = true;
        selReceita_ = sel_;  // na aba Receitas o número é o da receita
    }
    modal_ = Modal::Nenhum;
    buscando_ = false;
    arrasta_ = arrastaEquip_ = -1;
    arrastando_ = false;
    if (qReceita_.forja) setTab(0);  // [forja] depois do ferreiro, o inventário volta à mochila
    qReceita_.forja = false;
    qReceita_.raca.clear();
}

void InventoryScreen::enterForge(const std::string& raca) {
    enter();
    qReceita_ = RecipeQuery{};
    qReceita_.forja = true;
    qReceita_.raca = raca;
    topoReceita_ = 0;
    if (!std::getenv("WARLOCK_DEBUG_INV_SEL")) selReceita_ = -1;  // cai na primeira que dá para fazer
    setTab(kCategorias);
}

void InventoryScreen::notify(const std::string& msg, bool ok) {
    avisoTexto_ = msg;
    avisoOk_ = ok;
    aviso_ = 2.8f;
}

void InventoryScreen::setTab(int aba) {
    aba_ = std::clamp(aba, 0, kAbas - 1);
    if (aba_ < kCategorias) query_.categoria = static_cast<Categoria>(aba_);
    else {
        query_.categoria = Categoria::Tudo;
        focoEquip_ = false;
        mostrarTooltip_ = true;  // a prévia veste o item da receita escolhida
    }
}

void InventoryScreen::setSearch(const std::string& t) { busca() = t; }

bool InventoryScreen::escape() {
    if (modal_ != Modal::Nenhum) {
        modal_ = Modal::Nenhum;
        return true;
    }
    if (buscando_) {
        buscando_ = false;
        return true;
    }
    if (arrastando_ || arrasta_ >= 0 || arrastaEquip_ >= 0) {
        arrasta_ = arrastaEquip_ = -1;
        arrastando_ = false;
        return true;
    }
    return false;
}

std::vector<int> InventoryScreen::celulas(const Inventory& inv) const {
    std::vector<int> out;
    if (query_.identidade()) {
        for (int i = 0; i < inv.capacidade(); ++i) out.push_back(i);
        return out;
    }
    return filterSlots(inv, query_);
}

int InventoryScreen::posicaoDe(const std::vector<int>& cels, int espaco) const {
    for (size_t i = 0; i < cels.size(); ++i) {
        if (cels[i] == espaco) return static_cast<int>(i);
    }
    return -1;
}

InventoryScreen::Layout InventoryScreen::layout(int nCelulas, int nReceitas) const {
    Layout l;
    const float s = uiScale();
    l.s = s;
    const float W = 1400.0f * s;
    const float H = 760.0f * s;
    l.painel = Rectangle{(screenW() - W) * 0.5f, (screenH() - H) * 0.5f, W, H};
    const float px = l.painel.x;
    const float py = l.painel.y;
    l.abaGlossario = Rectangle{px + W - 440.0f * s, py + 26.0f * s, 190.0f * s, 38.0f * s};  // [glossario]

    // Equipamento (esquerda).
    const float topo = py + 106.0f * s;
    const float xEq = px + 30.0f * s;
    for (int i = 0; i < kEquipSlots; ++i) {
        l.equip[i] = Rectangle{xEq, topo + static_cast<float>(i) * 56.0f * s, 252.0f * s, 50.0f * s};
    }
    l.previa = Rectangle{xEq + 264.0f * s, topo, 290.0f * s, 498.0f * s};  // [roupas]

    // Área da direita: abas, controles e grade.
    const float x0 = px + 610.0f * s;
    const float largura = W - 610.0f * s - 30.0f * s;
    // Abas com largura proporcional ao texto (estimativa: 8,2 px por letra a 15 px).
    static const char* nomes[kAbas] = {"Tudo", "Armas", "Armaduras", "Implantes", "Consumíveis", "Materiais", "Missão", "Receitas"};
    float soma = 0.0f;
    float pesos[kAbas];
    for (int i = 0; i < kAbas; ++i) {
        pesos[i] = static_cast<float>(std::string(nomes[i]).size()) * 8.2f + 34.0f;
        soma += pesos[i];
    }
    const float escalaAbas = largura / (soma + 7.0f * 6.0f);
    float x = x0;
    for (int i = 0; i < kAbas; ++i) {
        const float w = pesos[i] * escalaAbas;
        l.abas[i] = Rectangle{x, py + 92.0f * s, w, 34.0f * s};
        x += w + 6.0f * s * escalaAbas;
    }
    const float yCtl = py + 136.0f * s;
    l.busca = Rectangle{x0, yCtl, 330.0f * s, 34.0f * s};
    l.ordem = Rectangle{x0 + 340.0f * s, yCtl, 230.0f * s, 34.0f * s};
    l.organizar = Rectangle{x0 + 580.0f * s, yCtl, largura - 580.0f * s, 34.0f * s};

    const float yG = py + 184.0f * s;
    const float esp = 8.0f * s;
    const float livre = py + 624.0f * s - yG;
    const int linhas = std::max(1, (nCelulas + kColunas - 1) / kColunas);
    const float cel = std::min((largura - esp * (kColunas - 1)) / kColunas, (livre - esp * static_cast<float>(linhas - 1)) / static_cast<float>(linhas));
    for (int i = 0; i < nCelulas; ++i) {
        const float col = static_cast<float>(i % kColunas);
        const float lin = static_cast<float>(i / kColunas);
        l.celulas.push_back(Rectangle{x0 + col * (cel + esp), yG + lin * (cel + esp), cel, cel});
    }
    // [criacao] Receitas: lista rolável à esquerda, detalhe e botão à direita.
    const float cw = 372.0f * s;
    const float er = 5.0f * s;
    const float ch = (livre - er * static_cast<float>(kLinhasReceita - 1)) / static_cast<float>(kLinhasReceita);
    for (int i = 0; i < std::min(nReceitas, kLinhasReceita); ++i) {
        l.receitas.push_back(Rectangle{x0, yG + static_cast<float>(i) * (ch + er), cw, ch});
    }
    l.detalhe = Rectangle{x0 + cw + 18.0f * s, yG, largura - cw - 18.0f * s, livre};
    l.criar = Rectangle{l.detalhe.x + 16.0f * s, l.detalhe.y + livre - 56.0f * s, l.detalhe.width - 32.0f * s, 42.0f * s};
    // Barras de peso e de espaços.
    const float yB = py + 652.0f * s;
    const float bw = (largura - 20.0f * s) * 0.5f;
    l.peso = Rectangle{x0, yB, bw, 12.0f * s};
    l.espacos = Rectangle{x0 + bw + 20.0f * s, yB, bw, 12.0f * s};
    // Janela de confirmação / divisor.
    const float mw = 440.0f * s;
    const float mh = 190.0f * s;
    l.modal = Rectangle{px + (W - mw) * 0.5f, py + (H - mh) * 0.5f, mw, mh};
    l.modalOk = Rectangle{l.modal.x + mw - 190.0f * s, l.modal.y + mh - 58.0f * s, 170.0f * s, 38.0f * s};
    l.modalCancela = Rectangle{l.modal.x + 20.0f * s, l.modal.y + mh - 58.0f * s, 170.0f * s, 38.0f * s};
    l.modalMenos = Rectangle{l.modal.x + mw * 0.5f - 110.0f * s, l.modal.y + 92.0f * s, 44.0f * s, 38.0f * s};
    l.modalMais = Rectangle{l.modal.x + mw * 0.5f + 66.0f * s, l.modal.y + 92.0f * s, 44.0f * s, 38.0f * s};
    return l;
}

InventoryScreen::Action InventoryScreen::actionFor(const Context& c) const {
    Action a;
    if (focoEquip_) {
        const EquipSlot es = static_cast<EquipSlot>(selEquip_);
        if (!c.inv->equipped(es).empty()) {
            a.tipo = Action::Tipo::Desequipar;
            a.slot = es;
        }
        return a;
    }
    const ItemStack& st = c.inv->slot(sel_);
    const ItemDef* d = st.empty() || !c.inv->registry() ? nullptr : c.inv->registry()->find(st.id);
    if (!d) return a;
    a.espaco = sel_;
    if (d->equipavel()) a.tipo = Action::Tipo::Equipar;
    else if (d->consumivel()) a.tipo = Action::Tipo::Usar;
    return a;
}

// Descartar: pede confirmação para raro ou acima; item de missão e favorito nem chegam lá.
InventoryScreen::Action InventoryScreen::tentaDescartar(const Context& c, int espaco, int qtd) {
    const DiscardResult r = c.inv->canDiscard(espaco);
    if (r != DiscardResult::Ok) {
        if (r != DiscardResult::Vazio) notify(describe(r), false);
        return {};
    }
    const ItemStack& st = c.inv->slot(espaco);
    const ItemDef* d = c.inv->registry() ? c.inv->registry()->find(st.id) : nullptr;
    qtd = std::clamp(qtd, 1, st.qtd);
    if (d && d->raridade >= Rarity::Raro) {
        modal_ = Modal::Descartar;
        modalEspaco_ = espaco;
        modalQtd_ = qtd;
        return {};
    }
    Action a;
    a.tipo = Action::Tipo::Descartar;
    a.espaco = espaco;
    a.qtd = qtd;
    return a;
}

void InventoryScreen::typeSearch() {
    for (int ch = GetCharPressed(); ch > 0; ch = GetCharPressed()) {
        if (ch < 32 || ch == 127 || busca().size() > 40) continue;
        int n = 0;
        const char* u = CodepointToUTF8(ch, &n);
        busca().append(u, static_cast<size_t>(n));
    }
    if (IsKeyPressed(KEY_BACKSPACE) || IsKeyPressedRepeat(KEY_BACKSPACE)) popUtf8(busca());
}

InventoryScreen::Action InventoryScreen::update(float dt, const Context& c, const UiSounds* sons) {
    tempo_ += dt;
    aviso_ = std::max(0.0f, aviso_ - dt);
    if (!c.inv) return {};
    const Inventory& inv = *c.inv;
    const ItemRegistry* reg = inv.registry();
    const bool receitas = aba_ == kCategorias;
    const std::vector<int> cels = celulas(inv);
    const std::vector<int> lista = receitas ? filterRecipes(inv, qReceita_, c.quem.nivel) : std::vector<int>{};
    topoReceita_ = std::clamp(topoReceita_, 0, std::max(0, static_cast<int>(lista.size()) - kLinhasReceita));
    const Layout l = layout(static_cast<int>(cels.size()), static_cast<int>(lista.size()));
    const Vector2 mouse = GetMousePosition();

    // Miniaturas 3D: prepara (com orçamento por quadro) o que está à vista.
    if (c.icons && reg) {
        c.icons->beginFrame(2);
        for (int i = 0; i < kEquipSlots; ++i) {
            const EquipSlot es = static_cast<EquipSlot>(i);
            const ItemStack& e = inv.equipped(es);
            const std::array<uint8_t, 3> tintura = inv.dyeColor(es);
            if (const ItemDef* d = e.empty() ? nullptr : reg->find(e.id)) c.icons->prepare(*d, c.quem.racaId, inv.dyed(es) ? &tintura : nullptr);
        }
        if (receitas) {
            for (size_t i = 0; i < l.receitas.size(); ++i) {
                const ItemRecipe& r = reg->receitas()[static_cast<size_t>(lista[static_cast<size_t>(topoReceita_) + i])];
                if (const ItemDef* d = reg->find(r.saida.id)) c.icons->prepare(*d, c.quem.racaId);
            }
            if (selReceita_ >= 0 && selReceita_ < static_cast<int>(reg->receitas().size())) {
                const ItemRecipe& r = reg->receitas()[static_cast<size_t>(selReceita_)];
                if (const ItemDef* d = reg->find(r.saida.id)) c.icons->prepare(*d, c.quem.racaId);
                for (const ItemQuantity& q : r.entradas) {
                    if (const ItemDef* d = reg->find(q.id)) c.icons->prepare(*d, c.quem.racaId);
                }
            }
        } else {
            for (int sl : cels) {
                const ItemStack& st = inv.slot(sl);
                if (const ItemDef* d = st.empty() ? nullptr : reg->find(st.id)) c.icons->prepare(*d, c.quem.racaId);
            }
        }
    }

    // [roupas] Prévia: arrastar sobre ela gira o personagem; vírgula e ponto giram pelo teclado.
    if (modal_ == Modal::Nenhum && c.previa && c.personagens) {
        if (IsMouseButtonPressed(MOUSE_BUTTON_LEFT) && CheckCollisionPointRec(mouse, l.previa)) girando_ = true;
        if (!IsMouseButtonDown(MOUSE_BUTTON_LEFT)) girando_ = false;
        if (girando_) previaYaw_ += GetMouseDelta().x * 0.011f / std::max(0.45f, l.s);
        if (!buscando_ && IsKeyDown(KEY_COMMA)) previaYaw_ -= dt * 2.4f;
        if (!buscando_ && IsKeyDown(KEY_PERIOD)) previaYaw_ += dt * 2.4f;
        const RaceDef* raca = c.racas ? c.racas->find(c.quem.racaId) : nullptr;
        c.previa->render(*c.personagens, c.quem.racaId, raca ? raca->corpo.altura : 1.8f, previewOutfit(c, nullptr), previaYaw_, tempo_,
                         static_cast<int>(l.previa.width) * 2, static_cast<int>(l.previa.height) * 2);  // dobro: suaviza as bordas
        if (girando_) return {};
    }

    // --- Janelas (confirmar descarte, dividir pilha): ficam com todo o teclado e o mouse.
    if (modal_ != Modal::Nenhum) {
        const bool ok = IsKeyPressed(KEY_ENTER) || IsKeyPressed(KEY_KP_ENTER) || IsKeyPressed(KEY_Y) ||
                        (IsMouseButtonPressed(MOUSE_BUTTON_LEFT) && CheckCollisionPointRec(mouse, l.modalOk));
        const bool cancela = IsKeyPressed(KEY_N) || (IsMouseButtonPressed(MOUSE_BUTTON_LEFT) && CheckCollisionPointRec(mouse, l.modalCancela));
        const ItemStack& st = inv.slot(modalEspaco_);
        const int maximo = modal_ == Modal::Dividir ? std::max(1, st.qtd - 1) : std::max(1, st.qtd);
        if (modal_ == Modal::Dividir || (modal_ == Modal::Descartar && st.qtd > 1)) {
            int delta = 0;
            if (keyPressedAny({KEY_RIGHT, KEY_D, KEY_UP, KEY_W})) delta += 1;
            if (keyPressedAny({KEY_LEFT, KEY_A, KEY_DOWN, KEY_S})) delta -= 1;
            if (IsMouseButtonPressed(MOUSE_BUTTON_LEFT) && CheckCollisionPointRec(mouse, l.modalMais)) delta += 1;
            if (IsMouseButtonPressed(MOUSE_BUTTON_LEFT) && CheckCollisionPointRec(mouse, l.modalMenos)) delta -= 1;
            delta += static_cast<int>(GetMouseWheelMove());
            if (delta != 0) {
                modalQtd_ = std::clamp(modalQtd_ + delta, 1, maximo);
                if (sons) sons->hover();
            }
        }
        modalQtd_ = std::clamp(modalQtd_, 1, maximo);
        if (st.empty()) modal_ = Modal::Nenhum;
        else if (cancela) {
            modal_ = Modal::Nenhum;
            if (sons) sons->back();
        } else if (ok) {
            Action a;
            a.espaco = modalEspaco_;
            a.qtd = modalQtd_;
            a.tipo = modal_ == Modal::Descartar ? Action::Tipo::Descartar : modal_ == Modal::Desmontar ? Action::Tipo::Desmontar : Action::Tipo::Dividir;
            modal_ = Modal::Nenhum;
            return a;
        }
        return {};
    }

    // --- Busca por nome: enquanto aberta, as letras vão para o campo.
    const bool clicou = IsMouseButtonPressed(MOUSE_BUTTON_LEFT);
    if (clicou) buscando_ = CheckCollisionPointRec(mouse, l.busca);
    if (buscando_) {
        typeSearch();
        if (IsKeyPressed(KEY_ENTER) || IsKeyPressed(KEY_KP_ENTER)) buscando_ = false;
        return {};
    }
    if (IsKeyPressed(KEY_SLASH) || (IsKeyDown(KEY_LEFT_CONTROL) && IsKeyPressed(KEY_F))) {
        buscando_ = true;
        GetCharPressed();  // descarta a própria barra
        return {};
    }
    if (IsKeyPressed(KEY_I)) return Action{Action::Tipo::Fechar};

    // [glossario] G ou clique na aba abre o glossário.
    if (IsKeyPressed(KEY_G) || (clicou && CheckCollisionPointRec(mouse, l.abaGlossario))) {
        return Action{Action::Tipo::Glossario};
    }

    // Abas: clique, 1-8 e PageUp/PageDown.
    int novaAba = -1;
    for (int i = 0; i < kAbas; ++i) {
        if (clicou && CheckCollisionPointRec(mouse, l.abas[i])) novaAba = i;
        if (IsKeyPressed(KEY_ONE + i)) novaAba = i;
    }
    if (IsKeyPressed(KEY_PAGE_DOWN)) novaAba = (aba_ + 1) % kAbas;
    if (IsKeyPressed(KEY_PAGE_UP)) novaAba = (aba_ + kAbas - 1) % kAbas;
    if (novaAba >= 0 && novaAba != aba_) {
        setTab(novaAba);
        if (sons) sons->hover();
        return {};
    }
    // Ordenação: clique troca o critério; botão direito inverte.
    if (receitas) {  // [criacao] os mesmos botões: categoria do item criado e "só as possíveis"
        const bool dir = IsMouseButtonPressed(MOUSE_BUTTON_RIGHT) && CheckCollisionPointRec(mouse, l.ordem);
        const bool esq = IsKeyPressed(KEY_T) || (clicou && CheckCollisionPointRec(mouse, l.ordem));
        if (esq || dir) {  // Missão fica de fora: item-chave não se cria
            constexpr int n = kCategorias - 1;
            qReceita_.categoria = static_cast<Categoria>((static_cast<int>(qReceita_.categoria) + (dir ? n - 1 : 1)) % n);
            if (sons) sons->hover();
            return {};
        }
        if (IsKeyPressed(KEY_R) || (clicou && CheckCollisionPointRec(mouse, l.organizar))) {
            qReceita_.soPossiveis = !qReceita_.soPossiveis;
            if (sons) sons->hover();
            return {};
        }
        return updateReceitas(c, l, lista, clicou, sons);
    }
    if (CheckCollisionPointRec(mouse, l.ordem)) {
        if (clicou) {
            query_.ordem = static_cast<Ordem>((static_cast<int>(query_.ordem) + 1) % kOrdens);
            if (sons) sons->hover();
        }
        if (IsMouseButtonPressed(MOUSE_BUTTON_RIGHT)) query_.decrescente = !query_.decrescente;
    }
    if (IsKeyPressed(KEY_T)) query_.ordem = static_cast<Ordem>((static_cast<int>(query_.ordem) + 1) % kOrdens);
    if (IsKeyPressed(KEY_R)) query_.decrescente = !query_.decrescente;
    if (IsKeyPressed(KEY_O) || (clicou && CheckCollisionPointRec(mouse, l.organizar))) return Action{Action::Tipo::Organizar};

    // --- Mochila e equipamento.
    const int antesSel = sel_;
    const int antesEq = selEquip_;
    const bool antesFoco = focoEquip_;
    const bool moveu = std::fabs(mouse.x - ultimoMouse_.x) + std::fabs(mouse.y - ultimoMouse_.y) > 0.5f;
    ultimoMouse_ = mouse;
    int sobreCel = -1;  // posição na grade
    int sobreEquip = -1;
    for (size_t i = 0; i < l.celulas.size(); ++i) {
        if (CheckCollisionPointRec(mouse, l.celulas[i])) sobreCel = static_cast<int>(i);
    }
    for (int i = 0; i < kEquipSlots; ++i) {
        if (CheckCollisionPointRec(mouse, l.equip[i])) sobreEquip = i;
    }
    if (moveu && !arrastando_) {
        mostrarTooltip_ = sobreCel >= 0 || sobreEquip >= 0;
        if (sobreCel >= 0) {
            focoEquip_ = false;
            sel_ = cels[static_cast<size_t>(sobreCel)];
        } else if (sobreEquip >= 0) {
            focoEquip_ = true;
            selEquip_ = sobreEquip;
        }
    }

    // Teclado. A posição de partida é a seleção visível (se o filtro escondeu a escolhida, o vizinho).
    bool teclou = false;
    const int visivel = resolveSelection(cels, sel_);
    int pos = posicaoDe(cels, visivel);
    const int n = static_cast<int>(cels.size());
    if (IsKeyPressed(KEY_TAB)) {
        focoEquip_ = !focoEquip_;
        teclou = true;
    }
    if (focoEquip_) {
        if (keyPressedAny({KEY_UP, KEY_W})) selEquip_ = std::max(0, selEquip_ - 1), teclou = true;
        if (keyPressedAny({KEY_DOWN, KEY_S})) selEquip_ = std::min(kEquipSlots - 1, selEquip_ + 1), teclou = true;
        if (keyPressedAny({KEY_RIGHT, KEY_D}) && n > 0) {
            focoEquip_ = false;
            pos = std::min(n - 1, std::min(selEquip_, (n - 1) / kColunas) * kColunas);
            sel_ = cels[static_cast<size_t>(pos)];
            teclou = true;
        }
    } else if (n > 0) {
        if (keyPressedAny({KEY_LEFT, KEY_A})) {
            if (pos % kColunas == 0) {
                focoEquip_ = true;
                selEquip_ = std::min(kEquipSlots - 1, pos / kColunas);
            } else {
                --pos;
            }
            teclou = true;
        }
        if (keyPressedAny({KEY_RIGHT, KEY_D})) pos = std::min(n - 1, pos + 1), teclou = true;
        if (keyPressedAny({KEY_UP, KEY_W}) && pos - kColunas >= 0) pos -= kColunas, teclou = true;
        if (keyPressedAny({KEY_DOWN, KEY_S}) && pos + kColunas < n) pos += kColunas, teclou = true;
        if (!focoEquip_ && pos >= 0) sel_ = cels[static_cast<size_t>(std::clamp(pos, 0, n - 1))];
    }
    if (teclou) mostrarTooltip_ = true;
    if (sons && (sel_ != antesSel || selEquip_ != antesEq || focoEquip_ != antesFoco)) sons->hover();

    // Arrastar e soltar: o botão desce sobre um item, passa de ~6 px e solta noutro lugar.
    const bool shift = IsKeyDown(KEY_LEFT_SHIFT) || IsKeyDown(KEY_RIGHT_SHIFT);
    if (clicou && !shift) {
        arrasta_ = arrastaEquip_ = -1;
        arrastando_ = false;
        if (sobreCel >= 0 && !inv.slot(cels[static_cast<size_t>(sobreCel)]).empty()) {
            arrasta_ = cels[static_cast<size_t>(sobreCel)];
            arrastaDe_ = mouse;
        } else if (sobreEquip >= 0 && !inv.equipped(static_cast<EquipSlot>(sobreEquip)).empty()) {
            arrastaEquip_ = sobreEquip;
            arrastaDe_ = mouse;
        }
    }
    if ((arrasta_ >= 0 || arrastaEquip_ >= 0) && IsMouseButtonDown(MOUSE_BUTTON_LEFT) && !arrastando_) {
        const float dx = mouse.x - arrastaDe_.x;
        const float dy = mouse.y - arrastaDe_.y;
        if (dx * dx + dy * dy > 36.0f * l.s * l.s) arrastando_ = true;
    }
    if (IsMouseButtonReleased(MOUSE_BUTTON_LEFT) && (arrasta_ >= 0 || arrastaEquip_ >= 0)) {
        const int de = arrasta_;
        const int deEq = arrastaEquip_;
        const bool foiArrasto = arrastando_;
        arrasta_ = arrastaEquip_ = -1;
        arrastando_ = false;
        if (foiArrasto) {
            Action a;
            if (de >= 0) {
                if (sobreEquip >= 0) {  // mochila -> equipamento
                    const ItemStack& st = inv.slot(de);
                    const ItemDef* d = reg ? reg->find(st.id) : nullptr;
                    if (d && d->equipavel() && static_cast<int>(d->slot) == sobreEquip) {
                        a.tipo = Action::Tipo::Equipar;
                        a.espaco = de;
                    } else {
                        notify(d && d->equipavel() ? "Esse item vai em outro espaço de equipamento" : "Esse item não se equipa", false);
                        if (sons) sons->back();
                    }
                } else if (sobreCel >= 0) {  // mochila -> mochila
                    const int para = cels[static_cast<size_t>(sobreCel)];
                    if (para != de) {
                        a.tipo = Action::Tipo::Mover;
                        a.espaco = de;
                        a.destino = para;
                        sel_ = para;
                    }
                }
            } else if (deEq >= 0 && sobreCel >= 0) {  // equipamento -> mochila
                a.tipo = Action::Tipo::Desequipar;
                a.slot = static_cast<EquipSlot>(deEq);
                a.destino = cels[static_cast<size_t>(sobreCel)];
            }
            return a;
        }
        // Soltou sem arrastar = clique normal (abaixo).
        desceuNaCelula_ = true;
    }

    // Clique sem arrasto age no espaço sob o mouse; o foco segue o clique. O botão direito age na hora.
    const bool direito = IsMouseButtonPressed(MOUSE_BUTTON_RIGHT);
    const bool solto = desceuNaCelula_;
    desceuNaCelula_ = false;
    if (((solto) || direito || (clicou && shift)) && (sobreCel >= 0 || sobreEquip >= 0)) {
        focoEquip_ = sobreCel < 0;
        if (sobreCel >= 0) sel_ = cels[static_cast<size_t>(sobreCel)];
        else selEquip_ = sobreEquip;
        mostrarTooltip_ = true;
        if (clicou && shift && !focoEquip_) {  // Shift+clique: dividir a pilha
            const ItemStack& st = inv.slot(sel_);
            if (st.qtd > 1) {
                modal_ = Modal::Dividir;
                modalEspaco_ = sel_;
                modalQtd_ = std::max(1, st.qtd / 2);
            } else if (!st.empty()) {
                notify("Só pilhas com mais de um item se dividem", false);
            }
            return {};
        }
        return actionFor(c);
    }
    if (keyPressedAny({KEY_ENTER, KEY_KP_ENTER, KEY_E, KEY_SPACE})) {
        if (shift && !focoEquip_ && inv.slot(sel_).qtd > 1) {
            modal_ = Modal::Dividir;
            modalEspaco_ = sel_;
            modalQtd_ = std::max(1, inv.slot(sel_).qtd / 2);
            return {};
        }
        return actionFor(c);
    }
    if ((IsKeyPressed(KEY_X) || IsKeyPressed(KEY_DELETE)) && !focoEquip_ && !inv.slot(sel_).empty()) {
        return tentaDescartar(c, sel_, shift ? inv.slot(sel_).qtd : 1);
    }
    // [criacao] C: receitas em que o item entra ou que o fazem; Z: desmontar (sempre confirma).
    if (IsKeyPressed(KEY_C) && reg) {
        const std::string id = focoEquip_ ? inv.equipped(static_cast<EquipSlot>(selEquip_)).id : inv.slot(sel_).id;
        const ItemDef* d = id.empty() ? nullptr : reg->find(id);
        if (d && reg->recipesUsing(id).empty() && reg->recipesMaking(id).empty()) {
            notify("Nenhuma receita usa " + d->nome, false);
            if (sons) sons->back();
        } else if (d) {
            qReceita_.categoria = Categoria::Tudo;
            qReceita_.soPossiveis = false;
            qReceita_.busca = d->nome;
            topoReceita_ = 0;
            setTab(kCategorias);
            if (sons) sons->confirm();
        }
        return {};
    }
    if (IsKeyPressed(KEY_Z)) {
        const CraftResult r = focoEquip_ ? CraftResult::NaoDesmonta : inv.canSalvage(sel_);
        if (r == CraftResult::Ok) {
            modal_ = Modal::Desmontar;
            modalEspaco_ = sel_;
            modalQtd_ = 1;
        } else if (focoEquip_ || !inv.slot(sel_).empty()) {
            notify(focoEquip_ ? "Guarde a peça na mochila antes de desmontar" : describe(r), false);
            if (sons) sons->back();
        }
        return {};
    }
    if (IsKeyPressed(KEY_F)) {  // favoritar: trava descarte e venda
        std::string id;
        if (focoEquip_) id = inv.equipped(static_cast<EquipSlot>(selEquip_)).id;
        else id = inv.slot(sel_).id;
        if (!id.empty()) {
            Action a;
            a.tipo = Action::Tipo::Favoritar;
            a.id = id;
            return a;
        }
    }
    return {};
}

// --- Desenho -----------------------------------------------------------------------
Outfit InventoryScreen::previewOutfit(const Context& c, const ItemDef** provando) const {
    if (provando) *provando = nullptr;
    if (!c.inv) return {};
    Outfit o = c.inv->outfit();
    const ItemRegistry* reg = c.inv->registry();
    if (!reg || focoEquip_ || !mostrarTooltip_) return o;
    std::string id;
    if (aba_ == kCategorias) {
        const auto& rs = reg->receitas();
        if (selReceita_ >= 0 && selReceita_ < static_cast<int>(rs.size())) id = rs[static_cast<size_t>(selReceita_)].saida.id;
    } else {
        id = c.inv->slot(resolveSelection(celulas(*c.inv), sel_)).id;
    }
    const ItemDef* d = id.empty() ? nullptr : reg->find(id);
    if (!d) return o;
    if (d->tipo == ItemType::Armadura) {
        WornPiece* w = outfitPiece(o, d->slot);
        // Falta de nível ou atributo não impede de provar; outra raça, sim (a peça não tem molde para o corpo).
        if (!w || checkRequirements(*d, c.quem) == EquipResult::RacaIncompativel) return o;
        *w = wornPieceFor(*d);
        if (provando) *provando = d;
    } else if (d->consumivel() && d->efeito.tinge && !o.empty()) {
        for (EquipSlot es : kBodySlots) {
            WornPiece* w = outfitPiece(o, es);
            if (w->empty()) continue;
            w->tingida = true;
            w->tinta = d->efeito.tinta;
        }
        if (provando) *provando = d;
    }
    return o;
}

void InventoryScreen::drawPrevia(const Fonts& fonts, const Context& c, Rectangle r, float a) const {
    const float s = uiScale();
    const ItemDef* provando = nullptr;
    previewOutfit(c, &provando);
    const bool sobre = girando_ || CheckCollisionPointRec(GetMousePosition(), r);
    const Color borda = provando ? rarityColor(provando->raridade) : cor::Violeta;
    fillChamfer(r, 12 * s, withAlpha(Color{9, 11, 26, 255}, 0.92f * a));
    DrawCircleGradient(static_cast<int>(r.x + r.width * 0.5f), static_cast<int>(r.y + r.height * 0.52f), r.width * 0.49f,
                       withAlpha(borda, 0.20f * a), withAlpha(borda, 0.0f));
    // Pedestal: elipses no chão.
    const int cx = static_cast<int>(r.x + r.width * 0.5f);
    const int cy = static_cast<int>(r.y + r.height * (0.5f + 0.5f * kChaoPrevia));
    DrawEllipse(cx, cy, r.width * 0.34f, 17 * s, withAlpha(Color{16, 34, 54, 255}, 0.9f * a));
    DrawEllipseLines(cx, cy, r.width * 0.34f, 17 * s, withAlpha(cor::Ciano, 0.8f * a));
    DrawEllipseLines(cx, cy, r.width * 0.40f, 21 * s, withAlpha(cor::Magenta, (0.35f + 0.2f * std::sin(tempo_ * 2.5f)) * a));
    if (const Texture2D* tex = c.previa ? c.previa->texture() : nullptr) {
        const Rectangle src{0, 0, static_cast<float>(tex->width), -static_cast<float>(tex->height)};
        DrawTexturePro(*tex, src, r, Vector2{0, 0}, 0.0f, withAlpha(WHITE, a));
    }
    strokeChamfer(r, 12 * s, (sobre ? 2.0f : 1.2f) * s, withAlpha(borda, (sobre || provando ? 0.9f : 0.5f) * a));
    if (provando) {
        text(fonts.negrito, "PROVANDO", Vector2{r.x + 14 * s, r.y + 10 * s}, 12 * s, withAlpha(cor::TextoFraco, a));
        text(fonts.negrito, provando->nome, Vector2{r.x + 14 * s, r.y + 25 * s}, 16 * s, withAlpha(borda, a));
    }
    const std::string dica = "Arraste para girar";
    const Vector2 m = measure(fonts.texto, dica, 13 * s);
    text(fonts.texto, dica, Vector2{r.x + (r.width - m.x) * 0.5f, r.y + r.height - 20 * s}, 13 * s, withAlpha(cor::TextoFraco, (sobre ? 1.0f : 0.6f) * a));
}

void InventoryScreen::drawIcone(const Context& c, const ItemDef& d, Rectangle r, float a, const std::array<uint8_t, 3>* tintura) const {
    const Texture2D* tex = c.icons ? c.icons->get(d, c.quem.racaId, tintura) : nullptr;
    if (!tex) {
        drawItemIcon(d, r, a);
        return;
    }
    // Halo na cor do item atrás da miniatura, e a textura (invertida em Y, como toda RenderTexture).
    const Color cc = rgb(d.cor);
    DrawCircleV(Vector2{r.x + r.width * 0.5f, r.y + r.height * 0.5f}, std::min(r.width, r.height) * 0.46f, withAlpha(cc, 0.14f * a));
    const Rectangle src{0, 0, static_cast<float>(tex->width), -static_cast<float>(tex->height)};
    DrawTexturePro(*tex, src, r, Vector2{0, 0}, 0.0f, withAlpha(WHITE, a));
}

void InventoryScreen::drawCelula(const Fonts& fonts, const Context& c, Rectangle r, int espaco, bool foco, bool alvoDrop,
                                 float a) const {
    const float s = uiScale();
    const Inventory& inv = *c.inv;
    const ItemRegistry* reg = inv.registry();
    const ItemStack& st = inv.slot(espaco);
    const ItemDef* d = st.empty() || !reg ? nullptr : reg->find(st.id);
    const bool arrastado = arrastando_ && arrasta_ == espaco;
    fillChamfer(r, 8 * s, withAlpha(foco ? Color{24, 30, 60, 255} : Color{12, 14, 32, 255}, 0.92f * a));
    if (!d) {
        strokeChamfer(r, 8 * s, foco ? 2.5f * s : 1.0f * s, withAlpha(foco ? cor::Ciano : cor::Desabilitado, (foco ? 1.0f : 0.4f) * a));
        if (alvoDrop) strokeChamfer(r, 8 * s, 2.5f * s, withAlpha(cor::Ok, a));
        return;
    }
    const Color rc = rarityColor(d->raridade);
    const float fa = arrastado ? 0.35f : 1.0f;
    // Fundo por raridade: gradiente de baixo; épico e lendário ganham brilho que pulsa e uma luz que corre na borda.
    DrawRectangleGradientV(static_cast<int>(r.x), static_cast<int>(r.y + r.height * 0.45f), static_cast<int>(r.width),
                           static_cast<int>(r.height * 0.55f), withAlpha(rc, 0.0f), withAlpha(rc, (0.12f + 0.07f * static_cast<float>(d->raridade)) * a * fa));
    if (d->raridade >= Rarity::Epico) {
        const float pulso = 0.5f + 0.5f * std::sin(tempo_ * (d->raridade == Rarity::Lendario ? 3.2f : 2.2f) + static_cast<float>(espaco));
        BeginBlendMode(BLEND_ADDITIVE);
        for (int k = 3; k >= 1; --k) {
            const Rectangle g{r.x - k * 2.0f * s, r.y - k * 2.0f * s, r.width + k * 4.0f * s, r.height + k * 4.0f * s};
            strokeChamfer(g, 10 * s, 1.5f * s, withAlpha(rc, (0.10f + 0.12f * pulso) / static_cast<float>(k) * a * fa));
        }
        EndBlendMode();
    }
    const float m = 5.0f * s;
    drawIcone(c, *d, Rectangle{r.x + m, r.y + m, r.width - 2 * m, r.height - 2 * m}, a * fa);
    // Quantidade, favorito, requisito não atendido, recarga.
    if (st.qtd > 1) {
        const std::string q = "x" + std::to_string(st.qtd);
        const Vector2 mq = measure(fonts.negrito, q, 16 * s);
        text(fonts.negrito, q, Vector2{r.x + r.width - mq.x - 7 * s, r.y + r.height - mq.y - 4 * s}, 16 * s, withAlpha(cor::Texto, a * fa));
    }
    drawRaritySymbol(d->raridade, Vector2{r.x + 12 * s, r.y + 12 * s}, 5.2f * s, withAlpha(rc, a * fa));
    if (inv.isFavorite(d->id)) {
        drawRaritySymbol(Rarity::Lendario, Vector2{r.x + r.width - 13 * s, r.y + 13 * s}, 6.0f * s, withAlpha(cor::Ambar, a * fa));
    }
    if (d->chave()) text(fonts.negrito, "MISSÃO", Vector2{r.x + 6 * s, r.y + r.height - 20 * s}, 11 * s, withAlpha(cor::Ambar, a * fa));
    if (d->equipavel() && checkRequirements(*d, c.quem) != EquipResult::Ok) {
        DrawCircleV(Vector2{r.x + 12 * s, r.y + r.height - 12 * s}, 5 * s, withAlpha(cor::Erro, a * fa));  // não pode usar
    }
    const float cd = inv.cooldown(d->id);
    if (cd > 0.0f && d->efeito.recarga > 0.0f) {
        const float f = std::min(1.0f, cd / d->efeito.recarga);
        DrawRectangleRec(Rectangle{r.x, r.y + r.height * (1.0f - f), r.width, r.height * f}, withAlpha(BLACK, 0.55f * a));
        const std::string t = num(std::ceil(cd));
        const Vector2 mt = measure(fonts.negrito, t, 20 * s);
        text(fonts.negrito, t, Vector2{r.x + (r.width - mt.x) * 0.5f, r.y + (r.height - mt.y) * 0.5f}, 20 * s, withAlpha(cor::Texto, a));
    }
    const float borda = d->raridade >= Rarity::Epico ? 2.2f : 1.4f;
    strokeChamfer(r, 8 * s, (foco ? 2.8f : borda) * s, withAlpha(foco ? cor::Ciano : rc, (foco ? 1.0f : 0.75f) * a * fa));
    if (alvoDrop) strokeChamfer(r, 8 * s, 2.5f * s, withAlpha(cor::Ok, a));
}

void InventoryScreen::draw(const Fonts& fonts, const Context& c) const {
    if (!c.inv) return;
    const Inventory& inv = *c.inv;
    const ItemRegistry* reg = inv.registry();
    const bool receitas = aba_ == kCategorias;
    const std::vector<int> cels = celulas(inv);
    const std::vector<int> lista = receitas ? filterRecipes(inv, qReceita_, c.quem.nivel) : std::vector<int>{};
    const Layout l = layout(static_cast<int>(cels.size()), static_cast<int>(lista.size()));
    const float s = l.s;
    const float a = easeOutCubic(clamp01(tempo_ / 0.25f));
    const Vector2 mouse = GetMousePosition();

    // Fundo: o jogo congelado escurecido.
    DrawRectangle(0, 0, static_cast<int>(screenW()), static_cast<int>(screenH()), withAlpha(cor::Fundo, 0.62f * a));
    drawVignette(0.6f * a);
    Rectangle p = l.painel;
    p.y += (1.0f - a) * 24.0f * s;
    drawPanel(p, qReceita_.forja ? cor::Ambar : cor::Ciano, a, 20.0f * s);
    const float dy = p.y - l.painel.y;
    auto desloca = [&](Rectangle r) {
        r.y += dy;
        return r;
    };

    // Cabeçalho.
    const bool forja = qReceita_.forja;  // [forja]
    glowText(fonts.titulo, forja ? "FERRARIA BRASA FUNDA" : "INVENTÁRIO", Vector2{p.x + 30 * s, p.y + 22 * s}, 40 * s, withAlpha(forja ? cor::Ambar : cor::Ciano, a), 0.8f);
    if (!forja) text(fonts.texto, c.nomeJogador, Vector2{p.x + 300 * s, p.y + 36 * s}, 18 * s, withAlpha(cor::TextoFraco, a));
    const std::string creditos = std::to_string(inv.moeda()) + " créditos";
    const Vector2 mc = measure(fonts.negrito, creditos, 24 * s);
    const float xc = p.x + p.width - 30 * s - mc.x;
    DrawCircleV(Vector2{xc - 18 * s, p.y + 42 * s}, 9 * s, withAlpha(cor::Ambar, a));
    DrawCircleV(Vector2{xc - 18 * s, p.y + 42 * s}, 5 * s, withAlpha(Color{120, 80, 10, 255}, a));
    text(fonts.negrito, creditos, Vector2{xc, p.y + 30 * s}, 24 * s, withAlpha(cor::Ambar, a));
    DrawLineEx(Vector2{p.x + 30 * s, p.y + 78 * s}, Vector2{p.x + p.width - 30 * s, p.y + 78 * s}, 1.5f * s, withAlpha(cor::Ciano, 0.25f * a));
    {  // [glossario] aba para o glossário
        const Rectangle r = desloca(l.abaGlossario);
        const bool sobre = CheckCollisionPointRec(mouse, r);
        fillChamfer(r, 8 * s, withAlpha(sobre ? Color{30, 22, 64, 255} : cor::Painel, 0.9f * a));
        strokeChamfer(r, 8 * s, 1.2f * s, withAlpha(cor::Violeta, (sobre ? 1.0f : 0.6f) * a));
        const std::string t = "GLOSSÁRIO [G]";
        const Vector2 m = measure(fonts.negrito, t, 17 * s);
        text(fonts.negrito, t, Vector2{r.x + (r.width - m.x) * 0.5f, r.y + (r.height - m.y) * 0.5f}, 17 * s, withAlpha(cor::Violeta, a));
    }

    // Equipamento.
    text(fonts.negrito, "EQUIPAMENTO", Vector2{l.equip[0].x, l.equip[0].y + dy - 24 * s}, 15 * s, withAlpha(cor::Violeta, a));
    int equipAlvo = -1;  // slot que aceita o item arrastado
    if (arrastando_ && arrasta_ >= 0 && reg) {
        const ItemStack& st = inv.slot(arrasta_);
        if (const ItemDef* d = st.empty() ? nullptr : reg->find(st.id)) {
            if (d->equipavel()) equipAlvo = static_cast<int>(d->slot);
        }
    }
    for (int i = 0; i < kEquipSlots; ++i) {
        const Rectangle r = desloca(l.equip[i]);
        const EquipSlot es = static_cast<EquipSlot>(i);
        const ItemStack& st = inv.equipped(es);
        const ItemDef* d = st.empty() || !reg ? nullptr : reg->find(st.id);
        const bool foco = focoEquip_ && selEquip_ == i;
        const Color destaque = d ? rarityColor(d->raridade) : cor::Desabilitado;
        fillChamfer(r, 10 * s, withAlpha(foco ? Color{24, 30, 60, 255} : cor::Painel, 0.9f * a));
        const bool drop = equipAlvo == i;
        strokeChamfer(r, 10 * s, foco || drop ? 2.5f * s : 1.2f * s,
                      withAlpha(drop ? cor::Ok : foco ? cor::Ciano : destaque, (foco || drop ? 1.0f : 0.55f) * a));
        const Rectangle icone{r.x + 5 * s, r.y + 5 * s, r.height - 10 * s, r.height - 10 * s};
        DrawRectangleRec(icone, withAlpha(Color{0, 0, 0, 255}, 0.35f * a));
        const bool arrastado = arrastando_ && arrastaEquip_ == i;
        const std::array<uint8_t, 3> tintura = inv.dyeColor(es);
        if (d) drawIcone(c, *d, icone, a * (arrastado ? 0.35f : 1.0f), inv.dyed(es) ? &tintura : nullptr);
        text(fonts.texto, equipSlotName(es), Vector2{icone.x + icone.width + 12 * s, r.y + 6 * s}, 13 * s, withAlpha(cor::TextoFraco, a));
        text(d ? fonts.negrito : fonts.texto, d ? fitText(fonts.negrito, d->nome, 15 * s, r.x + r.width - 8 * s - (icone.x + icone.width + 12 * s)) : "vazio",
             Vector2{icone.x + icone.width + 12 * s, r.y + 25 * s}, 15 * s,
             withAlpha(d ? cor::Texto : cor::Desabilitado, a));
        if (d) drawRaritySymbol(d->raridade, Vector2{r.x + r.width - 16 * s, r.y + 16 * s}, 5.2f * s, withAlpha(destaque, a));
        if (d && inv.isFavorite(d->id)) drawRaritySymbol(Rarity::Lendario, Vector2{r.x + r.width - 16 * s, r.y + r.height - 15 * s}, 5.5f * s, withAlpha(cor::Ambar, a));
    }

    // Resumo dos bônus do equipamento: só o que não é zero, em duas colunas.
    {
        const ItemBonus b = inv.bonus();
        drawPrevia(fonts, c, desloca(l.previa), a);  // [roupas]
        const Rectangle ult = desloca(l.equip[kEquipSlots - 1]);
        float y = ult.y + ult.height + 10 * s;
        text(fonts.negrito, "BÔNUS DO EQUIPAMENTO", Vector2{ult.x, y}, 15 * s, withAlpha(cor::Violeta, a));
        y += 22 * s;
        int k = 0;
        for (int i = 0; i < kStats; ++i) {
            const Stat st = static_cast<Stat>(i);
            const float v = b.get(st);
            if (v == 0.0f) continue;
            const float cx = ult.x + static_cast<float>(k % 3) * 190 * s;
            const float cy = y + static_cast<float>(k / 3) * 19 * s;
            text(fonts.texto, statName(st), Vector2{cx, cy}, 14 * s, withAlpha(cor::TextoFraco, a));
            const std::string val = formatStat(st, v, true);
            const Vector2 mv = measure(fonts.negrito, val, 14 * s);
            text(fonts.negrito, val, Vector2{cx + 172 * s - mv.x, cy}, 14 * s, withAlpha(deltaColor(v), a));
            ++k;
        }
        if (k == 0) text(fonts.texto, "Nenhum bônus equipado", Vector2{ult.x, y}, 15 * s, withAlpha(cor::Desabilitado, a));
    }

    // Abas com contador.
    {
        static const char* nomes[kAbas] = {"Tudo", "Armas", "Armaduras", "Implantes", "Consumíveis", "Materiais", "Missão", "Receitas"};
        for (int i = 0; i < kAbas; ++i) {
            const Rectangle r = desloca(l.abas[i]);
            const bool ativa = aba_ == i;
            const bool sobre = CheckCollisionPointRec(mouse, r);
            int cont = 0;
            if (i < kCategorias) cont = categoryCount(inv, static_cast<Categoria>(i), query_.busca);
            else if (reg) {
                for (const ItemRecipe& rc : reg->receitas()) cont += inv.canCraft(rc, c.quem.nivel, qReceita_.forja) ? 1 : 0;
            }
            const Color cc = i == kCategorias ? cor::Ambar : cor::Ciano;
            fillChamfer(r, 7 * s, withAlpha(ativa ? Color{22, 34, 62, 255} : cor::Painel, 0.92f * a));
            strokeChamfer(r, 7 * s, ativa ? 2.0f * s : 1.0f * s, withAlpha(cc, (ativa ? 1.0f : sobre ? 0.7f : 0.35f) * a));
            const std::string rot = nomes[i];
            const std::string n = std::to_string(cont);
            const float tw = measure(fonts.negrito, rot, 14 * s).x + 6 * s + measure(fonts.negrito, n, 11 * s).x;
            const float x0 = r.x + (r.width - tw) * 0.5f;
            text(fonts.negrito, rot, Vector2{x0, r.y + 8 * s}, 14 * s, withAlpha(ativa ? cor::Texto : cor::TextoFraco, a));
            text(fonts.negrito, n, Vector2{x0 + measure(fonts.negrito, rot, 14 * s).x + 6 * s, r.y + 6 * s}, 11 * s,
                 withAlpha(cont > 0 ? cc : cor::Desabilitado, a));
            text(fonts.texto, std::to_string(i + 1), Vector2{r.x + 5 * s, r.y + r.height - 13 * s}, 9 * s, withAlpha(cor::Desabilitado, a));
        }
    }
    // Busca, ordenação e organizar.
    {
        const Rectangle b = desloca(l.busca);
        fillChamfer(b, 7 * s, withAlpha(Color{6, 8, 20, 255}, 0.95f * a));
        strokeChamfer(b, 7 * s, buscando_ ? 2.0f * s : 1.0f * s, withAlpha(buscando_ ? cor::Ciano : cor::Desabilitado, a));
        // lupa
        DrawRing(Vector2{b.x + 18 * s, b.y + 16 * s}, 5.0f * s, 7.0f * s, 0.0f, 360.0f, 20, withAlpha(cor::TextoFraco, a));
        DrawLineEx(Vector2{b.x + 22 * s, b.y + 20 * s}, Vector2{b.x + 28 * s, b.y + 26 * s}, 2.0f * s, withAlpha(cor::TextoFraco, a));
        std::string t = busca();
        if (buscando_ && std::fmod(tempo_, 1.0f) < 0.5f) t += "|";
        if (t.empty()) text(fonts.texto, receitas ? "Item ou ingrediente  [ / ]" : "Buscar por nome  [ / ]", Vector2{b.x + 38 * s, b.y + 8 * s}, 16 * s, withAlpha(cor::Desabilitado, a));
        else text(fonts.texto, t, Vector2{b.x + 38 * s, b.y + 8 * s}, 16 * s, withAlpha(cor::Texto, a));
        const Rectangle o = desloca(l.ordem);
        const bool sobreO = CheckCollisionPointRec(mouse, o);
        fillChamfer(o, 7 * s, withAlpha(sobreO ? Color{22, 26, 52, 255} : cor::Painel, 0.92f * a));
        strokeChamfer(o, 7 * s, 1.0f * s, withAlpha(cor::Violeta, (sobreO ? 1.0f : 0.55f) * a));
        const std::string ot = receitas ? std::string("Mostrar: ") + categoriaNome(qReceita_.categoria) : std::string("Ordem: ") + ordemNome(query_.ordem);
        text(fonts.negrito, ot, Vector2{o.x + 12 * s, o.y + 8 * s}, 15 * s, withAlpha(cor::Texto, a));
        // seta de sentido: para baixo = maior primeiro (padrão); invertida = para cima.
        const float ax = o.x + o.width - 20 * s;
        const float ay = o.y + o.height * 0.5f;
        const float up = query_.decrescente && !receitas ? -1.0f : 1.0f;
        drawTri({ax - 6 * s, ay - 4 * s * up}, {ax + 6 * s, ay - 4 * s * up}, {ax, ay + 5 * s * up}, withAlpha(cor::Violeta, a));
        const Rectangle g = desloca(l.organizar);
        const bool sobreG = CheckCollisionPointRec(mouse, g);
        const bool ligado = receitas && qReceita_.soPossiveis;
        fillChamfer(g, 7 * s, withAlpha(sobreG || ligado ? Color{22, 26, 52, 255} : cor::Painel, 0.92f * a));
        strokeChamfer(g, 7 * s, (ligado ? 2.0f : 1.0f) * s, withAlpha(ligado ? cor::Ok : cor::Ciano, (sobreG || ligado ? 1.0f : 0.55f) * a));
        const std::string gt = receitas ? "Só possíveis [R]" : "Organizar [O]";
        const Vector2 mg = measure(fonts.negrito, gt, 15 * s);
        text(fonts.negrito, gt, Vector2{g.x + (g.width - mg.x) * 0.5f, g.y + 8 * s}, 15 * s, withAlpha(ligado ? cor::Ok : cor::Ciano, a));
    }

    // Mochila (ou receitas).
    int sobreCel = -1;
    if (receitas) {
        drawReceitas(fonts, c, l, dy, a);
    } else {
        const int foco = posicaoDe(cels, resolveSelection(cels, sel_));
        int alvoDrop = -1;
        if (arrastando_) {
            for (size_t i = 0; i < l.celulas.size(); ++i) {
                if (CheckCollisionPointRec(mouse, desloca(l.celulas[i])) && cels[i] != arrasta_) alvoDrop = static_cast<int>(i);
            }
        }
        for (size_t i = 0; i < l.celulas.size(); ++i) {
            const Rectangle r = desloca(l.celulas[i]);
            if (CheckCollisionPointRec(mouse, r)) sobreCel = static_cast<int>(i);
            drawCelula(fonts, c, r, cels[i], !focoEquip_ && static_cast<int>(i) == foco, static_cast<int>(i) == alvoDrop && arrastaEquip_ < 0 ? true : static_cast<int>(i) == alvoDrop, a);
        }
        if (cels.empty()) {
            const std::string vazio = query_.busca.empty() ? "Nada nesta categoria." : "Nenhum item com \"" + query_.busca + "\".";
            const Rectangle r0 = desloca(Rectangle{l.celulas.empty() ? l.painel.x + 610 * s : l.celulas[0].x, l.painel.y + 200 * s, 600 * s, 30 * s});
            text(fonts.texto, vazio, Vector2{r0.x, r0.y}, 18 * s, withAlpha(cor::TextoFraco, a));
        }
    }

    // Barras de peso e de espaços (amarelo acima de 80%, vermelho acima de 95%).
    if (reg) {
        const InventoryConfig& cfg = reg->config();
        auto barra = [&](Rectangle b, const char* rotulo, float valor, float max, const std::string& txt) {
            b.y += dy;
            const float frac = max > 0.0f ? clamp01(valor / max) : 0.0f;
            const int nivel = loadLevel(frac, cfg);
            const Color cp = nivel == 2 ? cor::Erro : nivel == 1 ? cor::Ambar : cor::Ciano;
            text(fonts.texto, rotulo, Vector2{b.x, b.y - 22 * s}, 15 * s, withAlpha(cor::TextoFraco, a));
            const Vector2 mp = measure(fonts.negrito, txt, 15 * s);
            text(fonts.negrito, txt, Vector2{b.x + b.width - mp.x, b.y - 22 * s}, 15 * s, withAlpha(cp, a));
            segmentedBar(b, valor, max, 30, cp, a);
            if (nivel > 0) {
                const std::string aviso = nivel == 2 ? "Quase cheio!" : "Atenção: enchendo";
                const float pisca = nivel == 2 ? 0.65f + 0.35f * std::sin(tempo_ * 6.0f) : 1.0f;
                text(fonts.negrito, aviso, Vector2{b.x, b.y + 16 * s}, 13 * s, withAlpha(cp, a * pisca));
            }
        };
        barra(l.peso, "Peso", inv.peso(), inv.pesoMax(), num(inv.peso()) + " / " + num(inv.pesoMax()) + " kg");
        const int usados = inv.capacidade() - inv.freeSlots();
        barra(l.espacos, "Espaços", static_cast<float>(usados), static_cast<float>(inv.capacidade()),
              std::to_string(usados) + " / " + std::to_string(inv.capacidade()));
    }

    // Rodapé: ajuda e aviso.
    {
        float x = p.x + 30 * s;
        const float y = p.y + p.height - 40 * s;
        using Pares = std::vector<std::pair<const char*, const char*>>;
        const Pares pares = receitas ? Pares{{"Setas", "escolher"}, {"Enter", forja ? "forjar" : "criar"}, {"Shift+Enter", forja ? "forjar todas" : "criar todas"}, {"T", "categoria"}, {"R", "só possíveis"}, {"I", "fechar"}}
                                     : Pares{{"Clique", "equipar/usar"}, {"Arrastar", "mover"}, {"Shift+clique", "dividir"}, {"F", "favoritar"}, {"C", "receitas"},
                                             {"Z", "desmontar"}, {"X", "descartar"}, {"Tab", "equipamento"}, {"I", "fechar"}};
        for (const auto& par : pares) x += keyHint(fonts.texto, par.first, par.second, Vector2{x, y}, 14 * s, a) + 14 * s;
        if (aviso_ > 0.0f && !avisoTexto_.empty()) {
            const float aa = a * clamp01(aviso_ / 0.4f);
            const Vector2 m = measure(fonts.negrito, avisoTexto_, 18 * s);
            const float ya = p.y + p.height - 72 * s;
            text(fonts.negrito, avisoTexto_, Vector2{p.x + p.width - 30 * s - m.x, ya}, 18 * s, withAlpha(avisoOk_ ? cor::Ok : cor::Erro, aa));
        }
    }

    // Tooltip do item em foco (some enquanto arrasta ou há janela aberta).
    if (mostrarTooltip_ && reg && !arrastando_ && modal_ == Modal::Nenhum && !receitas) {
        if (focoEquip_) {
            const ItemStack& st = inv.equipped(static_cast<EquipSlot>(selEquip_));
            if (const ItemDef* d = st.empty() ? nullptr : reg->find(st.id)) {
                Rectangle ancora = desloca(l.equip[selEquip_]);  // a dica abre depois da prévia, sem cobrir o personagem
                ancora.width = l.previa.x + l.previa.width - ancora.x;
                drawTooltip(fonts, c, *d, 1, ancora, true);
            }
        } else {
            const int pos = posicaoDe(cels, resolveSelection(cels, sel_));
            if (pos >= 0) {
                const ItemStack& st = inv.slot(cels[static_cast<size_t>(pos)]);
                if (const ItemDef* d = st.empty() ? nullptr : reg->find(st.id)) {
                    drawTooltip(fonts, c, *d, st.qtd, desloca(l.celulas[static_cast<size_t>(pos)]), false);
                }
            }
        }
    }
    // Item arrastado acompanha o mouse.
    if (arrastando_ && reg) {
        const ItemStack& st = arrasta_ >= 0 ? inv.slot(arrasta_) : inv.equipped(static_cast<EquipSlot>(std::max(0, arrastaEquip_)));
        if (const ItemDef* d = st.empty() ? nullptr : reg->find(st.id)) {
            const float t = 78.0f * s;
            const Rectangle r{mouse.x - t * 0.5f, mouse.y - t * 0.5f, t, t};
            fillChamfer(r, 8 * s, withAlpha(Color{12, 14, 32, 255}, 0.85f));
            strokeChamfer(r, 8 * s, 2.0f * s, withAlpha(rarityColor(d->raridade), 0.9f));
            drawIcone(c, *d, Rectangle{r.x + 5 * s, r.y + 5 * s, r.width - 10 * s, r.height - 10 * s}, 0.95f);
        }
    }
    (void)sobreCel;
    if (modal_ != Modal::Nenhum) drawModal(fonts, c, l, a);
}

// [criacao] Lista de receitas: setas/roda/clique escolhem; Enter ou o botão criam.
InventoryScreen::Action InventoryScreen::updateReceitas(const Context& c, const Layout& l, const std::vector<int>& lista, bool clicou,
                                                        const UiSounds* sons) {
    const int n = static_cast<int>(lista.size());
    if (n == 0) return {};
    const int antes = selReceita_;
    const auto it = std::find(lista.begin(), lista.end(), selReceita_);
    int pos = static_cast<int>(it - lista.begin());
    if (it == lista.end()) {  // o filtro escondeu a escolhida: vai para a primeira que dá para criar, ou a primeira
        const auto& rs = c.inv->registry()->receitas();
        const auto pode = std::find_if(lista.begin(), lista.end(), [&](int i) { return c.inv->canCraft(rs[static_cast<size_t>(i)], c.quem.nivel, qReceita_.forja); });
        pos = pode == lista.end() ? 0 : static_cast<int>(pode - lista.begin());
    }
    const int posAntes = pos;
    if (keyPressedAny({KEY_UP, KEY_W})) --pos;
    if (keyPressedAny({KEY_DOWN, KEY_S})) ++pos;
    if (keyPressedAny({KEY_LEFT, KEY_A})) pos -= kLinhasReceita;
    if (keyPressedAny({KEY_RIGHT, KEY_D})) pos += kLinhasReceita;
    pos = std::clamp(pos, 0, n - 1);
    const Vector2 mouse = GetMousePosition();
    bool agir = keyPressedAny({KEY_ENTER, KEY_KP_ENTER, KEY_E, KEY_SPACE});
    if (clicou) {
        for (size_t i = 0; i < l.receitas.size(); ++i) {
            if (CheckCollisionPointRec(mouse, l.receitas[i])) pos = topoReceita_ + static_cast<int>(i);
        }
        if (CheckCollisionPointRec(mouse, l.criar)) agir = true;
    }
    selReceita_ = lista[static_cast<size_t>(pos)];
    if (pos != posAntes || selReceita_ != antes) {  // mantém a escolhida à vista
        topoReceita_ = std::clamp(topoReceita_, std::max(0, pos - kLinhasReceita + 1), pos);
        if (sons && selReceita_ != antes) sons->hover();
    }
    if (const float roda = GetMouseWheelMove(); roda != 0.0f) {
        topoReceita_ = std::clamp(topoReceita_ - static_cast<int>(roda > 0.0f ? std::ceil(roda) : std::floor(roda)), 0, std::max(0, n - kLinhasReceita));
    }
    if (!agir) return {};
    Action a;
    a.tipo = Action::Tipo::Criar;
    a.id = c.inv->registry()->receitas()[static_cast<size_t>(selReceita_)].id;
    a.qtd = IsKeyDown(KEY_LEFT_SHIFT) || IsKeyDown(KEY_RIGHT_SHIFT) ? 0 : 1;  // Shift: todas as que os materiais derem
    return a;
}

void InventoryScreen::drawReceitas(const Fonts& fonts, const Context& c, const Layout& l, float dy, float a) const {
    const float s = l.s;
    const Inventory& inv = *c.inv;
    const ItemRegistry* reg = inv.registry();
    if (!reg) return;
    const std::vector<int> lista = filterRecipes(inv, qReceita_, c.quem.nivel);
    if (lista.empty()) {
        const char* vazio = qReceita_.soPossiveis ? "Nada para criar com o que você tem agora." : "Nenhuma receita encontrada.";
        text(fonts.texto, vazio, Vector2{l.detalhe.x - 390 * s, l.detalhe.y + 16 * s + dy}, 18 * s, withAlpha(cor::TextoFraco, a));
        return;
    }
    const Vector2 mouse = GetMousePosition();
    // Criar gasta materiais depois do update: a lista de "só possíveis" pode ter encolhido neste quadro.
    const int topo = std::clamp(topoReceita_, 0, std::max(0, static_cast<int>(lista.size()) - kLinhasReceita));
    for (size_t i = 0; i < l.receitas.size(); ++i) {
        const int idx = lista[static_cast<size_t>(topo) + i];
        const ItemRecipe& rc = reg->receitas()[static_cast<size_t>(idx)];
        const ItemDef* saida = reg->find(rc.saida.id);
        if (!saida) continue;
        Rectangle r = l.receitas[i];
        r.y += dy;
        const bool foco = idx == selReceita_;
        const bool sobre = CheckCollisionPointRec(mouse, r);
        const bool pode = inv.canCraft(rc, c.quem.nivel, qReceita_.forja);
        fillChamfer(r, 7 * s, withAlpha(foco ? Color{24, 30, 60, 255} : sobre ? Color{18, 22, 46, 255} : Color{12, 14, 32, 255}, 0.92f * a));
        strokeChamfer(r, 7 * s, (foco ? 2.2f : 1.1f) * s, withAlpha(foco ? cor::Ciano : pode ? cor::Ok : cor::Desabilitado, (foco || pode ? 1.0f : 0.45f) * a));
        const Rectangle ic{r.x + 5 * s, r.y + 3 * s, r.height - 6 * s, r.height - 6 * s};
        drawIcone(c, *saida, ic, a * (pode || foco ? 1.0f : 0.6f));
        const float xt = ic.x + ic.width + 10 * s;
        const std::string estado = pode ? "x" + std::to_string(inv.craftableTimes(rc)) : rc.ferreiro && !qReceita_.forja ? "ferreiro" : c.quem.nivel < rc.nivel ? "nível " + std::to_string(rc.nivel) : "";
        const float we = estado.empty() ? 0.0f : measure(fonts.negrito, estado, 15 * s).x + 10 * s;
        const std::string nome = saida->nome + (rc.saida.qtd > 1 ? "  (" + std::to_string(rc.saida.qtd) + ")" : "");
        text(fonts.negrito, fitText(fonts.negrito, nome, 16 * s, r.x + r.width - 14 * s - we - xt), Vector2{xt, r.y + (r.height - 18 * s) * 0.5f}, 16 * s,
             withAlpha(pode ? cor::Texto : cor::TextoFraco, a));
        if (we > 0.0f) {
            text(fonts.negrito, estado, Vector2{r.x + r.width - we, r.y + (r.height - 17 * s) * 0.5f}, 15 * s, withAlpha(pode ? cor::Ok : cor::Erro, a));
        }
    }
    const int n = static_cast<int>(lista.size());
    if (n > kLinhasReceita) {  // rolagem
        const Rectangle p = l.receitas.front();
        const float hTotal = l.detalhe.height;
        const float h = hTotal * static_cast<float>(kLinhasReceita) / static_cast<float>(n);
        const float y = p.y + dy + (hTotal - h) * static_cast<float>(topo) / static_cast<float>(n - kLinhasReceita);
        DrawRectangleRec(Rectangle{p.x + p.width + 6 * s, p.y + dy, 4 * s, hTotal}, withAlpha(cor::Painel, 0.9f * a));
        DrawRectangleRec(Rectangle{p.x + p.width + 6 * s, y, 4 * s, h}, withAlpha(cor::Ambar, 0.8f * a));
    }
    const int idx = std::find(lista.begin(), lista.end(), selReceita_) == lista.end() ? lista.front() : selReceita_;
    Rectangle d = l.detalhe;
    Rectangle b = l.criar;
    d.y += dy;
    b.y += dy;
    drawDetalheReceita(fonts, c, reg->receitas()[static_cast<size_t>(idx)], d, b, a);
}

// O item que sai (o que faz e para que serve), os ingredientes (tem/precisa) e o botão.
void InventoryScreen::drawDetalheReceita(const Fonts& fonts, const Context& c, const ItemRecipe& r, Rectangle d, Rectangle botao, float a) const {
    const float s = uiScale();
    const Inventory& inv = *c.inv;
    const ItemRegistry& reg = *inv.registry();
    const ItemDef* saida = reg.find(r.saida.id);
    if (!saida) return;
    const Color rc = rarityColor(saida->raridade);
    fillChamfer(d, 10 * s, withAlpha(Color{8, 10, 24, 255}, 0.92f * a));
    strokeChamfer(d, 10 * s, 1.4f * s, withAlpha(rc, 0.7f * a));
    const float x = d.x + 16 * s;
    const float larg = d.width - 32 * s;
    const Rectangle ic{x, d.y + 14 * s, 74 * s, 74 * s};
    DrawRectangleRec(ic, withAlpha(BLACK, 0.35f * a));
    drawIcone(c, *saida, ic, a);
    const float xt = ic.x + ic.width + 12 * s;
    float y = ic.y;
    const std::string nome = saida->nome + (r.saida.qtd > 1 ? "  x" + std::to_string(r.saida.qtd) : "");
    for (const std::string& t : wrap(fonts.negrito, nome, 19 * s, d.x + d.width - 14 * s - xt)) {
        text(fonts.negrito, t, Vector2{xt, y}, 19 * s, withAlpha(rc, a));
        y += 22 * s;
    }
    text(fonts.texto, std::string(rarityName(saida->raridade)) + "  ·  " + itemTypeName(saida->tipo), Vector2{xt, y + 2 * s}, 15 * s, withAlpha(cor::TextoFraco, a));
    y += 21 * s;
    text(fonts.texto, "Você tem " + std::to_string(inv.count(saida->id)), Vector2{xt, y + 2 * s}, 15 * s, withAlpha(cor::TextoFraco, a));
    y = std::max(y + 20 * s, ic.y + ic.height) + 8 * s;

    // De baixo para cima: botão, avisos e ingredientes têm lugar fixo; a função do item usa o que sobra.
    const float hIng = 34 * s;
    std::vector<std::pair<std::string, Color>> avisos;
    if (r.nivel > 1) avisos.push_back({"Exige nível " + std::to_string(r.nivel), c.quem.nivel >= r.nivel ? cor::TextoFraco : cor::Erro});
    if (r.ferreiro && !qReceita_.forja) avisos.push_back({"Só na Ferraria Brasa Funda, na Zona Industrial", cor::Ambar});  // [forja]
    if (r.creditos > 0) avisos.push_back({"Mão de obra: " + std::to_string(r.creditos) + " créditos", inv.moeda() >= r.creditos ? cor::Ambar : cor::Erro});
    const auto& racas = saida->requisitos.racas;
    if (!racas.empty() && std::find(racas.begin(), racas.end(), c.quem.racaId) == racas.end()) avisos.push_back({"Sua raça não pode usar este item", cor::Ambar});
    if (inv.checkCraft(r, c.quem.nivel, qReceita_.forja) == CraftResult::Favorito) avisos.push_back({"Usa um item favorito: tire a marca antes", cor::Erro});
    const float yAvisos = botao.y - 8 * s - 19 * s * static_cast<float>(avisos.size());
    const float yIng = yAvisos - 4 * s - hIng * static_cast<float>(r.entradas.size());

    std::vector<std::pair<std::string, Color>> faz;
    auto junta = [&](const std::string& t, Color cc) {
        for (const std::string& ln : wrap(fonts.texto, t, 15 * s, larg)) faz.push_back({ln, cc});
    };
    if (saida->tipo == ItemType::Arma && c.combate) {
        if (const WeaponDef* w = c.combate->find(saida->armaCombate)) {
            junta("Dano " + num(w->dano + saida->bonus.dano) + " (" + w->tipo + ")  ·  DPS " + num(std::round(weaponDps(*c.combate, *saida) * 10.0f) / 10.0f), cor::Ok);
        }
    }
    std::string bonus;
    for (const std::string& t : functionLines(*saida, c.habilidades)) bonus += (bonus.empty() ? "" : "  ·  ") + t;
    if (!bonus.empty()) junta(bonus, cor::Ok);
    const std::string uso = usedInText(reg, *saida, 3);
    if (!uso.empty()) junta("Ajuda a criar: " + uso, cor::Ambar);
    if (!faz.empty()) faz.push_back({"", cor::TextoFraco});
    junta(saida->descricao, cor::TextoFraco);  // por último: é a primeira a ficar de fora se faltar espaço
    const float yRotulo = yIng - 22 * s;
    for (const auto& [t, cc] : faz) {
        if (y + 18 * s > yRotulo) break;
        text(fonts.texto, t, Vector2{x, y}, 15 * s, withAlpha(cc, a));
        y += 19 * s;
    }

    text(fonts.negrito, "INGREDIENTES", Vector2{x, yRotulo}, 15 * s, withAlpha(cor::Violeta, a));
    for (size_t i = 0; i < r.entradas.size(); ++i) {
        const ItemQuantity& q = r.entradas[i];
        const ItemDef* e = reg.find(q.id);
        if (!e) continue;
        const float yi = yIng + hIng * static_cast<float>(i);
        const int tem = inv.count(q.id);
        const Color cc = tem >= q.qtd ? cor::Ok : cor::Erro;
        drawIcone(c, *e, Rectangle{x, yi + 1 * s, hIng - 4 * s, hIng - 4 * s}, a);
        const std::string t = std::to_string(tem) + " / " + std::to_string(q.qtd);
        const float wt = measure(fonts.negrito, t, 16 * s).x;
        text(fonts.negrito, t, Vector2{x + larg - wt, yi + 7 * s}, 16 * s, withAlpha(cc, a));
        text(fonts.texto, fitText(fonts.texto, e->nome, 16 * s, larg - wt - hIng - 16 * s), Vector2{x + hIng + 6 * s, yi + 7 * s}, 16 * s,
             withAlpha(tem >= q.qtd ? cor::Texto : cor::TextoFraco, a));
    }
    for (size_t i = 0; i < avisos.size(); ++i) {
        text(fonts.texto, avisos[i].first, Vector2{x, yAvisos + 19 * s * static_cast<float>(i)}, 15 * s, withAlpha(avisos[i].second, a));
    }

    const CraftResult res = inv.checkCraft(r, c.quem.nivel, qReceita_.forja);
    const bool pode = res == CraftResult::Ok;
    const bool sobre = pode && CheckCollisionPointRec(GetMousePosition(), botao);
    const Color cb = pode ? cor::Ok : cor::Desabilitado;
    fillChamfer(botao, 9 * s, withAlpha(sobre ? Color{20, 60, 50, 255} : pode ? Color{12, 36, 34, 255} : cor::Painel, 0.95f * a));
    strokeChamfer(botao, 9 * s, (pode ? 2.0f : 1.2f) * s, withAlpha(cb, a));
    const std::string tb = pode ? (qReceita_.forja ? "FORJAR [Enter]" : "CRIAR [Enter]") : res == CraftResult::SoNoFerreiro ? "Só com o ferreiro" : res == CraftResult::SemCreditos ? "Créditos insuficientes" : res == CraftResult::NivelInsuficiente ? "Nível insuficiente" : res == CraftResult::Favorito ? "Item favorito" : "Faltam materiais";
    const Vector2 mb = measure(fonts.negrito, tb, 18 * s);
    text(fonts.negrito, tb, Vector2{botao.x + (botao.width - mb.x) * 0.5f, botao.y + (botao.height - mb.y) * 0.5f}, 18 * s, withAlpha(cb, a));
}

void InventoryScreen::drawModal(const Fonts& fonts, const Context& c, const Layout& l, float a) const {
    const float s = l.s;
    const Inventory& inv = *c.inv;
    const ItemStack& st = inv.slot(modalEspaco_);
    const ItemDef* d = st.empty() || !inv.registry() ? nullptr : inv.registry()->find(st.id);
    if (!d) return;
    DrawRectangle(0, 0, static_cast<int>(screenW()), static_cast<int>(screenH()), withAlpha(BLACK, 0.55f * a));
    const bool descartar = modal_ == Modal::Descartar;
    const Color destaque = descartar ? cor::Erro : cor::Ciano;
    drawPanel(l.modal, destaque, a, 14.0f * s);
    const bool desmontar = modal_ == Modal::Desmontar;
    const std::string titulo = descartar ? "DESCARTAR ITEM?" : desmontar ? "DESMONTAR ITEM?" : "DIVIDIR PILHA";
    text(fonts.negrito, titulo, Vector2{l.modal.x + 24 * s, l.modal.y + 18 * s}, 20 * s, withAlpha(destaque, a));
    text(fonts.negrito, d->nome, Vector2{l.modal.x + 24 * s, l.modal.y + 50 * s}, 18 * s, withAlpha(rarityColor(d->raridade), a));
    const std::string sub = descartar ? std::string(rarityName(d->raridade)) + ": o item some do jogo."
                            : desmontar ? "Você recebe: " + quantitiesText(*inv.registry(), inv.registry()->salvage(*d))
                                        : "Quanto vai para um espaço novo?";
    float ySub = l.modal.y + 72 * s;
    for (const std::string& t : wrap(fonts.texto, sub, 15 * s, l.modal.width - 48 * s)) {
        text(fonts.texto, t, Vector2{l.modal.x + 24 * s, ySub}, 15 * s, withAlpha(cor::TextoFraco, a));
        ySub += 19 * s;
    }
    if (st.qtd > 1) {
        for (const Rectangle& b : {l.modalMenos, l.modalMais}) {
            fillChamfer(b, 6 * s, withAlpha(cor::Painel, a));
            strokeChamfer(b, 6 * s, 1.2f * s, withAlpha(cor::Ciano, a));
        }
        text(fonts.negrito, "-", Vector2{l.modalMenos.x + 17 * s, l.modalMenos.y + 5 * s}, 24 * s, withAlpha(cor::Ciano, a));
        text(fonts.negrito, "+", Vector2{l.modalMais.x + 15 * s, l.modalMais.y + 5 * s}, 24 * s, withAlpha(cor::Ciano, a));
        const std::string q = std::to_string(modalQtd_) + " de " + std::to_string(st.qtd);
        const Vector2 mq = measure(fonts.negrito, q, 22 * s);
        text(fonts.negrito, q, Vector2{l.modal.x + (l.modal.width - mq.x) * 0.5f, l.modalMenos.y + 6 * s}, 22 * s, withAlpha(cor::Texto, a));
    }
    for (int k = 0; k < 2; ++k) {
        const Rectangle b = k == 0 ? l.modalCancela : l.modalOk;
        const bool sobre = CheckCollisionPointRec(GetMousePosition(), b);
        const Color cb = k == 0 ? cor::TextoFraco : destaque;
        fillChamfer(b, 8 * s, withAlpha(sobre ? Color{30, 34, 64, 255} : cor::Painel, a));
        strokeChamfer(b, 8 * s, 1.4f * s, withAlpha(cb, (sobre ? 1.0f : 0.7f) * a));
        const std::string t = k == 0 ? "Cancelar [Esc]" : (descartar ? "Descartar [Enter]" : desmontar ? "Desmontar [Enter]" : "Dividir [Enter]");
        const Vector2 m = measure(fonts.negrito, t, 16 * s);
        text(fonts.negrito, t, Vector2{b.x + (b.width - m.x) * 0.5f, b.y + (b.height - m.y) * 0.5f}, 16 * s, withAlpha(cb, a));
    }
}

void InventoryScreen::drawTooltip(const Fonts& fonts, const Context& c, const ItemDef& d, int qtd, Rectangle ancora,
                                  bool equipado) const {
    const float s = uiScale();
    const float largura = 370 * s;
    const float pad = 16 * s;
    const float texto = largura - 2 * pad;
    const Color rc = rarityColor(d.raridade);
    const Inventory& inv = *c.inv;
    const ItemRegistry* reg = inv.registry();

    std::vector<Linha> linhas;
    linhas.push_back({&fonts.negrito, d.nome, 22 * s, rc, 2 * s});
    std::string sub = std::string(rarityName(d.raridade)) + "  ·  " + itemTypeName(d.tipo);
    if (d.equipavel()) sub += "  ·  " + std::string(equipSlotName(d.slot));
    if (qtd > 1) sub += "  ·  x" + std::to_string(qtd);
    linhas.push_back({&fonts.texto, sub, 15 * s, cor::TextoFraco, 4 * s});
    if (d.mundo != ItemWorld::Nenhum) {
        linhas.push_back({&fonts.negrito, std::string("Mundo: ") + worldLine(d.mundo), 14 * s, worldColor(d.mundo), 8 * s});
    } else {
        linhas.back().depois = 10 * s;
    }
    for (const std::string& t : wrap(fonts.texto, d.descricao, 16 * s, texto)) {
        linhas.push_back({&fonts.texto, t, 16 * s, cor::Texto, 1 * s});
    }
    linhas.back().depois = 10 * s;
    if (d.tipo == ItemType::Arma && c.combate) {  // [#94]
        weaponLines(fonts, *c.combate, d, equipado ? nullptr : equippedFor(inv, d), s, texto, linhas);
    }

    // Bônus. Equipável fora do corpo: compara com o que está no mesmo slot (seta e delta por atributo).
    const ItemDef* atual = equipado ? nullptr : equippedFor(inv, d);
    const bool compara = d.equipavel() && !equipado;
    if (compara) {
        const auto deltas = compareBonus(d.bonus, atual ? &atual->bonus : nullptr);
        linhas.push_back({&fonts.negrito, atual ? "COMPARADO COM " + atual->nome : std::string("SLOT VAZIO: tudo é ganho"), 12 * s,
                          cor::Violeta, 4 * s});
        if (deltas.empty()) linhas.push_back({&fonts.texto, "Sem bônus", 15 * s, cor::Desabilitado, 2 * s});
        for (const StatDelta& sd : deltas) {
            Linha ln{&fonts.negrito, statName(sd.stat), 16 * s, cor::TextoFraco, 2 * s};
            ln.valor = sd.novo != 0.0f ? formatStat(sd.stat, sd.novo, false) : "—";
            ln.seta = sd.delta > 0.0f ? 1 : sd.delta < 0.0f ? -1 : 0;
            ln.delta = sd.delta == 0.0f ? "=" : formatStat(sd.stat, sd.delta, true);
            ln.c = d.bonus.get(sd.stat) != 0.0f ? cor::Texto : cor::TextoFraco;
            linhas.push_back(ln);
        }
    } else if (!d.bonus.empty()) {
        for (int i = 0; i < kStats; ++i) {
            const Stat st = static_cast<Stat>(i);
            const float v = d.bonus.get(st);
            if (v == 0.0f) continue;
            Linha ln{&fonts.negrito, statName(st), 16 * s, cor::TextoFraco, 2 * s};
            ln.valor = formatStat(st, v, true);
            ln.c = deltaColor(v);
            linhas.push_back(ln);
        }
    }
    if (!d.bonus.empty() || compara) linhas.back().depois = 10 * s;
    if (d.espacos > 0) linhas.push_back({&fonts.negrito, "+" + std::to_string(d.espacos) + " espaços no inventário enquanto vestida", 16 * s, cor::Ok, 10 * s});

    // Consumível: efeito imediato, habilidade de item, recarga.
    if (d.consumivel()) {
        const size_t antes = linhas.size();
        if (d.efeito.vida > 0.0f) linhas.push_back({&fonts.negrito, "Restaura " + num(d.efeito.vida) + " de vida", 16 * s, cor::Vida, 2 * s});
        if (d.efeito.energia > 0.0f) linhas.push_back({&fonts.negrito, "Restaura " + num(d.efeito.energia) + " de energia", 16 * s, cor::Energia, 2 * s});
        if (!d.efeito.habilidade.empty() && c.habilidades) {
            if (const AbilityDef* ab = c.habilidades->find(d.efeito.habilidade)) {
                for (const std::string& t : wrap(fonts.texto, ab->descricao, 15 * s, texto)) linhas.push_back({&fonts.texto, t, 15 * s, rgb(ab->cor), 1 * s});
            }
        }
        if (d.efeito.antidoto) linhas.push_back({&fonts.negrito, "Antídoto: remove marcas e atordoamento", 15 * s, cor::Ok, 2 * s});
        if (d.efeito.recarga > 0.0f) {
            const float cd = inv.cooldown(d.id);
            linhas.push_back({&fonts.texto, "Recarga entre usos: " + num(d.efeito.recarga) + " s" + (cd > 0.0f ? "  (faltam " + num(std::ceil(cd)) + " s)" : ""), 14 * s,
                              cd > 0.0f ? cor::Ambar : cor::TextoFraco, 1 * s});
        }
        if (linhas.size() > antes) linhas.back().depois = 10 * s;
    }
    // [criacao] Para que serve (qualquer item que entre em receita) e o que rende desmontado.
    if (reg) {
        const size_t antes = linhas.size();
        const std::string uso = usedInText(*reg, d, 4);
        const std::string rende = quantitiesText(*reg, reg->salvage(d));
        if (!uso.empty()) {
            for (const std::string& t : wrap(fonts.texto, "Ajuda a criar: " + uso, 15 * s, texto)) linhas.push_back({&fonts.texto, t, 15 * s, cor::Ambar, 1 * s});
        }
        if (!rende.empty()) {
            for (const std::string& t : wrap(fonts.texto, "Desmontado rende: " + rende, 15 * s, texto)) linhas.push_back({&fonts.texto, t, 15 * s, cor::TextoFraco, 1 * s});
        }
        if (linhas.size() > antes) linhas.back().depois = 10 * s;
    }
    if (d.chave()) {
        linhas.push_back({&fonts.negrito, "Item de missão: não se descarta, não se vende, não pesa.", 14 * s, cor::Ambar, 8 * s});
    }
    if (inv.isFavorite(d.id)) linhas.push_back({&fonts.negrito, "Favorito: protegido contra descarte.", 14 * s, cor::Ambar, 6 * s});

    // [roupas] Conjunto: progresso e degraus de bônus (acesos quando atingidos).
    if (!d.conjunto.empty() && c.inv && c.inv->registry()) {
        if (const ItemSetDef* cj = c.inv->registry()->findSet(d.conjunto)) {
            const int tem = c.inv->setCount(cj->id);
            linhas.push_back({&fonts.negrito, cj->nome + " (" + std::to_string(tem) + "/" + std::to_string(cj->pecas.size()) + ")",
                              17 * s, rarityColor(Rarity::Raro), 2 * s});
            for (const ItemSetBonus& g : cj->bonus) {
                std::string t = std::to_string(g.pecas) + " peças:";
                for (int i = 0; i < kStats; ++i) {
                    const Stat st = static_cast<Stat>(i);
                    const float v = g.bonus.get(st);
                    if (v != 0.0f) t += std::string("  ") + formatStat(st, v, true) + " " + statName(st);
                }
                for (const std::string& parte : wrap(fonts.texto, t, 15 * s, texto)) {
                    linhas.push_back({&fonts.texto, parte, 15 * s, tem >= g.pecas ? cor::Ok : cor::TextoFraco, 1 * s});
                }
            }
            for (const std::string& t : wrap(fonts.texto, cj->lore, 14 * s, texto)) {
                linhas.push_back({&fonts.texto, t, 14 * s, cor::TextoFraco, 1 * s});
            }
            linhas.back().depois = 10 * s;
        }
    }

    // Requisitos (vermelho quando o personagem não atende).
    const ItemRequirements& rq = d.requisitos;
    if (!rq.racas.empty()) {
        std::string nomes;
        for (const std::string& id : rq.racas) {
            const RaceDef* r = c.racas ? c.racas->find(id) : nullptr;
            nomes += (nomes.empty() ? "" : ", ") + (r ? r->nome : id);
        }
        const bool ok = std::find(rq.racas.begin(), rq.racas.end(), c.quem.racaId) != rq.racas.end();
        for (const std::string& t : wrap(fonts.texto, "Raças: " + nomes, 15 * s, texto)) {
            linhas.push_back({&fonts.texto, t, 15 * s, ok ? cor::TextoFraco : cor::Erro, 1 * s});
        }
    }
    if (rq.nivel > 1) {
        linhas.push_back({&fonts.texto, "Nível " + std::to_string(rq.nivel), 15 * s, c.quem.nivel >= rq.nivel ? cor::TextoFraco : cor::Erro, 1 * s});
    }
    const char* attrs[] = {"forca", "agilidade", "intelecto", "vigor", "tecnologia", "magia"};
    const char* attrNomes[] = {"Força", "Agilidade", "Intelecto", "Vigor", "Tecnologia", "Magia"};
    for (int i = 0; i < 6; ++i) {
        const int min = attributeValue(rq.minimo, attrs[i]);
        if (min <= 0) continue;
        const int tem = attributeValue(c.quem.atributos, attrs[i]);
        linhas.push_back({&fonts.texto, std::string(attrNomes[i]) + " " + std::to_string(min) + " (você: " + std::to_string(tem) + ")", 15 * s,
                          tem >= min ? cor::TextoFraco : cor::Erro, 1 * s});
    }
    linhas.push_back({&fonts.texto, std::string("Peso ") + (d.chave() ? "0" : num(d.peso)) + " kg  ·  Valor " + std::to_string(d.valor) + " créditos", 15 * s,
                      cor::TextoFraco, 8 * s});
    std::string dica;
    if (equipado) dica = "Clique ou Enter: desequipar  ·  F: favoritar";
    else if (d.equipavel()) dica = "Clique ou Enter: equipar  ·  Z: desmontar  ·  C: receitas  ·  F: favoritar";
    else if (d.consumivel()) dica = "Clique ou Enter: usar  ·  C: receitas  ·  F: favoritar";
    else if (!d.chave()) dica = "C: ver receitas  ·  F: favoritar  ·  X: descartar";
    if (!dica.empty()) {
        for (const std::string& t : wrap(fonts.negrito, dica, 13 * s, texto)) linhas.push_back({&fonts.negrito, t, 13 * s, cor::Ciano, 0});
    }

    float altura = 2 * pad;
    for (const Linha& ln : linhas) altura += ln.tam + 4 * s + ln.depois;

    float x = ancora.x + ancora.width + 12 * s;
    if (x + largura > screenW() - 8 * s) x = ancora.x - largura - 12 * s;
    const float y = std::clamp(ancora.y, 8 * s, std::max(8 * s, screenH() - altura - 8 * s));
    const Rectangle r{x, y, largura, altura};
    DrawRectangleRec(Rectangle{r.x + 6 * s, r.y + 8 * s, r.width, r.height}, withAlpha(BLACK, 0.45f));  // sombra
    fillChamfer(r, 12 * s, Color{8, 10, 24, 248});
    strokeChamfer(r, 12 * s, 2 * s, withAlpha(rc, 0.9f));
    DrawRectangleGradientH(static_cast<int>(r.x), static_cast<int>(r.y), static_cast<int>(r.width), static_cast<int>(4 * s), withAlpha(rc, 0.9f), withAlpha(rc, 0.0f));
    drawRaritySymbol(d.raridade, Vector2{r.x + r.width - 20 * s, r.y + 24 * s}, 7.0f * s, withAlpha(rc, 0.95f));
    float ty = r.y + pad;
    for (const Linha& ln : linhas) {
        if (!ln.valor.empty() || ln.seta != 0 || !ln.delta.empty()) {
            // Linha de atributo: rótulo à esquerda, valor e (na comparação) seta + delta à direita.
            text(*ln.f, ln.t, Vector2{r.x + pad, ty}, ln.tam, cor::TextoFraco);
            const float xv = r.x + r.width - pad;
            float xd = xv;
            if (!ln.delta.empty()) {
                const Color cd = deltaColor(static_cast<float>(ln.seta));
                const Vector2 md = measure(fonts.negrito, ln.delta, ln.tam);
                xd = xv - md.x;
                text(fonts.negrito, ln.delta, Vector2{xd, ty}, ln.tam, cd);
                if (ln.seta != 0) {  // triângulo para cima (ganha) ou para baixo (perde)
                    const float cx = xd - 12 * s;
                    const float cy = ty + ln.tam * 0.55f;
                    const float h = 5 * s;
                    if (ln.seta > 0) drawTri({cx - h, cy + h * 0.8f}, {cx + h, cy + h * 0.8f}, {cx, cy - h}, cd);
                    else drawTri({cx - h, cy - h * 0.8f}, {cx + h, cy - h * 0.8f}, {cx, cy + h}, cd);
                    xd = cx - h - 8 * s;
                } else {
                    xd -= 8 * s;
                }
            }
            const Vector2 mv = measure(fonts.negrito, ln.valor, ln.tam);
            text(fonts.negrito, ln.valor, Vector2{xd - mv.x, ty}, ln.tam, ln.c);
        } else {
            text(*ln.f, ln.t, Vector2{r.x + pad, ty}, ln.tam, ln.c);
        }
        ty += ln.tam + 4 * s + ln.depois;
    }
}

} // namespace warlock::fe::ui
