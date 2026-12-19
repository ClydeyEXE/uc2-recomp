/*
 * The game's own data folder, %LOCALAPPDATA%\uc2-recomp.
 *
 * Builds before this one passed NULL to xbox_path_init, which puts everything
 * in %LOCALAPPDATA%\xboxrecomp: a folder every game on the toolkit shares.
 * UDATA and TDATA are split by title ID there, but the cache partitions
 * (Partition*.img, Cache) and TitleCache are not, so two games could write each
 * other's cache files. Our settings file and shader caches sat there too.
 *
 * On the first start with this folder missing, this game's own data is copied
 * across from the old one: its title's UDATA and TDATA folders, the settings
 * file and the shader caches. Copied, not moved, and nothing else is touched,
 * since the rest may belong to other games. The caches the title rebuilds (the
 * partitions, Cache, TitleCache) start empty. The copy goes to a .partial
 * folder that is renamed when it is done, so a start that dies halfway tries
 * again next time.
 *
 * RECOMP_SAVE_DIR still moves just UDATA, TDATA and TitleCache (kernel_path.c).
 */
#include <windows.h>
#include <shlobj.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "data_dir.h"

#define DATA_DIR_NAME   L"uc2-recomp"
#define OLD_DIR_NAME    L"xboxrecomp"
#define TITLE_ID_DIR    L"4d570021"     /* the title's UDATA / TDATA folder name */

static INIT_ONCE s_once = INIT_ONCE_STATIC_INIT;
static WCHAR s_wdir[MAX_PATH];
static char  s_dir[MAX_PATH];
static char  s_dir_utf8[MAX_PATH * 3];

/* What a start copies from the old folder: this title's saves, then our own files. */
static const WCHAR *const s_migrate[] = {
    L"UDATA\\" TITLE_ID_DIR,
    L"TDATA\\" TITLE_ID_DIR,
    L"ucc2_video.ini",
    L"vsh",
    L"psh",
};

static int exists(const WCHAR *p)
{
    return GetFileAttributesW(p) != INVALID_FILE_ATTRIBUTES;
}

/* Copies a file or a folder tree. Counts the files copied and those that
 * failed. */
static void copy_tree(const WCHAR *src, const WCHAR *dst, int *files, int *failed)
{
    DWORD a = GetFileAttributesW(src);
    WCHAR pat[MAX_PATH], s[MAX_PATH], d[MAX_PATH];
    WIN32_FIND_DATAW fd;
    HANDLE h;

    if (a == INVALID_FILE_ATTRIBUTES)
        return;
    if (!(a & FILE_ATTRIBUTE_DIRECTORY)) {
        if (CopyFileW(src, dst, FALSE))
            ++*files;
        else {
            ++*failed;
            fprintf(stderr, "[DATA] could not copy %ls (error %lu)\n", src, GetLastError());
        }
        return;
    }
    SHCreateDirectoryExW(NULL, dst, NULL);
    if (swprintf_s(pat, MAX_PATH, L"%s\\*", src) < 0)
        return;
    h = FindFirstFileW(pat, &fd);
    if (h == INVALID_HANDLE_VALUE)
        return;
    do {
        if (!wcscmp(fd.cFileName, L".") || !wcscmp(fd.cFileName, L".."))
            continue;
        if (swprintf_s(s, MAX_PATH, L"%s\\%s", src, fd.cFileName) < 0 ||
            swprintf_s(d, MAX_PATH, L"%s\\%s", dst, fd.cFileName) < 0) {
            ++*failed;
            continue;
        }
        copy_tree(s, d, files, failed);
    } while (FindNextFileW(h, &fd));
    FindClose(h);
}

/* The one-time copy from <root>\xboxrecomp to dir, when dir is missing and the
 * old folder holds any of this game's data. */
