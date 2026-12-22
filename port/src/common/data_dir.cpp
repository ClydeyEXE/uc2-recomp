// Where saves, settings, caches and logs go; the first match wins:
//   1. RECOMPLAUNCHER_DATA: under RecompLauncher a game writes only there.
//   2. portable.txt beside the exe: the folder "data" beside it, or the normal one when that can't be made.
//   3. sdk_dir.txt beside the exe, which only a source build has: beside the exe, as the test scripts expect.
//   4. %LOCALAPPDATA%\uc2-recomp.
// Up to v0.5 the saves were in UDATA and TDATA at the top of that folder, and before v0.5 in %LOCALAPPDATA%\xboxrecomp.
// A start with no saves of its own copies them to hdd\E, where the game now finds them, and leaves the old ones alone.
// Their settings were in ucc2_video.ini; a start with no settings.toml takes over what the player had changed there.
#define WIN32_LEAN_AND_MEAN
#define NOMINMAX
#include <windows.h>

#include <fstream>
#include <system_error>

#include "common/launch.h"
#include "core/log.h"

namespace uc {

namespace {

namespace fs = std::filesystem;

constexpr const wchar_t* kTitle = L"4d570021";
const char* g_why = "";
std::wstring g_failed;  // a folder that was asked for and couldn't be made

std::wstring Env(const wchar_t* name) {
    DWORD n = GetEnvironmentVariableW(name, nullptr, 0);
    std::wstring value(n, L'\0');
    if (n) value.resize(GetEnvironmentVariableW(name, value.data(), n));
    return value;
}

bool Writable(const fs::path& dir) {
    std::error_code ec;
    fs::create_directories(dir, ec);
    fs::path probe = dir / L"write_test.tmp";
    HANDLE f = CreateFileW(probe.c_str(), GENERIC_WRITE, 0, nullptr, CREATE_ALWAYS, FILE_FLAG_DELETE_ON_CLOSE, nullptr);
    if (f == INVALID_HANDLE_VALUE) return false;
    CloseHandle(f);
    return true;
}

enum class Kind { Launcher, Portable, Source, Normal };
Kind g_kind = Kind::Normal;

fs::path Local(const wchar_t* name) {
    std::wstring local = Env(L"LOCALAPPDATA");
    return local.empty() ? fs::path() : fs::path(local) / name;
}

fs::path Choose() {
    std::error_code ec;
    fs::path exe = app::ExeDir();
    struct Try {
        fs::path dir;
        Kind kind;
        const char* why;
    } tries[] = {
        {Env(L"RECOMPLAUNCHER_DATA"), Kind::Launcher, "RecompLauncher's"},
        {fs::exists(exe / L"portable.txt", ec) ? exe / L"data" : fs::path(), Kind::Portable, "portable.txt is beside the exe"},
        {fs::exists(exe / L"sdk_dir.txt", ec) ? exe : fs::path(), Kind::Source, "a source build"},
        {Local(L"uc2-recomp"), Kind::Normal, "the normal one"},
    };
    for (Try& t : tries) {
        if (t.dir.empty()) continue;
        if (Writable(t.dir)) {
            g_kind = t.kind;
            g_why = t.why;
            return t.dir.make_preferred();
        }
        g_failed = t.dir.wstring();
    }
    g_why = "nothing else could be written to";
    return exe;
}

// a folder tree or file, through a name of its own that is renamed when whole: a start ended halfway tries again
bool CopyWhole(const fs::path& from, const fs::path& to) {
    std::error_code ec;
    fs::path part = to;
    part += L".partial";
    fs::remove_all(part, ec);
    fs::create_directories(to.parent_path(), ec);
    fs::copy(from, part, fs::copy_options::recursive, ec);
    if (!ec) fs::rename(part, to, ec);
    if (ec) LOGE("data: copying %ls failed: %s", from.c_str(), ec.message().c_str());
    return !ec;
}

// What an older version's settings say, for a new settings file. Resolution and aspect are left out: that was the size
// the game drew at, for a window of its own, and the picture now follows the screen.
std::string OldSettings(const fs::path& ini) {
    auto read = [&](const wchar_t* section, const wchar_t* key, int none) {
        return int(GetPrivateProfileIntW(section, key, none, ini.c_str()));
    };
    std::string text;
    // off was the default then, and any other number was the most the monitor could show
    if (int limit = read(L"video", L"fps_limit", 0); limit > 0) {
        bool kept = limit == 30 || limit == 60 || limit == 120 || limit == 144 || limit == 240;
        text += "fps_cap = " + std::to_string(kept ? uint32_t(limit) : app::kFpsCapRefresh) + "\n";
    }
    if (read(L"video", L"vsync", 0)) text += "vsync = true\n";
    if (int level = read(L"video", L"anisotropy", 1); level == 2 || level == 4 || level == 8 || level == 16)
        text += "anisotropic_filtering = " + std::to_string(level) + "\n";
    if (read(L"video", L"fps_counter", 0)) text += "fps_counter = true\n";
    if (read(L"game", L"skip_boot_waits", 0)) text += "skip_intros = true\n";
    return text;
}

}  // namespace

fs::path DataDir() {
    static const fs::path dir = Choose();
    return dir;
}

void ImportSaves() {
    fs::path dir = DataDir();
    if (!g_failed.empty()) LOGE("data: %ls can't be written to", g_failed.c_str());
    LOGR("Data folder: %ls (%s)", dir.c_str(), g_why);
    std::error_code ec;
    fs::path saves = dir / L"hdd" / L"E" / L"UDATA" / kTitle;
    if (g_kind == Kind::Source || fs::exists(saves, ec)) return;
    // the launcher moves saves itself: only what an older version left in its folder is taken over
    std::vector<fs::path> from{dir};
    if (g_kind == Kind::Portable) from.push_back(Local(L"uc2-recomp") / L"hdd" / L"E");
    if (g_kind == Kind::Portable) from.push_back(Local(L"uc2-recomp"));
    if (g_kind != Kind::Launcher) from.push_back(Local(L"xboxrecomp"));
    for (const fs::path& old : from) {
        if (!fs::exists(old / L"UDATA" / kTitle, ec)) continue;
        // the game's downloaded data first: the saves being there is what says the copy is done
        fs::path data = dir / L"hdd" / L"E" / L"TDATA" / kTitle;
        if (fs::exists(old / L"TDATA" / kTitle, ec) && !fs::exists(data, ec)) CopyWhole(old / L"TDATA" / kTitle, data);
        if (CopyWhole(old / L"UDATA" / kTitle, saves)) LOGR("Saves copied from %ls", old.c_str());
        return;
    }
}

void ImportSettings() {
    std::error_code ec;
    DataDir();
    fs::path to = DataDir() / app::kGame.settings, from = Local(L"uc2-recomp") / app::kGame.settings;
    if (g_kind == Kind::Source || fs::exists(to, ec)) return;
    if (g_kind == Kind::Portable && fs::exists(from, ec)) {
        CopyWhole(from, to);
        return;
    }
    std::vector<fs::path> old{DataDir()};
    if (g_kind == Kind::Portable) old.push_back(Local(L"uc2-recomp"));
    if (g_kind != Kind::Launcher) old.push_back(Local(L"xboxrecomp"));
    for (const fs::path& dir : old) {
        fs::path ini = dir / L"ucc2_video.ini";
        if (!fs::exists(ini, ec)) continue;
        std::string text = OldSettings(ini);
        if (!text.empty()) std::ofstream(to, std::ios::binary) << text;
        return;
    }
}

}  // namespace uc
