#ifndef UCC2_PLAY_LOG_H
#define UCC2_PLAY_LOG_H

#include <errno.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#ifdef _WIN32
#include <windows.h>
#else
#include <sys/stat.h>
#endif

/* Slot zero is the live support path. Archives end in .txt even under
 * RecompLauncher, which selects the newest .log for crash reports. */
enum { PLAY_LOG_COUNT = 20 };

static int play_log_slot(const char *path)
{
#ifdef _WIN32
    WIN32_FILE_ATTRIBUTE_DATA info;
    if (!GetFileAttributesExA(path, GetFileExInfoStandard, &info))
        return GetLastError() == ERROR_FILE_NOT_FOUND ? 0 : -1;
    if (info.dwFileAttributes & (FILE_ATTRIBUTE_DIRECTORY | FILE_ATTRIBUTE_REPARSE_POINT))
        return -1;
    return info.nFileSizeHigh || info.nFileSizeLow ? 1 : 2;
#else
    struct stat info;
    if (lstat(path, &info))
        return errno == ENOENT ? 0 : -1;
    if (!S_ISREG(info.st_mode))
        return -1;
    return info.st_size ? 1 : 2;
#endif
}

static int rotate_play_log(const char *path)
{
    char slots[PLAY_LOG_COUNT][1024];
    int occupied[PLAY_LOG_COUNT] = {0};
    int count = 1, state;
    int i;
    if (strlen(path) + sizeof ".01.txt" > sizeof slots[0])
        return 0;
    strcpy(slots[0], path);
    state = play_log_slot(path);
    if (state <= 0)
        return state == 0;
    /* player_defaults may have just created an empty writability probe. */
    if (state == 2)
        return remove(path) == 0;

    /* Only touch exact numbered slots. Check all before moving any files. */
    for (i = 1; i < PLAY_LOG_COUNT; ++i) {
        snprintf(slots[i], sizeof slots[i], "%s.%02d.txt", path, i);
        state = play_log_slot(slots[i]);
        if (state < 0)
            return 0;
        if (state)
            occupied[count++] = i;
    }
    /* Compact any gaps left by manually removed logs. */
    if (count == PLAY_LOG_COUNT && remove(slots[occupied[--count]]))
        return 0;
    for (i = 1; i < count; ++i)
        if (occupied[i] > i && rename(slots[occupied[i]], slots[i]))
            return 0;
    for (i = count; i > 0; --i)
        if (rename(slots[i - 1], slots[i]))
            return 0;
    return 1;
}

static void open_play_log(int managed)
{
    const char *path = getenv("RECOMP_LOG");
    if (!path || !*path)
        return;
    /* tools/play.ps1 sets the relative support path explicitly. */
    if (!managed && strcmp(path, "play_log.txt"))
        freopen(path, "w", stderr);
    else if (rotate_play_log(path))
        freopen(path, "wx", stderr);
    else
        fprintf(stderr, "Could not rotate %s, leaving previous log intact\n", path);
}

#endif