static void migrate(const WCHAR *root, const WCHAR *dir)
{
    WCHAR old[MAX_PATH], tmp[MAX_PATH], s[MAX_PATH], d[MAX_PATH];
    int any = 0, total = 0, bad = 0;
    size_t i;

    if (exists(dir))
        return;
    if (swprintf_s(old, MAX_PATH, L"%s\\%s", root, OLD_DIR_NAME) < 0 ||
        swprintf_s(tmp, MAX_PATH, L"%s.partial", dir) < 0)
        return;
    for (i = 0; i < sizeof s_migrate / sizeof s_migrate[0]; i++) {
        if (swprintf_s(s, MAX_PATH, L"%s\\%s", old, s_migrate[i]) >= 0 && exists(s))
            any = 1;
    }
    if (!any)
        return;

    fprintf(stderr, "[DATA] first start with %ls: copying this game's data from %ls\n", dir, old);
    SHCreateDirectoryExW(NULL, tmp, NULL);
    for (i = 0; i < sizeof s_migrate / sizeof s_migrate[0]; i++) {
        int files = 0, failed = 0;
        if (swprintf_s(s, MAX_PATH, L"%s\\%s", old, s_migrate[i]) < 0 ||
            swprintf_s(d, MAX_PATH, L"%s\\%s", tmp, s_migrate[i]) < 0 || !exists(s))
            continue;
        if (wcschr(s_migrate[i], L'\\')) {      /* UDATA\<id>: make UDATA first */
            WCHAR parent[MAX_PATH];
            wcscpy_s(parent, MAX_PATH, d);
            *wcsrchr(parent, L'\\') = 0;
            SHCreateDirectoryExW(NULL, parent, NULL);
        }
        copy_tree(s, d, &files, &failed);
        fprintf(stderr, "[DATA]   %ls: %d file(s) copied%s\n", s_migrate[i], files,
                failed ? ", some failed (the originals are still in the old folder)" : "");
        total += files;
        bad += failed;
    }
    if (MoveFileW(tmp, dir))
        fprintf(stderr, "[DATA] copied %d file(s)%s; the old folder is left as it was\n", total,
                bad ? ", with failures" : "");
    else
        fprintf(stderr, "[DATA] could not rename %ls to %ls (error %lu); starting with an empty folder\n",
                tmp, dir, GetLastError());
}

/* The folder's parent. LOCALAPPDATA first, so a run can be pointed at another
 * profile by setting it; the shell's folder if it is not set. */
static int data_root(WCHAR *out)
{
    DWORD n = GetEnvironmentVariableW(L"LOCALAPPDATA", out, MAX_PATH);
    if (n && n < MAX_PATH)
        return 1;
    return SUCCEEDED(SHGetFolderPathW(NULL, CSIDL_LOCAL_APPDATA, NULL, 0, out));
}

static BOOL CALLBACK data_dir_init(PINIT_ONCE once, PVOID param, PVOID *ctx)
{
    WCHAR root[MAX_PATH];
    BOOL lossy = FALSE;
    (void)once; (void)param; (void)ctx;

    if (!data_root(root) || swprintf_s(s_wdir, MAX_PATH, L"%s\\%s", root, DATA_DIR_NAME) < 0) {
        s_wdir[0] = 0;
        fprintf(stderr, "[DATA] no local app data folder; saves and settings are not kept\n");
        return TRUE;
    }
    migrate(root, s_wdir);
    SHCreateDirectoryExW(NULL, s_wdir, NULL);

    WideCharToMultiByte(CP_UTF8, 0, s_wdir, -1, s_dir_utf8, sizeof s_dir_utf8, NULL, NULL);
    /* Our files are opened through the ANSI calls. A user name the code page
     * cannot spell gets the short (8.3) name, which it can. */
    if (!WideCharToMultiByte(CP_ACP, 0, s_wdir, -1, s_dir, sizeof s_dir, NULL, &lossy) || lossy) {
        WCHAR shortp[MAX_PATH];
        lossy = FALSE;
        if (!GetShortPathNameW(s_wdir, shortp, MAX_PATH) ||
            !WideCharToMultiByte(CP_ACP, 0, shortp, -1, s_dir, sizeof s_dir, NULL, &lossy) || lossy)
            s_dir[0] = 0;
    }
    fprintf(stderr, "[DATA] data folder: %ls\n", s_wdir);
    return TRUE;
}

const char *ucc2_data_dir(void)
{
    InitOnceExecuteOnce(&s_once, data_dir_init, NULL, NULL);
    return s_dir;
}

const char *ucc2_data_dir_utf8(void)
{
    InitOnceExecuteOnce(&s_once, data_dir_init, NULL, NULL);
    return s_dir_utf8[0] ? s_dir_utf8 : NULL;
}

int ucc2_data_path(char *out, size_t n, const char *name)
{
    const char *dir = ucc2_data_dir();
    int len;

    if (!n)
        return 0;
    out[0] = 0;
    if (!dir[0])
        return 0;
    len = _snprintf(out, n, "%s\\%s", dir, name);
    if (len < 0 || (size_t)len >= n) {
        out[0] = 0;
        return 0;
    }
    return 1;
}
