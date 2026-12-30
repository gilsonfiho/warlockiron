#pragma once

#include <string>
#include <utility>
#include <vector>

#include "campaign/Endings.hpp"

#include <string>

#include "ui/UiKit.hpp"
#include "ui/Widgets.hpp"

namespace warlock::fe::ui {

// Linha do menu para um personagem salvo.
struct PersonagemSalvo {
    std::string titulo;   // "Nome  ·  Raça"
    std::string detalhe;  // distrito, nível e data
};

// Menu principal: título com brilho neon e falha (glitch) ocasional, opções
// Novo jogo / Continuar / Opções / Sair. O fundo 3D (cidade com câmera
// orbitando) é desenhado pelo Game antes; aqui entra só a camada 2D.
class MainMenu {
public:
    enum class Action { Nenhuma, NovoJogo, Continuar, Opcoes, Sair };

    MainMenu();
    // saves: personagens salvos, do mais recente ao mais antigo. Com mais de um,
    // Continuar abre a lista para escolher. corrompido: há um save ilegível.
    void enter(std::vector<PersonagemSalvo> saves, bool corrompido,
               std::vector<std::pair<std::string, bool>> finais, const EndingTexts& textos);
    Action update(float dt, const UiSounds* sons);
    void draw(const Fonts& fonts, const std::string& versao) const;
    // Índice, na lista de enter(), do personagem escolhido em Action::Continuar.
    size_t saveEscolhido() const { return escolhido_; }

private:
    void mostrarPrincipal();
    void mostrarPersonagens(size_t primeiro);
    std::vector<Rectangle> layout() const;

    std::vector<std::pair<std::string, bool>> finais_;  // [finais] título e se já foi visto
    std::string rotuloFinais_, naoVisto_;
    MenuList lista_;
    std::vector<PersonagemSalvo> saves_;
    bool corrompido_ = false;
    bool escolhendo_ = false;  // lista de personagens aberta
    size_t primeiro_ = 0;      // primeiro personagem da página
    size_t naPagina_ = 0;
    size_t escolhido_ = 0;
    float tempo_ = 0.0f;
};

// Título "WARLOCKIRON" com aberração cromática, halo e falha periódica.
void drawGameTitle(const Fonts& fonts, Vector2 pos, float tamanho, float tempo, float alpha = 1.0f);

} // namespace warlock::fe::ui
