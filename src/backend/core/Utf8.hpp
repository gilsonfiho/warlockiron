#pragma once

#include <cstdint>
#include <string>
#include <vector>

namespace warlock {

// Utilidades mínimas de UTF-8 (texto digitado, nomes com acentos).
// Sequências inválidas viram U+FFFD na decodificação.
std::string utf8Encode(uint32_t codepoint);
std::vector<uint32_t> utf8Decode(const std::string& s);
// Número de letras (codepoints) do texto.
size_t utf8Length(const std::string& s);
// Remove a última letra (todos os bytes dela). Devolve false se estava vazio.
bool utf8PopBack(std::string& s);

} // namespace warlock
