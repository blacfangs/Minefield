#include "game.h"

#include <errno.h>
#include <stddef.h>
#include <stdlib.h>
#include <string.h>

/* SplitMix64: unlike rand(), gives the same board for a seed on every libc. */
static uint64_t rng_next(uint64_t *state)
{
    uint64_t z = (*state += 0x9E3779B97F4A7C15u);
    z = (z ^ (z >> 30)) * 0xBF58476D1CE4E5B9u;
    z = (z ^ (z >> 27)) * 0x94D049BB133111EBu;
    return z ^ (z >> 31);
}

static int rng_below(uint64_t *state, int bound)
{
    uint64_t n = (uint64_t)bound;
    uint64_t limit = UINT64_MAX - UINT64_MAX % n;
    uint64_t v;

    do {
        v = rng_next(state);
    } while (v >= limit);
    return (int)(v % n);
}

static bool inside(const Game *g, int row, int col)
{
    return row >= 0 && row < g->rows && col >= 0 && col < g->cols;
}

static int neighbours(const Game *g, int index, int out[8])
{
    int row = index / g->cols, col = index % g->cols, n = 0;

    for (int dr = -1; dr <= 1; dr++)
        for (int dc = -1; dc <= 1; dc++)
            if ((dr || dc) && inside(g, row + dr, col + dc))
                out[n++] = (row + dr) * g->cols + col + dc;
    return n;
}

static void count_adjacent(Game *g)
{
    int near[8];

    for (int i = 0; i < g->rows * g->cols; i++) {
        int n = neighbours(g, i, near), total = 0;
        for (int k = 0; k < n; k++)
            total += g->cells[near[k]].mine;
        g->cells[i].adjacent = (uint8_t)total;
    }
}

bool game_config_valid(int rows, int cols, int mines)
{
    return rows >= MIN_SIDE && rows <= MAX_ROWS &&
           cols >= MIN_SIDE && cols <= MAX_COLS &&
           mines >= 1 && mines < rows * cols;
}

static void reset(Game *g, int rows, int cols)
{
    memset(g, 0, sizeof *g);
    g->rows = rows;
    g->cols = cols;
    g->exploded = -1;
}

bool game_new(Game *g, int rows, int cols, int mines, uint64_t seed)
{
    int order[MAX_CELLS];

    if (!game_config_valid(rows, cols, mines))
        return false;

    reset(g, rows, cols);
    g->mines = mines;
    g->seed = g->rng = seed;

    /* Partial Fisher-Yates: exactly `mines` distinct cells at any density. */
    int total = rows * cols;
    for (int i = 0; i < total; i++)
        order[i] = i;
    for (int i = 0; i < mines; i++) {
        int j = i + rng_below(&g->rng, total - i);
        int picked = order[j];
        order[j] = order[i];
        g->cells[picked].mine = true;
    }
    count_adjacent(g);
    return true;
}

bool game_load(Game *g, int rows, int cols, const char *map)
{
    if (rows < 1 || rows > MAX_ROWS || cols < 1 || cols > MAX_COLS ||
        strlen(map) != (size_t)(rows * cols))
        return false;

    reset(g, rows, cols);
    for (int i = 0; i < rows * cols; i++) {
        g->cells[i].mine = map[i] == '*';
        g->mines += g->cells[i].mine;
    }
    count_adjacent(g);
    return true;
}

const Cell *game_cell(const Game *g, int row, int col)
{
    return inside(g, row, col) ? &g->cells[row * g->cols + col] : NULL;
}

int game_safe_remaining(const Game *g)
{
    return g->rows * g->cols - g->mines - g->revealed;
}

static bool finished(const Game *g)
{
    return g->status == GAME_WON || g->status == GAME_LOST;
}

/* Move the mine under the first click to a random free cell. */
static void protect_first_click(Game *g, int index)
{
    if (!g->cells[index].mine)
        return;

    int total = g->rows * g->cols;
    int skip = rng_below(&g->rng, total - g->mines);
    for (int i = 0; i < total; i++) {
        if (!g->cells[i].mine && skip-- == 0) {
            g->cells[i].mine = true;
            g->cells[index].mine = false;
            break;
        }
    }
    count_adjacent(g);
}

