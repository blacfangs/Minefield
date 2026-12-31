<div align="center">

```text
#   #  ###  #   #  ####  ####  ###  ####  #     ###
## ##   #   ##  #  #     #      #   #     #     #  #
# # #   #   # # #  ###   ###    #   ###   #     #  #
#   #   #   #  ##  #     #      #   #     #     #  #
#   #  ###  #   #  ####  #     ###  ####  ####  ###
---------------  FIELD CLEARANCE CONSOLE  ---------------
```

**Minesweeper for the terminal, laid out like an operations console.**<br>
C11 and POSIX. No ncurses, no external libraries.

![C11](https://img.shields.io/badge/C-11-14365C?style=flat-square&logo=c&logoColor=white)
![Platform: Linux](https://img.shields.io/badge/platform-Linux-3C6E5A?style=flat-square&logo=linux&logoColor=white)
![Dependencies: none](https://img.shields.io/badge/dependencies-none-39c5cf?style=flat-square)
[![Licence: MIT](https://img.shields.io/badge/licence-MIT-6e7681?style=flat-square)](LICENSE)

[Preview](#preview) · [Quick start](#quick-start) · [Controls](#controls) · [Usage](#usage) · [Internals](#how-it-works)

</div>

---

## Preview

<p align="center">
  <img src="assets/preview.svg" width="100%" alt="MINEFIELD mid-game on Intermediate: a status bar above a partly cleared 16 by 16 board with seven flags placed.">
</p>

<p align="center"><sub>Screen contents captured from the program in a pseudo-terminal and drawn as SVG. Fonts and colours vary with your terminal.</sub></p>

<details>
<summary><b>The same screen as plain text</b> (what it looks like without colour)</summary>

```text
+==================================================================+
| (*) M I N E F I E L D                              INTERMEDIATE  |
+------------------------------------------------------------------+
| MINES 033  FLAGS 007/040  SAFE 106  TIME 00:06  R08 C09          |
+------------------------------------------------------------------+
|                 # # # # # 1 . . . . . . . . 1 F                  |
|                 # # # # F 1 . . . . 1 1 1 . 1 1                  |
|                 # 1 1 1 1 1 . 1 1 1 1 F 1 . . .                  |
|                 # 1 . . . . . 1 F # # # 2 . . .                  |
|                 # 2 . . . . . 1 1 2 F # 2 1 . .                  |
|                 # 3 1 . . . . . . 1 2 # F 1 . .                  |
|                 # F 1 . . . . . . . 1 # # 1 . .                  |
|                 # # 2 1 . . . .[.]. 2 # # 1 1 .                  |
|                 # # # 1 1 2 2 1 . . 2 # # # 2 1                  |
|                 # # # # # # # 2 2 2 2 # # # # #                  |
|                 # # # # # # # # # # # # # # # #                  |
|                 # # # # # # # # # # # # # # # #                  |
|                 # # # # # # # # # # # # # # # #                  |
|                 # # # # # # # # # # # # # # # #                  |
|                 # # # # # # # # # # # # # # # #                  |
|                 # # # # # # # # # # # # # # # #                  |
+------------------------------------------------------------------+
 >> ACTIVE    sweep in progress
 arrows move  space open  f flag  ? mark  c chord  p help  q menu
```

</details>

| Tile | Meaning | Tile | Meaning |
|:--:|:--|:--:|:--|
| `#` | Hidden | `*` | Mine, shown after a loss |
| `.` | Cleared, no adjacent mines | `@` | The mine you hit |
| `1`–`8` | Adjacent mine count | `X` | Flag that was wrong |
| `F` | Flag | `[ ]` | Cursor |
| `?` | Question mark | | |

## Quick start

From the project directory:

```sh
make
./build/minefield
```

## Features

- Beginner, Intermediate, Expert and custom boards
- The first tile you open is never a mine
- Flood-fill clearing, flags, question marks and chording
- Live timer that stops while help is open or the terminal is too small
- Mines and wrong flags revealed on a loss, and a report with result, difficulty, time and seed
- Seeded boards you can replay
- Colour or monochrome, honouring `NO_COLOR`

## Controls

| Key | Action |
|:--|:--|
| Arrows, <kbd>W</kbd><kbd>A</kbd><kbd>S</kbd><kbd>D</kbd>, <kbd>H</kbd><kbd>J</kbd><kbd>K</kbd><kbd>L</kbd> | Move the cursor (wraps at the edges) |
| <kbd>Space</kbd>, <kbd>Enter</kbd> | Reveal a tile |
| <kbd>F</kbd> | Toggle flag |
| <kbd>?</kbd> | Toggle question mark |
| <kbd>C</kbd> | Chord |
| <kbd>R</kbd> | New board, same difficulty |
| <kbd>1</kbd> <kbd>2</kbd> <kbd>3</kbd> | New Beginner, Intermediate or Expert board |
| <kbd>P</kbd> | Pause and show help |
| <kbd>Q</kbd>, <kbd>Esc</kbd> | Menu (asks first during a game); quit from the menu |
| <kbd>Enter</kbd> after a game | Open the report |
| <kbd>Ctrl</kbd>+<kbd>C</kbd> | Quit at once |

**Chording:** with the cursor on a revealed number, <kbd>C</kbd> opens all unflagged neighbours if the adjacent flag count equals that number. A misplaced flag will detonate a mine.

<kbd>R</kbd> and <kbd>1</kbd>–<kbd>3</kbd> start over immediately, without asking.

## Difficulties

| Level | Rows × columns | Mines | Density | Terminal needed |
|:--|:--:|--:|--:|:--:|
| Beginner | 9 × 9 | 10 | 12% | 68 × 18 |
| Intermediate | 16 × 16 | 40 | 16% | 68 × 24 |
| Expert | 16 × 30 | 99 | 21% | 68 × 24 |

## Requirements

- Linux
- GCC or Clang with C11 support
- GNU Make
- A terminal that understands ANSI escape sequences

## Usage

```sh
./build/minefield                              # opening menu
./build/minefield --difficulty expert          # straight into a game
./build/minefield --size 12x16 --mines 30      # custom board, ROWSxCOLS
./build/minefield --seed 123456                # reproducible board
NO_COLOR=1 ./build/minefield                   # monochrome
```

| Option | Accepts |
|:--|:--|
| `--difficulty NAME` | `beginner`, `intermediate`, `expert` |
| `--size ROWSxCOLS` | `5x5` to `24x60`, together with `--mines` |
| `--mines N` | `1` to `ROWS*COLS-1` |
| `--seed N` | Unsigned 64-bit integer |
| `--help`, `--version` | |

`--difficulty` cannot be combined with `--size` or `--mines`. A custom board needs a terminal of at least `max(68, 2 × COLS + 7)` by `ROWS + 8`.

With `--seed`, every new board in that session uses the same seed. The same size, mine count, seed and first tile always give the same layout.

## Building and testing

| Command | Does |
|:--|:--|
| `make` | Build `build/minefield` |
| `make run` | Build and start |
| `make test` | Build and run the engine tests |
| `make sanitize` | Build and test with AddressSanitizer and UBSan |
| `make clean` | Remove `build/` |

Use `make CC=clang` to build with Clang, after `make clean` if you have already built with another compiler.

The tests have no dependencies. They cover mine placement across sizes and densities, adjacency counts, first-click protection over 500 seeds, flood fill, marks, win and loss, chording, input validation and out-of-range coordinates. They test the engine only, not rendering or keyboard handling.

## Project structure

```text
minefield/
├── src/
│   ├── game.c, game.h          rules, board generation, argument parsing helpers
│   ├── terminal.c, terminal.h  raw mode, signals, key decoding
│   ├── ui.c, ui.h              screen composition
│   └── main.c                  options, clock, state transitions
├── tests/test_game.c           engine tests
├── assets/preview.svg          README preview
├── Makefile
└── LICENSE
```

## How it works

**Engine.** The board is a fixed array sized for the 24 × 60 maximum, so the game never allocates memory. It does no I/O, which lets the tests drive it directly.

**Mine generation.** A partial Fisher–Yates shuffle picks exactly the requested number of cells, using SplitMix64 rather than `rand()` so that seeds do not depend on the C library.

**First click.** If the first tile holds a mine, the mine moves to a random free cell and the adjacency counts are recalculated. Only that tile is protected, so the first move does not always open an area.

**Flood fill.** An explicit stack replaces recursion. Each cell is marked revealed before it is pushed, so it is visited once. Flags stop the fill; question marks do not.

**Rendering.** Each frame is composed in memory and written in one pass on the alternate screen, only when something has changed. The cursor uses brackets as well as reverse video.

**Input.** `termios` non-canonical mode with `poll`. A short timeout separates a lone <kbd>Esc</kbd> from an arrow-key sequence. The terminal is restored on normal exit and on `SIGINT`, `SIGTERM`, `SIGHUP` and `SIGQUIT`; <kbd>Ctrl</kbd>+<kbd>Z</kbd> suspends and resumes cleanly.

## Compatibility and troubleshooting

Developed and tested on Ubuntu 24.04(Linux Mint). macOS and the BSDs are untested and may need different feature-test macros in the Makefile.

| Symptom | Cause and fix |
|:--|:--|
| `Terminal too small` | Enlarge the window or reduce the font size. Play resumes where it was. |
| No colour | `NO_COLOR` is set to a non-empty value. Unset it. |
| `an interactive terminal is required` | Input or output is redirected. Run it directly in a terminal. |
| Terminal left in a bad state after `kill -9` | That signal cannot be caught. Run `reset`. |

## Licence

[MIT](LICENSE)
