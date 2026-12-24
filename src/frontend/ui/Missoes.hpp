#pragma once

#include <deque>
#include <functional>
#include <string>
#include <vector>

#include "faction/Reputation.hpp"
#include "quest/Quest.hpp"
#include "raylib.h"
#include "ui/UiKit.hpp"
#include "ui/Widgets.hpp"

namespace warlock {
struct GameData;
}

namespace warlock::fe::ui {

// [missoes] Marcador do objetivo atual (abaixo do minimapa) e avisos
// "Missão iniciada / Objetivo cumprido / Missão concluída". Só desenha: o Game
// monta o Info a partir do QuestLog.
class QuestHud {
public:
    struct Linha {
        std::string texto;    // descrição do objetivo (vem do JSON)
        std::string contagem; // "1/3" ou vazio
        bool feito = false;
    };
    struct Info {
        std::string titulo;   // vazio = nenhuma missão acompanhada
        bool principal = false;
        std::vector<Linha> objetivos;  // só os objetivos em andamento
        std::string dica;     // ex.: "Volte a Kael Voss" quando pronta para entrega
    };
    enum class Aviso { Iniciada, Objetivo, Pronta, Concluida, Falha, Reputacao };

    void reset();
    void notify(Aviso tipo, const std::string& titulo, const std::string& detalhe);
    void update(float dt);
    void draw(const Fonts& fonts, const Info& info) const;

private:
    struct Toast {
        Aviso tipo = Aviso::Iniciada;
        std::string titulo, detalhe;
        float t = 0.0f;
    };
    std::deque<Toast> toasts_;
    float tempo_ = 0.0f;
};

// [missoes] Diário de missões (tecla J). Abas Em andamento / Histórico / Reputação, lista à
// esquerda, detalhes à direita (descrição, objetivos, recompensa). T acompanha a
// missão selecionada no HUD. A tela só lê o QuestLog.
class QuestScreen {
public:
    struct Context {
        const QuestLog* log = nullptr;
        const QuestDatabase* db = nullptr;
        const GameData* data = nullptr;
        const Reputation* reputacao = nullptr;
        int nivelJogador = 1;
        std::string ato;         // [campanha] "ATO I  ·  O Pulso"
        std::string semMissoes;  // texto da lista vazia (resumo do ato ou aviso de conteúdo futuro)
        std::function<std::string(const std::string&)> nomeNpc;      // id de NPC -> nome
        std::function<std::string(const std::string&)> nomeDistrito; // id de distrito -> nome
    };
    struct Action {
        enum class Tipo { Nenhuma, Fechar, Acompanhar };
        Tipo tipo = Tipo::Nenhuma;
        std::string missao;
    };

    void enter();
    Action update(float dt, const Context& c, const UiSounds* sons);
    void draw(const Fonts& fonts, const Context& c) const;
    // 0 = em andamento, 1 = histórico, 2 = reputação
    void selectTab(int aba) { aba_ = aba < 0 || aba >= kAbas ? 0 : aba; sel_ = 0; topo_ = 0; }

private:
    struct Layout {
        Rectangle painel{}, abas[3]{}, lista{}, detalhe{};
        float linha = 0.0f, s = 1.0f;
    };
    Layout layout() const;
    std::vector<const QuestDef*> items(const Context& c) const;
    int visibleRows(const Layout& l) const;
    void drawReputation(const Fonts& fonts, const Context& c, const Layout& l) const;

    static constexpr int kAbas = 3;
    static constexpr int kHistorico = 1;
    static constexpr int kReputacao = 2;

    float tempo_ = 0.0f;
    int aba_ = 0;
    int sel_ = 0;
    int topo_ = 0;
    Vector2 ultimoMouse_{};
};

} // namespace warlock::fe::ui
