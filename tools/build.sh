#!/usr/bin/env bash
# Compila o WarlockIron no Linux (Release), roda os testes e opcionalmente gera o zip.
# Uso: tools/build.sh [--package]
set -euo pipefail
cd "$(dirname "$0")/.."
cmake --preset linux
cmake --build build/linux --parallel
ctest --test-dir build/linux --output-on-failure
if [[ "${1:-}" == "--package" ]]; then
  (cd build/linux && cpack)
fi
echo "Executável: build/linux/warlockiron"
