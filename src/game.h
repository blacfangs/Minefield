#ifndef GAME_H
#define GAME_H

#include <stdbool.h>
#include <stdint.h>

#define MIN_SIDE 5
#define MAX_ROWS 24
#define MAX_COLS 60
#define MAX_CELLS (MAX_ROWS * MAX_COLS)

typedef enum { CELL_HIDDEN, CELL_REVEALED, CELL_FLAG, CELL_QUESTION } CellState;
typedef enum { GAME_READY, GAME_PLAYING, GAME_WON, GAME_LOST } GameStatus;

typedef struct {
    bool mine;
    uint8_t adjacent;
    uint8_t state;
} Cell;

typedef struct {
    int rows, cols, mines;
    int flags, revealed;
    int exploded; /* cell index, or -1 */
    GameStatus status;
    uint64_t seed, rng;
    Cell cells[MAX_CELLS];
} Game;

bool game_config_valid(int rows, int cols, int mines);
bool game_new(Game *g, int rows, int cols, int mines, uint64_t seed);

/* Build a known layout. map holds rows * cols characters; '*' is a mine. */
bool game_load(Game *g, int rows, int cols, const char *map);

const Cell *game_cell(const Game *g, int row, int col); /* NULL if outside */
void game_reveal(Game *g, int row, int col);
void game_chord(Game *g, int row, int col);
void game_toggle_flag(Game *g, int row, int col);
void game_toggle_question(Game *g, int row, int col);
int game_safe_remaining(const Game *g);

/* Strict decimal parsing: digits only, no sign, no trailing text. */
bool parse_u64(const char *text, uint64_t *out);
bool parse_size(const char *text, int *rows, int *cols); /* "ROWSxCOLS" */

#endif
