/*
 * Where the game is, and whether it is the disc this exe was built for (#35).
 *
 * The exe holds the translated code of one particular default.xbe and reads that
 * XBE's data sections from the player's copy as it starts. Any other XBE (another
 * game, another release, a patched one) would run the code against the wrong data
 * and crash in its first frames, so the player's default.xbe is checked first
 * against the build's: its title ID, then each section's stored SHA-1 digest and
 * size, then each section's contents against that digest. The build's values come
 * from tools/xbe_digests.cmake.
 *
 * The game is a folder extracted from the disc or the disc image itself; the
 * kernel's file layer reads an .iso in place (kernel_xdvdfs.c). Paths are kept in
 * UTF-8, as xbox_path_init and the .iso reader take them.
 */
#include <windows.h>
#include <commdlg.h>
#include <shellapi.h>
#include <bcrypt.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "data_dir.h"
#include "game_disc.h"

struct ucc2_xbe_section {
    const char *name;
    uint32_t raw_size;
    uint8_t digest[20];
};
#include "xbe_digests.h"        /* written by tools/xbe_digests.cmake as the game builds */

extern void *xbox_iso_load_file(const char *iso_utf8, const char *name, size_t *size_out);

#define SAVED_NAME "game_path.txt"  /* in the data folder: the game chosen last time */

enum check { CHECK_OK, CHECK_MISSING, CHECK_NOT_XBE, CHECK_NOT_UC2, CHECK_OTHER_RELEASE, CHECK_MODIFIED };

static char s_game[MAX_PATH * 3];
static int  s_quiet;            /* --check-game: say it in the log and the exit code, no dialogs */

static void to_wide(const char *s, WCHAR *out, int n)
{
    if (!MultiByteToWideChar(CP_UTF8, 0, s, -1, out, n))
        out[0] = 0;
}

static void to_utf8(const WCHAR *s, char *out, int n)
{
    if (!WideCharToMultiByte(CP_UTF8, 0, s, -1, out, n, NULL, NULL))
        out[0] = 0;
}

static uint32_t rd32(const uint8_t *p)
{
    return p[0] | (uint32_t)p[1] << 8 | (uint32_t)p[2] << 16 | (uint32_t)p[3] << 24;
}

/* SHA-1 of the section's size (little-endian) followed by its raw bytes: what an
 * XBE section header stores. */
static int section_sha1(const uint8_t *p, uint32_t n, uint8_t out[20])
{
    BCRYPT_ALG_HANDLE alg;
    BCRYPT_HASH_HANDLE h;
    uint8_t le[4] = { (uint8_t)n, (uint8_t)(n >> 8), (uint8_t)(n >> 16), (uint8_t)(n >> 24) };
    int ok = 0;

    if (BCryptOpenAlgorithmProvider(&alg, BCRYPT_SHA1_ALGORITHM, NULL, 0) != 0)
        return 0;
    if (BCryptCreateHash(alg, &h, NULL, 0, NULL, 0, 0) == 0) {
        ok = BCryptHashData(h, le, 4, 0) == 0 && BCryptHashData(h, (PUCHAR)p, n, 0) == 0 &&
             BCryptFinishHash(h, out, 20, 0) == 0;
        BCryptDestroyHash(h);
    }
    BCryptCloseAlgorithmProvider(alg, 0);
    return ok;
}

/* Compares the player's default.xbe with the build's. On a mismatch, *title or
 * *section says where. */
static enum check check_xbe(const uint8_t *d, size_t n, uint32_t *title, const char **section)
{
    uint32_t base, cert, count, headers, i;

    *title = 0;
    *section = "";
    if (n < 0x178 || memcmp(d, "XBEH", 4) != 0)
        return CHECK_NOT_XBE;
    base = rd32(d + 0x104);
    cert = rd32(d + 0x118) - base;
    if ((size_t)cert + 12 > n)
        return CHECK_NOT_XBE;
    *title = rd32(d + cert + 8);
    if (UCC2_XBE_SECTIONS == 0) {
        fprintf(stderr, "[GAME] this exe was built without a default.xbe, so the disc is not checked\n");
        return CHECK_OK;
    }
    if (*title != UCC2_XBE_TITLE_ID)
        return CHECK_NOT_UC2;
    count = rd32(d + 0x11C);
    headers = rd32(d + 0x120) - base;
    if (count != UCC2_XBE_SECTIONS || (size_t)headers + (size_t)count * 56 > n)
        return CHECK_OTHER_RELEASE;
    /* The stored digests first: a mismatch there is another build of the game. */
    for (i = 0; i < count; i++) {
        const uint8_t *h = d + headers + i * 56;
        const struct ucc2_xbe_section *want = &ucc2_xbe_sections[i];
        if (rd32(h + 16) != want->raw_size || memcmp(h + 36, want->digest, 20) != 0) {
            *section = want->name;
            return CHECK_OTHER_RELEASE;
        }
    }
    /* Then the contents against them: a mismatch there is a changed or damaged file. */
    for (i = 0; i < count; i++) {
        const uint8_t *h = d + headers + i * 56;
        uint32_t raw = rd32(h + 12), size = rd32(h + 16);
        uint8_t got[20];
        *section = ucc2_xbe_sections[i].name;
        if ((size_t)raw + size > n || !section_sha1(d + raw, size, got) ||
            memcmp(got, ucc2_xbe_sections[i].digest, 20) != 0)
            return CHECK_MODIFIED;
    }
    *section = "";
    return CHECK_OK;
}

