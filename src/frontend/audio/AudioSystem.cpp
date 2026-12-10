#include "audio/AudioSystem.hpp"

#include <algorithm>
#include <cmath>

#include "raymath.h"

namespace warlock::fe {
namespace {
constexpr int kAliases = 3;  // até 4 tocando juntos por variante

std::string join(const std::string& dir, const std::string& rel) { return dir + "/audio/" + rel; }

float approach(float v, float alvo, float passo) {
    if (v < alvo) return std::min(alvo, v + passo);
    return std::max(alvo, v - passo);
}
} // namespace

void AudioSystem::load(const AudioDefs& defs, const std::string& assetsDir) {
    unload();
    defs_ = defs;
    if (!IsAudioDeviceReady()) {
        TraceLog(LOG_WARNING, "[audio] sem dispositivo de áudio: jogo segue em silêncio");
        return;
    }
    int falhas = 0;
    for (const auto& [id, m] : defs_.musicas) {
        const std::string path = join(assetsDir, m.arquivo);
        Track t;
        if (FileExists(path.c_str())) t.music = LoadMusicStream(path.c_str());
        t.loaded = IsMusicValid(t.music);
        t.base = m.volume;
        if (!t.loaded) ++falhas;
        musicas_[id] = t;
    }
    for (const AmbientDef& a : defs_.ambiente) {
        const std::string path = join(assetsDir, a.arquivo);
        Track t;
        if (FileExists(path.c_str())) t.music = LoadMusicStream(path.c_str());
        t.loaded = IsMusicValid(t.music);
        t.base = a.volume;
        if (!t.loaded) ++falhas;
        ambiente_.push_back(t);
    }
    for (const auto& [id, d] : defs_.efeitos) {
        Sfx s;
        s.volume = d.volume;
        s.variacaoTom = d.variacaoTom;
        for (const std::string& rel : d.arquivos) {
            const std::string path = join(assetsDir, rel);
            if (!FileExists(path.c_str())) {
                ++falhas;
                continue;
            }
            Sound snd = LoadSound(path.c_str());
            if (!IsSoundValid(snd)) {
                ++falhas;
                continue;
            }
            s.variantes.push_back(snd);
            std::vector<Sound> al;
            for (int i = 0; i < kAliases; ++i) al.push_back(LoadSoundAlias(snd));
            s.aliases.push_back(std::move(al));
            s.proximo.push_back(0);
        }
        if (!s.variantes.empty()) efeitos_[id] = std::move(s);
    }
    if (falhas > 0) TraceLog(LOG_WARNING, "[audio] %d arquivo(s) de som não abriram", falhas);
    ready_ = true;
}

void AudioSystem::unload() {
    for (auto& [id, t] : musicas_) {
        if (t.loaded) UnloadMusicStream(t.music);
    }
    for (Track& t : ambiente_) {
        if (t.loaded) UnloadMusicStream(t.music);
    }
    for (auto& [id, s] : efeitos_) {
        for (auto& al : s.aliases) {
            for (Sound& a : al) UnloadSoundAlias(a);
        }
        for (Sound& v : s.variantes) UnloadSound(v);
    }
    musicas_.clear();
    ambiente_.clear();
    efeitos_.clear();
    loopId_.clear();
    musicaAlvo_.clear();
    ready_ = false;
}

void AudioSystem::playMusic(const std::string& id) { musicaAlvo_ = id; }

void AudioSystem::setAmbience(const std::string& distrito, bool ligado) {
    distrito_ = distrito;
    ambienteLigado_ = ligado;
}

void AudioSystem::updateStream(Track& t, float volume) {
    if (!t.loaded) return;
    const bool tocando = IsMusicStreamPlaying(t.music);
    if (t.fade <= 0.001f) {
        if (tocando) StopMusicStream(t.music);  // volta do começo na próxima vez
        return;
    }
    if (!tocando) PlayMusicStream(t.music);
    SetMusicVolume(t.music, t.base * t.fade * volume);
    UpdateMusicStream(t.music);
}

void AudioSystem::update(float dt) {
    if (!ready_) return;
    // Crossfade: a trilha alvo sobe enquanto as outras descem.
    const float passo = defs_.transicaoMusica > 0.0f ? dt / defs_.transicaoMusica : 1.0f;
    for (auto& [id, t] : musicas_) {
        t.fade = approach(t.fade, id == musicaAlvo_ ? 1.0f : 0.0f, passo);
        updateStream(t, vol_.musica);
    }
    for (size_t i = 0; i < ambiente_.size(); ++i) {
        const bool ativo = ambienteLigado_ && defs_.ambiente[i].tocaEm(distrito_);
        ambiente_[i].fade = approach(ambiente_[i].fade, ativo ? 1.0f : 0.0f, dt / 1.5f);
        updateStream(ambiente_[i], vol_.ambiente);
    }
}

void AudioSystem::setListener(Vector3 pos, Vector3 frente) {
    ouvinte_ = pos;
    frente_ = frente;
}

void AudioSystem::playSfx(Sfx& s, float volume, float pan) {
    if (s.variantes.empty() || volume <= 0.001f) return;
    // Sorteia uma variante, evitando repetir a última.
    int i = 0;
    const int n = static_cast<int>(s.variantes.size());
    if (n > 1) {
        std::uniform_int_distribution<int> d(0, n - 2);
        i = d(rng_);
        if (i >= s.ultimo && s.ultimo >= 0) ++i;
    }
    s.ultimo = i;
    // Original livre? Toca nele; senão, numa das cópias (som sobreposto).
    Sound snd = s.variantes[static_cast<size_t>(i)];
    if (IsSoundPlaying(snd)) {
        int& k = s.proximo[static_cast<size_t>(i)];
        snd = s.aliases[static_cast<size_t>(i)][static_cast<size_t>(k)];
        k = (k + 1) % kAliases;
    }
    float tom = 1.0f;
    if (s.variacaoTom > 0.0f) {
        std::uniform_real_distribution<float> d(-s.variacaoTom, s.variacaoTom);
        tom += d(rng_);
    }
    SetSoundVolume(snd, std::clamp(volume, 0.0f, 1.0f));
    SetSoundPitch(snd, tom);
    SetSoundPan(snd, std::clamp(pan, 0.0f, 1.0f));
    PlaySound(snd);
}

void AudioSystem::play(const std::string& id, float ganho) {
    if (!ready_ || id.empty()) return;
    auto it = efeitos_.find(id);
    if (it == efeitos_.end()) return;
    playSfx(it->second, it->second.volume * ganho * vol_.efeitos, 0.5f);
}

void AudioSystem::setLoop(const std::string& id, float ganho, float tom) {
    if (!ready_) return;
    if (id != loopId_) {
        auto antigo = efeitos_.find(loopId_);
        if (antigo != efeitos_.end() && !antigo->second.variantes.empty()) StopSound(antigo->second.variantes[0]);
        loopId_ = id;
    }
    auto it = efeitos_.find(id);
    if (id.empty() || it == efeitos_.end() || it->second.variantes.empty()) return;
    Sound snd = it->second.variantes[0];
    SetSoundVolume(snd, it->second.volume * ganho * vol_.efeitos);
    SetSoundPitch(snd, std::clamp(tom, 0.3f, 3.0f));
    SetSoundPan(snd, 0.5f);
    if (!IsSoundPlaying(snd)) PlaySound(snd);
}

void AudioSystem::playAt(const std::string& id, Vector3 pos, float ganho) {
    if (!ready_ || id.empty()) return;
    auto it = efeitos_.find(id);
    if (it == efeitos_.end()) return;
    const Vector3 d = Vector3Subtract(pos, ouvinte_);
    const float dist = Vector3Length(d);
    const float maxd = defs_.distanciaMaxima;
    if (dist >= maxd) return;
    // Atenuação suave: cheio até 3 m, some no limite.
    const float k = std::clamp((dist - 3.0f) / (maxd - 3.0f), 0.0f, 1.0f);
    const float atenua = (1.0f - k) * (1.0f - k);
    // Pan pelo lado do som em relação à frente da câmera (no plano XZ).
    // Na raylib, pan 1 = esquerda, 0 = direita.
    float pan = 0.5f;
    if (dist > 0.5f) {
        const Vector3 direita = Vector3Normalize(Vector3CrossProduct(frente_, Vector3{0, 1, 0}));
        const float lado = Vector3DotProduct(Vector3Scale(d, 1.0f / dist), direita);  // +1 = direita
        pan = 0.5f - 0.35f * lado;
    }
    playSfx(it->second, it->second.volume * ganho * vol_.efeitos * atenua, pan);
}

} // namespace warlock::fe
