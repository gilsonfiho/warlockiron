#pragma once

#include <string>

#include "raylib.h"
#include "ui/UiKit.hpp"

namespace warlock::fe::ui {

// [fendas] HUD do evento de fenda: faixa grande "Uma fenda se abriu em <distrito>"
// nos primeiros segundos e um painel discreto no alto da tela enquanto a fenda
// estiver aberta (nome, criaturas restantes, tempo e direção do portal). Só desenha:
// o Game passa os números do RiftSystem.
class RiftHud {
public:
    struct Info {
        bool ativa = false;
        std::string titulo;       // "FENDA ABERTA"
        std::string nome;         // "Fenda Arcana"
        std::string restantes;    // "5 restantes"
        std::string guardiao;     // "Guardião vivo" ("" = sem guardião)
        std::string tempo;        // "2:31"
        Color cor{170, 110, 255, 255};
        float fracaoTempo = 1.0f; // 1 = recém-aberta, 0 = fechando
        float distancia = 0.0f;   // m até o portal
        float anguloRel = 0.0f;   // rad: direção do portal em relação à câmera (0 = à frente)
        // Faixa de abertura/fechamento: tempo desde o início (<0 = nenhuma).
        float faixaT = -1.0f;
        std::string faixaTitulo;
        std::string faixaDetalhe;
        Color faixaCor{170, 110, 255, 255};
    };

    void draw(const Fonts& fonts, const Info& info, float tempo) const;
};

} // namespace warlock::fe::ui
