#!/bin/bash
# Configures (first time) and builds the port. The log goes to port/out/build.log.
set -o pipefail
. "$(dirname "${BASH_SOURCE[0]}")/env.sh"; cd "$PORT"; mkdir -p out
W=$(cygpath -m "$TC/deps")
if [ ! -f out/build/release/build.ninja ]; then
  cmake --preset release -DCMAKE_EXPORT_COMPILE_COMMANDS=ON -DFETCHCONTENT_SOURCE_DIR_ZYDIS=$W/zydis -DFETCHCONTENT_SOURCE_DIR_TOMLPLUSPLUS=$W/tomlplusplus -DFETCHCONTENT_SOURCE_DIR_IMGUI=$W/imgui -DFETCHCONTENT_SOURCE_DIR_SDL3=$W/SDL3 -DFETCHCONTENT_SOURCE_DIR_VULKAN_HEADERS=$W/vulkan_headers -DFETCHCONTENT_SOURCE_DIR_DXC=$W/dxc </dev/null > out/configure.log 2>&1 || { tail -20 out/configure.log; exit 1; }
fi
[ -f out/live/pid ] && python -I tools/live.py stop  # a test run left open holds the exe
ninja -C out/build/release "$@" </dev/null > out/build.log 2>&1 || { grep -n "error\|FAILED" out/build.log | head -20; exit 1; }
tail -1 out/build.log
