#pragma once

#include <string>

#include "ui/ScreenBlur.hpp"
#include "ui/UiKit.hpp"
#include "ui/Widgets.hpp"

namespace warlock::fe::ui {

// Pausa: o jogo congelado aparece borrado e escurecido ao fundo; opções
// Continuar, Salvar jogo (aviso "Jogo salvo às HH:MM"), Opções, Menu
// principal e Sair.
class PauseMenu {
public:
    enum class Action { Nenhuma, Continuar, Salvar, Opcoes, MenuPrincipal, Sair };

    PauseMenu();
    void enter();
    Action update(float dt, const UiSounds* sons);
    // `ativo` = pausa no topo (falso quando as opções estão abertas por cima).
    void draw(const Fonts& fonts, const ScreenBlur& fundo, bool ativo) const;

    // Mostra o aviso de salvamento (ok = gravou; senão, mostra a mensagem de erro).
    void notifySaved(bool ok, const std::string& mensagem);

private:
    std::vector<Rectangle> layout() const;

    MenuList lista_;
    float tempo_ = 0.0f;
    float aviso_ = 0.0f;  // segundos restantes do aviso
    bool avisoOk_ = true;
    std::string avisoTexto_;
};

} // namespace warlock::fe::ui
