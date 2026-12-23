#pragma once

#include <string>
#include <vector>

#include "raylib.h"
#include "ui/UiKit.hpp"
#include "ui/Widgets.hpp"

namespace warlock::fe::ui {

// [campanha] Prólogo em páginas, por cima da cidade escurecida. Os textos (inclusive as
// dicas de tecla) vêm de campanha.json. E, Enter, Espaço ou clique avançam; Esc pula tudo.
class Prologo {
public:
    struct Dicas {
        std::string continuar, comecar, pular;
    };

    void start(const std::string& titulo, std::vector<std::string> paginas, Dicas dicas);
    void close() { paginas_.clear(); }
    bool active() const { return !paginas_.empty(); }
    void goTo(size_t pagina);  // depuração
    // true quando terminou neste quadro (última página ou Esc).
    bool update(float dt, const UiSounds* sons);
    void draw(const Fonts& fonts) const;

private:
    std::string titulo_;
    std::vector<std::string> paginas_;
    Dicas dicas_;
    size_t pagina_ = 0;
    float t_ = 0.0f;  // tempo da página atual
};

} // namespace warlock::fe::ui
