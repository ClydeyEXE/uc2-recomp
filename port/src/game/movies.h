#pragma once
namespace uc {
bool MoviePlaying();  // any thread: a full screen movie is on, a 4:3 picture
bool MenuShown();     // any thread: a menu or the title screen is up
}
