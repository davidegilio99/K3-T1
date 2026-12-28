#!/bin/sh
# Ricompila il motore di K3 per l'app. Serve zig: `pip install ziglang`
cd "$(dirname "$0")" && node ../strumenti/parole.mjs && cp moto.h prova_corpo/moto.h && python3 -m ziglang c++ -target wasm32-wasi -mexec-model=reactor -O3 -std=c++17 -fno-exceptions -fno-rtti -fvisibility=hidden -Wl,--strip-all -Wl,--export-dynamic k3.cpp -o ../public/k3.wasm
