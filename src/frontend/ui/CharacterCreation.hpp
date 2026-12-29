#pragma once

#include <string>
#include <vector>

#include "character/CharacterRenderer.hpp"
#include "entity/Entity.hpp"
#include "progression/Progression.hpp"
#include "raylib.h"
#include "ui/NameField.hpp"
#include "ui/UiKit.hpp"
#include "ui/Widgets.hpp"
#include "world/GameData.hpp"

namespace warlock::fe::ui {

// Tela de criação de personagem em dois passos: (1) nome (UTF-8, validado pelo
// backend) e raça; (2) classe, só as da raça escolhida (classes.json). Preview
// 3D girando num pedestal neon (CharacterRenderer::drawPreview com iluminação
// própria), descrição, atributos e ficha derivada (computeStats).
// No modo SoClasse abre direto no passo 2, para o personagem de um save que
// ainda não escolheu a classe (#146).
class CharacterCreation {
public:
    enum class Action { Nenhuma, Voltar, Comecar };
    enum class Modo { Novo, SoClasse };

    CharacterCreation() = default;
    ~CharacterCreation();
    CharacterCreation(const CharacterCreation&) = delete;
    CharacterCreation& operator=(const CharacterCreation&) = delete;

    void load();    // shader do preview (precisa de janela aberta)
    void unload();
    // Troca o shader dos personagens para o do preview e reinicia a tela. classeInicial
    // vazia ou de outra raça fica a padrão; progresso é o do save (nível e pontos) no SoClasse.
    void enter(const GameData& data, CharacterRenderer& personagens, const std::string& nomeInicial,
               const std::string& racaInicial, const std::string& classeInicial = {}, Modo modo = Modo::Novo,
               const Progress& progresso = {});
    // Esc no passo da classe volta ao passo da raça; false = não há passo anterior (sair da tela).
    bool voltarPasso();
    void avancar(const GameData& data) { abrirClasses(data); }  // passo da raça -> passo da classe
    Action update(float dt, const GameData& data, const UiSounds* sons);
    void draw(const Fonts& fonts, const GameData& data, const CharacterRenderer& personagens) const;

    std::string nome() const;  // normalizado
    const std::string& racaId() const { return racaId_; }
    const std::string& classeId() const { return classeId_; }
    Modo modo() const { return modo_; }
    Shader previewShader() const { return shader_; }

private:
    struct Layout {
        Rectangle esquerda{}, direita{}, campoNome{}, voltar{}, comecar{}, palco{};
        std::vector<Rectangle> racas, classes;
    };
    void atualizarPrevia(const GameData& data);
    Layout layout(size_t nRacas, size_t nClasses) const;
    void selectRace(const GameData& data, int i, const UiSounds* sons);
    void selectClass(const GameData& data, int i, const UiSounds* sons);
    void abrirClasses(const GameData& data);
    // Raça (e, no passo 2, classe) que o painel direito mostra.
    Attributes atributos(const GameData& data, const RaceDef& r) const;
    DerivedStats ficha(const GameData& data, const RaceDef& r) const;
    void drawRaceList(const Fonts& fonts, const GameData& data, const Layout& l) const;
    void drawClassList(const Fonts& fonts, const GameData& data, const Layout& l) const;
    void drawStage(const GameData& data, const CharacterRenderer& personagens) const;
    void drawRaceInfo(const Fonts& fonts, const GameData& data, const Layout& l) const;

    Shader shader_{};
    bool loaded_ = false;
    NameField nome_;
    std::string racaId_;
    int raca_ = 0;
    std::string classeId_;
    Modo modo_ = Modo::Novo;
    int passo_ = 1;  // 1 = nome e raça, 2 = classe
    Progress progresso_{};
    std::vector<float> hoverClasse_;
    float tempo_ = 0.0f;
    float trocaRaca_ = 1.0f;  // 0 -> 1 após trocar de raça (efeito de materializar)
    float yaw_ = 0.4f;
    float giroManual_ = 0.0f; // segundos sem giro automático após arrastar
    bool arrastando_ = false;
    CharacterRenderer* personagens_ = nullptr;
    Entity previa_;            // personagem do pedestal, vestido como vai começar
    std::string previaChave_;  // "raça|classe" montada em previa_
    std::vector<float> hoverRaca_;
    float hoverVoltar_ = 0.0f;
    float hoverComecar_ = 0.0f;
    float erroPulso_ = 0.0f;
    float barras_[6]{};       // valores animados dos atributos
    float ficha_[4]{};        // vida, energia, velocidade, pulo animados
};

} // namespace warlock::fe::ui
