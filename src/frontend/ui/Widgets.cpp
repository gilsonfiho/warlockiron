#include "ui/Widgets.hpp"

#include <algorithm>
#include <cmath>

namespace warlock::fe::ui {

// --- Sons -----------------------------------------------------------------
namespace {
// Bipe curto com varredura de frequência e envelope exponencial.
Sound synth(float f0, float f1, float dur, float vol, float brilho) {
    const int rate = 44100;
    const int n = static_cast<int>(dur * static_cast<float>(rate));
    auto* data = static_cast<short*>(MemAlloc(static_cast<unsigned>(n) * sizeof(short)));
    float fase = 0.0f;
    for (int i = 0; i < n; ++i) {
        const float t = static_cast<float>(i) / static_cast<float>(rate);
        const float k = t / dur;
        const float f = f0 + (f1 - f0) * k;
        fase += 2.0f * PI * f / static_cast<float>(rate);
        const float ataque = std::min(1.0f, t / 0.004f);
        const float env = ataque * std::exp(-5.0f * k);
        const float v = std::sin(fase) + brilho * std::sin(fase * 3.0f) / 3.0f;
        data[i] = static_cast<short>(std::clamp(v * env * vol, -1.0f, 1.0f) * 32000.0f);
    }
    Wave w{static_cast<unsigned>(n), static_cast<unsigned>(rate), 16, 1, data};
    Sound s = LoadSoundFromWave(w);
    UnloadWave(w);
    return s;
}
} // namespace

void UiSounds::load() {
    if (loaded_ || !IsAudioDeviceReady()) return;
    hover_ = synth(1800.0f, 2400.0f, 0.035f, 0.10f, 0.2f);
    confirm_ = synth(660.0f, 1320.0f, 0.16f, 0.22f, 0.6f);
    back_ = synth(900.0f, 420.0f, 0.13f, 0.18f, 0.5f);
    type_ = synth(2600.0f, 2200.0f, 0.02f, 0.06f, 0.0f);
    loaded_ = true;
}

void UiSounds::unload() {
    if (!loaded_) return;
    UnloadSound(hover_);
    UnloadSound(confirm_);
    UnloadSound(back_);
    UnloadSound(type_);
    loaded_ = false;
}

void UiSounds::setVolume(float v) {
    if (!loaded_) return;
    for (Sound* s : {&hover_, &confirm_, &back_, &type_}) SetSoundVolume(*s, v);
}

void UiSounds::hover() const { if (loaded_) PlaySound(hover_); }
void UiSounds::confirm() const { if (loaded_) PlaySound(confirm_); }
void UiSounds::back() const { if (loaded_) PlaySound(back_); }
void UiSounds::type() const { if (loaded_) PlaySound(type_); }

// --- MenuList -------------------------------------------------------------
void MenuList::setItems(std::vector<Item> items) {
    items_ = std::move(items);
    hover_.assign(items_.size(), 0.0f);
    press_.assign(items_.size(), 0.0f);
    restart();
}

void MenuList::setEnabled(size_t i, bool enabled) {
    if (i < items_.size()) items_[i].enabled = enabled;
    if (!items_.empty() && !items_[static_cast<size_t>(selected_)].enabled) move(1, nullptr);
}

void MenuList::restart() {
    time_ = 0.0f;
    selected_ = 0;
    while (selected_ < static_cast<int>(items_.size()) && !items_[static_cast<size_t>(selected_)].enabled) ++selected_;
    if (selected_ >= static_cast<int>(items_.size())) selected_ = 0;
    std::fill(hover_.begin(), hover_.end(), 0.0f);
    lastMouse_ = GetMousePosition();
    mouseMoved_ = false;
}

void MenuList::move(int dir, const UiSounds* sons) {
    const int n = static_cast<int>(items_.size());
    if (n == 0) return;
    int i = selected_;
    for (int k = 0; k < n; ++k) {
        i = (i + dir + n) % n;
        if (items_[static_cast<size_t>(i)].enabled) break;
    }
    if (i != selected_ && sons) sons->hover();
    selected_ = i;
}

std::vector<Rectangle> MenuList::column(float x, float y, float largura, float altura, float espaco) const {
    std::vector<Rectangle> r;
    for (size_t i = 0; i < items_.size(); ++i) {
        r.push_back(Rectangle{x, y + static_cast<float>(i) * (altura + espaco), largura, altura});
    }
    return r;
}

int MenuList::update(float dt, const std::vector<Rectangle>& rects, const UiSounds* sons) {
    time_ += dt;
    int ativado = -1;
    if (IsKeyPressed(KEY_DOWN) || IsKeyPressed(KEY_S) || IsKeyPressed(KEY_TAB)) move(1, sons);
    if (IsKeyPressed(KEY_UP) || IsKeyPressed(KEY_W)) move(-1, sons);

    const Vector2 m = GetMousePosition();
    if (std::fabs(m.x - lastMouse_.x) + std::fabs(m.y - lastMouse_.y) > 0.5f) mouseMoved_ = true;
    lastMouse_ = m;
    const bool cursorLivre = !IsCursorHidden();
    for (size_t i = 0; i < items_.size() && i < rects.size(); ++i) {
        if (!items_[i].enabled || !cursorLivre) continue;
        if (CheckCollisionPointRec(m, rects[i])) {
            if (mouseMoved_ && selected_ != static_cast<int>(i)) {
                selected_ = static_cast<int>(i);
                if (sons) sons->hover();
            }
            if (IsMouseButtonPressed(MOUSE_BUTTON_LEFT)) {
                selected_ = static_cast<int>(i);
                ativado = static_cast<int>(i);
            }
        }
    }
    if (IsKeyPressed(KEY_ENTER) || IsKeyPressed(KEY_KP_ENTER) || IsKeyPressed(KEY_SPACE)) {
        if (selected_ >= 0 && selected_ < static_cast<int>(items_.size()) &&
            items_[static_cast<size_t>(selected_)].enabled) {
            ativado = selected_;
        }
    }
    for (size_t i = 0; i < items_.size(); ++i) {
        const float alvo = static_cast<int>(i) == selected_ ? 1.0f : 0.0f;
        hover_[i] = approach(hover_[i], alvo, 14.0f, dt);
        press_[i] = approach(press_[i], 0.0f, 8.0f, dt);
    }
    if (ativado >= 0) {
        press_[static_cast<size_t>(ativado)] = 1.0f;
        if (sons) sons->confirm();
    }
    return ativado;
}

void MenuList::draw(const Fonts& fonts, const std::vector<Rectangle>& rects, Color destaque) const {
    const float s = uiScale();
    for (size_t i = 0; i < items_.size() && i < rects.size(); ++i) {
        // Entrada escalonada: cada item desliza da esquerda.
        const float t = easeOutCubic((time_ - 0.07f * static_cast<float>(i)) / 0.45f);
        Rectangle r = rects[i];
        r.x -= (1.0f - t) * 60.0f * s;
        r.x += press_[i] * 6.0f * s;
        drawButton(fonts, r, items_[i].label, hover_[i], items_[i].enabled, destaque, t, items_[i].detalhe);
    }
}

void drawButton(const Fonts& fonts, Rectangle r, const std::string& label, float h, bool enabled,
                Color destaque, float alpha, const std::string& detalhe) {
    const float s = uiScale();
    const float k = 12.0f * s;
    if (alpha <= 0.01f) return;
    h = enabled ? h : 0.0f;
    // Halo de foco.
    if (h > 0.01f) {
        fillChamfer(Rectangle{r.x - 4 * s, r.y - 4 * s, r.width + 8 * s, r.height + 8 * s}, k,
                    withAlpha(destaque, 0.10f * h * alpha));
    }
    fillChamfer(r, k, withAlpha(cor::Painel, (0.55f + 0.25f * h) * alpha));
    // Faixa de cor que "acende" da esquerda para a direita.
    if (h > 0.01f) {
        fillChamfer(Rectangle{r.x, r.y, r.width * (0.25f + 0.75f * h), r.height}, k,
                    withAlpha(destaque, 0.16f * h * alpha));
    }
    strokeChamfer(r, k, std::max(1.0f, 1.3f * s),
                  withAlpha(enabled ? destaque : cor::Desabilitado, (0.30f + 0.70f * h) * alpha));
    // Marcador lateral magenta.
    const float barra = (3.0f + 3.0f * h) * s;
    DrawRectangleRec(Rectangle{r.x + k * 0.3f, r.y + r.height * 0.25f, barra, r.height * 0.5f},
                     withAlpha(enabled ? lerpColor(destaque, cor::Magenta, h) : cor::Desabilitado, alpha));

    const float tam = r.height * (detalhe.empty() ? 0.50f : 0.42f);
    const float tx = r.x + 26.0f * s + 10.0f * s * h;
    const float ty = r.y + (detalhe.empty() ? (r.height - tam) * 0.5f : r.height * 0.12f);
    const Color ct = enabled ? lerpColor(cor::Texto, brighten(destaque, 0.55f), h) : cor::Desabilitado;
    if (h > 0.5f) glowText(fonts.negrito, label, Vector2{tx, ty}, tam, withAlpha(ct, alpha), (h - 0.5f) * 1.2f);
    else text(fonts.negrito, label, Vector2{tx, ty}, tam, withAlpha(ct, alpha));
    if (!detalhe.empty()) {
        text(fonts.texto, detalhe, Vector2{tx, ty + tam * 1.05f}, r.height * 0.26f,
             withAlpha(enabled ? cor::TextoFraco : cor::Desabilitado, alpha));
    }
    // Seta ">" à direita quando em foco.
    if (h > 0.05f) {
        const float ax = r.x + r.width - 26.0f * s - 6.0f * s * (1.0f - h);
        const float ay = r.y + r.height * 0.5f;
        const float a = 7.0f * s;
        drawTri(Vector2{ax, ay - a}, Vector2{ax, ay + a}, Vector2{ax + a, ay}, withAlpha(cor::Magenta, h * alpha));
    }
}

float sliderInput(Rectangle r, float valor, bool* arrastando) {
    const float s = uiScale();
    const Vector2 m = GetMousePosition();
    const Rectangle hit{r.x - 8 * s, r.y - 12 * s, r.width + 16 * s, r.height + 24 * s};
    if (IsMouseButtonPressed(MOUSE_BUTTON_LEFT) && CheckCollisionPointRec(m, hit)) *arrastando = true;
    if (!IsMouseButtonDown(MOUSE_BUTTON_LEFT)) *arrastando = false;
    if (*arrastando) valor = clamp01((m.x - r.x) / r.width);
    return valor;
}

void drawSlider(Rectangle r, float valor, bool ativa, Color c, float alpha) {
    const float s = uiScale();
    // Trilho, preenchimento em gradiente e marcador.
    DrawRectangleRec(r, withAlpha(Color{20, 24, 48, 255}, 0.95f * alpha));
    const float w = r.width * clamp01(valor);
    DrawRectangleGradientH(static_cast<int>(r.x), static_cast<int>(r.y), static_cast<int>(w),
                           static_cast<int>(r.height), withAlpha(cor::Violeta, 0.9f * alpha), withAlpha(c, alpha));
    for (int i = 1; i < 10; ++i) {
        const float x = r.x + r.width * static_cast<float>(i) / 10.0f;
        DrawRectangleRec(Rectangle{x, r.y, 1.0f, r.height}, withAlpha(cor::Fundo, 0.6f * alpha));
    }
    DrawRectangleLinesEx(r, 1.0f, withAlpha(c, (ativa ? 0.9f : 0.4f) * alpha));
    const float kx = r.x + w;
    const float kh = r.height + 10 * s;
    if (ativa) DrawRectangleRec(Rectangle{kx - 8 * s, r.y - 9 * s, 16 * s, kh + 8 * s}, withAlpha(c, 0.18f * alpha));
    DrawRectangleRec(Rectangle{kx - 4 * s, r.y - 5 * s, 8 * s, kh}, withAlpha(ativa ? brighten(c, 0.4f) : c, alpha));
}

void segmentedBar(Rectangle r, float valor, float max, int segmentos, Color c, float alpha) {
    const float s = uiScale();
    const float gap = 3.0f * s;
    const float w = (r.width - gap * static_cast<float>(segmentos - 1)) / static_cast<float>(segmentos);
    const float cheio = max > 0.0f ? valor / max * static_cast<float>(segmentos) : 0.0f;
    for (int i = 0; i < segmentos; ++i) {
        const Rectangle seg{r.x + static_cast<float>(i) * (w + gap), r.y, w, r.height};
        const float f = clamp01(cheio - static_cast<float>(i));
        DrawRectangleRec(seg, withAlpha(Color{24, 28, 54, 255}, 0.9f * alpha));
        if (f > 0.0f) {
            const Color ci = lerpColor(withAlpha(cor::Violeta, 1.0f), c, static_cast<float>(i) / static_cast<float>(segmentos));
            DrawRectangleRec(Rectangle{seg.x, seg.y, seg.width * f, seg.height}, withAlpha(ci, alpha));
            DrawRectangleRec(Rectangle{seg.x, seg.y, seg.width * f, std::max(1.0f, seg.height * 0.3f)},
                             withAlpha(WHITE, 0.25f * alpha));
        }
    }
}

} // namespace warlock::fe::ui
