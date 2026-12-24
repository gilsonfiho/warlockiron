#pragma once

#include <set>
#include <string>
#include <vector>

#include "data/Json.hpp"
#include "dialogue/Dialogue.hpp"
#include "faction/Reputation.hpp"

namespace warlock {

// ---------------------------------------------------------------------------
// [finais] Finais, epílogo e créditos (#89). Lógica pura, sem raylib: os dados
// vêm de assets/data/finais.json e os créditos de terceiros de assets/CREDITS.md.
// ---------------------------------------------------------------------------

// Uma alternativa de condição: todas as flags e todas as reputações valem juntas.
struct EndingCondition {
    std::vector<std::string> flags;
    std::vector<DialogueCondition> reputacao;  // sempre do tipo Reputacao
};

struct EndingVariant {
    std::string flag;
    std::vector<std::string> paginas;
};

struct EndingDef {
    std::string id, titulo;
    std::string imagem;                      // opcional, dentro de assets
    std::vector<EndingCondition> condicoes;  // basta uma
    std::vector<std::string> paginas;
    std::vector<EndingVariant> variantes;

    // Páginas com as variantes das flags definidas e {jogador} trocado.
    std::vector<std::string> pages(const std::set<std::string>& flags, const std::string& jogador) const;
};

struct EndingTexts {
    std::string rotulo, continuar, creditos, pular, acelerar, fim, vistos, naoVisto;
    std::string explorar, explorarDica, menu, menuDica, diario;
};

struct CreditsSection {
    std::string titulo;
    std::vector<std::string> linhas;
};

// Tira de CREDITS.md uma linha "Pacote, de Autor (licença)" por linha das tabelas,
// sem repetir, mais os parágrafos de atribuição exigidos pelas licenças CC-BY.
std::vector<std::string> assetCredits(const std::string& markdown);

class EndingDatabase {
public:
    bool loadFromFile(const std::string& path, std::vector<std::string>* errors = nullptr);
    bool loadFromJson(const Json& root, std::vector<std::string>* errors = nullptr);
    // Acrescenta a seção de créditos tirada do arquivo citado em "creditos_assets".
    bool loadAssetCredits(const std::string& assetsDir, std::vector<std::string>* errors = nullptr);

    // Primeiro final cujas condições valem (nullptr se nenhum).
    const EndingDef* choose(const std::set<std::string>& flags, const Reputation& reputacao) const;
    const EndingDef* find(const std::string& id) const;
    const std::vector<EndingDef>& all() const { return finais_; }
    const std::vector<CreditsSection>& credits() const { return creditos_; }
    const EndingTexts& texts() const { return textos_; }
    const std::string& flagDecisao() const { return flagDecisao_; }
    const std::string& flagVisto() const { return flagVisto_; }

private:
    std::vector<EndingDef> finais_;
    std::vector<CreditsSection> creditos_;
    EndingTexts textos_;
    std::string flagDecisao_, flagVisto_;
    std::string arquivoCreditos_, tituloCreditos_;
};

} // namespace warlock
