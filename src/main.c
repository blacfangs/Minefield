#include "game.h"
#include "terminal.h"
#include "ui.h"

#include <ctype.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <time.h>
#include <unistd.h>

#ifndef VERSION
#define VERSION "dev"
#endif

typedef struct {
    Level level;
    bool start_now, fixed_seed;
    uint64_t seed;
} Options;

typedef struct {
    View view;
    const Options *options;
    double banked, since; /* seconds played; start of the running interval */
    bool running;
} App;

static const char usage[] =
    "Usage: minefield [options]\n\n"
    "  --difficulty NAME   beginner, intermediate or expert\n"
    "  --size ROWSxCOLS    custom board, 5x5 to 24x60 (needs --mines)\n"
    "  --mines N           1 to ROWS*COLS-1 (needs --size)\n"
    "  --seed N            reproducible boards\n"
    "  --help              show this text\n"
    "  --version           show the version\n\n"
    "Set NO_COLOR to disable colour.\n";

static void fail(const char *message, const char *detail)
{
    fprintf(stderr, "minefield: %s%s%s\nTry 'minefield --help'.\n",
            message, detail ? ": " : "", detail ? detail : "");
    exit(2);
}

static Options parse_options(int argc, char **argv)
{
    static const char *const names[] = {"beginner", "intermediate", "expert"};
    Options o = {.level = ui_levels[0]};
    const char *difficulty = NULL, *size = NULL, *mines = NULL;

    for (int i = 1; i < argc; i++) {
        const char *arg = argv[i];
        if (!strcmp(arg, "--help")) {
            fputs(usage, stdout);
            exit(0);
        }
        if (!strcmp(arg, "--version")) {
            puts("minefield " VERSION);
            exit(0);
        }
        if (strcmp(arg, "--difficulty") && strcmp(arg, "--size") &&
            strcmp(arg, "--mines") && strcmp(arg, "--seed"))
            fail("unknown argument", arg);
        if (++i == argc)
            fail("missing value for", arg);

        if (!strcmp(arg, "--difficulty"))
            difficulty = argv[i];
        else if (!strcmp(arg, "--size"))
            size = argv[i];
        else if (!strcmp(arg, "--mines"))
            mines = argv[i];
        else if (parse_u64(argv[i], &o.seed))
            o.fixed_seed = true;
        else
            fail("invalid seed", argv[i]);
    }

    if (difficulty && (size || mines))
        fail("--difficulty cannot be combined with --size or --mines", NULL);
    if (!size != !mines)
        fail("--size and --mines must be used together", NULL);

    if (difficulty) {
        int i = 0;
        while (i < LEVEL_COUNT && strcmp(difficulty, names[i]))
            i++;
        if (i == LEVEL_COUNT)
            fail("unknown difficulty", difficulty);
        o.level = ui_levels[i];
        o.start_now = true;
    }
    if (size) {
        uint64_t count;
        o.level.name = "CUSTOM";
        if (!parse_size(size, &o.level.rows, &o.level.cols))
            fail("size must be ROWSxCOLS from 5x5 to 24x60", size);
        if (!parse_u64(mines, &count) || count > MAX_CELLS ||
            !game_config_valid(o.level.rows, o.level.cols, (int)count))
            fail("mine count must be 1 to ROWS*COLS-1", mines);
        o.level.mines = (int)count;
        o.start_now = true;
    }
    return o;
}

static double now(void)
{
    struct timespec t;
    clock_gettime(CLOCK_MONOTONIC, &t);
    return (double)t.tv_sec + (double)t.tv_nsec / 1e9;
}

/* The clock runs only while a game is live and its board is on screen. */
static void update_clock(App *app, bool visible)
{
    View *v = &app->view;
    bool run = v->screen == SCREEN_GAME && v->game.status == GAME_PLAYING &&
               !v->confirming && visible;
    double t = now();

    if (app->running)
        app->banked += t - app->since;
    app->since = t;
    app->running = run;
    v->seconds = (long)app->banked;
}

static void start_game(App *app, Level level)
{
    View *v = &app->view;
    uint64_t seed = app->options->seed;

    if (!app->options->fixed_seed) {
        struct timespec t;
        clock_gettime(CLOCK_REALTIME, &t);
        seed = (uint32_t)((uint64_t)t.tv_nsec ^ ((uint64_t)t.tv_sec << 20) ^
                          ((uint64_t)getpid() << 8));
    }
    v->level = level;
    game_new(&v->game, level.rows, level.cols, level.mines, seed);
    v->row = level.rows / 2;
    v->col = level.cols / 2;
    v->screen = SCREEN_GAME;
    v->confirming = false;
    v->seconds = 0;
    app->banked = 0;
    app->running = false;
}