static void *read_file(const WCHAR *path, size_t *size)
{
    FILE *f = _wfopen(path, L"rb");
    long len;
    void *buf = NULL;

    if (!f)
        return NULL;
    if (fseek(f, 0, SEEK_END) == 0 && (len = ftell(f)) > 0 && fseek(f, 0, SEEK_SET) == 0 &&
        (buf = malloc((size_t)len)) != NULL && fread(buf, 1, (size_t)len, f) != (size_t)len) {
        free(buf);
        buf = NULL;
    }
    if (buf)
        *size = (size_t)len;
    fclose(f);
    return buf;
}

/* Reads default.xbe from a folder, from a path to default.xbe itself, or from a
 * disc image, and checks it. On success *xbe holds it and s_game the folder or
 * image. */
static enum check try_game(const char *path, void **xbe, size_t *size,
                           uint32_t *title, const char **section)
{
    WCHAR w[MAX_PATH * 2], full[MAX_PATH * 2], file[MAX_PATH * 2];
    char game[MAX_PATH * 3];
    DWORD attr;
    const WCHAR *leaf;
    enum check r;

    *xbe = NULL;
    *title = 0;
    *section = "";
    to_wide(path, w, MAX_PATH * 2);
    if (!w[0] || !GetFullPathNameW(w, MAX_PATH * 2, full, NULL))
        return CHECK_MISSING;
    attr = GetFileAttributesW(full);
    if (attr == INVALID_FILE_ATTRIBUTES)
        return CHECK_MISSING;
    leaf = wcsrchr(full, L'\\');
    leaf = leaf ? leaf + 1 : full;
    if (!(attr & FILE_ATTRIBUTE_DIRECTORY) && _wcsicmp(leaf, L"default.xbe") == 0) {
        /* The XBE itself, as the picker gives it: the game is its folder. */
        wcscpy_s(file, MAX_PATH * 2, full);
        full[leaf - full == 3 ? 3 : leaf - full - 1] = 0;     /* keep the \ of a drive's root */
        attr = FILE_ATTRIBUTE_DIRECTORY;
    } else if (attr & FILE_ATTRIBUTE_DIRECTORY) {
        swprintf_s(file, MAX_PATH * 2, L"%s\\default.xbe", full);
    }
    to_utf8(full, game, sizeof game);
    if (attr & FILE_ATTRIBUTE_DIRECTORY) {
        if (GetFileAttributesW(file) == INVALID_FILE_ATTRIBUTES)
            return CHECK_NOT_XBE;
        *xbe = read_file(file, size);
        if (!*xbe)
            return CHECK_MISSING;
    } else {
        *xbe = xbox_iso_load_file(game, "default.xbe", size);
        if (!*xbe)
            return CHECK_NOT_XBE;
    }
    r = check_xbe(*xbe, *size, title, section);
    if (r != CHECK_OK) {
        free(*xbe);
        *xbe = NULL;
        return r;
    }
    snprintf(s_game, sizeof s_game, "%s", game);
    return CHECK_OK;
}

/* Says what is wrong, in the log and (unless --check-game) in a dialog. --check-game also prints
 * it on stdout as RecompLauncher's "wrong-input game <reason>" line: the launcher runs the check
 * as its setup step (recomplauncher.json, #45), reopens the game's row with that reason and lets
 * the player choose another copy. One line, without the path: the player has just picked it. */
