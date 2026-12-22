#include "rift/Rift.hpp"

#include <algorithm>
#include <stdexcept>

namespace warlock {

std::string riftFormat(std::string texto, const std::string& chave, const std::string& valor) {
    const std::string alvo = "{" + chave + "}";
    for (size_t i = texto.find(alvo); i != std::string::npos; i = texto.find(alvo, i + valor.size())) {
        texto.replace(i, alvo.size(), valor);
    }
    return texto;
}

bool RiftDatabase::loadFromFile(const std::string& path, const MobDatabase& mobs, std::string* err) {
    Json root;
    if (!loadJsonFile(path, root, err)) return false;
    return loadFromJson(root, mobs, err);
}

const std::string& RiftDatabase::origemTexto(MobOrigin o) const {
    switch (o) {
    case MobOrigin::Arcano: return textos_.origemArcano;
    case MobOrigin::Tecnologico: return textos_.origemTecnologico;
    case MobOrigin::Hibrido: return textos_.origemHibrido;
    }
    return textos_.origemHibrido;
}

bool RiftDatabase::loadFromJson(const Json& root, const MobDatabase& mobs, std::string* err) {
    RiftDatabase d;
    std::string atual = "regras";
    try {
        if (root.contains("regras")) {
            const Json& r = root["regras"];
            RiftRules& g = d.regras_;
            g.primeiraEspera = r.value("primeira_espera", g.primeiraEspera);
            g.intervaloMin = r.value("intervalo_min", g.intervaloMin);
            g.intervaloMax = r.value("intervalo_max", g.intervaloMax);
            g.chance = r.value("chance", g.chance);
            g.duracao = r.value("duracao", g.duracao);
            g.raioOnda = r.value("raio_onda", g.raioOnda);
            g.distanciaMinJogador = r.value("distancia_min_jogador", g.distanciaMinJogador);
            g.distanciaMaxJogador = r.value("distancia_max_jogador", g.distanciaMaxJogador);
            g.maxSimultaneas = r.value("max_simultaneas", g.maxSimultaneas);
            g.preferenciaInstavel = r.value("preferencia_instavel", g.preferenciaInstavel);
            if (g.intervaloMin <= 0.0f || g.intervaloMax < g.intervaloMin || g.chance < 0.0f || g.chance > 1.0f || g.preferenciaInstavel < 0.0f || g.preferenciaInstavel > 1.0f ||
                g.duracao <= 0.0f || g.raioOnda <= 0.0f || g.maxSimultaneas < 1) {
                throw std::runtime_error("regras inválidas (intervalo, chance, duração, raio ou simultâneas)");
            }
        }
        if (root.contains("textos")) {
            const Json& t = root["textos"];
            RiftTexts& x = d.textos_;
            x.aviso = t.value("aviso", x.aviso);
            x.avisoDetalhe = t.value("aviso_detalhe", x.avisoDetalhe);
            x.guardiao = t.value("guardiao", x.guardiao);
            x.fechada = t.value("fechada", x.fechada);
            x.fechadaDetalhe = t.value("fechada_detalhe", x.fechadaDetalhe);
            x.expirou = t.value("expirou", x.expirou);
            x.expirouDetalhe = t.value("expirou_detalhe", x.expirouDetalhe);
            x.hudTitulo = t.value("hud_titulo", x.hudTitulo);
            x.hudRestantes = t.value("hud_restantes", x.hudRestantes);
            x.hudGuardiao = t.value("hud_guardiao", x.hudGuardiao);
            x.origemArcano = t.value("origem_arcano", x.origemArcano);
            x.origemTecnologico = t.value("origem_tecnologico", x.origemTecnologico);
            x.origemHibrido = t.value("origem_hibrido", x.origemHibrido);
        }
        const bool validarMobs = mobs.size() > 0;
        for (const Json& j : root.at("fendas")) {
            RiftDef f;
            f.id = j.at("id").get<std::string>();
            atual = f.id;
            if (d.find(f.id)) throw std::runtime_error("id duplicado");
            f.nome = j.value("nome", f.id);
            f.mundo = j.value("mundo", f.mundo);
            const std::string origem = j.value("origem", std::string("arcano"));
            if (!parseMobOrigin(origem, f.origem)) throw std::runtime_error("origem desconhecida: " + origem);
            if (j.contains("cor")) {
                for (size_t i = 0; i < 3; ++i) f.cor[i] = static_cast<uint8_t>(std::clamp(j["cor"].at(i).get<int>(), 0, 255));
            }
            f.peso = j.value("peso", f.peso);
            for (const Json& e : j.at("onda")) {
                RiftWaveEntry w;
                w.mob = e.at("mob").get<std::string>();
                w.min = e.value("min", w.min);
                w.max = e.value("max", std::max(w.min, w.max));
                if (w.min < 0 || w.max < w.min || w.max < 1) throw std::runtime_error("onda: quantidade inválida de " + w.mob);
                if (validarMobs && !mobs.find(w.mob)) throw std::runtime_error("onda: mob desconhecido: " + w.mob);
                f.onda.push_back(std::move(w));
            }
            if (j.contains("guardiao")) {
                const Json& g = j["guardiao"];
                f.guardiao = g.at("mob").get<std::string>();
                f.chanceGuardiao = g.value("chance", 1.0f);
                if (f.chanceGuardiao < 0.0f || f.chanceGuardiao > 1.0f) throw std::runtime_error("chance do guardião inválida");
                if (validarMobs && !mobs.find(f.guardiao)) throw std::runtime_error("guardião desconhecido: " + f.guardiao);
            }
            if (j.contains("recompensa")) {
                f.recompensa.xp = j["recompensa"].value("xp", 0);
                f.recompensa.drops = j["recompensa"].value("drops", std::string());
            }
            if (f.onda.empty() || f.peso <= 0.0f || f.recompensa.xp < 0) {
                throw std::runtime_error("onda vazia, peso ou xp inválidos");
            }
            d.fendas_.push_back(std::move(f));
        }
    } catch (const std::exception& e) {
        if (err) *err = "eventos.json: " + atual + ": " + e.what();
        return false;
    }
    *this = std::move(d);
    return true;
}

const RiftDef* RiftDatabase::find(const std::string& id) const {
    for (const auto& f : fendas_) {
        if (f.id == id) return &f;
    }
    return nullptr;
}

} // namespace warlock
