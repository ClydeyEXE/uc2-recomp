# Toolchain for the port, sourced by build.sh. UC2_TOOLCHAIN: a folder with llvm/ and deps/ (the SDK's fetched sources).
PORT=$(cd "$(dirname "${BASH_SOURCE[0]}")" && pwd)
MAIN=$(cd "$(git -C "$PORT" rev-parse --git-common-dir)/.." && pwd)
TC=${UC2_TOOLCHAIN:-$MAIN/build/ab-hle}
export PATH="$TC/llvm/bin:$PATH"
