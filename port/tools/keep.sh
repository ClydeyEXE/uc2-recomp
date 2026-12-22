#!/usr/bin/env bash
# keep.sh: copies this build (no game data) to build/switch/good in the main checkout
S="$(cd "$(dirname "$0")/../out/build/release" && pwd)"; G=/c/Users/Adam/Desktop/ucc2-recomp/build/switch/good; mkdir -p "$G"
cp -p "$S"/{Game.exe,Game.dll,Game.pdb,Game_built.txt,dxcompiler.dll,dxil.dll,settings.toml,sdk_dir.txt,xbe_symbols.exe,shaders.cache} "$G"/
git -C "$(dirname "$0")" log --oneline -1 > "$G/COMMIT.txt"; cat "$G/COMMIT.txt"
