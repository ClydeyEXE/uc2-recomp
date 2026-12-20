/* The game's own data folder: saves, the partition images and caches the
 * runtime keeps (xbox_path_init), the settings file and the shader caches.
 * Every one of those paths comes from here. */
#ifndef UCC2_DATA_DIR_H
#define UCC2_DATA_DIR_H

#include <stddef.h>

/* The folder, created on first use (after the one-time copy from the folder used
 * before): RECOMPLAUNCHER_DATA under RecompLauncher, <exe folder>\data when
 * portable.txt is beside the exe, else %LOCALAPPDATA%\uc2-recomp. In the ANSI
 * code page, for the A-suffixed Win32 calls and fopen; "" if there is none. */
const char *ucc2_data_dir(void);

/* The same folder in UTF-8, for xbox_path_init; NULL if there is none. */
const char *ucc2_data_dir_utf8(void);

/* <folder>\<name> into out (ANSI). Returns 0, and leaves out empty, if there is
 * no folder or the path does not fit. */
int ucc2_data_path(char *out, size_t n, const char *name);

#endif
