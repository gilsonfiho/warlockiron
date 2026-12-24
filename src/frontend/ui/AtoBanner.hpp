#pragma once

#include <deque>
#include <string>

#include "raylib.h"
#include "ui/UiKit.hpp"

namespace warlock::fe::ui {

// [campanha] Faixa de transição de ato: "ATO I", título e uma frase. Os textos vêm
// de campanha.json. Fica abaixo das faixas de distrito e de fenda, que podem
// aparecer ao mesmo tempo. Só avança em update(): quem chama segura a faixa
// enquanto o HUD estiver escondido (conversa, inventário).
class AtoBanner {
public:
    void reset() { fila_.clear(); }
    bool showing() const { return !fila_.empty(); }
    void show(const std::string& rotulo, const std::string& titulo, const std::string& detalhe);
    void update(float dt);
    void draw(const Fonts& fonts) const;

private:
    struct Faixa {
        std::string rotulo, titulo, detalhe;
        float t = 0.0f;
    };
    std::deque<Faixa> fila_;
};

} // namespace warlock::fe::ui
