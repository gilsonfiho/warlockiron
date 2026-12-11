#!/usr/bin/env bash
# Compila o WarlockIron no macOS Apple Silicon (arm64, Release), roda os testes
# e opcionalmente gera o zip. Uso: tools/build-macos.sh [--package]
set -euo pipefail
cd "$(dirname "$0")/.."
cmake --preset macos
cmake --build build/macos --parallel
ctest --test-dir build/macos --output-on-failure
file build/macos/warlockiron
if [[ "${1:-}" == "--package" ]]; then
  (cd build/macos && cpack)
fi
echo "Executável: build/macos/warlockiron"
