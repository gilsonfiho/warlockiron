#include "flow/ScreenFlow.hpp"

#include <algorithm>

namespace warlock {

bool ScreenFlow::contains(Screen s) const {
    return std::find(stack_.begin(), stack_.end(), s) != stack_.end();
}

void ScreenFlow::replace(Screen s) {
    stack_.clear();
    stack_.push_back(s);
    ++changes_;
}

void ScreenFlow::push(Screen s) {
    stack_.push_back(s);
    ++changes_;
}

void ScreenFlow::pop() {
    if (stack_.size() > 1) {
        stack_.pop_back();
        ++changes_;
    }
}

bool ScreenFlow::handle(FlowEvent e) {
    if (e == FlowEvent::Sair) {
        quit_ = true;
        return true;
    }
    const Screen atual = current();
    if (atual == Screen::MenuPrincipal) {
        if (e == FlowEvent::NovoJogo) replace(Screen::CriacaoPersonagem);
        else if (e == FlowEvent::Continuar) replace(Screen::Jogo);
        else if (e == FlowEvent::AbrirOpcoes) push(Screen::Opcoes);
        else return false;
    } else if (atual == Screen::CriacaoPersonagem) {
        if (e == FlowEvent::Voltar) replace(Screen::MenuPrincipal);
        else if (e == FlowEvent::Comecar) replace(Screen::Jogo);
        else return false;
    } else if (atual == Screen::Jogo) {
        if (e == FlowEvent::Voltar) push(Screen::Pausa);
        else if (e == FlowEvent::Inventario) push(Screen::Inventario);
        else if (e == FlowEvent::Mapa) push(Screen::Mapa);
        else return false;
    } else if (atual == Screen::Inventario) {
        if (e == FlowEvent::Voltar || e == FlowEvent::Inventario) pop();
        else return false;
    } else if (atual == Screen::Mapa) {
        if (e == FlowEvent::Voltar || e == FlowEvent::Mapa) pop();
        else return false;
    } else if (atual == Screen::Pausa) {
        if (e == FlowEvent::Voltar) pop();
        else if (e == FlowEvent::AbrirOpcoes) push(Screen::Opcoes);
        else if (e == FlowEvent::MenuPrincipal) replace(Screen::MenuPrincipal);
        else return false;
    } else {  // Opcoes
        if (e == FlowEvent::Voltar) pop();
        else return false;
    }
    return true;
}

} // namespace warlock
