#pragma once

#include <string>
#include <vector>

#include "ability/AbilityView.hpp"
#include "raylib.h"
#include "ui/UiKit.hpp"
#include "ui/Widgets.hpp"

namespace warlock::fe::ui {

// Símbolo de uma habilidade centrado em `c`, com meia largura `r` (HUD e tela de habilidades).
void drawAbilityIcon(AbilityIcon icone, Vector2 c, float r, Color cor);

// [habilidades] Tela para equipar habilidades nas teclas 1 a 4 (issue #148, tecla K). Mostra as da
// classe, as da raça e o detalhe da escolhida. Só devolve o pedido; quem altera o jogador é o Game.
class AbilityScreen {
public:
    struct Habilidade {
        std::string id, nome, descricao;
        std::vector<std::string> linhas;  // efeito em texto
        AbilityIcon icone = AbilityIcon::Golpe;
        Color cor{150, 200, 255, 255};
        int nivel = 1;
        float custo = 0, recarga = 0;
        bool passiva = false;
        bool liberada = false;
        int tecla = -1;  // 0..3 se equipada
    };
    struct Info {
        std::string classe, raca;
        Color corRaca{200, 200, 200, 255};
        std::vector<Habilidade> daClasse, daRaca;
        int teclas = 4;
    };
    struct Pedido {
        enum class Tipo { Nenhum, Equipar, Esvaziar };
        Tipo tipo = Tipo::Nenhum;
        std::string id;
        int tecla = -1;
    };

    void open();
    void close() { aberto_ = false; }
    bool isOpen() const { return aberto_; }
    Pedido update(float dt, const Info& info, const UiSounds* sons);
    void draw(const Fonts& fonts, const Info& info) const;
    void select(int i) { sel_ = i; }  // prints

private:
    bool aberto_ = false;
    float anim_ = 0.0f;
    float tempo_ = 0.0f;
    int sel_ = 0;     // índice na lista classe + raça
    int focoTecla_ = -1;
    float aviso_ = 0.0f;  // brilho de "ainda bloqueada"
};

} // namespace warlock::fe::ui
