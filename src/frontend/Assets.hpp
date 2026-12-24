#pragma once

#include <string>

#include "raylib.h"

namespace warlock::fe {

// Descobre a pasta assets/: ao lado do executável, no diretório atual ou,
// em desenvolvimento, na pasta do código-fonte.
std::string findAssetsDir(const char* sourceAssetsFallback);

// Carrega uma fonte TTF com todos os glifos latinos (acentos do português).
// Se o arquivo não existir, devolve a fonte padrão da raylib.
Font loadUiFont(const std::string& ttfPath, int baseSize);
// Libera a fonte e os atlas por tamanho criados pelo drawText.
void unloadUiFont(Font& font);

// Desenha texto UTF-8 com a fonte da UI.
void drawText(const Font& font, const char* text, float x, float y, float size, Color color);
Vector2 measureText(const Font& font, const char* text, float size);

} // namespace warlock::fe
