#include "world/GameData.hpp"

namespace warlock {

bool GameData::loadAll(const std::string& assetsDirPath, std::vector<std::string>* errors) {
    assetsDir = assetsDirPath;
    bool ok = true;
    std::string err;
    if (!racas.loadFromFile(dataPath("racas.json"), &err)) {
        ok = false;
        if (errors) errors->push_back(err);
    }
    err.clear();
    if (!faccoes.loadFromFile(dataPath("faccoes.json"), &err)) {
        ok = false;
        if (errors) errors->push_back(err);
    }
    err.clear();
    if (!progressao.loadFromFile(dataPath("progressao.json"), &err)) {
        ok = false;
        if (errors) errors->push_back(err);
    }
    err.clear();
    if (!itens.loadFromFile(dataPath("itens.json"), &err)) {
        ok = false;
        if (errors) errors->push_back(err);
    }
    err.clear();
    if (!combate.loadFromFile(dataPath("combate.json"), &err)) {
        ok = false;
        if (errors) errors->push_back(err);
    }
    // [armas] arma de item precisa existir em combate.json
    for (const ItemDef& d : itens.all()) {
        if (!d.armaCombate.empty() && !combate.find(d.armaCombate)) {
            ok = false;
            if (errors) errors->push_back("itens.json: '" + d.id + "' aponta para arma inexistente: " + d.armaCombate);
        }
    }
    // [mobs] mobs do mundo aberto e tabelas de saque
    err.clear();
    if (!mobs.loadFromFile(dataPath("mobs.json"), &err)) {
        ok = false;
        if (errors) errors->push_back(err);
    }
    err.clear();
    if (!drops.loadFromFile(dataPath("drops.json"), &err)) {
        ok = false;
        if (errors) errors->push_back(err);
    }
    // [habilidades] habilidades por raça
    err.clear();
    if (!habilidades.loadFromFile(dataPath("habilidades.json"), &err)) {
        ok = false;
        if (errors) errors->push_back(err);
    }
    for (const AbilityDef& a : habilidades.all()) {
        if (!racas.find(a.raca)) {
            ok = false;
            if (errors) errors->push_back("habilidades.json: '" + a.id + "' aponta para raça inexistente: " + a.raca);
        }
    }
    // Cidade: distritos, catálogo de modelos e configuração do mundo.
    struct Arquivo {
        const char* nome;
        bool (CityDefs::*carregar)(const std::string&, std::string*);
    };
    const Arquivo arquivosCidade[] = {
        {"distritos.json", &CityDefs::loadDistricts},
        {"modelos_cidade.json", &CityDefs::loadModels},
        {"mundo.json", &CityDefs::loadWorld},
    };
    for (const Arquivo& a : arquivosCidade) {
        err.clear();
        if (!(cidade.*a.carregar)(dataPath(a.nome), &err)) {
            ok = false;
            if (errors) errors->push_back(err);
        }
    }
    // [montarias]
    err.clear();
    if (!montarias.loadFromFile(dataPath("montarias.json"), &err)) {
        ok = false;
        if (errors) errors->push_back(err);
    }
    // [veiculos] tráfego: modelos e distritos precisam existir
    err.clear();
    if (!veiculos.loadFromFile(dataPath("veiculos.json"), &err)) {
        ok = false;
        if (errors) errors->push_back(err);
    }
    for (const VehicleType& t : veiculos.tipos()) {
        if (!cidade.findModel(t.modelo)) {
            ok = false;
            if (errors) errors->push_back("veiculos.json: '" + t.id + "' com modelo inexistente: " + t.modelo);
        }
    }
    for (const TrafficDistrict& d : veiculos.distritos()) {
        if (!cidade.findDistrict(d.distrito)) {
            ok = false;
            if (errors) errors->push_back("veiculos.json: distrito inexistente: " + d.distrito);
        }
    }
    // [lore] cânone: ids citados precisam existir nos outros arquivos
    err.clear();
    if (!lore.loadFromFile(dataPath("lore.json"), &err)) {
        ok = false;
        if (errors) errors->push_back(err);
    }
    for (const LoreEntry& e : lore.entries()) {
        const bool existe = e.ref == LoreRef::Raca ? racas.find(e.refId) != nullptr
                            : e.ref == LoreRef::Faccao ? faccoes.find(e.refId) != nullptr
                            : e.ref == LoreRef::Distrito ? cidade.findDistrict(e.refId) != nullptr
                                                          : true;
        if (!existe) {
            ok = false;
            if (errors) errors->push_back("lore.json: '" + e.id + "' aponta para id inexistente: " + e.refId);
        }
    }
    // [eldoria] mundos e o gerador de Eldoria (precisa do catálogo da cidade)
    err.clear();
    if (!loadJsonFile(dataPath("arcano.json"), arcano, &err)) {
        ok = false;
        if (errors) errors->push_back(err);
    }
    err.clear();
    if (!mundos.loadFromFile(dataPath("mundos.json"), &err)) {
        ok = false;
        if (errors) errors->push_back(err);
    }
    err.clear();
    if (!portais.loadFromFile(dataPath("portais.json"), &err)) {  // [portais]
        ok = false;
        if (errors) errors->push_back(err);
    }
    for (const RealmDef& m : mundos.all()) {
        if (m.gerador != "eldoria") continue;
        err.clear();
        if (!eldoria.loadFromFile(dataPath(m.arquivo), cidade, arcano, &err)) {
            ok = false;
            if (errors) errors->push_back(err);
        } else if (m.temAmbiente) {
            eldoria.cidade.mundo.ambiente = m.ambiente;  // céu, luas, nevoa e chão do mundo
        }
    }
    // [fendas] eventos de fenda: mobs (validados na leitura), mundos e tabelas de saque existentes
    err.clear();
    if (!eventos.loadFromFile(dataPath("eventos.json"), mobs, &err)) {
        ok = false;
        if (errors) errors->push_back(err);
    }
    for (const RiftDef& f : eventos.all()) {
        if (!mundos.find(f.mundo)) {
            ok = false;
            if (errors) errors->push_back("eventos.json: fenda '" + f.id + "' em mundo inexistente: " + f.mundo);
        }
        if (!f.recompensa.drops.empty() && !drops.find(f.recompensa.drops)) {
            ok = false;
            if (errors) errors->push_back("eventos.json: fenda '" + f.id + "' com tabela de saque inexistente: " + f.recompensa.drops);
        }
    }
    // Áreas de mob e NPCs precisam apontar para um mundo que existe.
    for (const MobArea& a : mobs.areas()) {
        if (!mundos.find(a.mundo)) {
            ok = false;
            if (errors) errors->push_back("mobs.json: área '" + a.id + "' em mundo inexistente: " + a.mundo);
        }
    }
    return ok;
}

} // namespace warlock
