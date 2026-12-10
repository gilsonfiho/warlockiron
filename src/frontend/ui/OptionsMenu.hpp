#pragma once

#include "settings/Settings.hpp"
#include "ui/UiKit.hpp"
#include "ui/Widgets.hpp"

namespace warlock::fe::ui {

// Opções: volume, sensibilidade do mouse, tela cheia e FPS. As mudanças
// valem na hora (o Game aplica a cada Result::Alterou) e são gravadas em
// config.json ao fechar.
class OptionsMenu {
public:
    enum class Result { Nada, Alterou, Fechar };

    void enter(const GameSettings& atual);
    Result update(float dt, const UiSounds* sons);
    void draw(const Fonts& fonts) const;
    const GameSettings& settings() const { return s_; }

private:
    static constexpr int kLinhas = 8;
    static constexpr int kSliders = 5;  // volumes (geral, música, ambiente, efeitos) e sensibilidade
    struct Layout {
        Rectangle painel{};
        Rectangle linhas[kLinhas]{};
        Rectangle controles[kLinhas]{};
    };
    Layout layout() const;

    GameSettings s_;
    int sel_ = 0;
    float hover_[kLinhas]{};
    bool arrastando_[kSliders]{};
    float tempo_ = 0.0f;
    Vector2 lastMouse_{};
};

} // namespace warlock::fe::ui
