# Credits and licenses

## Credits
- **[XboxXBE-Recomp](https://github.com/TGP482/XboxXBE-Recomp)** by TGP482: the toolkit this port is built on. It
  translates the game's code and supplies the runtime. Our changes to it are in
  [`patches/xboxxbe-recomp-uc2.patch`](../patches/xboxxbe-recomp-uc2.patch).
- **BLACK-XBERecomp**, also by TGP482: the mouse and keyboard input, monitor and color blind code is adapted from it.
- **[SDL](https://github.com/libsdl-org/SDL)** (controllers), **[Dear ImGui](https://github.com/ocornut/imgui)** and
  **[toml++](https://github.com/marzer/tomlplusplus)**: the libraries built into the program.
  [Zydis](https://github.com/zyantific/zydis) reads the game's code when it is translated.
- **[xboxrecomp](https://github.com/sp00nznet/xboxrecomp)** by sp00nz: the toolkit behind every version up to v0.5.
  That port is still in the repository for reference (see [OLD-PORT.md](OLD-PORT.md)), but none of it is in the program
  you download.
- **Epic Games**, who made Unreal Championship 2, and **Midway**, who published it.

## Licenses
The code in this repository is MIT licensed (see [LICENSE](../LICENSE)), with these exceptions:
- XboxXBE-Recomp and BLACK-XBERecomp are MIT licensed, copyright TGP482 (see
  [port/THIRD_PARTY.txt](../port/THIRD_PARTY.txt)), and so are our changes to them.
- The `patches/xboxrecomp-*.patch` files, for the old port, fall under xboxrecomp's licenses: the hunks for its
  `src/apu/` files change xemu code and are LGPL-2.1-or-later, the rest MIT.
- `tools/xboxkrnl.exe.def` is CC0-1.0, © 2017 Stefan Schmidt.

The licenses of the libraries are in the download's `licenses` folder. Unreal Championship 2 and Unreal are trademarks
of Epic Games; Xbox is a trademark of Microsoft.
