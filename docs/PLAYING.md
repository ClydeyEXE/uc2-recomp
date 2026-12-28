# Playing guide

Everything about playing the port that doesn't fit in the [README](../README.md).

- [Your copy of the game](#your-copy-of-the-game)
- [Controls](#controls)
- [Recomp Settings](#recomp-settings)
- [Saves](#saves)
- [Updating](#updating)
- [Common problems](#common-problems)
- [Reporting a bug](#reporting-a-bug)

## Your copy of the game
The port works with the USA/Europe release, which is one disc for both regions. A full dump (`.iso`) and a trimmed
`.xiso.iso` both work, and so does a folder of the disc's files: choose the `default.xbe` in it.

The first time, the program checks that this is the release it was built for, then remembers it, so later starts go
straight to the game. If the disc is another game, another release or a modified copy, it says so and asks again.

To use another copy later, start it once with the new one (a folder works too):

    ucc2_recomp.exe --game "D:\Games\Unreal Championship 2.iso"

`--check-game` only checks the game and exits: code 0 if it is good, 2 if no game was found, 3 if it is the wrong one.

## Controls
An Xbox controller, or any controller Windows or SDL knows, works as on the console. With mouse and keyboard, the menus
take the mouse, and the button symbols in the game change to your keys:

| Action | Key |
|---|---|
| Move | W A S D |
| Look, fire, alt fire or shield | Mouse, left button, right button |
| Jump | Space |
| Dodge | A move key twice, or Space while moving |
| Pistols, energy, explosive weapon | 1, 2, 3, or the wheel |
| Change weapon, pick up a weapon | E |
| Melee | Q or mouse button 4 |
| Power menu | F or mouse button 5, twice for the lower row; then left button, Space or right button (hold it to keep the menu open) |
| Finish a stunned enemy | F, E, then the keys shown: W A S D, Space and the mouse buttons |
| Lock on | Middle button or Shift |
| First or third person | V |
| Taunt menu | T, then the wheel and T |
| Scoreboard | Hold Tab |
| Pause | Esc |

All of them can be changed in **Recomp Settings > Controls**. **F11** or **Alt+Enter** switches between a window and the
whole screen.

To set a match up with the mouse, click what you want in any order, then **Next** or **Start Match** at the bottom
right. A double click chooses and goes on.

## Recomp Settings
The PC settings are in the game's own menu: **Options**, then **Recomp Settings**.

| Page | Settings |
|---|---|
| Display | Monitor, display mode, resolution, aspect ratio (up to 21:9), vertical sync, NVIDIA Reflex (on cards that have it), frame limit, FPS counter |
| Graphics | Presets, render resolution, brightness with a picture to set it by, field of view, anti-aliasing, texture filtering, color blind modes |
| Controls | Mouse sensitivity, invert mouse, double tap to dodge, vibration, key bindings |
| Game | Skip intros, menu animations (normal, fast or off), language (after v0.6.1) |

With a G-Sync or FreeSync display, leave vertical sync off and set the frame limit to Match Monitor.

**Language** comes with the next release after v0.6.1: English, German, French, Italian and Spanish, text and speech. On
Auto it follows Windows, or is in English if the disc lacks your language. A change shows the next time you start the
game.

## Saves
Saves, settings and logs are kept in `%LOCALAPPDATA%\uc2-recomp`.

**To keep everything with the game**, for a USB stick or a synced folder, put an empty file named `portable.txt` beside
`ucc2_recomp.exe`. It then goes in a `data` folder beside the exe. The first portable start copies your saves and
settings there. Delete `portable.txt` to go back; the `data` folder is not copied back.

**Under RecompLauncher**, the launcher's own data folder is used instead: bring saves from another install across with
its Saves tab.

## Updating
Unzip the new release over the old one, or to a new folder. RecompLauncher updates the game from its own page. Your
saves are kept, and so is your choice of game.

**Coming from v0.5 or older**, the first start copies your saves to where this version keeps them, and takes over your
frame limit, vsync, texture filtering, FPS counter and skipped intros. The old files stay as they were, so the older
version still works. The **F1** menu is now **Options > Recomp Settings**, and the keyboard controls are new (above).

## Common problems
**The first start is slow.** The first start, and the first after some updates, prepares the graphics from your copy of
the game, so the picture does not stutter in play. It takes a few seconds, or up to a minute on a slow PC. You can close
it: the next start goes on.

**The movies don't play on an N or KN edition of Windows.** Install Microsoft's Media Feature Pack.

**The game hitches for about a quarter of a second every 9 seconds or so.** Check for RivaTuner Statistics Server: its
overlay hook stalls the game even with its frame limit off. Set the game's detection level to None in RivaTuner, or
close it, and use the port's own frame limit instead.

## Reporting a bug
The [bug report form](https://github.com/ClydeyEXE/uc2-recomp/issues/new?template=bug_report.yml) asks for your version,
your GPU and the end of `game.log`. Please attach no game files.

- The log is in `%LOCALAPPDATA%\uc2-recomp\logs`, or under RecompLauncher in `recompdata\logs` in the game's folder.
- If you have started the game again since, use `game.log.01.txt`: the 19 starts before the last are kept, `01` the
  newest.
