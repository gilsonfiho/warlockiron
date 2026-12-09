# WarlockIron

RPG em terceira pessoa, no estilo MMORPG, numa metrópole cyberpunk onde convivem raças de fantasia (humanos, elfos, anões e orcs) e seres sintéticos (androides, robôs e IAs holográficas).

Nesta fase o jogo roda 100% local e offline. A simulação (backend) é separada da renderização (frontend) para virar um servidor multiplayer no futuro sem reescrever a lógica.

## Requisitos

- Windows 10/11 x64 com Visual Studio 2022 Build Tools (workload "Desenvolvimento para desktop com C++"), ou Linux x64 com g++ 11+
- CMake 3.20+ (Ninja no Linux)
- Git

`tools/setup-windows.ps1` e `tools/setup-linux.sh` instalam tudo. As bibliotecas (raylib 5.5, nlohmann/json, doctest) são baixadas pelo CMake na primeira configuração.

## Como compilar

Windows (PowerShell):

```powershell
powershell -ExecutionPolicy Bypass -File tools\build.ps1
```

Linux:

```bash
tools/build.sh
```

Ou manualmente:

```bash
cmake --preset windows          # ou: cmake --preset linux
cmake --build build/windows --config Release
ctest --test-dir build/windows -C Release
```

## Como rodar

O executável fica em `build/windows/Release/warlockiron.exe` (Linux: `build/linux/warlockiron`), com a pasta `assets/` copiada ao lado. Para distribuir, gere o zip com `tools\build.ps1 -Package`.

## Estrutura de pastas

```
src/
  backend/   simulação pura, sem raylib
  frontend/  raylib: janela, câmera, render, HUD, menus, input
  app/       main e loop do jogo
assets/
  data/      raças, facções, distritos, NPCs e diálogos (JSON)
  models/    modelos .glb exportados do Blender
  fonts/     fontes TTF
docs/        GDD, arquitetura e gitflow
tests/       testes do backend (doctest + CTest)
tools/       scripts de setup e build
```

## Documentação

- [docs/GDD.md](docs/GDD.md): documento de game design
- [docs/ARQUITETURA.md](docs/ARQUITETURA.md): arquitetura e fluxo de dados
- [docs/GITFLOW.md](docs/GITFLOW.md): fluxo de branches, commits e releases
