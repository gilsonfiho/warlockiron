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
    // [classes] classes de cada raça
    err.clear();
    if (!classes.loadFromFile(dataPath("classes.json"), &err)) {
        ok = false;
        if (errors) errors->push_back(err);
    } else if (!classes.validate(racas, errors)) {
        ok = false;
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
    // [inventario] itens extras (consumíveis, itens de missão, tecnomagia, lendários)
    err.clear();
    if (!itens.appendFromFile(dataPath("itens_inventario.json"), &err)) {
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
    // [habilidades] habilidades por raça e por classe
    err.clear();
    if (!habilidades.loadFromFile(dataPath("habilidades.json"), &err)) {
        ok = false;
        if (errors) errors->push_back(err);
    }
    for (const AbilityDef& a : habilidades.all()) {
        if (!a.raca.empty() && !a.deItem() && !racas.find(a.raca)) {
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
    // [missoes] ids de mob, item e facção citados precisam existir (NPCs e distritos são conferidos nos testes)
    err.clear();
    {
        std::vector<std::string> erros;
        if (!missoes.loadDirectory(dataPath("missoes"), &erros)) ok = false;
        if (errors) errors->insert(errors->end(), erros.begin(), erros.end());
    }
    for (const QuestDef& q : missoes.all()) {
        auto falta = [&](const std::string& msg) {
            ok = false;
            if (errors) errors->push_back("missoes: '" + q.id + "' " + msg);
        };
        for (const QuestObjective& o : q.objetivos) {
            if (o.tipo == ObjectiveType::Matar && !mobs.find(o.alvo)) falta("mata mob inexistente: " + o.alvo);
            if ((o.tipo == ObjectiveType::Coletar || o.tipo == ObjectiveType::Entregar) && !itens.find(o.alvo)) {
                falta("usa item inexistente: " + o.alvo);
            }
        }
        for (const QuestItemReward& i : q.recompensa.itens) {
            if (!itens.find(i.item)) falta("recompensa com item inexistente: " + i.item);
        }
        for (const QuestRelationReward& r : q.recompensa.relacoes) {
            if (!faccoes.find(r.faccao)) falta("recompensa com facção inexistente: " + r.faccao);
        }
        for (const QuestReputation& r : q.requisitos.reputacao) {
            if (!faccoes.find(r.faccao)) falta("pede reputação com facção inexistente: " + r.faccao);
        }
    }
    // [reputacao] [areas]
    err.clear();
    if (!reputacao.loadFromFile(dataPath("reputacao.json"), &err)) {
        ok = false;
        if (errors) errors->push_back(err);
    }
    err.clear();
    if (!areas.loadFromFile(dataPath("areas.json"), &err)) {
        ok = false;
        if (errors) errors->push_back(err);
    }
    for (const AreaDef& a : areas.all()) {
        if (a.mundo == "nexo" && !cidade.findDistrict(a.distrito)) {
            ok = false;
            if (errors) errors->push_back("areas.json: '" + a.id + "' em distrito inexistente: " + a.distrito);
        }
    }
    // [chefe] chefes em fases (os ids de mob são conferidos nos testes e ao começar a luta)
    if (!chefes.loadFromFile(dataPath("chefes.json"), &err)) {
        if (errors) errors->push_back(err);
        ok = false;
    }
    // [campanha] atos e missões obrigatórias (as flags dependem dos diálogos: ver Game::initCampanha)
    if (!campanha.loadFromFile(dataPath("campanha.json"), errors)) ok = false;
    if (!campanha.validateQuests(missoes, errors)) ok = false;
    std::vector<std::string> idsRacas;
    for (const RaceDef& r : racas.all()) idsRacas.push_back(r.id);
    if (!campanha.validatePrologue(idsRacas, errors)) ok = false;
    // [finais] finais, epílogo e créditos (#89)
    if (!finais.loadFromFile(dataPath("finais.json"), errors)) ok = false;
    if (!finais.loadAssetCredits(assetsDir, errors)) ok = false;
    for (const EndingDef& e : finais.all()) {
        for (const EndingCondition& c : e.condicoes) {
            for (const DialogueCondition& r : c.reputacao) {
                if (faccoes.find(r.faccao)) continue;
                ok = false;
                if (errors) errors->push_back("finais.json: '" + e.id + "' com facção inexistente: " + r.faccao);
            }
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
    // [interiores] prédios com interior: depois do catálogo de modelos e dos mundos
    err.clear();
    Json interioresRoot;
    if (!loadJsonFile(dataPath("interiores.json"), interioresRoot, &err) || !interiores.loadFromJson(interioresRoot, cidade, &err)) {
        ok = false;
        if (errors) errors->push_back(err);
    }
    for (const InteriorDef& i : interiores.all()) {
        if (!mundos.find(i.mundo)) {
            ok = false;
            if (errors) errors->push_back("interiores.json: '" + i.id + "' em mundo inexistente: " + i.mundo);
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
    // [#94] armas novas (arquivo próprio, mesmo formato de itens.json)
    err.clear();
    Json armasRoot;
    if (!loadJsonFile(dataPath("armas.json"), armasRoot, &err) || !itens.appendFromJson(armasRoot, &err)) {
        ok = false;
        if (errors) errors->push_back(err);
    }
    // [#95] materiais temáticos e itens exclusivos de fenda/chefe (mesmo formato de itens.json)
    err.clear();
    Json saqueRoot;
    if (!loadJsonFile(dataPath("itens_saque.json"), saqueRoot, &err) || !itens.appendFromJson(saqueRoot, &err)) {
        ok = false;
        if (errors) errors->push_back(err);
    }
    // [fauna] animais de Eldoria: arma, saque, isca, montaria, mundo e distrito precisam existir
    err.clear();
    Json faunaRoot;
    if (!loadJsonFile(dataPath("fauna.json"), faunaRoot, &err) || !itens.appendFromJson(faunaRoot, &err) ||
        !drops.appendFromJson(faunaRoot, &err) || !fauna.loadFromJson(faunaRoot, mobs, &err)) {
        ok = false;
        if (errors) errors->push_back(err);
    }
    // [roupas] peças extras (roupas.json, mesmo formato de itens.json) e conjuntos (conjuntos.json)
    err.clear();
    Json roupasRoot;
    if (!loadJsonFile(dataPath("roupas.json"), roupasRoot, &err) || !itens.appendFromJson(roupasRoot, &err)) {
        ok = false;
        if (errors) errors->push_back(err);
    }
    err.clear();
    Json conjuntosRoot;
    if (!loadJsonFile(dataPath("conjuntos.json"), conjuntosRoot, &err) || !itens.appendSetsFromJson(conjuntosRoot, &err)) {
        ok = false;
        if (errors) errors->push_back(err);
    }
    // [criacao] receitas e desmonte: por último, porque citam itens de todos os arquivos acima
    err.clear();
    if (!itens.appendFromFile(dataPath("receitas.json"), &err)) {
        ok = false;
        if (errors) errors->push_back(err);
    }
    // [habilidades] classe e efeitos citados pelas habilidades (depois de classes.json e combate.json)
    for (const AbilityDef& a : habilidades.all()) {
        auto falha = [&](const std::string& msg) {
            ok = false;
            if (errors) errors->push_back("habilidades.json: '" + a.id + "' " + msg);
        };
        if (!a.classe.empty() && !classes.find(a.classe)) falha("aponta para classe inexistente: " + a.classe);
        else if (!a.classe.empty() && !a.raca.empty() && !classes.findFor(a.raca, a.classe)) {
            falha("é da classe " + a.classe + ", que a raça " + a.raca + " não pode usar");
        }
        for (const AbilityStatus& s : a.efeito.aplica) {
            if (!combate.findEffect(s.efeito)) falha("aplica efeito inexistente: " + s.efeito);
        }
    }
    // [arvore] árvore de habilidades de cada classe
    err.clear();
    if (!arvores.loadFromFile(dataPath("arvores.json"), &err)) {
        ok = false;
        if (errors) errors->push_back(err);
    } else if (!arvores.validate(classes, habilidades, errors)) {
        ok = false;
    }
    // [coletaveis] itens escondidos pelo mapa: depois dos itens e dos mundos
    err.clear();
    Json coletaveisRoot;
    if (!loadJsonFile(dataPath("coletaveis.json"), coletaveisRoot, &err) || !coletaveis.loadFromJson(coletaveisRoot, itens, &err)) {
        ok = false;
        if (errors) errors->push_back(err);
    }
    for (const CollectibleDef& c : coletaveis.all()) {
        const RealmDef* m = mundos.find(c.mundo);
        const CityDefs& catalogo = m && m->gerador == "eldoria" ? eldoria.cidade : cidade;
        if (!m || !catalogo.findDistrict(c.distrito)) {
            ok = false;
            if (errors) errors->push_back("coletaveis.json: '" + c.id + "' em lugar inexistente: " + c.mundo + "/" + c.distrito);
        }
    }
    // [comercio] loja e baú: depois dos itens
    err.clear();
    Json lojaRoot;
    if (!loadJsonFile(dataPath("loja.json"), lojaRoot, &err) || !lojas.load(lojaRoot, itens, &err)) {
        ok = false;
        if (errors) errors->push_back(err);
    }
    // [inventario] consumível aponta para uma habilidade de item (raca "item") que existe
    for (const ItemDef& d : itens.all()) {
        if (d.efeito.habilidade.empty()) continue;
        const AbilityDef* a = habilidades.find(d.efeito.habilidade);
        if (!a || a->raca != AbilityDatabase::kRacaItem) {
            ok = false;
            if (errors) errors->push_back("itens: '" + d.id + "' usa habilidade inexistente ou que não é de item: " + d.efeito.habilidade);
        }
    }
    for (const FaunaSpec& s : fauna.all()) {
        const MobDef* m = mobs.find(s.id);
        if (m && !m->arma.empty() && !combate.find(m->arma)) {
            ok = false;
            if (errors) errors->push_back("fauna.json: '" + s.id + "' com arma inexistente: " + m->arma);
        }
        if (m && !m->drops.empty() && !drops.find(m->drops)) {
            ok = false;
            if (errors) errors->push_back("fauna.json: '" + s.id + "' com tabela de saque inexistente: " + m->drops);
        }
        if (s.doma.ativa) {
            if (!montarias.find(s.doma.montaria)) {
                ok = false;
                if (errors) errors->push_back("fauna.json: '" + s.id + "' doma montaria inexistente: " + s.doma.montaria);
            }
            if (!s.doma.isca.empty() && !itens.find(s.doma.isca)) {
                ok = false;
                if (errors) errors->push_back("fauna.json: '" + s.id + "' com isca inexistente: " + s.doma.isca);
            }
        }
        for (const FaunaHabitat& h : s.habitats) {
            const RealmDef* r = mundos.find(h.mundo);
            if (!r) {
                ok = false;
                if (errors) errors->push_back("fauna.json: '" + s.id + "' em mundo inexistente: " + h.mundo);
                continue;
            }
            const CityDefs& defs = r->gerador == "eldoria" ? eldoria.cidade : cidade;
            if (!defs.findDistrict(h.distrito)) {
                ok = false;
                if (errors) errors->push_back("fauna.json: '" + s.id + "' em distrito inexistente: " + h.distrito);
            }
        }
    }
    // [#95] todo item de drops.json precisa existir em itens.json (raridade e tipo vêm de lá)
    err.clear();
    if (!drops.bind(itens, &err)) {
        ok = false;
        if (errors) errors->push_back(err);
    }
    // [classes] itens do kit de cada classe (#147); no fim, com armas e itens extras já carregados
    for (const ClassDef& c : classes.all()) {
        for (const auto& [chave, kit] : c.kit) {
            for (const ItemQuantity& k : kit) {
                if (itens.find(k.id)) continue;
                ok = false;
                if (errors) errors->push_back("classes.json: kit de '" + c.id + "' com item inexistente: " + k.id);
            }
        }
    }
    return ok;
}

} // namespace warlock
