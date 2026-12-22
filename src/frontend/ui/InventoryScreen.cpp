#include "ui/InventoryScreen.hpp"

#include <algorithm>
#include <cctype>
#include <cmath>
#include <cstdio>
#include <cstdlib>

#include "progression/Progression.hpp"
#include "ui/WeaponIcon.hpp"

namespace warlock::fe::ui {

namespace {
constexpr int kColunas = 6;

Color rgb(const std::array<uint8_t, 3>& c) { return Color{c[0], c[1], c[2], 255}; }

std::string num(float v) {
    char buf[32];
    if (std::fabs(v - std::round(v)) < 0.05f) std::snprintf(buf, sizeof(buf), "%d", static_cast<int>(std::round(v)));
    else std::snprintf(buf, sizeof(buf), "%.1f", static_cast<double>(v));
    return buf;
}

std::string sinal(float v) { return (v >= 0.0f ? "+" : "") + num(v); }

bool keyPressedAny(std::initializer_list<int> teclas) {
    for (int k : teclas) {
        if (IsKeyPressed(k) || IsKeyPressedRepeat(k)) return true;
    }
    return false;
}

struct Linha {
    const Font* f;
    std::string t;
    float tam;
    Color c;
    float depois;  // espaço extra abaixo
};

void bonusLines(const ItemBonus& b, float tam, const Font* f, std::vector<Linha>& out) {
    auto add = [&](float v, const std::string& rotulo, bool pct) {
        if (v == 0.0f) return;
        const std::string t = pct ? sinal(v * 100.0f) + "% " + rotulo : sinal(v) + " " + rotulo;
        out.push_back({f, t, tam, v > 0.0f ? cor::Ok : cor::Erro, 2.0f});
    };
    add(b.dano, "Dano", false);
    add(b.defesa, "Defesa", false);
    add(b.vida, "Vida máxima", false);
    add(b.energia, "Energia máxima", false);
    add(b.velocidade, "Velocidade", true);
}

// [#94] Bloco de arma do tooltip: categoria e mundo, dano, alcance, recarga, DPS (com a diferença para
// a arma equipada), tipo de dano, golpes do estilo e efeitos com a chance de cada um.
std::string cap(std::string t) {
    if (!t.empty()) t[0] = static_cast<char>(std::toupper(static_cast<unsigned char>(t[0])));
    return t;
}

float weaponDps(const CombatDefs& cd, const ItemDef& d) {
    const WeaponDef* w = cd.find(d.armaCombate);
    return w && w->recarga > 0.0f ? (w->dano + d.bonus.dano) / w->recarga : 0.0f;
}

void weaponLines(const Fonts& fonts, const CombatDefs& cd, const ItemDef& d, const ItemDef* equipada, float s, float largura,
                 std::vector<Linha>& out) {
    const WeaponDef* w = cd.find(d.armaCombate);
    if (!w) return;
    static const std::pair<const char*, const char*> kMundos[] = {{"vertice", "Vértice"}, {"eldoria", "Eldoria"}, {"hibrido", "Híbrida"}};
    std::string quem = cap(d.categoria);
    for (const auto& [id, nome] : kMundos) {
        if (d.mundo == id) quem += std::string("  ·  ") + nome;
    }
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
        } else if (d.slot == EquipSlot::Pernas) {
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
    }
}

void InventoryScreen::notify(const std::string& msg, bool ok) {
    avisoTexto_ = msg;
    avisoOk_ = ok;
    aviso_ = 2.8f;
}

InventoryScreen::Layout InventoryScreen::layout(int capacidade) const {
    Layout l;
    const float s = uiScale();
    l.s = s;
    const float W = 1000.0f * s;
    const float H = 700.0f * s;
    l.painel = Rectangle{(screenW() - W) * 0.5f, (screenH() - H) * 0.5f, W, H};
    l.abaGlossario = Rectangle{l.painel.x + 520.0f * s, l.painel.y + 26.0f * s, 190.0f * s, 38.0f * s};  // [glossario]
    const float topo = l.painel.y + 96.0f * s;
    const float xEq = l.painel.x + 30.0f * s;
    for (int i = 0; i < kEquipSlots; ++i) {
        l.equip[i] = Rectangle{xEq, topo + static_cast<float>(i) * 70.0f * s, 320.0f * s, 60.0f * s};
    }
    const float cel = 88.0f * s;
    const float esp = 10.0f * s;
    const float xG = l.painel.x + 390.0f * s;
    for (int i = 0; i < capacidade; ++i) {
        const float col = static_cast<float>(i % kColunas);
        const float lin = static_cast<float>(i / kColunas);
        l.grade.push_back(Rectangle{xG + col * (cel + esp), topo + lin * (cel + esp), cel, cel});
    }
    const int linhas = (capacidade + kColunas - 1) / kColunas;
    const float fimGrade = topo + static_cast<float>(linhas) * (cel + esp);
    l.peso = Rectangle{xG, fimGrade + 34.0f * s, kColunas * cel + (kColunas - 1) * esp, 12.0f * s};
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

InventoryScreen::Action InventoryScreen::update(float dt, const Context& c, const UiSounds* sons) {
    tempo_ += dt;
    aviso_ = std::max(0.0f, aviso_ - dt);
    if (!c.inv) return {};
    if (IsKeyPressed(KEY_I)) return Action{Action::Tipo::Fechar};

    const int cap = c.inv->capacidade();
    const Layout l = layout(cap);
    // [glossario] G ou clique na aba abre o glossário.
    if (IsKeyPressed(KEY_G) ||
        (IsMouseButtonPressed(MOUSE_BUTTON_LEFT) && CheckCollisionPointRec(GetMousePosition(), l.abaGlossario))) {
        return Action{Action::Tipo::Glossario};
    }
    const int antesSel = sel_;
    const int antesEq = selEquip_;
    const bool antesFoco = focoEquip_;

    // Mouse: passar por cima seleciona.
    const Vector2 mouse = GetMousePosition();
    const bool moveu = std::fabs(mouse.x - ultimoMouse_.x) + std::fabs(mouse.y - ultimoMouse_.y) > 0.5f;
    ultimoMouse_ = mouse;
    int sobreGrade = -1;
    int sobreEquip = -1;
    for (int i = 0; i < cap; ++i) {
        if (CheckCollisionPointRec(mouse, l.grade[static_cast<size_t>(i)])) sobreGrade = i;
    }
    for (int i = 0; i < kEquipSlots; ++i) {
        if (CheckCollisionPointRec(mouse, l.equip[i])) sobreEquip = i;
    }
    if (moveu) {
        mostrarTooltip_ = sobreGrade >= 0 || sobreEquip >= 0;
        if (sobreGrade >= 0) {
            focoEquip_ = false;
            sel_ = sobreGrade;
        } else if (sobreEquip >= 0) {
            focoEquip_ = true;
            selEquip_ = sobreEquip;
        }
    }

    // Teclado.
    bool teclou = false;
    if (IsKeyPressed(KEY_TAB)) {
        focoEquip_ = !focoEquip_;
        teclou = true;
    }
    if (focoEquip_) {
        if (keyPressedAny({KEY_UP, KEY_W})) selEquip_ = std::max(0, selEquip_ - 1), teclou = true;
        if (keyPressedAny({KEY_DOWN, KEY_S})) selEquip_ = std::min(kEquipSlots - 1, selEquip_ + 1), teclou = true;
        if (keyPressedAny({KEY_RIGHT, KEY_D})) {
            focoEquip_ = false;
            sel_ = std::min(cap - 1, std::min(selEquip_, (cap - 1) / kColunas) * kColunas);
            teclou = true;
        }
    } else {
        if (keyPressedAny({KEY_LEFT, KEY_A})) {
            if (sel_ % kColunas == 0) {
                focoEquip_ = true;
                selEquip_ = std::min(kEquipSlots - 1, sel_ / kColunas);
            } else {
                --sel_;
            }
            teclou = true;
        }
        if (keyPressedAny({KEY_RIGHT, KEY_D})) sel_ = std::min(cap - 1, sel_ + 1), teclou = true;
        if (keyPressedAny({KEY_UP, KEY_W}) && sel_ - kColunas >= 0) sel_ -= kColunas, teclou = true;
        if (keyPressedAny({KEY_DOWN, KEY_S}) && sel_ + kColunas < cap) sel_ += kColunas, teclou = true;
    }
    if (teclou) mostrarTooltip_ = true;
    if (sons && (sel_ != antesSel || selEquip_ != antesEq || focoEquip_ != antesFoco)) sons->hover();

    // Clique (esquerdo ou direito) age no espaço sob o mouse, mesmo sem ter
    // movido o mouse até ele (o foco segue o clique). Descartar só pelo teclado:
    // o clique direito descartava e o item sumia em vez de ser equipado.
    const bool clique = IsMouseButtonPressed(MOUSE_BUTTON_LEFT) || IsMouseButtonPressed(MOUSE_BUTTON_RIGHT);
    if (clique && (sobreGrade >= 0 || sobreEquip >= 0)) {
        focoEquip_ = sobreGrade < 0;
        if (sobreGrade >= 0) sel_ = sobreGrade;
        else selEquip_ = sobreEquip;
        mostrarTooltip_ = true;
        return actionFor(c);
    }
    if (keyPressedAny({KEY_ENTER, KEY_KP_ENTER, KEY_E, KEY_SPACE})) return actionFor(c);
    if ((IsKeyPressed(KEY_X) || IsKeyPressed(KEY_DELETE)) && !focoEquip_ && !c.inv->slot(sel_).empty()) {
        Action a;
        a.tipo = Action::Tipo::Descartar;
        a.espaco = sel_;
        return a;
    }
    return {};
}

// --- Desenho -----------------------------------------------------------------------
void InventoryScreen::draw(const Fonts& fonts, const Context& c) const {
    if (!c.inv) return;
    const Inventory& inv = *c.inv;
    const ItemRegistry* reg = inv.registry();
    const Layout l = layout(inv.capacidade());
    const float s = l.s;
    const float a = easeOutCubic(clamp01(tempo_ / 0.25f));

    // Fundo: o jogo congelado escurecido.
    DrawRectangle(0, 0, static_cast<int>(screenW()), static_cast<int>(screenH()), withAlpha(cor::Fundo, 0.62f * a));
    drawVignette(0.6f * a);
    Rectangle p = l.painel;
    p.y += (1.0f - a) * 24.0f * s;
    drawPanel(p, cor::Ciano, a, 20.0f * s);
    const float dy = p.y - l.painel.y;

    // Cabeçalho.
    glowText(fonts.titulo, "INVENTÁRIO", Vector2{p.x + 30 * s, p.y + 22 * s}, 40 * s, withAlpha(cor::Ciano, a), 0.8f);
    const std::string quem = c.nomeJogador;
    text(fonts.texto, quem, Vector2{p.x + 300 * s, p.y + 36 * s}, 18 * s, withAlpha(cor::TextoFraco, a));
    const std::string creditos = std::to_string(inv.moeda()) + " créditos";
    const Vector2 mc = measure(fonts.negrito, creditos, 24 * s);
    const float xc = p.x + p.width - 30 * s - mc.x;
    DrawCircleV(Vector2{xc - 18 * s, p.y + 42 * s}, 9 * s, withAlpha(cor::Ambar, a));
    DrawCircleV(Vector2{xc - 18 * s, p.y + 42 * s}, 5 * s, withAlpha(Color{120, 80, 10, 255}, a));
    text(fonts.negrito, creditos, Vector2{xc, p.y + 30 * s}, 24 * s, withAlpha(cor::Ambar, a));
    DrawLineEx(Vector2{p.x + 30 * s, p.y + 78 * s}, Vector2{p.x + p.width - 30 * s, p.y + 78 * s}, 1.5f * s,
               withAlpha(cor::Ciano, 0.25f * a));
    {  // [glossario] aba para o glossário
        Rectangle r = l.abaGlossario;
        r.y += dy;
        const bool sobre = CheckCollisionPointRec(GetMousePosition(), r);
        fillChamfer(r, 8 * s, withAlpha(sobre ? Color{30, 22, 64, 255} : cor::Painel, 0.9f * a));
        strokeChamfer(r, 8 * s, 1.2f * s, withAlpha(cor::Violeta, (sobre ? 1.0f : 0.6f) * a));
        const std::string t = "GLOSSÁRIO [G]";
        const Vector2 m = measure(fonts.negrito, t, 17 * s);
        text(fonts.negrito, t, Vector2{r.x + (r.width - m.x) * 0.5f, r.y + (r.height - m.y) * 0.5f}, 17 * s,
             withAlpha(cor::Violeta, a));
    }

    // Equipamento.
    for (int i = 0; i < kEquipSlots; ++i) {
        Rectangle r = l.equip[i];
        r.y += dy;
        const EquipSlot es = static_cast<EquipSlot>(i);
        const ItemStack& st = inv.equipped(es);
        const ItemDef* d = st.empty() || !reg ? nullptr : reg->find(st.id);
        const bool foco = focoEquip_ && selEquip_ == i;
        const Color destaque = d ? rarityColor(d->raridade) : cor::Desabilitado;
        fillChamfer(r, 10 * s, withAlpha(foco ? Color{24, 30, 60, 255} : cor::Painel, 0.9f * a));
        strokeChamfer(r, 10 * s, foco ? 2.5f * s : 1.2f * s, withAlpha(foco ? cor::Ciano : destaque, (foco ? 1.0f : 0.55f) * a));
        const Rectangle icone{r.x + 6 * s, r.y + 6 * s, r.height - 12 * s, r.height - 12 * s};
        DrawRectangleRec(icone, withAlpha(Color{0, 0, 0, 255}, 0.35f * a));
        if (d) drawItemIcon(*d, icone, a);
        text(fonts.texto, equipSlotName(es), Vector2{icone.x + icone.width + 12 * s, r.y + 8 * s}, 14 * s,
             withAlpha(cor::TextoFraco, a));
        text(d ? fonts.negrito : fonts.texto, d ? d->nome : "vazio", Vector2{icone.x + icone.width + 12 * s, r.y + 28 * s},
             18 * s, withAlpha(d ? cor::Texto : cor::Desabilitado, a));
    }

    // Resumo dos bônus do equipamento.
    {
        const ItemBonus b = inv.bonus();
        float y = l.equip[kEquipSlots - 1].y + dy + 60 * s + 22 * s;
        text(fonts.negrito, "BÔNUS DO EQUIPAMENTO", Vector2{l.equip[0].x, y}, 15 * s, withAlpha(cor::Violeta, a));
        y += 24 * s;
        const std::pair<const char*, std::string> itens[] = {
            {"Dano", sinal(b.dano)},
            {"Defesa", sinal(b.defesa)},
            {"Vida", sinal(b.vida)},
            {"Energia", sinal(b.energia)},
            {"Velocidade", sinal(b.velocidade * 100.0f) + "%"},
        };
        float x = l.equip[0].x;
        int k = 0;
        for (const auto& [rotulo, valor] : itens) {
            const float cx = x + static_cast<float>(k % 2) * 165 * s;
            const float cy = y + static_cast<float>(k / 2) * 24 * s;
            text(fonts.texto, rotulo, Vector2{cx, cy}, 16 * s, withAlpha(cor::TextoFraco, a));
            text(fonts.negrito, valor, Vector2{cx + 96 * s, cy}, 16 * s, withAlpha(cor::Texto, a));
            ++k;
        }
    }

    // Mochila.
    text(fonts.negrito, "MOCHILA", Vector2{l.grade.front().x, l.grade.front().y + dy - 24 * s}, 15 * s,
         withAlpha(cor::Violeta, a));
    text(fonts.negrito, "EQUIPAMENTO", Vector2{l.equip[0].x, l.equip[0].y + dy - 24 * s}, 15 * s,
         withAlpha(cor::Violeta, a));
    for (int i = 0; i < inv.capacidade(); ++i) {
        Rectangle r = l.grade[static_cast<size_t>(i)];
        r.y += dy;
        const ItemStack& st = inv.slot(i);
        const ItemDef* d = st.empty() || !reg ? nullptr : reg->find(st.id);
        const bool foco = !focoEquip_ && sel_ == i;
        fillChamfer(r, 8 * s, withAlpha(foco ? Color{24, 30, 60, 255} : Color{12, 14, 32, 255}, 0.92f * a));
        if (d) {
            const Color rc = rarityColor(d->raridade);
            DrawRectangleGradientV(static_cast<int>(r.x), static_cast<int>(r.y + r.height * 0.55f),
                                   static_cast<int>(r.width), static_cast<int>(r.height * 0.45f), withAlpha(rc, 0.0f),
                                   withAlpha(rc, 0.18f * a));
            drawItemIcon(*d, Rectangle{r.x + 14 * s, r.y + 12 * s, r.width - 28 * s, r.height - 28 * s}, a);
            if (st.qtd > 1) {
                const std::string q = "x" + std::to_string(st.qtd);
                const Vector2 mq = measure(fonts.negrito, q, 16 * s);
                text(fonts.negrito, q, Vector2{r.x + r.width - mq.x - 8 * s, r.y + r.height - mq.y - 4 * s}, 16 * s,
                     withAlpha(cor::Texto, a));
            }
            if (d->equipavel() && checkRequirements(*d, c.quem) != EquipResult::Ok) {
                DrawCircleV(Vector2{r.x + 12 * s, r.y + 12 * s}, 5 * s, withAlpha(cor::Erro, a));  // não pode usar
            }
            strokeChamfer(r, 8 * s, foco ? 2.5f * s : 1.4f * s, withAlpha(foco ? cor::Ciano : rc, (foco ? 1.0f : 0.6f) * a));
        } else {
            strokeChamfer(r, 8 * s, foco ? 2.5f * s : 1.0f * s, withAlpha(foco ? cor::Ciano : cor::Desabilitado, (foco ? 1.0f : 0.4f) * a));
        }
    }

    // Peso.
    {
        Rectangle b = l.peso;
        b.y += dy;
        const float frac = inv.pesoMax() > 0.0f ? clamp01(inv.peso() / inv.pesoMax()) : 0.0f;
        const Color cp = frac > 0.9f ? cor::Erro : (frac > 0.7f ? cor::Ambar : cor::Ciano);
        text(fonts.texto, "Peso", Vector2{b.x, b.y - 24 * s}, 16 * s, withAlpha(cor::TextoFraco, a));
        const std::string pt = num(inv.peso()) + " / " + num(inv.pesoMax()) + " kg";
        const Vector2 mp = measure(fonts.negrito, pt, 16 * s);
        text(fonts.negrito, pt, Vector2{b.x + b.width - mp.x, b.y - 24 * s}, 16 * s, withAlpha(cp, a));
        segmentedBar(b, inv.peso(), inv.pesoMax(), 30, cp, a);
        const std::string livres = std::to_string(inv.freeSlots()) + " espaços livres";
        text(fonts.texto, livres, Vector2{b.x, b.y + 20 * s}, 15 * s, withAlpha(cor::TextoFraco, a));
    }

    // Rodapé: ajuda e aviso.
    {
        float x = p.x + 30 * s;
        const float y = p.y + p.height - 44 * s;
        const char* pares[][2] = {{"Clique/Enter", "equipar ou usar"}, {"X", "descartar"}, {"Tab", "equipamento"},
                                  {"G", "glossário"}, {"I/Esc", "fechar"}};
        for (const auto& par : pares) x += keyHint(fonts.texto, par[0], par[1], Vector2{x, y}, 16 * s, a) + 18 * s;
        if (aviso_ > 0.0f && !avisoTexto_.empty()) {
            const float aa = a * clamp01(aviso_ / 0.4f);
            const Vector2 m = measure(fonts.negrito, avisoTexto_, 18 * s);
            text(fonts.negrito, avisoTexto_, Vector2{p.x + p.width - 30 * s - m.x, y}, 18 * s,
                 withAlpha(avisoOk_ ? cor::Ok : cor::Erro, aa));
        }
    }

    // Tooltip do item em foco.
    if (mostrarTooltip_ && reg) {
        if (focoEquip_) {
            const ItemStack& st = inv.equipped(static_cast<EquipSlot>(selEquip_));
            if (const ItemDef* d = st.empty() ? nullptr : reg->find(st.id)) {
                Rectangle r = l.equip[selEquip_];
                r.y += dy;
                drawTooltip(fonts, c, *d, 1, r, true);
            }
        } else {
            const ItemStack& st = inv.slot(sel_);
            if (const ItemDef* d = st.empty() ? nullptr : reg->find(st.id)) {
                Rectangle r = l.grade[static_cast<size_t>(sel_)];
                r.y += dy;
                drawTooltip(fonts, c, *d, st.qtd, r, false);
            }
        }
    }
}

void InventoryScreen::drawTooltip(const Fonts& fonts, const Context& c, const ItemDef& d, int qtd, Rectangle ancora,
                                  bool equipado) const {
    const float s = uiScale();
    const float largura = 340 * s;
    const float pad = 16 * s;
    const float texto = largura - 2 * pad;
    const Color rc = rarityColor(d.raridade);

    std::vector<Linha> linhas;
    linhas.push_back({&fonts.negrito, d.nome, 22 * s, rc, 2 * s});
    std::string sub = std::string(rarityName(d.raridade)) + "  ·  " + itemTypeName(d.tipo);
    if (d.equipavel()) sub += "  ·  " + std::string(equipSlotName(d.slot));
    if (qtd > 1) sub += "  ·  x" + std::to_string(qtd);
    linhas.push_back({&fonts.texto, sub, 15 * s, cor::TextoFraco, 10 * s});
    for (const std::string& t : wrap(fonts.texto, d.descricao, 16 * s, texto)) {
        linhas.push_back({&fonts.texto, t, 16 * s, cor::Texto, 1 * s});
    }
    linhas.back().depois = 10 * s;
    if (d.tipo == ItemType::Arma && c.combate) {  // [#94]
        const ItemDef* equipada = nullptr;
        if (c.inv && c.inv->registry() && !c.inv->equipped(EquipSlot::Arma).empty()) {
            equipada = c.inv->registry()->find(c.inv->equipped(EquipSlot::Arma).id);
        }
        weaponLines(fonts, *c.combate, d, equipado ? nullptr : equipada, s, texto, linhas);
    }
    const size_t antesBonus = linhas.size();
    bonusLines(d.bonus, 17 * s, &fonts.negrito, linhas);
    if (d.efeito.vida > 0.0f) linhas.push_back({&fonts.negrito, "Restaura " + num(d.efeito.vida) + " de vida", 17 * s, cor::Vida, 2 * s});
    if (d.efeito.energia > 0.0f) {
        linhas.push_back({&fonts.negrito, "Restaura " + num(d.efeito.energia) + " de energia", 17 * s, cor::Energia, 2 * s});
    }
    if (linhas.size() > antesBonus) linhas.back().depois = 10 * s;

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
        linhas.push_back({&fonts.texto, "Nível " + std::to_string(rq.nivel), 15 * s,
                          c.quem.nivel >= rq.nivel ? cor::TextoFraco : cor::Erro, 1 * s});
    }
    const char* attrs[] = {"forca", "agilidade", "intelecto", "vigor", "tecnologia", "magia"};
    const char* attrNomes[] = {"Força", "Agilidade", "Intelecto", "Vigor", "Tecnologia", "Magia"};
    for (int i = 0; i < 6; ++i) {
        const int min = attributeValue(rq.minimo, attrs[i]);
        if (min <= 0) continue;
        const int tem = attributeValue(c.quem.atributos, attrs[i]);
        linhas.push_back({&fonts.texto, std::string(attrNomes[i]) + " " + std::to_string(min) + " (você: " +
                                            std::to_string(tem) + ")",
                          15 * s, tem >= min ? cor::TextoFraco : cor::Erro, 1 * s});
    }
    linhas.push_back({&fonts.texto, "Peso " + num(d.peso) + " kg  ·  Valor " + std::to_string(d.valor) + " créditos",
                      15 * s, cor::TextoFraco, 8 * s});
    std::string dica;
    if (equipado) dica = "Clique ou Enter: desequipar";
    else if (d.equipavel()) dica = "Clique ou Enter: equipar";
    else if (d.consumivel()) dica = "Clique ou Enter: usar";
    if (!dica.empty()) linhas.push_back({&fonts.negrito, dica, 15 * s, cor::Ciano, 0});

    float altura = 2 * pad;
    for (const Linha& ln : linhas) altura += ln.tam + 4 * s + ln.depois;

    float x = ancora.x + ancora.width + 12 * s;
    if (x + largura > screenW() - 8 * s) x = ancora.x - largura - 12 * s;
    float y = std::clamp(ancora.y, 8 * s, std::max(8 * s, screenH() - altura - 8 * s));
    const Rectangle r{x, y, largura, altura};
    DrawRectangleRec(Rectangle{r.x + 6 * s, r.y + 8 * s, r.width, r.height}, withAlpha(BLACK, 0.45f));  // sombra
    fillChamfer(r, 12 * s, Color{8, 10, 24, 246});
    strokeChamfer(r, 12 * s, 2 * s, withAlpha(rc, 0.9f));
    DrawRectangleGradientH(static_cast<int>(r.x), static_cast<int>(r.y), static_cast<int>(r.width), static_cast<int>(4 * s),
                           withAlpha(rc, 0.9f), withAlpha(rc, 0.0f));
    float ty = r.y + pad;
    for (const Linha& ln : linhas) {
        text(*ln.f, ln.t, Vector2{r.x + pad, ty}, ln.tam, ln.c);
        ty += ln.tam + 4 * s + ln.depois;
    }
}

} // namespace warlock::fe::ui
