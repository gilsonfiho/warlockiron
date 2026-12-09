#!/usr/bin/env bash
# Instala dependências de build no Ubuntu/Debian.
set -euo pipefail
sudo apt-get update
sudo apt-get install -y git gh cmake ninja-build g++ blender \
  libx11-dev libxrandr-dev libxinerama-dev libxcursor-dev libxi-dev \
  libgl1-mesa-dev libasound2-dev