static void report(enum check r, const char *path, const char *from, uint32_t title, const char *section)
{
    char msg[2048], what[1024], line[512];
    WCHAR wmsg[2048];

    switch (r) {
    case CHECK_MISSING:
        snprintf(what, sizeof what, "Cannot find or read the game at\n%s", path);
        snprintf(line, sizeof line, "Cannot read that disc image or folder.");
        break;
    case CHECK_NOT_XBE:
        snprintf(what, sizeof what, "%s\n\nis not an Xbox game: it has no valid default.xbe. Choose a disc image (.iso) "
                 "of Unreal Championship 2, or the default.xbe in a folder extracted from one.", path);
        snprintf(line, sizeof line, "That is not an Xbox game: it has no valid default.xbe. Choose your Unreal "
                 "Championship 2 disc image (.iso) or a folder extracted from it.");
        break;
    case CHECK_NOT_UC2:
        snprintf(what, sizeof what, "%s\n\nis another Xbox game (title ID %08X), not Unreal Championship 2: "
                 "The Liandri Conflict.", path, title);
        snprintf(line, sizeof line, "That is another Xbox game (title ID %08X), not Unreal Championship 2: "
                 "The Liandri Conflict.", title);
        break;
    case CHECK_OTHER_RELEASE:
        snprintf(what, sizeof what, "%s\n\nis Unreal Championship 2, but not the release this program is built "
                 "for (the USA/Europe disc), or its default.xbe was patched: it differs%s%s.\n\nThis program "
                 "runs only an unmodified copy of that release.", path,
                 section[0] ? " in section " : "", section);
        snprintf(line, sizeof line, "That is Unreal Championship 2, but not the USA/Europe release this build "
                 "runs, or its default.xbe was patched. Use an unmodified dump of the USA/Europe disc.");
        break;
    case CHECK_MODIFIED:
        snprintf(what, sizeof what, "%s\n\nhas a modified or damaged default.xbe: its section %s does not match its "
                 "own checksum.\n\nUse an unmodified dump of your disc.", path, section);
        snprintf(line, sizeof line, "That copy's default.xbe is modified or damaged (section %s). Use an "
                 "unmodified dump of your disc.", section);
        break;
    default:
        return;
    }
    fprintf(stderr, "[GAME] %s (from %s): %s\n", path, from, r == CHECK_MISSING ? "not found" :
            r == CHECK_NOT_XBE ? "no valid default.xbe" : r == CHECK_NOT_UC2 ? "another game" :
            r == CHECK_OTHER_RELEASE ? "another release or patched" : "modified or damaged");
    if (s_quiet) {
        printf("wrong-input game %s\n", line);
        return;
    }
    snprintf(msg, sizeof msg, "%s", what);
    to_wide(msg, wmsg, 2048);
    MessageBoxW(NULL, wmsg, L"Unreal Championship 2", MB_ICONERROR | MB_OK);
}

static int exit_code(enum check r)
{
    return r == CHECK_NOT_UC2 || r == CHECK_OTHER_RELEASE || r == CHECK_MODIFIED ? UCC2_EXIT_WRONG_GAME
                                                                                 : UCC2_EXIT_NO_GAME;
}

static int load_saved(char *out, size_t n)
{
    char path[MAX_PATH];
    FILE *f;
    size_t len;

    if (!ucc2_data_path(path, sizeof path, SAVED_NAME) || !(f = fopen(path, "rb")))
        return 0;
    len = fread(out, 1, n - 1, f);
    fclose(f);
    out[len] = 0;
    while (len && (out[len - 1] == '\n' || out[len - 1] == '\r'))
        out[--len] = 0;
    return len > 0;
}

static void save_choice(void)
{
    char path[MAX_PATH];
    FILE *f;

    if (!ucc2_data_path(path, sizeof path, SAVED_NAME) || !(f = fopen(path, "wb")))
        return;
    fprintf(f, "%s\n", s_game);
    fclose(f);
}

static int pick(char *out, int n)
{
    WCHAR file[MAX_PATH * 2] = L"";
    OPENFILENAMEW ofn;

    memset(&ofn, 0, sizeof ofn);
    ofn.lStructSize = sizeof ofn;
    ofn.lpstrFilter = L"Disc image (*.iso) or default.xbe\0*.iso;default.xbe\0All files\0*.*\0";
    ofn.lpstrFile = file;
    ofn.nMaxFile = MAX_PATH * 2;
    ofn.lpstrTitle = L"Unreal Championship 2: choose your disc image (.iso), or default.xbe in an extracted game folder";
    ofn.Flags = OFN_FILEMUSTEXIST | OFN_PATHMUSTEXIST | OFN_NOCHANGEDIR | OFN_EXPLORER | OFN_HIDEREADONLY;
    if (!GetOpenFileNameW(&ofn))
        return 0;
    to_utf8(file, out, n);
    return out[0] != 0;
}

