// The monitor the game window opens on, and the sizes it has.
// Adapted from BLACK-XBERecomp's src/common/monitor.cpp, copyright (c) 2026 TGP482, MIT License (port/THIRD_PARTY.txt)
#define WIN32_LEAN_AND_MEAN
#define NOMINMAX
#include <windows.h>

#include <algorithm>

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
        DISPLAY_DEVICEW dd{};
        dd.cb = sizeof(dd);
        if (EnumDisplayDevicesW(mi.szDevice, 0, &dd, 0)) d.name = dd.DeviceString;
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
