#pragma once

#include <string>
#include <utility>
#include <vector>

#include "data/Json.hpp"

namespace warlock {

// [lore] Cânone de assets/data/lore.json: os dois mundos, a Convergência,
// linha do tempo e a leitura de raças, facções e distritos. O texto vem todo
// do arquivo; aqui só se organiza em entradas para o glossário (aba CRÔNICAS).
enum class LoreRef { Nenhuma, Raca, Faccao, Distrito };

struct LoreEntry {
    std::string id;         // único entre as crônicas
    LoreRef ref = LoreRef::Nenhuma;
    std::string refId;      // id em racas/faccoes/distritos quando ref != Nenhuma
    std::string nome;       // vazio quando o nome vem do arquivo referenciado
    std::string subtitulo;
    std::string lado;       // "tecnologico", "arcano" ou "hibrido"
    std::string texto;
    std::vector<std::pair<std::string, std::string>> detalhes;  // rótulo -> valor
};

struct LoreWorld {
    std::string id, nome, lado, era;
};

struct LoreEvent {
    int ano = 0;
    std::string titulo;
};

class LoreDatabase {
public:
    bool loadFromFile(const std::string& path, std::string* err = nullptr);
    bool loadFromJson(const Json& root, std::string* err = nullptr);

    const std::string& cidade() const { return cidade_; }
    const std::vector<LoreWorld>& mundos() const { return mundos_; }
    const std::vector<LoreEvent>& linhaDoTempo() const { return eventos_; }
    // Entradas na ordem de leitura: metrópole, mundos, Convergência, linha do
    // tempo, raças, facções, distritos e dragões.
    const std::vector<LoreEntry>& entries() const { return entradas_; }
    const LoreEntry* find(const std::string& id) const;

private:
    std::string cidade_;
    std::vector<LoreWorld> mundos_;
    std::vector<LoreEvent> eventos_;
    std::vector<LoreEntry> entradas_;
};

// "Tecnológico", "Arcano" ou "Híbrido".
const char* loreSideName(const std::string& lado);
// "Ano 23 depois da Convergência", "12 anos antes da Convergência"...
std::string loreYearLabel(int ano);

} // namespace warlock