/* An assets folder from a source build: in the current folder (as tools/play.ps1
 * and the scripts start the game), beside the exe, or two folders up from it
 * (build\game\ucc2_recomp.exe). */
static int find_assets(int which, char *out, int n)
{
    WCHAR exe[MAX_PATH], dir[MAX_PATH * 2], full[MAX_PATH * 2], *slash;

    if (which == 0) {
        wcscpy_s(dir, MAX_PATH * 2, L"assets");
    } else {
        if (!GetModuleFileNameW(NULL, exe, MAX_PATH) || !(slash = wcsrchr(exe, L'\\')))
            return 0;
        *slash = 0;
        swprintf_s(dir, MAX_PATH * 2, which == 1 ? L"%s\\assets" : L"%s\\..\\..\\assets", exe);
    }
    if (!GetFullPathNameW(dir, MAX_PATH * 2, full, NULL))
        return 0;
    swprintf_s(dir, MAX_PATH * 2, L"%s\\default.xbe", full);
    if (GetFileAttributesW(dir) == INVALID_FILE_ATTRIBUTES)
        return 0;
    to_utf8(full, out, n);
    return 1;
}

static int found(const char *from, int keep, int check_only,
                 void *xbe, size_t size, void **out_xbe, size_t *out_size, const char **game)
{
    fprintf(stderr, "[GAME] %s (from %s): default.xbe matches this build (%d sections)\n",
            s_game, from, UCC2_XBE_SECTIONS);
    if (check_only) {
        /* Kept as a start's choice is: under RecompLauncher, game_path.txt is the
         * setup step's prepare.done file (recomplauncher.json), which keeps the
         * game set up across updates. */
        if (keep)
            save_choice();
        printf("progress 1 Your copy is the USA/Europe release this build runs\n");
        free(xbe);
        return -1;
    }
    if (keep)
        save_choice();
    *out_xbe = xbe;
    *out_size = size;
    *game = s_game;
    return 0;
}

int ucc2_game_load(void **out_xbe, size_t *out_size, const char **game)
{
    char arg[MAX_PATH * 3] = "", path[MAX_PATH * 3];
    int argc = 0, i, check_only = 0;
    WCHAR **argv = CommandLineToArgvW(GetCommandLineW(), &argc);
    const char *env = getenv("RECOMP_GAME_ISO"), *section;
    uint32_t title;
    void *xbe;
    size_t size = 0;
    enum check r;

    for (i = 1; argv && i < argc; i++) {
        if (wcscmp(argv[i], L"--game") == 0 && i + 1 < argc)
            to_utf8(argv[++i], arg, sizeof arg);
        else if (wcsncmp(argv[i], L"--game=", 7) == 0)
            to_utf8(argv[i] + 7, arg, sizeof arg);
        else if (wcscmp(argv[i], L"--check-game") == 0)
            check_only = s_quiet = 1;
    }
    LocalFree(argv);
    if (check_only)
        printf("progress 0 Checking your copy of the game\n");

    /* Named for this start: it is that or nothing. */
    if (arg[0] || (env && *env)) {
        const char *p = arg[0] ? arg : env, *from = arg[0] ? "--game" : "RECOMP_GAME_ISO";
        r = try_game(p, &xbe, &size, &title, &section);
        if (r == CHECK_OK)
            return found(from, arg[0] != 0, check_only, xbe, size, out_xbe, out_size, game);
        report(r, p, from, title, section);
        return exit_code(r);
    }

    if (load_saved(path, sizeof path)) {
        r = try_game(path, &xbe, &size, &title, &section);
        if (r == CHECK_OK)
            return found("the last start", 0, check_only, xbe, size, out_xbe, out_size, game);
        report(r, path, "the last start", title, section);
    }

    for (i = 0; i < 3; i++) {
        if (!find_assets(i, path, sizeof path))
            continue;
        r = try_game(path, &xbe, &size, &title, &section);
        if (r == CHECK_OK)
            return found("assets", 0, check_only, xbe, size, out_xbe, out_size, game);
        report(r, path, "assets", title, section);
        break;
    }

    if (check_only) {
        fprintf(stderr, "[GAME] no game given or found\n");
        return UCC2_EXIT_NO_GAME;
    }
    /* First start, or the kept one has gone: ask, until a good one or Cancel. */
    while (pick(path, sizeof path)) {
        r = try_game(path, &xbe, &size, &title, &section);
        if (r == CHECK_OK)
            return found("the file picker", 1, 0, xbe, size, out_xbe, out_size, game);
        report(r, path, "the file picker", title, section);
    }
    fprintf(stderr, "[GAME] no game chosen\n");
    return UCC2_EXIT_NO_GAME;
}
