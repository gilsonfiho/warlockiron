#pragma once

#include <string>
#include <utility>
#include <vector>

#include "campaign/Endings.hpp"
#include "raylib.h"
#include "ui/Prologo.hpp"
#include "ui/Widgets.hpp"

namespace warlock::fe::ui {

// Fim de jogo (#89): páginas do epílogo, créditos rolando e a tela final, com a
// escolha entre continuar explorando e voltar ao menu.
class Epilogo {
public:
    enum class Action { Nenhuma, Explorar, Menu };
    struct Conteudo {
        std::string titulo;
        std::vector<std::string> paginas;
        std::string imagem;                              // caminho completo ("" = sem imagem)
        std::vector<std::pair<std::string, bool>> finais;  // título e se já foi visto
        std::vector<CreditsSection> creditos;
        EndingTexts textos;
    };

    void start(Conteudo c);
    void close();  // também libera a imagem (chamar antes de fechar a janela)
    bool active() const { return fase_ != Fase::Fechado; }
    // Depuração (prints): página do epílogo, "creditos" ou "fim".
    void goTo(const std::string& onde);
    Action update(float dt, const UiSounds* sons);
    void draw(const Fonts& fonts) const;

private:
    enum class Fase { Fechado, Paginas, Creditos, Final };
    std::vector<Rectangle> botoes() const;

    Fase fase_ = Fase::Fechado;
    Conteudo c_;
    Prologo paginas_;
    MenuList lista_;
    Texture2D imagem_{};
    float t_ = 0.0f;
    float rolagem_ = 0.0f;          // px já subidos nos créditos
    mutable float alturaCreditos_ = 0.0f;  // medida no draw
};

} // namespace warlock::fe::ui