static void show_help(View *v)
{
    v->help_return = v->screen;
    v->screen = SCREEN_HELP;
}

static bool menu_key(App *app, int key)
{
    View *v = &app->view;

    if (key == KEY_UP || key == 'w' || key == 'k')
        v->choice = (v->choice + LEVEL_COUNT - 1) % LEVEL_COUNT;
    else if (key == KEY_DOWN || key == 's' || key == 'j')
        v->choice = (v->choice + 1) % LEVEL_COUNT;
    else if (key >= '1' && key <= '3')
        start_game(app, ui_levels[v->choice = key - '1']);
    else if (key == KEY_ENTER || key == ' ')
        start_game(app, ui_levels[v->choice]);
    else if (key == 'p')
        show_help(v);
    else if (key == 'q' || key == KEY_ESC)
        return false;
    return true;
}

static void game_key(App *app, int key)
{
    View *v = &app->view;
    Game *g = &v->game;
    bool over = g->status == GAME_WON || g->status == GAME_LOST;

    if (v->confirming) {
        if (key == 'y')
            v->screen = SCREEN_MENU;
        if (key == 'y' || key == 'n' || key == KEY_ESC)
            v->confirming = false;
        return;
    }

    switch (key) {
    case KEY_UP: case 'w': case 'k':
        v->row = (v->row + g->rows - 1) % g->rows;
        break;
    case KEY_DOWN: case 's': case 'j':
        v->row = (v->row + 1) % g->rows;
        break;
    case KEY_LEFT: case 'a': case 'h':
        v->col = (v->col + g->cols - 1) % g->cols;
        break;
    case KEY_RIGHT: case 'd': case 'l':
        v->col = (v->col + 1) % g->cols;
        break;
    case KEY_ENTER:
        if (over)
            v->screen = SCREEN_REPORT;
        else
            game_reveal(g, v->row, v->col);
        break;
    case ' ': game_reveal(g, v->row, v->col); break;
    case 'f': game_toggle_flag(g, v->row, v->col); break;
    case '?': game_toggle_question(g, v->row, v->col); break;
    case 'c': game_chord(g, v->row, v->col); break;
    case 'r': start_game(app, v->level); break;
    case '1': case '2': case '3':
        start_game(app, ui_levels[v->choice = key - '1']);
        break;
    case 'p': show_help(v); break;
    case 'q': case KEY_ESC:
        if (g->status == GAME_PLAYING)
            v->confirming = true;
        else
            v->screen = SCREEN_MENU;
        break;
    default: break;
    }
}

/* Returns false when the player quits. */
static bool handle_key(App *app, int key, bool visible)
{
    View *v = &app->view;

    if (key < 256)
        key = tolower(key);
    if (!visible) /* never act on a board the player cannot see */
        return key != 'q' && key != KEY_ESC;

    switch (v->screen) {
    case SCREEN_MENU:
        return menu_key(app, key);
    case SCREEN_HELP:
        v->screen = v->help_return;
        break;
    case SCREEN_REPORT:
        if (key == 'r')
            start_game(app, v->level);
        else if (key == KEY_ENTER)
            v->screen = SCREEN_GAME;
        else if (key == 'q' || key == KEY_ESC)
            v->screen = SCREEN_MENU;
        break;
    case SCREEN_GAME:
        game_key(app, key);
        break;
    }
    return true;
}

int main(int argc, char **argv)
{
    static char frame[1 << 16], previous[1 << 16];
    Options options = parse_options(argc, argv);
    static App app;
    const char *no_color = getenv("NO_COLOR");

    app.options = &options;
    app.view.colour = !(no_color && *no_color);
    if (!term_open()) {
        fputs("minefield: an interactive terminal is required\n", stderr);
        return 1;
    }
    if (options.start_now)
        start_game(&app, options.level);

    size_t previous_length = 0;
    bool playing = true;
    while (playing && !term_should_quit()) {
        int rows, cols;
        term_size(&rows, &cols);
        update_clock(&app, ui_fits(&app.view, rows, cols));

        size_t length = ui_render(&app.view, rows, cols, frame, sizeof frame);
        bool clear = term_take_resize();
        if (clear)
            term_write("\x1b[2J", 4);
        if (clear || length != previous_length ||
            memcmp(frame, previous, length)) {
            term_write(frame, length);
            memcpy(previous, frame, length);
            previous_length = length;
        }

        int key = term_read_key(200);
        if (key == KEY_EOF)
            break;
        if (key != KEY_NONE) {
            term_size(&rows, &cols);
            bool visible = ui_fits(&app.view, rows, cols);
            update_clock(&app, visible);
            playing = handle_key(&app, key, visible);
        }
    }
    term_close();
    return 0;
}
