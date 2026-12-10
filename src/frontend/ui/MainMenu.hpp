#pragma once

#include <string>

#include "ui/UiKit.hpp"
#include "ui/Widgets.hpp"

namespace warlock::fe::ui {

// Menu principal: título com brilho neon e falha (glitch) ocasional, opções
// Novo jogo / Continuar / Opções / Sair. O fundo 3D (cidade com câmera
// orbitando) é desenhado pelo Game antes; aqui entra só a camada 2D.
class MainMenu {
public:
    enum class Action { Nenhuma, NovoJogo, Continuar, Opcoes, Sair };

    MainMenu();
    // infoSave: resumo do save ("Nome · Raça · data"), vazio se não houver.
    void enter(bool temSave, const std::string& infoSave);
    Action update(float dt, const UiSounds* sons);
    void draw(const Fonts& fonts, const std::string& versao) const;

private:
    std::vector<Rectangle> layout() const;

    MenuList lista_;
    float tempo_ = 0.0f;
};

// Título "WARLOCKIRON" com aberração cromática, halo e falha periódica.
void drawGameTitle(const Fonts& fonts, Vector2 pos, float tamanho, float tempo, float alpha = 1.0f);

} // namespace warlock::fe::ui
