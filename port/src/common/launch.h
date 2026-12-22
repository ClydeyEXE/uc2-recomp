#pragma once
#include <filesystem>

#include "app/app.h"

// what happens before the game runs: its data folder, and the player's disc
namespace uc {

std::filesystem::path DataDir();  // data_dir.cpp: saves, settings, caches and logs
void ImportSettings();            // those of older versions or, in portable mode, the normal ones, before the settings load
void ImportSaves();               // the saves of older versions, on the first start

// find_game.cpp: the disc this build is for, from --game, the last start, an assets folder or a file picker. 0 with
// it mounted, else the exit code; -1 when --check-game asked only for the check and it passed
int FindGame(app::GameFiles& game);

}  // namespace uc
