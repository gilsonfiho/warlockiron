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

// [habilidades] Árvore de habilidades (tecla K). No centro, as ativas da classe, para equipar nas teclas
// 1 a 4 (#148); dos lados, os dois ramos de passivas, que evoluem com pontos (#149); embaixo, as da
// raça. Só devolve o pedido; quem altera o jogador é o Game.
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
        // Lugar na árvore: linha = faixa de nível, coluna = ramo esquerdo, ativas, ramo direito.
        int linha = 0, coluna = 1;
        // Passivas da árvore
        int grau = 0, graus = 0;           // graus = 0: não evolui
        bool podeEvoluir = false;
        std::string motivo;                // por que não evolui agora
        std::vector<std::string> proximo;  // efeito com mais um grau
        std::vector<int> requer;           // índices em daClasse
    };
    struct Info {
        std::string classe, raca;
        Color corRaca{200, 200, 200, 255};
        std::vector<Habilidade> daClasse, daRaca;
        std::vector<std::string> ramos;  // nomes dos ramos (esquerdo e direito)
        int pontos = 0;   // livres
        int gastos = 0;
        int teclas = 4;
    };
    struct Pedido {
        enum class Tipo { Nenhum, Equipar, Esvaziar, Evoluir, Devolver };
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
    float evoluiu_ = 0.0f;   // brilho do nó que acabou de evoluir
    float devolver_ = 0.0f;  // s para confirmar a devolução dos pontos (R duas vezes)
};

} // namespace warlock::fe::ui
