#pragma once

#include <vector>

namespace warlock {

// Navegação entre as telas do jogo. Lógica pura (sem raylib) para poder ser
// testada; o frontend desenha a tela de cima da pilha e o Game executa as
// ações (gerar mundo, carregar save) antes de pedir a transição.
//
//   MenuPrincipal -> CriacaoPersonagem -> Jogo <-> Pausa
//   MenuPrincipal -> (Continuar) -> Jogo
//   Opcoes abre por cima do menu ou da pausa.
//   Jogo <-> Inventario (tecla I; Esc ou I fecha).
//   Jogo <-> Mapa (tecla M; Esc ou M fecha).
enum class Screen { MenuPrincipal, CriacaoPersonagem, Jogo, Pausa, Opcoes, Inventario, Mapa };

enum class FlowEvent {
    NovoJogo,       // menu -> criação
    Continuar,      // menu -> jogo (save já carregado)
    Comecar,        // criação -> jogo
    AbrirOpcoes,    // menu/pausa -> opções
    Voltar,         // Esc: volta uma tela (no jogo, abre a pausa)
    MenuPrincipal,  // pausa -> menu
    Sair,           // fecha o jogo
    Inventario,     // jogo -> inventário; no inventário, fecha
    Mapa,           // jogo -> mapa; no mapa, fecha
};

class ScreenFlow {
public:
    ScreenFlow() { stack_.push_back(Screen::MenuPrincipal); }

    Screen current() const { return stack_.back(); }
    // Tela "de baixo" (MenuPrincipal, CriacaoPersonagem ou Jogo).
    Screen base() const { return stack_.front(); }
    const std::vector<Screen>& stack() const { return stack_; }
    bool contains(Screen s) const;

    // O mundo do jogo está carregado com o jogador (Jogo, Pausa ou opções da pausa).
    bool inGame() const { return base() == Screen::Jogo; }
    // O jogador controla o personagem (nenhuma tela por cima).
    bool gameplayActive() const { return current() == Screen::Jogo; }
    // A simulação fica congelada (pausa e opções abertas durante o jogo).
    bool simulationPaused() const { return inGame() && current() != Screen::Jogo; }

    // Aplica o evento; devolve true se a tela mudou (ou pediu para sair).
    bool handle(FlowEvent e);

    bool quitRequested() const { return quit_; }
    // Quantas mudanças de tela já houve (para animar transições).
    int changes() const { return changes_; }

private:
    void replace(Screen s);
    void push(Screen s);
    void pop();

    std::vector<Screen> stack_;
    bool quit_ = false;
    int changes_ = 0;
};

} // namespace warlock
