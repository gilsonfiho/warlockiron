#pragma once

#include <string>
#include <vector>

#include "ability/AbilityView.hpp"
#include "raylib.h"
#include "ui/Minimap.hpp"
#include "ui/UiKit.hpp"

namespace warlock::fe::ui {

// HUD em jogo: barras de vida e energia (com valor e rastro animado), nome e
// raça, distrito atual com aviso "Entrando em <distrito>", minimapa, prompt
// de interação e FPS (F3). O Game preenche HudInfo a cada frame.
class Hud {
public:
    struct Info {
        std::string nome;
        std::string raca;
        Color corRaca{200, 200, 200, 255};
        float vida = 0, vidaMax = 1, energia = 0, energiaMax = 1;
        std::string distritoId;    // "" = fora da cidade / desconhecido
        std::string distritoNome;
        Color corDistrito = cor::Ciano;
        std::string prompt;        // ex.: "Falar com Kael" ("" = nada)
        std::string teclaPrompt = "E";
        bool mostrarFps = false;
        std::string golpeLeve = "murro";   // [armas] nome dos golpes da arma na mão
        std::string golpeForte = "chute";
        // [habilidades] uma posição por tecla (1 a 4) e passiva da raça
        struct Habilidade {
            std::string nome;
            std::string tecla;          // vazio = o número da posição
            Color cor{150, 200, 255, 255};
            float recarga = 0.0f;       // s restantes
            float recargaTotal = 1.0f;
            float ativa = 0.0f;         // 0..1 do bônus ainda em vigor
            int nivel = 1;              // nível que libera
            bool bloqueada = false;
            bool semEnergia = false;
            bool vazia = false;         // nada equipado nesta tecla
            AbilityIcon icone = AbilityIcon::Golpe;
        };
        std::vector<Habilidade> habilidades;
        std::string passiva;
        Color corPassiva{150, 200, 255, 255};
        // Minimapa
        bool minimapa = false;
        float px = 0, pz = 0, playerYaw = 0, cameraYaw = 0;
        std::vector<Minimap::Dot> pontos;
    };

    void reset();  // novo jogo / save carregado: sem aviso de distrito
    void update(float dt, const Info& info);
    void draw(const Fonts& fonts, const Info& info) const;

    Minimap& minimap() { return mapa_; }
    const Minimap& minimap() const { return mapa_; }

private:
    void drawBars(const Fonts& fonts, const Info& info) const;
    void drawDistrict(const Fonts& fonts, const Info& info) const;
    void drawAbilities(const Fonts& fonts, const Info& info) const;  // [habilidades]

    Minimap mapa_;
    float tempo_ = 0.0f;
    float vidaRastro_ = -1.0f;
    float energiaRastro_ = -1.0f;
    float vidaVista_ = -1.0f;
    float energiaVista_ = -1.0f;
    std::string ultimoDistrito_;
    bool primeiroDistrito_ = true;
    std::string avisoTexto_;
    Color avisoCor_ = cor::Ciano;
    float aviso_ = 0.0f;   // tempo desde o início do aviso (<0 = nenhum)
    float prompt_ = 0.0f;  // 0..1 aparecendo
    std::string promptTexto_;
    float ajuda_ = 0.0f;   // tempo de jogo, a ajuda de controles some depois de um tempo
};

} // namespace warlock::fe::ui
