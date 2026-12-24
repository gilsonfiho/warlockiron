#pragma once

#include <array>
#include <deque>
#include <string>
#include <vector>

#include "raylib.h"
#include "ui/UiKit.hpp"
#include "ui/Widgets.hpp"

namespace warlock::fe::ui {

// Barra de XP no rodapé, avisos "+120 XP" e o aviso de subida de nível
// (issue #18). Só desenha: o Game passa os números do backend.
class XpHud {
public:
    struct Info {
        int nivel = 1;
        int nivelMax = 1;
        long long xp = 0;
        long long xpProximo = 0;  // 0 = nível máximo
        int pontosLivres = 0;
        int pontosHabilidade = 0;  // [arvore]
    };
    struct LevelUp {
        int nivel = 1;
        float vida = 0, energia = 0;
        int pontos = 0;
        int pontosHabilidade = 0;  // [arvore]
        std::vector<std::string> desbloqueios;  // nomes
    };

    void reset();
    void notifyXp(long long xp, const std::string& motivo);
    void notifyLevelUp(const LevelUp& l);
    void update(float dt, const Info& info);
    void draw(const Fonts& fonts, const Info& info) const;
    bool levelUpVisivel() const { return banner_ >= 0.0f; }

private:
    struct Toast {
        std::string texto;
        float t = 0.0f;
    };
    std::deque<Toast> toasts_;
    float tempo_ = 0.0f;
    float vista_ = -1.0f;   // fração exibida (anima até a real)
    int nivelVisto_ = -1;
    float banner_ = -1.0f;  // tempo desde a subida (<0 = nenhum)
    LevelUp ultimo_;
};

// Tela de personagem (tecla C): ficha com nível, XP, atributos (raça +
// ganho racial + pontos), vida/energia e próximos desbloqueios. Distribui
// pontos com o mouse (+) ou as teclas 1 a 6.
class CharacterSheet {
public:
    struct Atributo {
        std::string id;    // "forca"
        std::string nome;  // "Força"
        int base = 0, racial = 0, gastos = 0;
    };
    struct Desbloqueio {
        int nivel = 0;
        std::string nome;
        std::string tipo;
        bool liberado = false;
    };
    struct Info {
        std::string nome, raca, faccao;
        Color corRaca{200, 200, 200, 255};
        int nivel = 1, nivelMax = 1;
        long long xp = 0, xpProximo = 0, xpTotal = 0;
        int pontosLivres = 0;
        float vidaMax = 0, energiaMax = 0, velocidade = 0;
        std::vector<Atributo> atributos;
        std::vector<Desbloqueio> desbloqueios;
    };

    void open();
    void close() { aberto_ = false; }
    bool isOpen() const { return aberto_; }
    // Devolve o id do atributo que recebeu um ponto neste frame ("" = nenhum).
    std::string update(float dt, const Info& info, const UiSounds* sons);
    void draw(const Fonts& fonts, const Info& info) const;

private:
    bool aberto_ = false;
    float anim_ = 0.0f;  // 0..1 aparecendo
    float tempo_ = 0.0f;
    int foco_ = -1;
    std::array<float, 6> pulso_{};  // brilho ao ganhar ponto
};

} // namespace warlock::fe::ui
