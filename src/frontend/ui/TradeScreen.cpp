#include "ui/TradeScreen.hpp"

#include <algorithm>
#include <cmath>
#include <cstdio>

#include "item/ItemView.hpp"
#include "ui/InventoryScreen.hpp"  // rarityColor, drawItemIcon

namespace warlock::fe::ui {

void TradeScreen::enter(Modo m) {
    modo_ = m;
    foco_ = 0;
    sel_ = 0;
    aviso_ = 0.0f;
    confirmar_ = -1;
    oferta_ = -1;
    ultimoMouse_ = GetMousePosition();
}

void TradeScreen::notify(const std::string& msg, bool ok) {
    avisoTexto_ = msg;
    avisoOk_ = ok;
    aviso_ = 2.5f;
}

int TradeScreen::quantos(const Context& c, int lado) const {
    if (lado == 0) return c.mochila->capacidade();
    return modo_ == Modo::Bau ? c.bau->capacidade() : static_cast<int>(c.loja->estoque.size());
}

const ItemDef* TradeScreen::itemEm(const Context& c, int lado, int i, int* qtd) const {
    if (qtd) *qtd = 0;
    if (i < 0 || i >= quantos(c, lado)) return nullptr;
    if (lado == 1 && modo_ != Modo::Bau) return c.mochila->registry()->find(c.loja->estoque[static_cast<size_t>(i)]);
    const Inventory& inv = lado == 0 ? *c.mochila : *c.bau;
    const ItemStack& st = inv.slot(i);
    if (st.empty()) return nullptr;
    if (qtd) *qtd = st.qtd;
    return inv.registry()->find(st.id);
}

TradeScreen::Layout TradeScreen::layout(const Context& c) const {
    Layout l;
    const float s = uiScale();
    l.s = s;
    l.painel = {screenW() * 0.5f - 660 * s, screenH() * 0.5f - 390 * s, 1320 * s, 780 * s};
    const float largura = 620 * s, altura = 500 * s, vao = 8 * s;
    for (int lado = 0; lado < 2; ++lado) {
        const int n = quantos(c, lado);
        const int linhas = std::max(4, (n + kColunas - 1) / kColunas);
        const float cel = std::min((largura - vao * (kColunas - 1)) / kColunas, (altura - vao * static_cast<float>(linhas - 1)) / static_cast<float>(linhas));
        const float x = l.painel.x + 30 * s + static_cast<float>(lado) * (largura + 20 * s) + (largura - kColunas * cel - (kColunas - 1) * vao) * 0.5f;
        const float y = l.painel.y + 100 * s;
        for (int i = 0; i < n; ++i) {
            l.lado[lado].push_back({x + static_cast<float>(i % kColunas) * (cel + vao), y + static_cast<float>(i / kColunas) * (cel + vao), cel, cel});
        }
    }
    l.detalhe = {l.painel.x + 30 * s, l.painel.y + 612 * s, 1260 * s, 120 * s};
    return l;
}

TradeScreen::Action TradeScreen::acaoTroca(const Context& c) {
    Action a;
    if (foco_ == 0) {
        const TradeResult r = canOffer(*c.mochila, sel_);
        if (r == TradeResult::Ok) oferta_ = oferta_ == sel_ ? -1 : sel_;
        else if (r != TradeResult::Vazio) notify(describe(r), false);
        return a;
    }
    const ItemDef* quer = itemEm(c, 1, sel_, nullptr);
    const ItemDef* da = oferta(c);
    if (!quer) return a;
    if (!da) {
        notify("Escolha antes a arma que você entrega", false);
        return a;
    }
    if (confirmar_ != sel_ && da->id != quer->id && c.loja->tradePrice(*da, *quer) <= c.mochila->moeda()) {
        confirmar_ = sel_;
        notify("Entregar " + da->nome + "? Clique de novo para confirmar", false);
        return a;
    }
    confirmar_ = -1;
    a.tipo = Action::Tipo::Trocar;
    a.espaco = oferta_;
    a.id = quer->id;
    return a;
}

TradeScreen::Action TradeScreen::acao(const Context& c, bool tudo) {
    using Tipo = Action::Tipo;
    if (modo_ == Modo::Troca) return acaoTroca(c);
    Action a;
    int qtd = 0;
    const ItemDef* d = itemEm(c, foco_, sel_, &qtd);
    if (!d) return a;
    a.espaco = sel_;
    a.qtd = tudo ? qtd : 1;
    if (modo_ == Modo::Bau) {
        a.tipo = foco_ == 0 ? Tipo::Guardar : Tipo::Retirar;
    } else if (foco_ == 0) {
        // Raro para cima pede um segundo clique: não há recompra.
        if (d->raridade >= Rarity::Raro && confirmar_ != sel_ && c.mochila->canSell(sel_) == DiscardResult::Ok) {
            confirmar_ = sel_;
            notify("Vender " + d->nome + "? Clique de novo para confirmar", false);
            return a;
        }
        a.tipo = Tipo::Vender;
    } else {
        a.tipo = Tipo::Comprar;
        a.id = d->id;
        if (tudo) a.qtd = std::max(1, std::min({5, c.mochila->moeda() / c.loja->price(*d), c.mochila->roomFor(d->id)}));
    }
    confirmar_ = -1;
    return a;
}

TradeScreen::Action TradeScreen::update(float dt, const Context& c, const UiSounds* sons) {
    aviso_ = std::max(0.0f, aviso_ - dt);
    Action fechar;
    fechar.tipo = Action::Tipo::Fechar;
    if (IsKeyPressed(KEY_I)) return fechar;
    const Layout l = layout(c);
    if (c.icons) {
        c.icons->beginFrame(3);
        for (int lado = 0; lado < 2; ++lado) {
            for (int i = 0; i < quantos(c, lado); ++i) {
                if (const ItemDef* d = itemEm(c, lado, i, nullptr)) c.icons->prepare(*d, c.quem.racaId);
            }
        }
    }
    const int antes = foco_ * 1000 + sel_;
    if (IsKeyPressed(KEY_TAB)) {
        foco_ = 1 - foco_;
        sel_ = 0;
    }
    auto tecla = [](int a, int b) { return IsKeyPressed(a) || IsKeyPressedRepeat(a) || IsKeyPressed(b) || IsKeyPressedRepeat(b); };
    int passo = 0;
    if (tecla(KEY_RIGHT, KEY_D)) passo = 1;
    if (tecla(KEY_LEFT, KEY_A)) passo = -1;
    if (tecla(KEY_DOWN, KEY_S)) passo = kColunas;
    if (tecla(KEY_UP, KEY_W)) passo = -kColunas;
    if (passo != 0) sel_ = std::clamp(sel_ + passo, 0, std::max(0, quantos(c, foco_) - 1));

    const Vector2 mouse = GetMousePosition();
    const bool mexeu = mouse.x != ultimoMouse_.x || mouse.y != ultimoMouse_.y;
    ultimoMouse_ = mouse;
    const bool clique = IsMouseButtonPressed(MOUSE_BUTTON_LEFT);
    bool clicou = false;
    for (int lado = 0; lado < 2; ++lado) {
        for (size_t i = 0; i < l.lado[lado].size(); ++i) {
            if ((mexeu || clique) && CheckCollisionPointRec(mouse, l.lado[lado][i])) {
                foco_ = lado;
                sel_ = static_cast<int>(i);
                clicou = clique;
            }
        }
    }
    if (foco_ * 1000 + sel_ != antes) {
        confirmar_ = -1;
        if (sons) sons->hover();
    }
    const bool tudo = IsKeyDown(KEY_LEFT_SHIFT) || IsKeyDown(KEY_RIGHT_SHIFT);
    if (clicou || IsKeyPressed(KEY_ENTER) || IsKeyPressed(KEY_E)) return acao(c, tudo);
    return {};
}

// O que aparece ao lado do item escolhido: quanto rende, quanto custa ou quanto falta na troca.
std::string TradeScreen::textoPreco(const Context& c, const ItemDef& d) const {
    if (modo_ == Modo::Bau) return {};
    if (modo_ == Modo::Troca) {
        if (foco_ == 0) {
            const TradeResult r = canOffer(*c.mochila, sel_);
            if (r != TradeResult::Ok) return describe(r);
            return "Abate " + std::to_string(static_cast<int>(std::floor(static_cast<float>(d.valor) * c.loja->fracaoTroca))) + " cr na troca";
        }
        const ItemDef* da = oferta(c);
        if (!da) return "Vale " + std::to_string(c.loja->price(d)) + " cr";
        if (da->id == d.id) return describe(TradeResult::MesmoItem);
        const int falta = c.loja->tradePrice(*da, d);
        return falta > 0 ? "Sua arma + " + std::to_string(falta) + " cr" : "Só a sua arma, sem troco";
    }
    if (foco_ == 0) {
        const DiscardResult r = c.mochila->canSell(sel_);
        return r == DiscardResult::Ok ? "Vende por " + std::to_string(c.mochila->sellValue(sel_)) + " cr" : describe(r);
    }
    return "Custa " + std::to_string(c.loja->price(d)) + " cr  (você tem " + std::to_string(c.mochila->count(d.id)) + ")";
}

void TradeScreen::draw(const Fonts& fonts, const Context& c) const {
    const Layout l = layout(c);
    const float s = l.s;
    DrawRectangle(0, 0, GetScreenWidth(), GetScreenHeight(), withAlpha(cor::Fundo, 0.72f));
    drawPanel(l.painel, cor::Ambar, 1.0f, 18 * s);
    const bool bau = modo_ == Modo::Bau, troca = modo_ == Modo::Troca;
    const ItemDef* ofertado = oferta(c);
    glowText(fonts.titulo, bau ? std::string("BAÚ") : c.loja->titulo, {l.painel.x + 30 * s, l.painel.y + 18 * s}, 34 * s, cor::Ambar);
    const std::string saldo = std::to_string(c.mochila->moeda()) + " créditos";
    text(fonts.negrito, saldo, {l.painel.x + l.painel.width - 30 * s - measure(fonts.negrito, saldo, 24 * s).x, l.painel.y + 26 * s}, 24 * s, cor::Ambar);
    char peso[64];
    std::snprintf(peso, sizeof(peso), "MOCHILA  %.1f / %.0f kg", static_cast<double>(c.mochila->peso()), static_cast<double>(c.mochila->pesoMax()));
    text(fonts.negrito, peso, {l.painel.x + 30 * s, l.painel.y + 68 * s}, 20 * s, cor::Ciano);
    text(fonts.negrito, bau ? "GUARDADO NO BAÚ" : troca ? "ARMAS PARA TROCA" : "À VENDA", {l.painel.x + 670 * s, l.painel.y + 68 * s}, 20 * s, cor::Magenta);

    for (int lado = 0; lado < 2; ++lado) {
        for (size_t i = 0; i < l.lado[lado].size(); ++i) {
            const Rectangle r = l.lado[lado][i];
            const bool foco = foco_ == lado && sel_ == static_cast<int>(i);
            int qtd = 0;
            const ItemDef* d = itemEm(c, lado, static_cast<int>(i), &qtd);
            // Na troca, o que não dá para entregar fica apagado.
            const bool apagado = troca && lado == 0 && d && canOffer(*c.mochila, static_cast<int>(i)) != TradeResult::Ok;
            const bool marcado = troca && lado == 0 && ofertado && oferta_ == static_cast<int>(i);
            fillChamfer(r, 8 * s, withAlpha(foco ? Color{24, 30, 60, 255} : Color{12, 14, 32, 255}, 0.92f));
            if (d) {
                const Color rc = rarityColor(d->raridade);
                DrawRectangleGradientV(static_cast<int>(r.x), static_cast<int>(r.y + r.height * 0.45f), static_cast<int>(r.width),
                                       static_cast<int>(r.height * 0.55f), withAlpha(rc, 0.0f), withAlpha(rc, 0.25f));
                const Rectangle ic{r.x + r.width * 0.1f, r.y + r.height * 0.06f, r.width * 0.8f, r.height * 0.8f};
                if (const Texture2D* tex = c.icons ? c.icons->get(*d, c.quem.racaId) : nullptr) {
                    DrawTexturePro(*tex, {0, 0, static_cast<float>(tex->width), -static_cast<float>(tex->height)}, ic, {0, 0}, 0.0f, WHITE);
                } else {
                    drawItemIcon(*d, ic);
                }
                if (qtd > 1) text(fonts.negrito, "x" + std::to_string(qtd), {r.x + 6 * s, r.y + r.height - 20 * s}, 16 * s, cor::Texto);
                if (lado == 0 && c.mochila->isFavorite(d->id)) drawRaritySymbol(Rarity::Lendario, {r.x + r.width - 12 * s, r.y + 12 * s}, 7 * s, cor::Ambar);
                if (lado == 1 && !bau) {
                    const int preco = ofertado ? c.loja->tradePrice(*ofertado, *d) : c.loja->price(*d);
                    const std::string t = std::to_string(preco);
                    text(fonts.negrito, t, {r.x + r.width - 6 * s - measure(fonts.negrito, t, 15 * s).x, r.y + r.height - 18 * s}, 15 * s,
                         preco <= c.mochila->moeda() || (troca && !ofertado) ? cor::Ambar : cor::Erro);
                }
                if (d->equipavel() && checkRequirements(*d, c.quem) != EquipResult::Ok) {
                    DrawCircleV({r.x + 11 * s, r.y + 11 * s}, 4.5f * s, cor::Erro);  // não pode usar (como no inventário)
                }
                if (apagado) fillChamfer(r, 8 * s, withAlpha(cor::Fundo, 0.65f));
            }
            strokeChamfer(r, 8 * s, foco || marcado ? 2.5f * s : 1.0f * s,
                          marcado ? cor::Ok : foco ? cor::Ciano : withAlpha(d ? rarityColor(d->raridade) : cor::Desabilitado, d ? 0.8f : 0.4f));
        }
    }

    drawPanel(l.detalhe, cor::Violeta, 0.9f, 10 * s);
    int qtd = 0;
    if (const ItemDef* d = itemEm(c, foco_, sel_, &qtd)) {
        const float x = l.detalhe.x + 18 * s;
        text(fonts.negrito, d->nome, {x, l.detalhe.y + 10 * s}, 24 * s, rarityColor(d->raridade));
        float y = l.detalhe.y + 40 * s;
        for (const std::string& linha : wrap(fonts.texto, d->descricao, 17 * s, 820 * s)) {
            if (y > l.detalhe.y + 80 * s) break;
            text(fonts.texto, linha, {x, y}, 17 * s, cor::TextoFraco);
            y += 20 * s;
        }
        std::string funcao;
        if (const WeaponDef* w = d->tipo == ItemType::Arma && c.combate ? c.combate->find(d->armaCombate) : nullptr) {
            char dano[64];
            std::snprintf(dano, sizeof(dano), "Dano %.0f  ·  DPS %.1f", static_cast<double>(w->dano + d->bonus.dano),
                          static_cast<double>(weaponDps(*c.combate, *d)));
            funcao = dano;
        }
        for (const std::string& f : functionLines(*d, c.habilidades)) funcao += (funcao.empty() ? "" : "  ·  ") + f;
        if (!funcao.empty()) {
            const auto linhas = wrap(fonts.texto, funcao, 16 * s, 820 * s);
            if (!linhas.empty()) text(fonts.texto, linhas.front(), {x, l.detalhe.y + 96 * s}, 16 * s, cor::Ok);
        }
        std::string verbo = bau ? (foco_ == 0 ? "guardar" : "retirar") : (foco_ == 0 ? "vender" : "comprar");
        if (troca) verbo = foco_ == 0 ? (ofertado && oferta_ == sel_ ? "desmarcar" : "entregar esta") : "trocar";
        const std::string preco = textoPreco(c, *d);
        const float dx = l.detalhe.x + 880 * s;
        if (!preco.empty()) text(fonts.negrito, preco, {dx, l.detalhe.y + 16 * s}, 20 * s, cor::Ambar);
        const bool podeAgir = !troca || foco_ == 1 || canOffer(*c.mochila, sel_) == TradeResult::Ok;
        if (podeAgir) keyHint(fonts.texto, "Enter", verbo, {dx, l.detalhe.y + 52 * s}, 17 * s);
        const EquipResult req = d->equipavel() ? checkRequirements(*d, c.quem) : EquipResult::Ok;
        if (req != EquipResult::Ok) text(fonts.texto, describe(req), {dx, l.detalhe.y + (troca ? 86 : 100) * s}, 16 * s, cor::Erro);
        if (!troca) keyHint(fonts.texto, "Shift", !bau && foco_ == 1 ? verbo + " 5" : verbo + " a pilha", {dx, l.detalhe.y + 82 * s}, 17 * s);
    } else {
        text(fonts.texto, troca ? "Marque na mochila a arma que você entrega e escolha do outro lado a que quer. Arma na mão não entra: guarde antes."
                               : "Escolha um item. Clique para passar para o outro lado.", {l.detalhe.x + 18 * s, l.detalhe.y + 48 * s}, 18 * s, cor::TextoFraco);
    }
    float x = l.painel.x + 30 * s;
    const float y = l.painel.y + l.painel.height - 34 * s;
    x += keyHint(fonts.texto, "Tab", "trocar de lado", {x, y}, 16 * s) + 24 * s;
    keyHint(fonts.texto, "I / Esc", "fechar", {x, y}, 16 * s);
    if (aviso_ > 0.0f) {
        const float larg = measure(fonts.negrito, avisoTexto_, 20 * s).x;
        text(fonts.negrito, avisoTexto_, {l.painel.x + l.painel.width - 30 * s - larg, y}, 20 * s, avisoOk_ ? cor::Ok : cor::Erro);
    }
}

} // namespace warlock::fe::ui
