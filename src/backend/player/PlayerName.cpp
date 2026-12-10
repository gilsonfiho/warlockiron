#include "player/PlayerName.hpp"

#include "core/Utf8.hpp"

namespace warlock {

bool isNameCodepointAllowed(uint32_t cp) {
    if ((cp >= 'a' && cp <= 'z') || (cp >= 'A' && cp <= 'Z') || (cp >= '0' && cp <= '9')) return true;
    if (cp == ' ' || cp == '-' || cp == '\'' || cp == '.') return true;
    // Latin-1: À..ÿ, exceto × e ÷.
    return cp >= 0xC0 && cp <= 0xFF && cp != 0xD7 && cp != 0xF7;
}

std::string normalizeName(const std::string& nome) {
    std::string out;
    bool espaco = false;
    for (char c : nome) {
        if (c == ' ' || c == '\t' || c == '\n' || c == '\r') {
            espaco = !out.empty();
            continue;
        }
        if (espaco) out += ' ';
        espaco = false;
        out += c;
    }
    return out;
}

NameCheck validateName(const std::string& nome) {
    NameCheck r;
    const size_t letras = utf8Length(nome);
    if (letras == 0) {
        r.erro = NameError::Vazio;
        r.mensagem = "Digite um nome.";
        return r;
    }
    for (uint32_t cp : utf8Decode(nome)) {
        if (!isNameCodepointAllowed(cp)) {
            r.erro = NameError::CaractereInvalido;
            r.mensagem = "Use só letras, números, espaço, hífen ou apóstrofo.";
            return r;
        }
    }
    if (letras < kNomeMinLetras) {
        r.erro = NameError::Curto;
        r.mensagem = "O nome precisa de pelo menos " + std::to_string(kNomeMinLetras) + " letras.";
        return r;
    }
    if (letras > kNomeMaxLetras) {
        r.erro = NameError::Longo;
        r.mensagem = "O nome pode ter no máximo " + std::to_string(kNomeMaxLetras) + " letras.";
        return r;
    }
    r.ok = true;
    r.erro = NameError::Nenhum;
    return r;
}

bool appendNameCodepoint(std::string& nome, uint32_t cp) {
    if (!isNameCodepointAllowed(cp)) return false;
    if (utf8Length(nome) >= kNomeMaxLetras) return false;
    if (cp == ' ' && (nome.empty() || nome.back() == ' ')) return false;
    nome += utf8Encode(cp);
    return true;
}

} // namespace warlock
