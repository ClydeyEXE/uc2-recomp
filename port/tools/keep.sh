#!/usr/bin/env bash
# keep.sh: copies this build (no game data, no settings) to build/switch/good in the main checkout
S="$(cd "$(dirname "$0")/../out/build/release" && pwd)"; G=/c/Users/Adam/Desktop/ucc2-recomp/build/switch/good; mkdir -p "$G"
cp -p "$S"/{ucc2_recomp.exe,ucc2_recomp.dll,ucc2_recomp.pdb,dxcompiler.dll,dxil.dll,sdk_dir.txt,xbe_symbols.exe} "$G"/
cp -p "$(dirname "$0")/../shaders.list" "$G"/
git -C "$(dirname "$0")" log --oneline -1 > "$G/COMMIT.txt"; cat "$G/COMMIT.txt"
