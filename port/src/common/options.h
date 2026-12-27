#pragma once
#include <atomic>
#include <cstdint>
#include <map>
#include <string>
#include <vector>

#include "app/app.h"

// the port's own settings, in the settings file beside the host's (app::Settings)
namespace uc {

struct Options {
    std::string monitor;       // device name, \\.\DISPLAY2; empty the primary
    uint32_t language = 0;     // language::Setting, read at the start
    uint32_t aspect = 0;       // Aspect
    uint32_t fov = 0;          // horizontal degrees on a 4:3 picture, 0 the game's own
    uint32_t msaa = 0;         // samples a pixel, 0 off
    uint32_t brightness = 100; // %, 100 the game's own
    uint32_t colour_blind = 0; // 0 off, 1 protanopia, 2 deuteranopia, 3 tritanopia
    bool fps_counter = false;
    bool skip_intros = false;
    uint32_t menu_animations = 0;  // 0 the game's own, 1 fast, 2 none
    float mouse_sensitivity = 1.0f;
    bool invert_mouse = false;
    bool double_tap_dodge = true;
    bool vibration = true;
    std::map<std::string, std::string> keys;  // action id to key names, absent is the default
};
enum AspectSetting : uint32_t { kAspectAuto, kAspect4x3, kAspect16x9, kAspect21x9, kAspectCount };
Options& Opt();

bool FrameColour(float m[9]);  // colour_blind.cpp: the shown frame's 3x3 matrix, false for none

// monitor.cpp
struct Display {
    std::string device;
    std::string name;  // MSI MAG274QRF-QD (1)
    app::Mode mode;
    bool primary;
};
std::vector<Display> Displays();
std::vector<app::Mode> Resolutions();     // the chosen monitor's sizes, largest first
void MoveToMonitor(void* window);         // window thread: the game window onto the chosen monitor
inline std::atomic<uint32_t> g_moves{0};  // moves so far

float Aspect();  // any thread: the shape the picture is drawn for, from 4:3 up
inline bool Wide() { return Aspect() > 1.34f; }

void DrawUi(double fps);  // overlay.cpp
inline std::atomic<uint64_t> g_reference_ms{0};  // the brightness row was last in focus, GetTickCount64

}  // namespace uc
