#ifndef UI_H
#define UI_H

#include "game.h"

#include <stddef.h>

typedef struct {
    const char *name;
    int rows, cols, mines;
} Level;

typedef enum { SCREEN_MENU, SCREEN_GAME, SCREEN_HELP, SCREEN_REPORT } Screen;

typedef struct {
    Game game;
    Level level;
    Screen screen, help_return;
    int row, col, choice;
    long seconds;
    bool confirming, colour;
} View;

#define LEVEL_COUNT 3
extern const Level ui_levels[LEVEL_COUNT];

/* False when the terminal cannot hold the current screen. */
bool ui_fits(const View *v, int term_rows, int term_cols);

/* Compose one complete frame into out. Returns its length in bytes. */
size_t ui_render(const View *v, int term_rows, int term_cols,
                 char *out, size_t size);

#endif
