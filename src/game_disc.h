/* Where the game is, and whether it is the disc this exe was built for (#35). */
#ifndef UCC2_GAME_DISC_H
#define UCC2_GAME_DISC_H

#include <stddef.h>

/* Exit codes for a start that does not get as far as the game. */
#define UCC2_EXIT_NO_GAME     2   /* none given or found, the picker was closed, or it could not be read */
#define UCC2_EXIT_WRONG_GAME  3   /* another game, another release, or a modified default.xbe */

/* Finds the game, checks its default.xbe and loads it. The game comes from, in order:
 *   --game <folder or .iso> on the command line (kept for later starts once it checks out),
 *   RECOMP_GAME_ISO, the path kept from an earlier start, an assets folder (in the current
 *   folder, beside the exe, or two up from it as in a source build), and last a file picker.
 * Returns 0 with *xbe (malloc'd), *size and *game (the folder or .iso, UTF-8, for
 * xbox_path_init) set; -1 when --check-game asked only for the check and it passed; or one of
 * the exit codes above. */
int ucc2_game_load(void **xbe, size_t *size, const char **game);

#endif
