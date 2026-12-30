#include "combat/CombatOverlay.hpp"

#include <algorithm>
#include <cmath>
#include <cstdio>
#include <utility>

#include "Assets.hpp"
#include "Convert.hpp"
#include "raymath.h"

namespace warlock::fe {
namespace {

Color fade(Color c, float a) {
    c.a = static_cast<unsigned char>(static_cast<float>(c.a) * clampf(a, 0.0f, 1.0f));
    return c;
}

bool project(const Camera3D& cam, const Vector3& p, Vector2& out) {
    const Vector3 frente = Vector3Subtract(cam.target, cam.position);
    if (Vector3DotProduct(frente, Vector3Subtract(p, cam.position)) <= 0.0f) return false;
    out = GetWorldToScreen(p, cam);
    return true;
}

constexpr Color kVida{255, 50, 98, 255};
constexpr Color kRastro{255, 220, 230, 255};
constexpr Color kFundo{8, 8, 20, 255};
constexpr Color kDanoCausado{255, 214, 90, 255};
constexpr Color kDanoRecebido{255, 70, 90, 255};
constexpr Color kXp{255, 200, 60, 255};
constexpr Color kSaque{150, 235, 255, 255};

} // namespace

void CombatOverlay::reset() {
    numeros_.clear();
    recompensas_.clear();
    dor_ = 0.0f;
    acerto_ = 0.0f;
    combo_.clear();
    comboT_ = 99.0f;
}

void CombatOverlay::push(const CombatEvent& ev, const World& world) {
    if (ev.tipo == CombatEventType::Renascer) {
        if (ev.alvo == world.playerId()) dor_ = 0.0f;
        return;
    }
    if (ev.tipo == CombatEventType::Combo) {  // [golpes]
        if (ev.atacante == world.playerId()) {
            combo_ = ev.golpe;
            comboT_ = 0.0f;
        }
        return;
    }
    if (ev.tipo != CombatEventType::Acerto) return;
    Numero n;
    n.alvo = ev.alvo;
    n.pos = ev.pos;
    n.valor = ev.dano;
    n.noJogador = ev.alvo == world.playerId();
    if (ev.atacante == world.playerId() && ev.golpe != "Murro") n.golpe = ev.golpe;  // [golpes]
    n.desvio = static_cast<float>((sorteio_++ * 37) % 9 - 4) * 7.0f;  // não empilha números iguais
    numeros_.push_back(n);
    if (n.noJogador) dor_ = 1.0f;
    if (ev.atacante == world.playerId()) acerto_ = 1.0f;
}

void CombatOverlay::addReward(const Vec3& pos, const std::string& titulo, int xp, std::vector<LinhaSaque> itens) {
    recompensas_.push_back({pos, titulo, xp, std::move(itens), 0.0f});
    if (recompensas_.size() > 4) recompensas_.erase(recompensas_.begin());
}

void CombatOverlay::pushReward(const Vec3& pos, const std::string& nome, int xp,
                               const std::vector<std::string>& itens) {
    std::vector<LinhaSaque> v;
    for (const std::string& i : itens) v.push_back({i, kSaque, false});
    addReward(pos, nome + " derrotado", xp, std::move(v));
}

void CombatOverlay::pushReward(const Vec3& pos, const std::string& nome, int xp,
                               const std::vector<LinhaSaque>& itens) {
    addReward(pos, nome + " derrotado", xp, itens);
}

void CombatOverlay::pushNotice(const Vec3& pos, const std::string& titulo, const std::vector<std::string>& itens) {
    std::vector<LinhaSaque> v;
    for (const std::string& i : itens) v.push_back({i, kSaque, false});
    addReward(pos, titulo, 0, std::move(v));
}

void CombatOverlay::pushPickup(const Vec3& pos, const std::string& titulo, const std::vector<LinhaSaque>& itens) {
    addReward(pos, titulo, 0, itens);
}

void CombatOverlay::update(float dt) {
    tempo_ += dt;
    comboT_ += dt;
    for (Recompensa& r : recompensas_) r.t += dt;
    recompensas_.erase(std::remove_if(recompensas_.begin(), recompensas_.end(),
                                      [&](const Recompensa& r) { return r.t >= duracaoRecompensa; }),
                       recompensas_.end());
    for (Numero& n : numeros_) n.t += dt;
    numeros_.erase(std::remove_if(numeros_.begin(), numeros_.end(),
                                  [&](const Numero& n) { return n.t >= duracaoNumero; }),
                   numeros_.end());
    dor_ = std::max(0.0f, dor_ - dt * 1.8f);
    acerto_ = std::max(0.0f, acerto_ - dt * 5.0f);
}

void CombatOverlay::draw(const Font& font, const Camera3D& cam, const World& world, const NpcSystem& npcs,
                         const CombatRules& regras) const {
    drawBars(font, cam, world, npcs);
    drawNumbers(font, cam, world);
    drawRewards(font, cam);
    drawPlayerState(font, world, regras);
}

void CombatOverlay::drawBars(const Font& font, const Camera3D& cam, const World& world,
                             const NpcSystem& npcs) const {
    (void)font;
    for (const NpcState& s : npcs.npcs()) {
        const Entity* e = world.get(s.entity);
        if (!e || !e->combate.vivo) continue;
        // Só quem está brigando ou apanhou há pouco mostra a barra.
        const float recente = 1.0f - clampf((e->combate.desdeDano - 5.0f) / 1.0f, 0.0f, 1.0f);
        const float dist = Vector3Distance(cam.position, toRl(e->pos));
        float a = s.emCombate ? 1.0f : recente;
        // [mobs] mob perto sempre mostra a vida (para escolher a briga).
        if (s.def.mob) a = std::max(a, 1.0f - clampf((dist - distanciaBarraMob) / 4.0f, 0.0f, 1.0f));
        if (a <= 0.0f) continue;
        if (dist > distanciaBarras) continue;
        Vector2 sp;
        if (!project(cam, toRl(e->pos + Vec3{0.0f, e->altura + 0.15f, 0.0f}), sp)) continue;

        const float w = clampf(110.0f - dist * 1.6f, 60.0f, 96.0f);
        const float h = 8.0f;
        const float y = sp.y - 34.0f;  // acima do nome
        const Rectangle fundo{sp.x - w * 0.5f, y, w, h};
        const float frac = clampf(e->stats.vida / std::max(1.0f, e->stats.vidaMax), 0.0f, 1.0f);
        DrawRectangleRec(Rectangle{fundo.x - 2, fundo.y - 2, fundo.width + 4, fundo.height + 4}, fade(kFundo, 0.8f * a));
        // Clarão branco logo após o golpe.
        const float clarao = 1.0f - clampf(e->combate.desdeDano / 0.18f, 0.0f, 1.0f);
        DrawRectangleRec(Rectangle{fundo.x, fundo.y, fundo.width * frac, fundo.height},
                         fade(ColorLerp(kVida, kRastro, clarao), a));
        DrawRectangleLinesEx(fundo, 1.0f, fade(Color{255, 120, 150, 255}, 0.7f * a));
    }
}

void CombatOverlay::drawNumbers(const Font& font, const Camera3D& cam, const World& world) const {
    for (const Numero& n : numeros_) {
        const Entity* e = world.get(n.alvo);
        const Vec3 base = e ? e->pos : n.pos;
        const float altura = e ? e->altura : 1.8f;
        const float u = n.t / duracaoNumero;
        Vector2 sp;
        if (!project(cam, toRl(base + Vec3{0.0f, altura + 0.35f + u * 0.9f, 0.0f}), sp)) continue;
        char txt[16];
        std::snprintf(txt, sizeof(txt), "%d", static_cast<int>(std::lround(n.valor)));
        // Surge grande e encolhe; some no fim.
        const float pop = 1.0f + 0.6f * std::max(0.0f, 1.0f - n.t / 0.15f);
        const float tam = (n.noJogador ? 30.0f : 34.0f) * pop;
        const float a = 1.0f - clampf((u - 0.6f) / 0.4f, 0.0f, 1.0f);
        const Vector2 m = measureText(font, txt, tam);
        const float x = sp.x - m.x * 0.5f + n.desvio;
        const float y = sp.y - m.y * 0.5f;
        drawText(font, txt, x + 2, y + 2, tam, fade(Color{0, 0, 0, 220}, a));
        drawText(font, txt, x, y, tam, fade(n.noJogador ? kDanoRecebido : kDanoCausado, a));
        if (!n.golpe.empty()) {  // [golpes] nome do golpe embaixo do número
            const float ts = 20.0f;
            const Vector2 mg = measureText(font, n.golpe.c_str(), ts);
            const float gx = sp.x - mg.x * 0.5f + n.desvio;
            drawText(font, n.golpe.c_str(), gx + 1, y + m.y + 1, ts, fade(Color{0, 0, 0, 220}, a));
            drawText(font, n.golpe.c_str(), gx, y + m.y, ts, fade(kSaque, a));
        }
    }
    // [golpes] faixa do combo acima da mira: surge grande e some em 1,3 s.
    if (!combo_.empty() && comboT_ < 1.3f) {
        const float sw = static_cast<float>(GetScreenWidth());
        const float sh = static_cast<float>(GetScreenHeight());
        const float a = clampf(comboT_ / 0.08f, 0.0f, 1.0f) * (1.0f - clampf((comboT_ - 0.9f) / 0.4f, 0.0f, 1.0f));
        const float pop = 1.0f + 0.35f * std::max(0.0f, 1.0f - comboT_ / 0.18f);
        const float tt = 26.0f * pop;
        const float tc = 34.0f * pop;
        const char* titulo = "COMBO";
        const Vector2 mt = measureText(font, titulo, tt);
        const Vector2 mc = measureText(font, combo_.c_str(), tc);
        const float y = sh * 0.34f;  // abaixo do aviso de distrito
        drawText(font, titulo, sw * 0.5f - mt.x * 0.5f + 2, y + 2, tt, fade(Color{0, 0, 0, 200}, a));
        drawText(font, titulo, sw * 0.5f - mt.x * 0.5f, y, tt, fade(Color{255, 60, 170, 255}, a));
        drawText(font, combo_.c_str(), sw * 0.5f - mc.x * 0.5f + 2, y + mt.y + 2, tc, fade(Color{0, 0, 0, 200}, a));
        drawText(font, combo_.c_str(), sw * 0.5f - mc.x * 0.5f, y + mt.y, tc, fade(kXp, a));
    }
}

void CombatOverlay::drawRewards(const Font& font, const Camera3D& cam) const {
    const float sw = static_cast<float>(GetScreenWidth());
    const float sh = static_cast<float>(GetScreenHeight());
    float y = sh * 0.36f;
    for (const Recompensa& r : recompensas_) {
        // "+XP" sobe do corpo no primeiro segundo e meio.
        const float u = r.t / 1.6f;
        Vector2 sp;
        if (u < 1.0f && r.xp > 0 && project(cam, toRl(r.pos + Vec3{0.0f, 2.2f + u * 1.2f, 0.0f}), sp)) {
            char txt[24];
            std::snprintf(txt, sizeof(txt), "+%d XP", r.xp);
            const float tam = 38.0f * (1.0f + 0.4f * std::max(0.0f, 1.0f - r.t / 0.2f));
            const float a = 1.0f - clampf((u - 0.7f) / 0.3f, 0.0f, 1.0f);
            const Vector2 m = measureText(font, txt, tam);
            drawText(font, txt, sp.x - m.x * 0.5f + 2, sp.y + 2, tam, fade(Color{0, 0, 0, 220}, a));
            drawText(font, txt, sp.x - m.x * 0.5f, sp.y, tam, fade(kXp, a));
        }
        // Aviso no canto direito: quem caiu, o XP e o saque.
        const float a = clampf(r.t / 0.2f, 0.0f, 1.0f) *
                        (1.0f - clampf((r.t - (duracaoRecompensa - 0.6f)) / 0.6f, 0.0f, 1.0f));
        struct Linha {
            std::string texto;
            Color cor;
            bool destaque;
        };
        std::vector<Linha> linhas;
        char xp[48];
        std::snprintf(xp, sizeof(xp), "+%d XP", r.xp);
        linhas.push_back({r.titulo, Color{240, 240, 250, 255}, false});
        if (r.xp > 0) linhas.push_back({xp, kXp, false});
        Color borda = kXp;
        for (const LinhaSaque& i : r.itens) {
            linhas.push_back({i.destaque ? "» " + i.texto : i.texto, i.cor, i.destaque});
            if (i.destaque) borda = i.cor;  // a borda leva a cor do último (maior) destaque
        }
        if (r.itens.empty() && r.xp > 0) linhas.push_back({"Nenhum saque", Color{170, 170, 190, 255}, false});
        const float ts = 22.0f;
        const float tsD = 26.0f;  // [#95] raro para cima: letra maior
        float w = 0.0f;
        float h = 16.0f;
        for (const Linha& l : linhas) {
            w = std::max(w, measureText(font, l.texto.c_str(), l.destaque ? tsD : ts).x);
            h += l.destaque ? 32.0f : 26.0f;
        }
        const Rectangle box{sw - w - 56.0f, y, w + 32.0f, h};
        DrawRectangleRounded(box, 0.18f, 8, fade(Color{10, 10, 28, 210}, a));
        DrawRectangleRoundedLinesEx(box, 0.18f, 8, 1.5f, fade(borda, 0.7f * a));
        float ly = box.y + 8.0f;
        for (const Linha& l : linhas) {
            if (l.destaque) {  // brilho pulsando atrás da linha
                const float pulso = 0.55f + 0.45f * std::sin(r.t * 6.0f);
                DrawRectangleRounded(Rectangle{box.x + 6.0f, ly - 2.0f, box.width - 12.0f, 32.0f}, 0.3f, 6,
                                     fade(l.cor, (0.10f + 0.12f * pulso) * a));
            }
            drawText(font, l.texto.c_str(), box.x + 16.0f, ly, l.destaque ? tsD : ts, fade(l.cor, a));
            ly += l.destaque ? 32.0f : 26.0f;
        }
        y += h + 10.0f;
    }
}

void CombatOverlay::drawPlayerState(const Font& font, const World& world, const CombatRules& regras) const {
    const Entity* p = world.player();
    if (!p) return;
    const int sw = GetScreenWidth();
    const int sh = GetScreenHeight();

    // Marcador de acerto na mira.
    if (acerto_ > 0.0f && p->combate.vivo) {
        const float cx = static_cast<float>(sw) * 0.5f;
        const float cy = static_cast<float>(sh) * 0.5f;
        const float r1 = 9.0f + (1.0f - acerto_) * 6.0f;
        const float r2 = r1 + 9.0f;
        const Color c = fade(Color{255, 235, 200, 255}, acerto_);
        for (int i = 0; i < 4; ++i) {
            const float ang = kPi * 0.25f + static_cast<float>(i) * kPi * 0.5f;
            const Vector2 d{std::cos(ang), std::sin(ang)};
            DrawLineEx(Vector2{cx + d.x * r1, cy + d.y * r1}, Vector2{cx + d.x * r2, cy + d.y * r2}, 3.0f, c);
        }
    }

    // Borda vermelha quando apanha (mais forte com pouca vida).
    const float pouca = 1.0f - clampf(p->stats.vida / std::max(1.0f, p->stats.vidaMax) / 0.3f, 0.0f, 1.0f);
    const float pulso = pouca * (0.35f + 0.15f * std::sin(tempo_ * 5.0f));
    const float borda = std::max(dor_ * 0.6f, p->combate.vivo ? pulso : 0.0f);
    if (borda > 0.01f) {
        const int g = sh / 4;
        const Color forte = fade(Color{200, 0, 30, 255}, borda);
        const Color nada = fade(Color{200, 0, 30, 0}, 0.0f);
        DrawRectangleGradientV(0, 0, sw, g, forte, nada);
        DrawRectangleGradientV(0, sh - g, sw, g, nada, forte);
        DrawRectangleGradientH(0, 0, g, sh, forte, nada);
        DrawRectangleGradientH(sw - g, 0, g, sh, nada, forte);
    }

    if (p->combate.vivo) return;
    // Caído: escurece e mostra a contagem para renascer no ponto seguro.
    const float a = clampf(p->combate.tempoMorto / 0.8f, 0.0f, 1.0f);
    DrawRectangle(0, 0, sw, sh, fade(Color{25, 0, 8, 255}, 0.55f * a));
    const char* titulo = "VOCÊ CAIU";
    const float tt = 72.0f;
    const Vector2 mt = measureText(font, titulo, tt);
    const float x = static_cast<float>(sw) * 0.5f - mt.x * 0.5f;
    const float y = static_cast<float>(sh) * 0.42f - mt.y * 0.5f;
    drawText(font, titulo, x + 3, y + 3, tt, fade(Color{0, 0, 0, 230}, a));
    drawText(font, titulo, x, y, tt, fade(kDanoRecebido, a));
    char sub[64];
    const float resta = std::max(0.0f, regras.tempoRenascer - p->combate.tempoMorto);
    std::snprintf(sub, sizeof(sub), "Renascendo no ponto seguro em %.0f s", std::ceil(resta));
    const float ts = 28.0f;
    const Vector2 ms = measureText(font, sub, ts);
    drawText(font, sub, static_cast<float>(sw) * 0.5f - ms.x * 0.5f, y + mt.y + 16.0f, ts,
             fade(Color{235, 225, 235, 255}, a));
}

} // namespace warlock::fe
