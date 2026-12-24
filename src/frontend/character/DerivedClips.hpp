#pragma once
// [#94] Clipes de golpe derivados: o esqueleto UAL só traz 4 golpes (espada, tiro, feitiço,
// soco). Cada receita em assets/data/animacoes.json monta um clipe novo a partir deles:
// trechos de clipes existentes (com curva de tempo), emendados ou repetidos, mais giros
// extras em ossos (tronco, braços, pernas) que dão ao golpe o seu próprio peso.
#include <string>
#include <vector>

#include "raylib.h"

namespace warlock::fe {

struct ClipSegment {
    std::string clip;
    float de = 0.0f;       // trecho do clipe de origem (0..1)
    float ate = 1.0f;
    float duracao = 0.3f;  // segundos que o trecho ocupa no clipe novo
    std::string curva = "linear";  // linear | entrada (começa lento) | saida (começa rápido)
};

struct BoneKick {
    std::vector<std::string> ossos;  // nomes alternativos (esqueletos diferentes)
    char eixo = 'x';
    float graus = 0.0f;
    float inicio = 0.0f, pico = 0.5f, fim = 1.0f;  // fases do clipe novo (0..1)
    int pulsos = 1;                                 // repete o pico (rajada)
};

struct ClipRecipe {
    std::string id;
    std::vector<ClipSegment> trechos;
    std::vector<BoneKick> giros;
};

std::vector<ClipRecipe> loadClipRecipes(const std::string& jsonPath);

// Acrescenta os clipes das receitas em `anims` (realocado com a mesma alocação da raylib).
// Receitas cujo clipe de origem não existe no modelo são ignoradas.
void appendDerivedClips(ModelAnimation*& anims, int& count, const Model& model,
                        const std::vector<ClipRecipe>& recipes);

}  // namespace warlock::fe
