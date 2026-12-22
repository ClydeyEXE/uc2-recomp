// The player's own disc: an image (.iso), read in place, or a folder extracted from one. The exe holds the code of one
// default.xbe and reads that file's data from the player's copy, so another game, another release or a changed file is
// turned away first: its title ID, each section's stored digest against the build's, then the contents against those.
#define WIN32_LEAN_AND_MEAN
#define NOMINMAX
#include <windows.h>
#include <commdlg.h>
#include <shellapi.h>

#include <cstdio>
#include <cstring>
#include <fstream>
#include <string>
#include <vector>

#include "common/launch.h"
#include "core/log.h"
#include "kernel/crypto.h"
#include "kernel/disc.h"

struct ucc2_xbe_section {
    const char* name;
    uint32_t raw_size;
    uint8_t digest[20];
};
#include "xbe_digests.h"  // tools/xbe_digests.cmake, from the default.xbe this build is made from

namespace uc {

namespace {

namespace fs = std::filesystem;

// recomplauncher.json names these
constexpr int kExitNoGame = 2, kExitWrongGame = 3;

enum class Check { Ok, Missing, NotXbe, NotUc2, OtherRelease, Modified };

bool g_check_only = false;  // --check-game: no windows, the answer on stdout and in the exit code

std::string Utf8(const std::wstring& s) {
    int n = WideCharToMultiByte(CP_UTF8, 0, s.data(), int(s.size()), nullptr, 0, nullptr, nullptr);
    std::string out(size_t(n), '\0');
    WideCharToMultiByte(CP_UTF8, 0, s.data(), int(s.size()), out.data(), n, nullptr, nullptr);
    return out;
}

std::wstring Wide(const std::string& s) {
    int n = MultiByteToWideChar(CP_UTF8, 0, s.data(), int(s.size()), nullptr, 0);
    std::wstring out(size_t(n), L'\0');
    MultiByteToWideChar(CP_UTF8, 0, s.data(), int(s.size()), out.data(), n);
    return out;
}

// RecompLauncher reads these lines; the exe is no console program, so straight to the handle it was given
void Say(const std::string& line) {
    HANDLE out = GetStdHandle(STD_OUTPUT_HANDLE);
    std::string text = line + "\n";
    DWORD n;
    if (out && out != INVALID_HANDLE_VALUE) WriteFile(out, text.data(), DWORD(text.size()), &n, nullptr);
}

uint32_t U32(const std::vector<uint8_t>& d, size_t at) {
    uint32_t v = 0;
    if (at + 4 <= d.size()) std::memcpy(&v, &d[at], 4);
    return v;
}

Check CheckXbe(const std::vector<uint8_t>& d, uint32_t& title, std::string& section) {
    if (d.size() < 0x178 || std::memcmp(d.data(), "XBEH", 4)) return Check::NotXbe;
    size_t base = U32(d, 0x104), cert = U32(d, 0x118) - base, count = U32(d, 0x11C), headers = U32(d, 0x120) - base;
    if (cert > d.size() - 12) return Check::NotXbe;
    title = U32(d, cert + 8);
    if (title != UCC2_XBE_TITLE_ID) return Check::NotUc2;
    if (count != UCC2_XBE_SECTIONS || headers > d.size() || count * 56 > d.size() - headers) return Check::OtherRelease;
    for (size_t i = 0; i < count; i++) {
        const ucc2_xbe_section& want = ucc2_xbe_sections[i];
        size_t h = headers + i * 56;
        if (U32(d, h + 16) == want.raw_size && !std::memcmp(&d[h + 36], want.digest, 20)) continue;
        section = want.name;
        return Check::OtherRelease;
    }
    for (size_t i = 0; i < count; i++) {
        size_t h = headers + i * 56, raw = U32(d, h + 12);
        uint32_t size = U32(d, h + 16);
        alignas(8) uint8_t ctx[128];
        uint8_t digest[20];
        section = ucc2_xbe_sections[i].name;
        if (raw > d.size() || size > d.size() - raw) return Check::Modified;
        crypto::ShaInit(ctx);
        crypto::ShaUpdate(ctx, reinterpret_cast<const uint8_t*>(&size), 4);
        crypto::ShaUpdate(ctx, d.data() + raw, size);
        crypto::ShaFinal(ctx, digest);
        if (std::memcmp(digest, ucc2_xbe_sections[i].digest, 20)) return Check::Modified;
    }
    section.clear();
    return Check::Ok;
}

struct Found {
    app::GameFiles files;
    std::unique_ptr<kernel::Disc> disc;
    fs::path path;  // the image or the folder
    uint32_t title = 0;
    std::string section;
};

Check Try(const std::wstring& name, Found& f) {
    std::error_code ec;
    f = {};
    f.path = fs::absolute(name, ec);
    if (ec || !fs::exists(f.path, ec)) return Check::Missing;
    // default.xbe itself, as the picker gives it: the game is its folder
    if (!fs::is_directory(f.path, ec) && !_wcsicmp(f.path.filename().c_str(), L"default.xbe")) f.path = f.path.parent_path();
    std::vector<uint8_t> xbe;
    if (fs::is_directory(f.path, ec)) {
        if (!fs::exists(f.path / L"default.xbe", ec)) return Check::NotXbe;
        std::ifstream in(f.path / L"default.xbe", std::ios::binary);
        if (!in) return Check::Missing;
        xbe.assign(std::istreambuf_iterator<char>(in), {});
        f.files.dir = f.path;
    } else {
        f.disc = std::make_unique<kernel::Disc>();
        std::string error;
        if (!f.disc->Open(f.path, error)) {
            LOGR("Game: %ls: %s", f.path.c_str(), error.c_str());
            return Check::NotXbe;
        }
        if (!f.disc->Load("default.xbe", xbe)) return Check::NotXbe;
        f.files.dir = f.path.parent_path();
    }
    Check c = CheckXbe(xbe, f.title, f.section);
    f.files.xbe = std::move(xbe);
    return c;
}

void Report(Check c, const std::wstring& name, const Found& f, const char* from) {
    std::string why;
    char title[16];
    std::snprintf(title, sizeof(title), "%08X", f.title);
    switch (c) {
        case Check::Missing: why = "It can't be found or read."; break;
        case Check::NotXbe:
            why = "It is not an Xbox game: it has no valid default.xbe. Choose your Unreal Championship 2 disc image "
                  "(.iso), or the default.xbe in a folder extracted from it.";
            break;
        case Check::NotUc2:
            why = std::string("It is another Xbox game (title ID ") + title +
                  "), not Unreal Championship 2: The Liandri Conflict.";
            break;
        case Check::OtherRelease:
            why = "It is Unreal Championship 2, but not the USA/Europe release this program runs, or its default.xbe was "
                  "patched. Use an unmodified dump of the USA/Europe disc.";
            break;
        case Check::Modified:
            why = "Its default.xbe is modified or damaged (section " + f.section + "). Use an unmodified dump of your disc.";
            break;
        default: return;
    }
    LOGR("Game: %ls (from %s): %s", name.c_str(), from, why.c_str());
    if (g_check_only) Say("wrong-input game " + why);
    else MessageBoxW(nullptr, (name + L"\n\n" + Wide(why)).c_str(), app::kGame.short_title, MB_ICONERROR);
}

int ExitCode(Check c) { return c == Check::Missing || c == Check::NotXbe ? kExitNoGame : kExitWrongGame; }

fs::path SavedFile() { return DataDir() / L"game_path.txt"; }

std::wstring Saved() {
    std::ifstream f(SavedFile(), std::ios::binary);
    std::string line;
    std::getline(f, line);
    while (!line.empty() && line.back() == '\r') line.pop_back();
    return Wide(line);
}

std::wstring Pick() {
    wchar_t file[2048] = L"";
    OPENFILENAMEW ofn{sizeof(ofn)};
    ofn.lpstrFilter = L"Disc image (*.iso) or default.xbe\0*.iso;default.xbe\0All files\0*.*\0";
    ofn.lpstrFile = file;
    ofn.nMaxFile = DWORD(std::size(file));
    ofn.lpstrTitle = L"Unreal Championship 2: choose your disc image (.iso), or default.xbe in an extracted game folder";
    ofn.Flags = OFN_FILEMUSTEXIST | OFN_PATHMUSTEXIST | OFN_NOCHANGEDIR | OFN_EXPLORER | OFN_HIDEREADONLY;
    return GetOpenFileNameW(&ofn) ? file : L"";
}

// a source build's: beside the exe or in any folder above it
std::wstring Assets() {
    std::error_code ec;
    fs::path dir = app::ExeDir();
    for (int i = 0; i < 6; i++, dir = dir.parent_path()) {
        if (fs::exists(dir / L"assets" / L"default.xbe", ec)) return dir / L"assets";
        if (dir == dir.parent_path()) break;
    }
    return {};
}

}  // namespace

int FindGame(app::GameFiles& game) {
    std::wstring named;
    int argc = 0;
    wchar_t** argv = CommandLineToArgvW(GetCommandLineW(), &argc);
    for (int i = 1; argv && i < argc; i++) {
        if (!std::wcscmp(argv[i], L"--game") && i + 1 < argc) named = argv[++i];
        else if (!std::wcsncmp(argv[i], L"--game=", 7)) named = argv[i] + 7;
        else if (!std::wcscmp(argv[i], L"--check-game")) g_check_only = true;
    }
    LocalFree(argv);
    if (g_check_only) Say("progress 0 Checking your copy of the game");

    Found found;
    auto use = [&](const char* from, bool keep) {
        LOGR("Game: %ls (from %s) matches this build", found.path.c_str(), from);
        if (keep) std::ofstream(SavedFile(), std::ios::binary) << Utf8(found.path.wstring()) << "\n";
        if (g_check_only) {
            Say("progress 1 Your copy is the USA/Europe release this build runs");
            return -1;
        }
        game = std::move(found.files);
        kernel::MountDisc(std::move(found.disc));
        return 0;
    };
    // named for this start: that or nothing
    if (!named.empty()) {
        Check c = Try(named, found);
        if (c == Check::Ok) return use("--game", true);
        Report(c, named, found, "--game");
        return ExitCode(c);
    }
    struct {
        std::wstring path;
        const char* from;
    } known[] = {{Saved(), "the last start"}, {Assets(), "assets"}};
    for (auto& k : known) {
        if (k.path.empty()) continue;
        Check c = Try(k.path, found);
        if (c == Check::Ok) return use(k.from, false);
        Report(c, k.path, found, k.from);
    }
    if (g_check_only) return kExitNoGame;
    // the first start, or the last one's has gone: ask until a good one or Cancel
    for (std::wstring path; !(path = Pick()).empty();) {
        Check c = Try(path, found);
        if (c == Check::Ok) return use("the file picker", true);
        Report(c, path, found, "the file picker");
    }
    LOGR("Game: none chosen");
    return kExitNoGame;
}

}  // namespace uc