static void uncover(Game *g, int index)
{
    if (g->cells[index].state == CELL_FLAG)
        g->flags--;
    g->cells[index].state = CELL_REVEALED;
    g->revealed++;
}

/* Iterative flood fill. A cell is uncovered before it is pushed, so each
 * enters the stack at most once and MAX_CELLS entries always suffice. */
static void open_cell(Game *g, int index)
{
    Cell *start = &g->cells[index];
    if (start->state == CELL_REVEALED || start->state == CELL_FLAG)
        return;

    if (start->mine) {
        if (g->exploded < 0)
            g->exploded = index;
        g->status = GAME_LOST;
        return;
    }

    int stack[MAX_CELLS], top = 0, near[8];
    uncover(g, index);
    stack[top++] = index;

    while (top > 0) {
        int current = stack[--top];
        if (g->cells[current].adjacent)
            continue;

        int n = neighbours(g, current, near);
        for (int k = 0; k < n; k++) {
            uint8_t state = g->cells[near[k]].state;
            if (state == CELL_REVEALED || state == CELL_FLAG)
                continue;
            uncover(g, near[k]);
            stack[top++] = near[k];
        }
    }
}

static void check_win(Game *g)
{
    if (g->status != GAME_PLAYING || game_safe_remaining(g) > 0)
        return;

    g->status = GAME_WON;
    for (int i = 0; i < g->rows * g->cols; i++)
        if (g->cells[i].mine)
            g->cells[i].state = CELL_FLAG;
    g->flags = g->mines;
}

void game_reveal(Game *g, int row, int col)
{
    if (finished(g) || !inside(g, row, col))
        return;

    int index = row * g->cols + col;
    if (g->cells[index].state == CELL_FLAG)
        return;

    if (g->status == GAME_READY) {
        protect_first_click(g, index);
        g->status = GAME_PLAYING;
    }
    open_cell(g, index);
    check_win(g);
}

void game_chord(Game *g, int row, int col)
{
    if (g->status != GAME_PLAYING || !inside(g, row, col))
        return;

    int index = row * g->cols + col;
    const Cell *cell = &g->cells[index];
    if (cell->state != CELL_REVEALED || !cell->adjacent)
        return;

    int near[8], n = neighbours(g, index, near), flagged = 0;
    for (int k = 0; k < n; k++)
        flagged += g->cells[near[k]].state == CELL_FLAG;
    if (flagged != cell->adjacent)
        return;

    for (int k = 0; k < n; k++)
        open_cell(g, near[k]);
    check_win(g);
}

static void toggle_mark(Game *g, int row, int col, CellState mark)
{
    if (finished(g) || !inside(g, row, col))
        return;

    Cell *cell = &g->cells[row * g->cols + col];
    if (cell->state == CELL_REVEALED)
        return;

    g->flags -= cell->state == CELL_FLAG;
    cell->state = (uint8_t)(cell->state == mark ? CELL_HIDDEN : mark);
    g->flags += cell->state == CELL_FLAG;
}

void game_toggle_flag(Game *g, int row, int col)
{
    toggle_mark(g, row, col, CELL_FLAG);
}

void game_toggle_question(Game *g, int row, int col)
{
    toggle_mark(g, row, col, CELL_QUESTION);
}

bool parse_u64(const char *text, uint64_t *out)
{
    if (!*text || strspn(text, "0123456789") != strlen(text))
        return false;

    errno = 0;
    unsigned long long value = strtoull(text, NULL, 10);
    if (errno == ERANGE || value > UINT64_MAX)
        return false;
    *out = value;
    return true;
}

bool parse_size(const char *text, int *rows, int *cols)
{
    char copy[16];
    size_t length = strlen(text);
    if (length >= sizeof copy)
        return false;
    memcpy(copy, text, length + 1);

    char *sep = strchr(copy, 'x');
    if (!sep)
        return false;
    *sep = '\0';

    uint64_t r, c;
    if (!parse_u64(copy, &r) || !parse_u64(sep + 1, &c) ||
        r > MAX_ROWS || c > MAX_COLS || r < MIN_SIDE || c < MIN_SIDE)
        return false;
    *rows = (int)r;
    *cols = (int)c;
    return true;
}
