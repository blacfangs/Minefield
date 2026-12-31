#include "ui.h"

#include <stdarg.h>
#include <stdio.h>
#include <string.h>

const Level ui_levels[LEVEL_COUNT] = {
    {"BEGINNER", 9, 9, 10},
    {"INTERMEDIATE", 16, 16, 40},
    {"EXPERT", 16, 30, 99},
};

#define PANEL_MIN 68
#define TEXT_WIDTH 68

typedef enum {
    PLAIN, ACCENT, MUTED, AMBER, RED, BRIGHT, CURSOR, BOOM, NUMBER /* 1..8 */
} Style;

typedef struct {
    char *out;
    size_t size, length;
    bool colour;
    int left, used; /* margin, and columns written on the current line */
} Frame;

static void emit(Frame *f, const char *text)
{
    size_t n = strlen(text);
    if (f->length + n < f->size) {
        memcpy(f->out + f->length, text, n);
        f->length += n;
    }
}

static void style(Frame *f, Style s)
{
    static const char *const colour[] = {
        "0", "36", "90", "33", "31", "1;97", "1;7;36", "1;97;41",
        "94", "32", "91", "35", "95", "96", "97", "37"};
    static const char *const mono[] = {
        "0", "1", "0", "1", "1", "1", "1;7", "1;7",
        "0", "0", "0", "0", "0", "0", "0", "0"};
    char code[16];

    snprintf(code, sizeof code, "\x1b[0;%sm", (f->colour ? colour : mono)[s]);
    emit(f, code);
}

/* All on-screen text is ASCII, so bytes equal columns. */
static void put(Frame *f, Style s, const char *format, ...)
{
    char text[256];
    va_list args;

    va_start(args, format);
    vsnprintf(text, sizeof text, format, args);
    va_end(args);

    style(f, s);
    emit(f, text);
    f->used += (int)strlen(text);
}

static void begin(Frame *f)
{
    char pad[24];
    f->used = 0;
    if (f->left > 0) {
        snprintf(pad, sizeof pad, "\x1b[%dC", f->left);
        emit(f, pad);
    }
}

static void end(Frame *f)
{
    emit(f, "\x1b[0m\x1b[K\r\n");
}

static void line(Frame *f, Style s, const char *text)
{
    begin(f);
    put(f, s, "%s", text);
    end(f);
}

static void centred(Frame *f, Style s, int width, const char *text)
{
    int pad = (width - (int)strlen(text)) / 2;
    begin(f);
    put(f, PLAIN, "%*s", pad > 0 ? pad : 0, "");
    put(f, s, "%s", text);
    end(f);
}

static void rule(Frame *f, int width, char fill)
{
    char bar[160];
    memset(bar, fill, (size_t)width - 2);
    bar[width - 2] = '\0';
    begin(f);
    put(f, MUTED, "+%s+", bar);
    end(f);
}

static void open_row(Frame *f)
{
    begin(f);
    put(f, MUTED, "| ");
}

static void close_row(Frame *f, int width)
{
    put(f, PLAIN, "%*s", width - 1 - f->used, "");
    put(f, MUTED, "|");
    end(f);
}

static void clock_text(long seconds, char out[24])
{
    snprintf(out, 24, "%02ld:%02ld", seconds / 60, seconds % 60);
}

static void wordmark(Frame *f)
{
    static const char *const art[] = {
        "#   #  ###  #   #  ####  ####  ###  ####  #     ### ",
        "## ##   #   ##  #  #     #      #   #     #     #  #",
        "# # #   #   # # #  ###   ###    #   ###   #     #  #",
        "#   #   #   #  ##  #     #      #   #     #     #  #",
        "#   #  ###  #   #  ####  #     ###  ####  ####  ### "};

    for (int i = 0; i < 5; i++)
        centred(f, ACCENT, TEXT_WIDTH, art[i]);
}

static void draw_menu(Frame *f, const View *v)
{
    line(f, PLAIN, "");
    wordmark(f);
    centred(f, MUTED, TEXT_WIDTH,
            "---------------  FIELD CLEARANCE CONSOLE  ---------------");
    centred(f, MUTED, TEXT_WIDTH, "\\ | /");
    centred(f, AMBER, TEXT_WIDTH, "--(*)--");
    centred(f, MUTED, TEXT_WIDTH, "/ | \\");
    line(f, PLAIN, "");

    for (int i = 0; i < LEVEL_COUNT; i++) {
        const Level *level = &ui_levels[i];
        bool selected = i == v->choice;
        begin(f);
        put(f, PLAIN, "%14s", "");
        put(f, selected ? ACCENT : MUTED, "%s", selected ? "> " : "  ");
        put(f, selected ? CURSOR : PLAIN, " %d  %-12s ", i + 1, level->name);
        put(f, MUTED, "   %2d x %-2d   %2d mines",
            level->rows, level->cols, level->mines);
        end(f);
    }
    line(f, PLAIN, "");
    centred(f, MUTED, TEXT_WIDTH,
            "up/down select    enter deploy    p help    q quit");
}

