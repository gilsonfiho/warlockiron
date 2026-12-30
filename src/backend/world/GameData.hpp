#pragma once

#include "boss/Boss.hpp"
#include <string>
#include <vector>

#include "ability/Ability.hpp"
#include "ability/SkillTree.hpp"
#include "campaign/Area.hpp"
#include "campaign/Campaign.hpp"
#include "campaign/Endings.hpp"
#include "charclass/CharacterClass.hpp"
#include "city/CityDefs.hpp"
#include "combat/CombatDefs.hpp"
#include "faction/Faction.hpp"
#include "faction/Reputation.hpp"
#include "fauna/Fauna.hpp"
#include "interior/Interior.hpp"
#include "item/Collectible.hpp"
#include "item/Item.hpp"
#include "item/Shop.hpp"
#include "lore/Lore.hpp"
#include "mob/Mob.hpp"
#include "mount/Mount.hpp"
#include "progression/Progression.hpp"
#include "quest/Quest.hpp"
#include "race/Race.hpp"
#include "portal/Portal.hpp"
#include "realm/Realm.hpp"
#include "rift/Rift.hpp"
#include "realm/EldoriaGenerator.hpp"
#include "traffic/Traffic.hpp"

namespace warlock {

// Todo o conteúdo carregado de assets/data. Novos sistemas (distritos, NPCs,
// diálogos) acrescentam seus registros aqui.
struct GameData {
    std::string assetsDir;
    RaceRegistry racas;
    ClassRegistry classes;  // [classes] classes.json: classes de cada raça (#143)
    FactionSystem faccoes;
    ReputationDefs reputacao;  // [reputacao] reputacao.json: faixas e valores iniciais
    AreaDatabase areas;        // [areas] areas.json: áreas restritas da campanha
    ProgressionDef progressao;  // progressao.json: nível e XP
    CityDefs cidade;  // distritos.json, modelos_cidade.json e mundo.json
    InteriorDatabase interiores;  // [interiores] interiores.json: prédios em que dá para entrar (#180)
    ItemRegistry itens;  // itens.json (itens e configuração do inventário)
    CollectibleDatabase coletaveis;  // [coletaveis] coletaveis.json: itens escondidos pelo mapa (#179)
    ShopDatabase lojas;  // [comercio] loja.json: lojas de NPC e baú
    CombatDefs combate;  // combate.json: armas, regras e IA hostil
    MobDatabase mobs;    // mobs.json: mobs, níveis e áreas de spawn
    DropDatabase drops;  // drops.json: tabelas de saque
    FaunaDatabase fauna; // [fauna] fauna.json: animais místicos (os MobDef ficam em mobs.fauna())
    RiftDatabase eventos;  // [fendas] eventos.json: eventos de fenda
    AbilityDatabase habilidades;  // [habilidades] habilidades.json
    SkillTreeDatabase arvores;    // [arvore] arvores.json: árvore de habilidades de cada classe (#149)
    TrafficDefs veiculos;
    QuestDatabase missoes;  // [missoes] missoes/*.json: diário e campanha
    BossDatabase chefes;  // [chefe] chefes.json: chefes em fases (#88)
    CampaignDatabase campanha;  // [campanha] campanha.json: atos da história (#85)
    EndingDatabase finais;      // [finais] finais.json: epílogo e créditos (#89)
    LoreDatabase lore;  // [lore] lore.json: cânone dos dois mundos
    PortalDefs portais;        // [portais] portais.json: estados, custo e textos (#46)
    RealmDatabase mundos;      // [eldoria] mundos.json: Nexo e Eldoria
    EldoriaDefs eldoria;     // [eldoria] eldoria.json (gerador do mundo arcano)
    Json arcano;               // [eldoria] arcano.json bruto (base do arcano de cada mundo)
    MountDatabase montarias;  // [montarias] montarias.json  // [veiculos] veiculos.json: tráfego ambiente

    // Carrega tudo de <assetsDir>/data. Erros não fatais vão para warnings.
    bool loadAll(const std::string& assetsDirPath, std::vector<std::string>* errors = nullptr);
    std::string dataPath(const std::string& file) const { return assetsDir + "/data/" + file; }
};

} // namespace warlock
