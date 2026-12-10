#pragma once

#include <string>
#include <vector>

#include "character/CharacterRenderer.hpp"
#include "raylib.h"
#include "ui/NameField.hpp"
#include "ui/UiKit.hpp"
#include "ui/Widgets.hpp"
#include "world/GameData.hpp"

namespace warlock::fe::ui {

// Tela de criação de personagem: nome (UTF-8, validado pelo backend), raça
// com preview 3D girando num pedestal neon (CharacterRenderer::drawPreview
// com iluminação própria), descrição, atributos e ficha derivada
// (computeStats), tudo vindo de racas.json. Botões Voltar e Começar.
class CharacterCreation {
public:
    enum class Action { Nenhuma, Voltar, Comecar };

    CharacterCreation() = default;
    ~CharacterCreation();
    CharacterCreation(const CharacterCreation&) = delete;
    CharacterCreation& operator=(const CharacterCreation&) = delete;

    void load();    // shader do preview (precisa de janela aberta)
    void unload();
    // Troca o shader dos personagens para o do preview e reinicia a tela.
    void enter(const GameData& data, CharacterRenderer& personagens, const std::string& nomeInicial,
               const std::string& racaInicial);
    Action update(float dt, const GameData& data, const UiSounds* sons);
    void draw(const Fonts& fonts, const GameData& data, const CharacterRenderer& personagens) const;

    std::string nome() const;  // normalizado
    const std::string& racaId() const { return racaId_; }
    Shader previewShader() const { return shader_; }

private:
    struct Layout {
        Rectangle esquerda{}, direita{}, campoNome{}, voltar{}, comecar{}, palco{};
        std::vector<Rectangle> racas;
    };
    Layout layout(size_t nRacas) const;
    void selectRace(const GameData& data, int i, const UiSounds* sons);
    void drawStage(const GameData& data, const CharacterRenderer& personagens) const;
    void drawRaceInfo(const Fonts& fonts, const GameData& data, const Layout& l) const;

    Shader shader_{};
    bool loaded_ = false;
    NameField nome_;
    std::string racaId_;
    int raca_ = 0;
    float tempo_ = 0.0f;
    float trocaRaca_ = 1.0f;  // 0 -> 1 após trocar de raça (efeito de materializar)
    float yaw_ = 0.4f;
    float giroManual_ = 0.0f; // segundos sem giro automático após arrastar
    bool arrastando_ = false;
    float alturaCam_ = 1.8f;  // suavizada entre raças
    std::vector<float> hoverRaca_;
    float hoverVoltar_ = 0.0f;
    float hoverComecar_ = 0.0f;
    float erroPulso_ = 0.0f;
    float barras_[6]{};       // valores animados dos atributos
    float ficha_[4]{};        // vida, energia, velocidade, pulo animados
};

} // namespace warlock::fe::ui
