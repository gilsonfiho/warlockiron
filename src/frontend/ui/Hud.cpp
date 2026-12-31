#include "ui/Hud.hpp"

#include <algorithm>
#include <cmath>
#include <cstdio>

#include "ui/AbilityScreen.hpp"

namespace warlock::fe::ui {
namespace {
constexpr float kAvisoDuracao = 3.6f;
}

void Hud::reset() {
    tempo_ = 0.0f;
    vidaRastro_ = energiaRastro_ = vidaVista_ = energiaVista_ = -1.0f;
    ultimoDistrito_.clear();
    primeiroDistrito_ = true;
    aviso_ = -1.0f;
    prompt_ = 0.0f;
    ajuda_ = 0.0f;
}

void Hud::update(float dt, const Info& in) {
    tempo_ += dt;
    ajuda_ += dt;
    const float vf = in.vidaMax > 0 ? in.vida / in.vidaMax : 0.0f;
    const float ef = in.energiaMax > 0 ? in.energia / in.energiaMax : 0.0f;
    if (vidaVista_ < 0.0f) vidaVista_ = vidaRastro_ = vf;
    if (energiaVista_ < 0.0f) energiaVista_ = energiaRastro_ = ef;
    vidaVista_ = approach(vidaVista_, vf, 18.0f, dt);
    energiaVista_ = approach(energiaVista_, ef, 18.0f, dt);
    // O rastro desce devagar (mostra o quanto perdeu) e sobe junto.
    vidaRastro_ = vf > vidaRastro_ ? vf : approach(vidaRastro_, vf, 2.5f, dt);
    energiaRastro_ = ef > energiaRastro_ ? ef : approach(energiaRastro_, ef, 2.5f, dt);

    if (in.distritoId != ultimoDistrito_) {
        if (!in.distritoId.empty()) {
            avisoTexto_ = in.distritoNome;
            avisoCor_ = in.corDistrito;
            aviso_ = 0.0f;
        }
        ultimoDistrito_ = in.distritoId;
        primeiroDistrito_ = false;
    }
    if (aviso_ >= 0.0f) {
        aviso_ += dt;
        if (aviso_ > kAvisoDuracao) aviso_ = -1.0f;
    }
    if (!in.prompt.empty()) promptTexto_ = in.prompt;
    prompt_ = approach(prompt_, in.prompt.empty() ? 0.0f : 1.0f, 14.0f, dt);
}

void Hud::drawBars(const Fonts& fonts, const Info& in) const {
    const float s = uiScale();
    const Rectangle p{28 * s, 26 * s, 400 * s, 150 * s};
    drawPanel(p, cor::Ciano, 0.95f, 12.0f);
    // Losango da raça + nome.
    const Vector2 c{p.x + 30 * s, p.y + 34 * s};
    const float d = 11 * s;
    const Vector2 lz[4] = {{c.x, c.y - d}, {c.x + d, c.y}, {c.x, c.y + d}, {c.x - d, c.y}};
    fillConvex(lz, 4, in.corRaca);
    text(fonts.negrito, in.nome, Vector2{p.x + 52 * s, p.y + 16 * s}, 28 * s, cor::Texto);
    const float wn = measure(fonts.negrito, in.nome, 28 * s).x;
    text(fonts.texto, in.raca, Vector2{p.x + 62 * s + wn, p.y + 22 * s}, 21 * s, withAlpha(cor::Ciano, 0.85f));

    auto barra = [&](float y, const char* rot, float vista, float rastro, float val, float max, Color c1, Color c2) {
        const Rectangle r{p.x + 22 * s, y, p.width - 44 * s, 18 * s};
        const float k = 6 * s;
        fillChamfer(r, k, withAlpha(Color{20, 22, 46, 255}, 0.95f));
        if (rastro > vista) {
            fillChamfer(Rectangle{r.x, r.y, r.width * clamp01(rastro), r.height}, k, withAlpha(WHITE, 0.55f));
        }
        if (vista > 0.001f) {
            const Rectangle f{r.x, r.y, std::max(k * 2.0f, r.width * clamp01(vista)), r.height};
            fillChamfer(f, k, c1);
            DrawRectangleGradientH(static_cast<int>(f.x + k), static_cast<int>(f.y), static_cast<int>(std::max(0.0f, f.width - 2 * k)),
                                   static_cast<int>(f.height), withAlpha(c1, 0.0f), withAlpha(c2, 0.75f));
            DrawRectangleRec(Rectangle{f.x + k, f.y + 2 * s, std::max(0.0f, f.width - 2 * k), 3 * s}, withAlpha(WHITE, 0.3f));
        }
        // Marcas a cada 10%.
        for (int i = 1; i < 10; ++i) {
            DrawRectangleRec(Rectangle{r.x + r.width * static_cast<float>(i) / 10.0f, r.y + r.height * 0.55f, 1.0f, r.height * 0.45f},
                             withAlpha(cor::Fundo, 0.7f));
        }
        strokeChamfer(r, k, 1.0f, withAlpha(c1, 0.6f));
        char buf[48];
        std::snprintf(buf, sizeof(buf), "%.0f / %.0f", static_cast<double>(std::ceil(val)), static_cast<double>(max));
        text(fonts.negrito, rot, Vector2{r.x, r.y - 22 * s}, 17 * s, withAlpha(c1, 0.95f));
        const Vector2 m = measure(fonts.negrito, buf, 17 * s);
        text(fonts.negrito, buf, Vector2{r.x + r.width - m.x, r.y - 22 * s}, 17 * s, cor::Texto);
    };
    // Vida pisca quando baixa.
    const float baixa = in.vidaMax > 0 && in.vida / in.vidaMax < 0.25f ? 0.5f + 0.5f * std::sin(tempo_ * 8.0f) : 0.0f;
    barra(p.y + 78 * s, "VIDA", vidaVista_, vidaRastro_, in.vida, in.vidaMax, lerpColor(cor::Vida, WHITE, baixa * 0.4f),
          Color{255, 150, 110, 255});
    barra(p.y + 124 * s, "ENERGIA", energiaVista_, energiaRastro_, in.energia, in.energiaMax, cor::Energia,
          Color{150, 120, 255, 255});
}

void Hud::drawDistrict(const Fonts& fonts, const Info& in) const {
    const float s = uiScale();
    const float W = screenW();
    if (aviso_ < 0.0f || avisoTexto_.empty()) return;
    // Entra deslizando, fica, sai desbotando.
    const float t = aviso_;
    const float entra = easeOutCubic(t / 0.5f);
    const float sai = clamp01((kAvisoDuracao - t) / 0.7f);
    const float a = entra * sai;
    const float y = screenH() * 0.2f;
    const float tamS = 22 * s;
    const float tam = 56 * s;
    // Faixa escura atrás do texto para ler sobre qualquer cenário.
    const float bandaH = tam + 70 * s;
    const float bandaY = y - 16 * s;
    DrawRectangleGradientH(0, static_cast<int>(bandaY), static_cast<int>(W * 0.5f), static_cast<int>(bandaH),
                           withAlpha(cor::Fundo, 0.0f), withAlpha(cor::Fundo, 0.6f * a));
    DrawRectangleGradientH(static_cast<int>(W * 0.5f), static_cast<int>(bandaY), static_cast<int>(W * 0.5f) + 1,
                           static_cast<int>(bandaH), withAlpha(cor::Fundo, 0.6f * a), withAlpha(cor::Fundo, 0.0f));
    textCentered(fonts.negrito, "ENTRANDO EM", W * 0.5f, y - (1.0f - entra) * 10 * s, tamS, withAlpha(cor::TextoFraco, a));
    const Vector2 m = measure(fonts.titulo, avisoTexto_, tam);
    const float x = W * 0.5f - m.x * 0.5f;
    glowText(fonts.titulo, avisoTexto_, Vector2{x, y + 30 * s}, tam, withAlpha(avisoCor_, a), 1.1f);
    // Linhas que se abrem dos lados.
    const float lw = (m.x * 0.5f + 60 * s) * entra;
    const float ly = y + 30 * s + tam + 12 * s;
    DrawRectangleGradientH(static_cast<int>(W * 0.5f - lw), static_cast<int>(ly), static_cast<int>(lw), static_cast<int>(2 * s + 1),
                           withAlpha(avisoCor_, 0.0f), withAlpha(avisoCor_, a));
    DrawRectangleGradientH(static_cast<int>(W * 0.5f), static_cast<int>(ly), static_cast<int>(lw), static_cast<int>(2 * s + 1),
                           withAlpha(avisoCor_, a), withAlpha(avisoCor_, 0.0f));
}

void Hud::draw(const Fonts& fonts, const Info& in) const {
    const float s = uiScale();
    const float W = screenW();
    const float H = screenH();
    drawBars(fonts, in);
    drawDistrict(fonts, in);
    drawAbilities(fonts, in);  // [habilidades]

    // Minimapa no canto superior direito.
    const float lado = 230 * s;
    const Rectangle area{W - lado - 28 * s, 26 * s, lado, lado};
    if (in.minimapa) {
        mapa_.draw(fonts, area, in.px, in.pz, in.playerYaw, in.cameraYaw, in.pontos, in.distritoNome.c_str(),
                   in.distritoId.empty() ? cor::TextoFraco : in.corDistrito, tempo_);
    } else if (!in.distritoNome.empty()) {
        const Vector2 m = measure(fonts.negrito, in.distritoNome, 20 * s);
        text(fonts.negrito, in.distritoNome, Vector2{W - m.x - 32 * s, 32 * s}, 20 * s, in.corDistrito);
    }

    // Prompt de interação: pílula no centro, abaixo da mira.
    if (prompt_ > 0.01f && !promptTexto_.empty()) {
        const float a = prompt_;
        const float tam = 24 * s;
        const Vector2 m = measure(fonts.negrito, promptTexto_, tam);
        const float tecla = 40 * s;
        const float w = m.x + tecla + 44 * s;
        const Rectangle r{W * 0.5f - w * 0.5f, H * 0.70f + (1.0f - a) * 16 * s, w, 50 * s};
        fillChamfer(r, 10 * s, withAlpha(cor::Painel, 0.85f * a));
        strokeChamfer(r, 10 * s, 1.4f * s, withAlpha(cor::Ciano, 0.8f * a));
        const Rectangle k{r.x + 12 * s, r.y + 8 * s, tecla, r.height - 16 * s};
        const float pulso = 0.6f + 0.4f * std::sin(tempo_ * 5.0f);
        DrawRectangleRec(k, withAlpha(cor::Ciano, 0.25f * a * pulso + 0.1f));
        DrawRectangleLinesEx(k, 1.5f, withAlpha(cor::Ciano, a));
        textCentered(fonts.negrito, in.teclaPrompt, k.x + k.width * 0.5f, k.y + (k.height - tam) * 0.5f, tam, withAlpha(cor::Ciano, a));
        text(fonts.negrito, promptTexto_, Vector2{k.x + k.width + 14 * s, r.y + (r.height - tam) * 0.5f}, tam, withAlpha(cor::Texto, a));
    }

    // Ajuda de controles nos primeiros segundos.
    const float ajudaA = clamp01((14.0f - ajuda_) / 1.5f);
    if (ajudaA > 0.0f) {
        float x = 28 * s;
        const float y = H - 86 * s;  // acima da barra de XP
        const float t = 18 * s;
        DrawRectangleGradientH(0, static_cast<int>(y - 12 * s), static_cast<int>(W * 0.7f), static_cast<int>(44 * s),
                               withAlpha(cor::Fundo, 0.6f * ajudaA), withAlpha(cor::Fundo, 0.0f));
        const char* pares[][2] = {{"WASD", "mover"}, {"Shift", "correr"}, {"Espaço", "pular"}, {"Ctrl", "agachar"},
                                  {"Clique", in.golpeLeve.c_str()}, {"Direito", in.golpeForte.c_str()}, {"1-4 / K", "habilidades"},
                                  {"E", "interagir"}, {"H", "montaria"}, {"I", "inventário"}, {"M", "mapa"}, {"J", "missões"}, {"C", "personagem"}, {"Alt", "cursor"},
                                  {"Esc", "pausa"}, {"F3", "FPS"}};
        // Em janelas pequenas o texto não encolhe abaixo do mínimo legível:
        // aperta o espaço entre as dicas para a barra caber.
        float usado = 0.0f;
        for (const auto& p : pares) usado += measure(fonts.texto, p[0], t).x + 22 * s + measure(fonts.texto, p[1], t).x;
        const float vaos = static_cast<float>(std::size(pares) - 1);
        const float vao = std::clamp((W - 2 * x - usado) / vaos, 4 * s, 20 * s);
        for (const auto& p : pares) x += keyHint(fonts.texto, p[0], p[1], Vector2{x, y}, t, ajudaA) + vao;
    }

    if (in.mostrarFps) {
        char buf[32];
        std::snprintf(buf, sizeof(buf), "%d FPS", GetFPS());
        const float t = 18 * s;
        const Vector2 m = measure(fonts.negrito, buf, t);
        const float y = in.minimapa ? area.y + area.height + 46 * s : 60 * s;
        const int fps = GetFPS();
        const Color c = fps >= 55 ? cor::Ok : (fps >= 30 ? cor::Ambar : cor::Erro);
        text(fonts.negrito, buf, Vector2{W - m.x - 32 * s, y}, t, c);
    }
}

// [habilidades] Barra no rodapé, acima da barra de XP: um quadro por tecla,
// com varredura escura da recarga, segundos restantes e brilho do bônus ativo.
void Hud::drawAbilities(const Fonts& fonts, const Info& in) const {
    if (in.habilidades.empty()) return;
    const float s = uiScale();
    const float W = screenW();
    const float H = screenH();
    const int n = std::max(4, static_cast<int>(in.habilidades.size()));
    const float lado = 62 * s;
    const float gap = 12 * s;
    const float total = n * lado + (n - 1) * gap;
    const float x0 = W * 0.5f - total * 0.5f;
    const float y = H - 196 * s;
    if (!in.passiva.empty()) {
        const std::string t = "Passiva: " + in.passiva;
        const Vector2 m = measure(fonts.texto, t, 16 * s);
        text(fonts.texto, t, Vector2{W * 0.5f - m.x * 0.5f, y - 24 * s}, 16 * s, withAlpha(in.corPassiva, 0.9f));
    }
    for (int i = 0; i < n; ++i) {
        const Rectangle r{x0 + i * (lado + gap), y, lado, lado};
        const bool tem = i < static_cast<int>(in.habilidades.size()) && !in.habilidades[static_cast<size_t>(i)].vazia;
        fillChamfer(r, 8 * s, withAlpha(cor::Painel, tem ? 0.88f : 0.45f));
        const std::string propria = i < static_cast<int>(in.habilidades.size()) ? in.habilidades[static_cast<size_t>(i)].tecla : std::string();
        const std::string tecla = propria.empty() ? std::to_string(i + 1) : propria;
        if (!tem) {
            strokeChamfer(r, 8 * s, 1.0f * s, withAlpha(cor::TextoFraco, 0.35f));
            text(fonts.negrito, tecla, Vector2{r.x + 6 * s, r.y + 3 * s}, 15 * s, withAlpha(cor::TextoFraco, 0.5f));
            continue;
        }
        const Info::Habilidade& h = in.habilidades[static_cast<size_t>(i)];
        const Color c = h.bloqueada ? cor::TextoFraco : h.cor;
        // Símbolo na cor da habilidade no centro.
        const Vector2 m{r.x + lado * 0.5f, r.y + lado * 0.52f};
        drawAbilityIcon(h.icone, m, lado * 0.27f, withAlpha(c, h.bloqueada ? 0.25f : (h.semEnergia ? 0.45f : 0.85f)));
        if (h.ativa > 0.0f) {
            const float pulso = 0.6f + 0.4f * std::sin(tempo_ * 8.0f);
            strokeChamfer(Rectangle{r.x - 3 * s, r.y - 3 * s, r.width + 6 * s, r.height + 6 * s}, 10 * s, 2.5f * s,
                          withAlpha(h.cor, pulso));
        }
        if (h.recarga > 0.0f) {  // varredura de baixo para cima
            const float f = clamp01(h.recarga / std::max(0.01f, h.recargaTotal));
            DrawRectangleRec(Rectangle{r.x, r.y + r.height * (1.0f - f), r.width, r.height * f}, withAlpha(cor::Fundo, 0.7f));
            char buf[16];
            std::snprintf(buf, sizeof(buf), h.recarga >= 1.0f ? "%.0f" : "%.1f", h.recarga);
            textCentered(fonts.negrito, buf, m.x, m.y - 12 * s, 24 * s, cor::Texto);
        }
        if (h.bloqueada) {
            const std::string t = "Nv " + std::to_string(h.nivel);
            textCentered(fonts.negrito, t, m.x, m.y - 10 * s, 18 * s, cor::Texto);
        }
        strokeChamfer(r, 8 * s, 1.4f * s, withAlpha(c, 0.85f));
        text(fonts.negrito, tecla, Vector2{r.x + 6 * s, r.y + 3 * s}, 15 * s, cor::Texto);
        // Nome embaixo, em até duas linhas.
        const std::vector<std::string> linhas = wrap(fonts.texto, h.nome, 13 * s, lado + gap - 10 * s);
        float ny = r.y + r.height + 4 * s;
        for (size_t l = 0; l < linhas.size() && l < 2; ++l) {
            textCentered(fonts.texto, linhas[l], m.x, ny, 13 * s, withAlpha(cor::Texto, h.bloqueada ? 0.5f : 0.9f));
            ny += measure(fonts.texto, linhas[l], 13 * s).y;
        }
    }
}

} // namespace warlock::fe::ui
