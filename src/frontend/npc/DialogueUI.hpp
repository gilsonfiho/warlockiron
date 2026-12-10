#pragma once

#include <string>
#include <vector>

#include "dialogue/Dialogue.hpp"
#include "faction/Faction.hpp"
#include "raylib.h"

namespace warlock::fe {

// Caixa de diálogo estilo cyberpunk: painel escuro translúcido, borda neon,
// nome e raça de quem fala, texto com efeito de digitação e opções numeradas.
//
// Controles: E / Espaço / clique pulam a digitação; 1-9 escolhem direto;
// setas (ou W/S) + Enter; mouse (passar por cima + clique).
class DialogueUI {
public:
    // Quem está do outro lado da conversa (mostrado no cabeçalho).
    struct Header {
        std::string racaNpc;    // nome de exibição da raça
        Attitude atitude = Attitude::Neutro;
        Color corRaca{200, 200, 200, 255};
    };

    float letrasPorSegundo = 55.0f;

    void reset();
    // Lê o input do frame. Devolve o índice da opção visível escolhida ou -1.
    int update(const DialogueSession& s, const Font& font, float dt);
    void draw(const DialogueSession& s, const Font& font, const Header& h) const;

    bool digitando() const { return revelado_ < totalLetras_; }

private:
    struct Layout {
        Rectangle painel{};
        float textoX = 0, textoY = 0, textoW = 0;
        std::vector<std::string> linhas;
        std::vector<Rectangle> opcoes;
    };
    Layout layout(const DialogueSession& s, const Font& font) const;
    void syncNode(const DialogueSession& s);

    const DialogueNode* node_ = nullptr;
    float tempo_ = 0.0f;
    int revelado_ = 0;
    int totalLetras_ = 0;
    int selecionada_ = 0;
    float espera_ = 0.0f;  // trava curta antes de aceitar a escolha
    bool mouseAtivo_ = false;
    Vector2 ultimoMouse_{};
};

// Quebra texto UTF-8 em linhas que cabem em `largura` (respeita acentos e \n).
std::vector<std::string> wrapText(const Font& font, const std::string& texto, float tamanho,
                                  float largura);
// Número de letras (codepoints) de um texto UTF-8.
int countCodepoints(const std::string& s);
// Prefixo com as primeiras `n` letras de um texto UTF-8.
std::string utf8Prefix(const std::string& s, int n);

} // namespace warlock::fe