static void draw_help(Frame *f)
{
    static const char *const keys[][2] = {
        {"Arrows  WASD  HJKL", "move the cursor"},
        {"Space  Enter", "reveal a tile"},
        {"F", "place or remove a flag"},
        {"?", "place or remove a question mark"},
        {"C", "chord: open neighbours of a satisfied number"},
        {"R", "new board, same difficulty"},
        {"1  2  3", "beginner, intermediate, expert"},
        {"P", "pause and show this page"},
        {"Q  Esc", "back to the menu"},
        {"Ctrl+C", "quit at once"}};

    rule(f, TEXT_WIDTH, '=');
    open_row(f);
    put(f, ACCENT, "OPERATIONS MANUAL");
    put(f, MUTED, "    clock stopped");
    close_row(f, TEXT_WIDTH);
    rule(f, TEXT_WIDTH, '-');
    for (size_t i = 0; i < sizeof keys / sizeof *keys; i++) {
        open_row(f);
        put(f, BRIGHT, "%-20s", keys[i][0]);
        put(f, PLAIN, "%s", keys[i][1]);
        close_row(f, TEXT_WIDTH);
    }
    rule(f, TEXT_WIDTH, '-');
    open_row(f);
    put(f, MUTED, "# hidden  . clear  F flag  ? unsure  * mine  @ hit  X bad flag");
    close_row(f, TEXT_WIDTH);
    rule(f, TEXT_WIDTH, '=');
    centred(f, MUTED, TEXT_WIDTH, "press any key to return");
}

static void draw_report(Frame *f, const View *v)
{
    const Game *g = &v->game;
    bool won = g->status == GAME_WON;
    char time[24];
    clock_text(v->seconds, time);

    line(f, PLAIN, "");
    rule(f, TEXT_WIDTH, '=');
    centred(f, won ? ACCENT : RED, TEXT_WIDTH,
            won ? "*  F I E L D   C L E A R E D  *"
                : "@  D E T O N A T I O N  @");
    rule(f, TEXT_WIDTH, '-');

    static const char *const labels[] = {"Result", "Difficulty", "Board",
                                         "Time", "Seed"};
    char values[5][48];
    snprintf(values[0], sizeof values[0], "%s", won ? "victory" : "defeat");
    snprintf(values[1], sizeof values[1], "%s", v->level.name);
    snprintf(values[2], sizeof values[2], "%d x %d, %d mines",
             g->rows, g->cols, g->mines);
    snprintf(values[3], sizeof values[3], "%s", time);
    snprintf(values[4], sizeof values[4], "%llu", (unsigned long long)g->seed);

    for (int i = 0; i < 5; i++) {
        open_row(f);
        put(f, MUTED, "%14s%-14s", "", labels[i]);
        put(f, BRIGHT, "%s", values[i]);
        close_row(f, TEXT_WIDTH);
    }
    rule(f, TEXT_WIDTH, '=');
    centred(f, MUTED, TEXT_WIDTH,
            "r new board    enter view field    q menu");
}

/* The glyph and style of one tile, ignoring the cursor. */
static char tile(const Game *g, int row, int col, Style *s)
{
    const Cell *cell = game_cell(g, row, col);
    bool lost = g->status == GAME_LOST;

    if (lost && row * g->cols + col == g->exploded) {
        *s = BOOM;
        return '@';
    }
    if (lost && cell->state == CELL_FLAG && !cell->mine) {
        *s = RED;
        return 'X';
    }
    if (lost && cell->mine && cell->state != CELL_FLAG) {
        *s = RED;
        return '*';
    }
    switch (cell->state) {
    case CELL_FLAG:     *s = AMBER; return 'F';
    case CELL_QUESTION: *s = BRIGHT; return '?';
    case CELL_HIDDEN:   *s = PLAIN; return '#';
    default:
        *s = cell->adjacent ? (Style)(NUMBER + cell->adjacent - 1) : MUTED;
        return cell->adjacent ? (char)('0' + cell->adjacent) : '.';
    }
}

static int panel_width(const Game *g)
{
    int needed = g->cols * 2 + 7;
    return needed > PANEL_MIN ? needed : PANEL_MIN;
}

