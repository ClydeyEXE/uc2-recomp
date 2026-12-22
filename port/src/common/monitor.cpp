// The monitor the game window opens on, and the sizes it has.
// Adapted from BLACK-XBERecomp's src/common/monitor.cpp, copyright (c) 2026 TGP482, MIT License (port/THIRD_PARTY.txt)
#define WIN32_LEAN_AND_MEAN
#define NOMINMAX
#include <windows.h>

#include <algorithm>
#include <cctype>
#include <cstring>

#include "common/options.h"

namespace uc {

namespace {

std::string Chosen() {
    std::lock_guard lock(app::UiLock());
    return Opt().monitor;
}

// the primary for empty or one not connected
HMONITOR Handle(const std::string& device) {
    struct Find {
        std::wstring device;
        HMONITOR found;
    } find{std::wstring(device.begin(), device.end()), nullptr};
    auto match = [](HMONITOR mon, HDC, LPRECT, LPARAM p) -> BOOL {
        auto* f = reinterpret_cast<Find*>(p);
        MONITORINFOEXW mi{};
        mi.cbSize = sizeof(mi);
        if (GetMonitorInfoW(mon, &mi) && f->device == mi.szDevice) f->found = mon;
        return !f->found;
    };
    if (!device.empty()) EnumDisplayMonitors(nullptr, nullptr, match, LPARAM(&find));
    return find.found ? find.found : MonitorFromPoint(POINT{0, 0}, MONITOR_DEFAULTTOPRIMARY);
}

// the host restores a fullscreen mode only on the window's monitor, so the one left behind is restored here
void RestoreDesktop(HMONITOR mon) {
    MONITORINFOEXW mi{};
    mi.cbSize = sizeof(mi);
    DEVMODEW now{}, desktop{};
    now.dmSize = desktop.dmSize = sizeof(DEVMODEW);
    if (!GetMonitorInfoW(mon, &mi) || !EnumDisplaySettingsW(mi.szDevice, ENUM_CURRENT_SETTINGS, &now) ||
        !EnumDisplaySettingsW(mi.szDevice, ENUM_REGISTRY_SETTINGS, &desktop))
        return;
    if (now.dmPelsWidth != desktop.dmPelsWidth || now.dmPelsHeight != desktop.dmPelsHeight)
        ChangeDisplaySettingsExW(mi.szDevice, nullptr, nullptr, 0, nullptr);
}

// "MSI MAG274QRF-QD (1)": the maker and model the monitor reports, and Windows' number for it
std::string DisplayName(const std::string& device) {
    std::wstring want(device.begin(), device.end());
    std::string name;
    UINT32 paths = 0, modes = 0;
    std::vector<DISPLAYCONFIG_PATH_INFO> path;
    std::vector<DISPLAYCONFIG_MODE_INFO> mode;
    LONG result = ERROR_INSUFFICIENT_BUFFER;
    for (int tries = 0; tries < 3 && result == ERROR_INSUFFICIENT_BUFFER; tries++) {  // it can change in between
        if (GetDisplayConfigBufferSizes(QDC_ONLY_ACTIVE_PATHS, &paths, &modes) != ERROR_SUCCESS) break;
        path.resize(paths), mode.resize(modes);
        result = QueryDisplayConfig(QDC_ONLY_ACTIVE_PATHS, &paths, path.data(), &modes, mode.data(), nullptr);
    }
    for (UINT32 i = 0; result == ERROR_SUCCESS && i < paths; i++) {
        DISPLAYCONFIG_SOURCE_DEVICE_NAME source{};
        source.header = {DISPLAYCONFIG_DEVICE_INFO_GET_SOURCE_NAME, sizeof(source), path[i].sourceInfo.adapterId,
                         path[i].sourceInfo.id};
        if (DisplayConfigGetDeviceInfo(&source.header) != ERROR_SUCCESS || want != source.viewGdiDeviceName) continue;
        DISPLAYCONFIG_TARGET_DEVICE_NAME target{};
        target.header = {DISPLAYCONFIG_DEVICE_INFO_GET_TARGET_NAME, sizeof(target), path[i].targetInfo.adapterId,
                         path[i].targetInfo.id};
        if (DisplayConfigGetDeviceInfo(&target.header) != ERROR_SUCCESS) continue;
        for (const wchar_t* c = target.monitorFriendlyDeviceName; *c; c++)
            if (*c < 128) name += char(std::toupper(int(*c)));  // the menu's font has capitals only
        if (name.empty() || !target.flags.edidIdsValid) break;
        // three letters of 5 bits, the bytes swapped
        UINT16 id = UINT16(target.edidManufactureId << 8 | target.edidManufactureId >> 8);
        char pnp[4] = {char('@' + (id >> 10 & 31)), char('@' + (id >> 5 & 31)), char('@' + (id & 31)), 0};
        constexpr const char* kMakers[][2] = {{"MSI", "MSI"}, {"DEL", "DELL"}, {"SAM", "SAMSUNG"}, {"GSM", "LG"},
                                              {"AUS", "ASUS"}, {"ACI", "ASUS"}, {"ACR", "ACER"}, {"AOC", "AOC"},
                                              {"BNQ", "BENQ"}, {"GBT", "GIGABYTE"}, {"HWP", "HP"}, {"HPN", "HP"},
                                              {"LEN", "LENOVO"}, {"PHL", "PHILIPS"}, {"VSC", "VIEWSONIC"},
                                              {"IVM", "IIYAMA"}, {"SNY", "SONY"}};
        for (auto& [code, maker] : kMakers)
            if (!std::strcmp(code, pnp) && !name.starts_with(maker)) name = std::string(maker) + " " + name;
        break;
    }
    if (name.empty()) name = "MONITOR";
    size_t digits = device.find_last_not_of("0123456789") + 1;
    return name + " (" + device.substr(digits) + ")";
}

}  // namespace

std::vector<Display> Displays() {
    std::vector<Display> out;
    auto add = [](HMONITOR mon, HDC, LPRECT, LPARAM list) -> BOOL {
        MONITORINFOEXW mi{};
        mi.cbSize = sizeof(mi);
        DEVMODEW dm{};
        dm.dmSize = sizeof(dm);
        if (!GetMonitorInfoW(mon, &mi)) return TRUE;
        if ((!EnumDisplaySettingsW(mi.szDevice, ENUM_REGISTRY_SETTINGS, &dm) || !dm.dmPelsWidth) &&
            !EnumDisplaySettingsW(mi.szDevice, ENUM_CURRENT_SETTINGS, &dm))
            return TRUE;
        Display d;
        for (const wchar_t* c = mi.szDevice; *c; c++) d.device += char(*c);
        d.name = DisplayName(d.device);
        d.mode = {dm.dmPelsWidth, dm.dmPelsHeight};
        d.primary = mi.dwFlags & MONITORINFOF_PRIMARY;
        reinterpret_cast<std::vector<Display>*>(list)->push_back(std::move(d));
        return TRUE;
    };
    EnumDisplayMonitors(nullptr, nullptr, add, LPARAM(&out));
    std::sort(out.begin(), out.end(), [](const Display& a, const Display& b) { return a.device < b.device; });
    return out;
}

std::vector<app::Mode> Resolutions() {
    MONITORINFOEXW mi{};
    mi.cbSize = sizeof(mi);
    std::vector<app::Mode> out;
    if (!GetMonitorInfoW(Handle(Chosen()), &mi)) return out;
    DEVMODEW dm{};
    dm.dmSize = sizeof(dm);
    for (DWORD i = 0; EnumDisplaySettingsW(mi.szDevice, i, &dm); i++) {
        app::Mode m{dm.dmPelsWidth, dm.dmPelsHeight};
        if (m.height < 480 || m.width < m.height) continue;
        if (std::none_of(out.begin(), out.end(), [&](app::Mode o) { return o.width == m.width && o.height == m.height; }))
            out.push_back(m);
    }
    std::sort(out.begin(), out.end(),
              [](app::Mode a, app::Mode b) { return a.width != b.width ? a.width > b.width : a.height > b.height; });
    return out;
}

void MoveToMonitor(void* window) {
    HWND hwnd = static_cast<HWND>(window);
    HMONITOR target = Handle(Chosen()), current = MonitorFromWindow(hwnd, MONITOR_DEFAULTTOPRIMARY);
    if (target == current) return;
    RestoreDesktop(current);  // first: it can shift the target's rectangle
    MONITORINFO mi{sizeof(mi)};
    if (!GetMonitorInfoW(target, &mi)) return;
    const RECT& m = mi.rcMonitor;
    SetWindowPos(hwnd, nullptr, m.left, m.top, m.right - m.left, m.bottom - m.top, SWP_NOZORDER | SWP_NOACTIVATE);
    g_moves++;
}

float Aspect() {
    constexpr float kShapes[] = {0, 4.0f / 3, 16.0f / 9, 64.0f / 27};
    uint32_t setting = Opt().aspect;
    if (setting && setting < kAspectCount) return kShapes[setting];
    // the output's own; the lookup runs again only when the size or the monitor changed
    static std::atomic<uint64_t> key{~0ull};
    static std::atomic<float> aspect{4.0f / 3};
    const app::Settings& s = app::Get();
    uint64_t now = uint64_t(s.width) << 32 | s.height | uint64_t(g_moves & 0xFFFF) << 48 | uint64_t(g_moves & 1) << 31;
    if (key.exchange(now) != now) {
        app::Mode m = app::Output();
        aspect = std::clamp(float(m.width) / float(std::max(m.height, 1u)), 4.0f / 3, 3.6f);
    }
    return aspect;
}

}  // namespace uc
