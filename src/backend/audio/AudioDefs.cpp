#include "audio/AudioDefs.hpp"

#include <algorithm>

namespace warlock {
namespace {
template <typename T>
T readOr(const Json& j, const char* key, T fallback) {
    if (!j.is_object() || !j.contains(key)) return fallback;
    try {
        return j.at(key).get<T>();
    } catch (const Json::exception&) {
        return fallback;
    }
}

float vol01(float v) { return std::clamp(v, 0.0f, 1.0f); }

// {"padrao": "x", "<grupo>": {"chave": "efeito"}} -> SfxChoice.
SfxChoice readChoice(const Json& j, const char* grupo) {
    SfxChoice c;
    if (!j.is_object()) return c;
    c.padrao = readOr<std::string>(j, "padrao", "");
    const Json* m = &j;
    if (grupo) {
        if (!j.contains(grupo) || !j.at(grupo).is_object()) return c;
        m = &j.at(grupo);
    }
    for (auto it = m->begin(); it != m->end(); ++it) {
        if (it.key() == "padrao" || it.key().rfind('_', 0) == 0 || !it.value().is_string()) continue;
        c.porChave[it.key()] = it.value().get<std::string>();
    }
    return c;
}

const Json& sub(const Json& j, const char* key) {
    static const Json vazio = Json::object();
    return j.is_object() && j.contains(key) ? j.at(key) : vazio;
}
} // namespace

bool AmbientDef::tocaEm(const std::string& distrito) const {
    return distritos.empty() || std::find(distritos.begin(), distritos.end(), distrito) != distritos.end();
}

const std::string& SfxChoice::pick(const std::string& a, const std::string& b) const {
    for (const std::string* k : {&a, &b}) {
        if (k->empty()) continue;
        if (auto it = porChave.find(*k); it != porChave.end()) return it->second;
    }
    return padrao;
}

const std::string& AudioDefs::musicaDoDistrito(const std::string& distrito) const {
    if (auto it = musicaDistritos.find(distrito); it != musicaDistritos.end()) return it->second;
    return musicaPadrao;
}

const std::string& AudioDefs::somDoAcerto(const std::string& arma, const std::string& golpe) const {
    if (auto it = acertoArma.porChave.find(arma); !arma.empty() && it != acertoArma.porChave.end()) return it->second;
    return acertoGolpe.pick(golpe);
}

bool AudioDefs::loadFromJson(const Json& j, std::string* err) {
    if (!j.is_object()) {
        if (err) *err = "audio.json: raiz não é um objeto";
        return false;
    }
    *this = AudioDefs{};
    transicaoMusica = std::max(0.0f, readOr(j, "transicao_musica", transicaoMusica));
    distanciaMaxima = std::max(1.0f, readOr(j, "distancia_maxima", distanciaMaxima));
    musicaMenu = readOr<std::string>(j, "musica_menu", "");
    musicaPadrao = readOr<std::string>(j, "musica_padrao", "");

    const Json& mus = sub(j, "musica");
    for (auto it = mus.begin(); it != mus.end(); ++it) {
        if (!it.value().is_object()) continue;
        MusicDef m;
        m.arquivo = readOr<std::string>(it.value(), "arquivo", "");
        m.volume = vol01(readOr(it.value(), "volume", 1.0f));
        if (!m.arquivo.empty()) musicas[it.key()] = m;
    }
    musicaDistritos = readChoice(sub(j, "musica_distritos"), nullptr).porChave;

    for (const Json& a : sub(j, "ambiente").is_array() ? sub(j, "ambiente") : Json::array()) {
        AmbientDef d;
        d.id = readOr<std::string>(a, "id", "");
        d.arquivo = readOr<std::string>(a, "arquivo", "");
        d.volume = vol01(readOr(a, "volume", 1.0f));
        d.distritos = readOr(a, "distritos", std::vector<std::string>{});
        if (!d.arquivo.empty()) ambiente.push_back(std::move(d));
    }

    const Json& efs = sub(j, "efeitos");
    for (auto it = efs.begin(); it != efs.end(); ++it) {
        if (!it.value().is_object()) continue;
        SfxDef s;
        s.arquivos = readOr(it.value(), "arquivos", std::vector<std::string>{});
        s.volume = vol01(readOr(it.value(), "volume", 1.0f));
        s.variacaoTom = std::clamp(readOr(it.value(), "variacao_tom", 0.0f), 0.0f, 0.5f);
        if (!s.arquivos.empty()) efeitos[it.key()] = std::move(s);
    }

    passos = readChoice(sub(j, "passos"), nullptr);
    acertoArma = readChoice(sub(j, "acertos"), "armas");
    acertoGolpe = readChoice(sub(j, "acertos"), "golpes");
    golpeNoAr = readChoice(sub(j, "golpe_no_ar"), "armas");
    morte = readChoice(sub(j, "morte"), "racas");
    equipar = readChoice(sub(j, "equipar"), "armas");
    return true;
}

bool AudioDefs::loadFromFile(const std::string& path, std::string* err) {
    Json j;
    if (!loadJsonFile(path, j, err)) return false;
    return loadFromJson(j, err);
}

} // namespace warlock
