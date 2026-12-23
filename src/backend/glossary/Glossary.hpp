#pragma once

#include <set>
#include <string>
#include <vector>

#include "data/Json.hpp"
#include "mob/Mob.hpp"

namespace warlock {

struct GameData;

// [glossario] Bestiário e catálogo de itens. Guarda só o que o jogador já
// descobriu (mob visto ou derrotado, item obtido); nomes, descrições e
// detalhes vêm de mobs.json, itens.json, drops.json e racas.json.
// [lore] Crônicas: entradas do cânone (lore.json), sempre reveladas.
enum class GlossaryCategory { Mobs, Itens, Cronicas };

struct GlossaryEntry {
    std::string id;
    GlossaryCategory categoria = GlossaryCategory::Mobs;
    bool revelado = false;
    std::string nome;       // "???" quando não revelado
    std::string descricao;  // vazio quando não revelado
    std::string subtitulo;  // [lore] crônicas: "Raça · Arcano", ano...
    std::string lado;       // [lore] crônicas: tecnologico/arcano/hibrido
    std::vector<std::pair<std::string, std::string>> detalhes;  // rótulo -> valor
};

class Glossary {
public:
    // Devolvem true quando a descoberta é nova.
    bool discoverMob(const std::string& id);
    bool discoverItem(const std::string& id);
    bool knowsMob(const std::string& id) const { return mobs_.count(id) > 0; }
    bool knowsItem(const std::string& id) const { return itens_.count(id) > 0; }
    size_t mobsKnown() const { return mobs_.size(); }
    size_t itemsKnown() const { return itens_.size(); }
    void clear();
    // [eldoria] Mundos já visitados (RealmTravel::visitedRealms): as crônicas dos mundos mostram
    // "Visitado" ou "Nunca visitado". Ponteiro de quem manda no estado; nulo = nenhum visitado.
    void setVisitedRealms(const std::set<std::string>* visitados) { mundosVisitados_ = visitados; }

    // {"mobs": [...], "itens": [...]}; ids desconhecidos são ignorados na tela.
    Json toJson() const;
    void fromJson(const Json& j);

    // Entradas da categoria na ordem dos arquivos de dados. `busca` filtra por
    // nome (sem diferenciar maiúsculas nem acentos) e só acha entradas reveladas.
    std::vector<GlossaryEntry> entries(const GameData& data, GlossaryCategory cat,
                                       const std::string& busca = {}) const;
    // Descobertas e total da categoria (por exemplo 12/30).
    int known(const GameData& data, GlossaryCategory cat) const;
    int total(const GameData& data, GlossaryCategory cat) const;

private:
    std::set<std::string> mobs_;
    std::set<std::string> itens_;
    const std::set<std::string>* mundosVisitados_ = nullptr;
};

// Nome da família do mob para a tela ("Criatura mágica", "Robô"...).
const char* mobTypeLabel(MobType t);
// [fendas] Origem do mob para a tela ("Arcano", "Tecnológico", "Híbrido").
const char* mobOriginLabel(MobOrigin o);

// Texto em minúsculas e sem acentos (para a busca).
std::string foldSearch(const std::string& s);

} // namespace warlock