static void draw_game(Frame *f, const View *v)
{
    const Game *g = &v->game;
    int width = panel_width(g);
    int inset = (width - 4 - (g->cols * 2 + 1)) / 2;
    bool over = g->status == GAME_WON || g->status == GAME_LOST;
    char time[24];
    clock_text(v->seconds, time);

    rule(f, width, '=');
    open_row(f);
    put(f, AMBER, "(*) ");
    put(f, ACCENT, "M I N E F I E L D");
    put(f, BRIGHT, "%*s", width - 3 - f->used, v->level.name);
    close_row(f, width);
    rule(f, width, '-');

    open_row(f);
    put(f, MUTED, "MINES ");
    put(f, BRIGHT, "%03d", g->mines - g->flags);
    put(f, MUTED, "  FLAGS ");
    put(f, AMBER, "%03d/%03d", g->flags, g->mines);
    put(f, MUTED, "  SAFE ");
    put(f, BRIGHT, "%3d", game_safe_remaining(g));
    put(f, MUTED, "  TIME ");
    put(f, BRIGHT, "%s", time);
    put(f, MUTED, "  R%02d C%02d", v->row + 1, v->col + 1);
    close_row(f, width);
    rule(f, width, '-');

    /* Each tile is a gap plus a glyph; the gaps beside the cursor become
     * brackets, so the cursor stays visible without colour. */
    for (int r = 0; r < g->rows; r++) {
        open_row(f);
        put(f, PLAIN, "%*s", inset, "");
        for (int c = 0; c <= g->cols; c++) {
            const char *gap = " ";
            if (r == v->row && c == v->col)
                gap = "[";
            else if (r == v->row && c == v->col + 1)
                gap = "]";
            put(f, ACCENT, "%s", gap);
            if (c == g->cols)
                break;

            Style s;
            char glyph = tile(g, r, c, &s);
            if (r == v->row && c == v->col && s != BOOM)
                s = CURSOR;
            put(f, s, "%c", glyph);
        }
        close_row(f, width);
    }
    rule(f, width, '-');

    begin(f);
    if (v->confirming)
        put(f, AMBER, " !! Abandon this field? Press Y to confirm, N to resume.");
    else if (g->status == GAME_READY)
        put(f, ACCENT, " >> STANDBY   the first tile you open is always safe");
    else if (g->status == GAME_PLAYING)
        put(f, ACCENT, " >> ACTIVE    sweep in progress");
    else
        put(f, g->status == GAME_WON ? ACCENT : RED,
            " >> %s  %s  seed %llu",
            g->status == GAME_WON ? "CLEARED  " : "DETONATED", time,
            (unsigned long long)g->seed);
    end(f);

    begin(f);
    put(f, MUTED, "%s", over
        ? " enter report  r new board  1/2/3 difficulty  p help  q menu"
        : " arrows move  space open  f flag  ? mark  c chord  p help  q menu");
    emit(f, "\x1b[0m\x1b[K");
}

static void screen_size(const View *v, int *width, int *height)
{
    *width = TEXT_WIDTH;
    switch (v->screen) {
    case SCREEN_MENU:
    case SCREEN_HELP:   *height = 18; break;
    case SCREEN_REPORT: *height = 12; break;
    default:
        *width = panel_width(&v->game);
        *height = v->game.rows + 8;
        break;
    }
}

bool ui_fits(const View *v, int term_rows, int term_cols)
{
    int width, height;
    screen_size(v, &width, &height);
    return term_cols >= width && term_rows >= height;
}

size_t ui_render(const View *v, int term_rows, int term_cols,
                 char *out, size_t size)
{
    Frame f = {.out = out, .size = size, .colour = v->colour};
    int width, height;
    screen_size(v, &width, &height);

    emit(&f, "\x1b[H");
    if (!ui_fits(v, term_rows, term_cols)) {
        char need[64], have[64];
        snprintf(need, sizeof need, "need %dx%d", width, height);
        snprintf(have, sizeof have, "have %dx%d", term_cols, term_rows);
        line(&f, AMBER, "Terminal too small");
        line(&f, PLAIN, need);
        line(&f, PLAIN, have);
        line(&f, MUTED, "Resize, or q");
    } else {
        f.left = (term_cols - width) / 2;
        switch (v->screen) {
        case SCREEN_MENU:   draw_menu(&f, v); break;
        case SCREEN_HELP:   draw_help(&f); break;
        case SCREEN_REPORT: draw_report(&f, v); break;
        default:            draw_game(&f, v); break;
        }
    }
    emit(&f, "\x1b[J");
    return f.length;
}
