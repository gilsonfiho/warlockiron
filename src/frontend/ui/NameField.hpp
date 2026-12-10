#pragma once

#include <string>

#include "raylib.h"
#include "ui/UiKit.hpp"
#include "ui/Widgets.hpp"

namespace warlock::fe::ui {

// Campo de texto do nome: UTF-8 com acentos (GetCharPressed), limite de
// letras do backend (PlayerName), cursor piscando e nome padrão selecionado
// (a primeira tecla digitada o substitui).
class NameField {
public:
    void reset(const std::string& inicial);
    // Devolve true se o texto mudou.
    bool update(float dt, const UiSounds* sons);
    void draw(const Fonts& fonts, Rectangle r, bool valido) const;

    const std::string& value() const { return texto_; }

private:
    std::string texto_;
    bool selecionado_ = true;
    float tempo_ = 0.0f;
    float erroPulso_ = 0.0f;  // tremida quando a letra é recusada
};

} // namespace warlock::fe::ui
