#pragma once

#include <string>
#include <vector>

#include "raylib.h"
#include "ui/UiKit.hpp"

namespace warlock::fe::ui {

// Sons curtos da interface, sintetizados na hora (sem arquivo de áudio).
class UiSounds {
public:
    void load();
    void unload();
    void hover() const;
    void confirm() const;
    void back() const;
    void type() const;
    void setVolume(float v);  // [audio] volume dos efeitos (0..1)

private:
    Sound hover_{};
    Sound confirm_{};
    Sound back_{};
    Sound type_{};
    bool loaded_ = false;
};

// Lista vertical de opções (menu principal, pausa). Mouse e teclado
// (setas/W/S + Enter/Espaço), com animação de foco e entrada escalonada.
class MenuList {
public:
    struct Item {
        std::string label;
        bool enabled = true;
        std::string detalhe;  // linha pequena abaixo do rótulo (opcional)
    };

    void setItems(std::vector<Item> items);
    std::vector<Item>& items() { return items_; }
    void setEnabled(size_t i, bool enabled);
    // Reinicia a animação de entrada e seleciona a primeira opção ativa.
    void restart();
    void select(int i) { selected_ = i; }
    int selected() const { return selected_; }

    // Devolve o índice ativado neste frame ou -1. `rects` = área de cada item.
    int update(float dt, const std::vector<Rectangle>& rects, const UiSounds* sons);
    void draw(const Fonts& fonts, const std::vector<Rectangle>& rects, Color destaque) const;

    // Layout padrão: coluna começando em (x, y).
    std::vector<Rectangle> column(float x, float y, float largura, float altura, float espaco) const;

private:
    void move(int dir, const UiSounds* sons);

    std::vector<Item> items_;
    std::vector<float> hover_;
    std::vector<float> press_;
    int selected_ = 0;
    float time_ = 0.0f;
    bool mouseMoved_ = false;
    Vector2 lastMouse_{};
};

// Desenha um botão neon com animação h (0..1) de foco.
void drawButton(const Fonts& fonts, Rectangle r, const std::string& label, float h, bool enabled,
                Color destaque, float alpha = 1.0f, const std::string& detalhe = {});

// Barra deslizante: sliderInput lê o mouse (arrastar) e devolve o novo valor
// (0..1); drawSlider desenha. `ativa` = em foco pelo teclado.
float sliderInput(Rectangle r, float valor, bool* arrastando);
void drawSlider(Rectangle r, float valor, bool ativa, Color c, float alpha = 1.0f);

// Barra de atributo segmentada (0..max), com preenchimento animado.
void segmentedBar(Rectangle r, float valor, float max, int segmentos, Color c, float alpha = 1.0f);

} // namespace warlock::fe::ui
