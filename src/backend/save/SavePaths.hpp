#pragma once

#include <string>

namespace warlock {

// Onde ficam o save e as opções do jogador:
//   Windows: %APPDATA%/WarlockIron
//   macOS:   ~/Library/Application Support/WarlockIron
//   Linux:   $XDG_DATA_HOME/warlockiron ou ~/.local/share/warlockiron
// Se a pasta do usuário não existir ou não puder ser criada, o jogo usa
// <pasta do executável>/saves (passada como `fallback`).
std::string userDataDir();  // "" se a variável de ambiente não existir

// Cria `preferida` (se preciso) e a devolve; se falhar, cria e devolve
// `fallback`. Caminhos em UTF-8.
std::string resolveDataDir(const std::string& preferida, const std::string& fallback);

bool ensureDirectory(const std::string& utf8Path);

inline std::string savePathIn(const std::string& dir) { return dir + "/save.json"; }
inline std::string configPathIn(const std::string& dir) { return dir + "/config.json"; }

} // namespace warlock
