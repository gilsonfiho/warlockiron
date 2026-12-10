#pragma once

#include <cstdint>
#include <string>

namespace warlock {

// Regras do nome do personagem (tela de criação). Puro, sem raylib.
constexpr size_t kNomeMinLetras = 2;
constexpr size_t kNomeMaxLetras = 16;
inline const char* kNomePadrao = "Viajante";

enum class NameError { Nenhum, Vazio, Curto, Longo, CaractereInvalido };

struct NameCheck {
    bool ok = false;
    NameError erro = NameError::Vazio;
    std::string mensagem;  // pronta para a UI, em português
};

// Letras (inclusive acentuadas do Latin-1, que a fonte da UI desenha),
// dígitos, espaço, hífen, apóstrofo e ponto.
bool isNameCodepointAllowed(uint32_t cp);

// Tira espaços das pontas e junta espaços repetidos.
std::string normalizeName(const std::string& nome);

// Valida o nome já normalizado.
NameCheck validateName(const std::string& nome);

// Tenta acrescentar uma letra digitada respeitando as regras e o limite.
bool appendNameCodepoint(std::string& nome, uint32_t cp);

} // namespace warlock
