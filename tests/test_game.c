#include "game.h"

#include <stdio.h>

static int checks, failures;

#define CHECK(cond)                                                   \
    do {                                                              \
        checks++;                                                     \
        if (!(cond)) {                                                \
            failures++;                                               \
            printf("FAIL %s:%d  %s\n", __FILE__, __LINE__, #cond);    \
        }                                                             \
    } while (0)

static Game g;

static int mine_count(void)
{
    int n = 0;
    for (int i = 0; i < g.rows * g.cols; i++)
        n += g.cells[i].mine;
    return n;
}

static bool counts_correct(void)
{
    for (int r = 0; r < g.rows; r++)
        for (int c = 0; c < g.cols; c++) {
            int n = 0;
            for (int dr = -1; dr <= 1; dr++)
                for (int dc = -1; dc <= 1; dc++) {
                    const Cell *x = game_cell(&g, r + dr, c + dc);
                    n += (dr || dc) && x && x->mine;
                }
            if (n != game_cell(&g, r, c)->adjacent)
                return false;
        }
    return true;
}

static void test_placement(void)
{
    static const int sizes[][2] = {{5, 5}, {9, 9}, {16, 30}, {24, 60}, {5, 60}};

    for (size_t s = 0; s < sizeof sizes / sizeof *sizes; s++) {
        int r = sizes[s][0], c = sizes[s][1];
        int densities[] = {1, r * c / 8, r * c / 2, r * c - 1};
        for (int d = 0; d < 4; d++) {
            CHECK(game_new(&g, r, c, densities[d], 42u + (uint64_t)d));
            CHECK(mine_count() == densities[d]);
            CHECK(counts_correct());
        }
    }

    static Game other;
    game_new(&g, 16, 30, 99, 123456);
    game_new(&other, 16, 30, 99, 123456);
    int same = 0;
    for (int i = 0; i < 480; i++)
        same += g.cells[i].mine == other.cells[i].mine;
    CHECK(same == 480);
    game_new(&other, 16, 30, 99, 123457);
    for (same = 0; same < 480; same++)
        if (g.cells[same].mine != other.cells[same].mine)
            break;
    CHECK(same < 480);
}

static void test_first_click(void)
{
    for (uint64_t seed = 0; seed < 500; seed++) {
        int row = (int)(seed % 9), col = (int)(seed * 7 % 9);
        game_new(&g, 9, 9, seed % 2 ? 80 : 40, seed);
        int before = mine_count();
        game_reveal(&g, row, col);
        CHECK(g.status != GAME_LOST);
        CHECK(!game_cell(&g, row, col)->mine);
        CHECK(mine_count() == before && counts_correct());
    }
}

static void test_reveal_and_flood(void)
{
    const char *map = "....." "....." "....." "...**" ".....";
    CHECK(game_load(&g, 5, 5, map));
    CHECK(game_cell(&g, 2, 2)->adjacent == 1);
    CHECK(game_cell(&g, 4, 4)->adjacent == 2);

    game_reveal(&g, 2, 3); /* numbered tile: opens only itself */
    CHECK(g.revealed == 1 && g.status == GAME_PLAYING);

    game_load(&g, 5, 5, map);
    game_toggle_flag(&g, 0, 4);
    game_toggle_question(&g, 0, 3);
    game_reveal(&g, 0, 0);
    CHECK(game_cell(&g, 0, 4)->state == CELL_FLAG);
    CHECK(game_cell(&g, 0, 3)->state == CELL_REVEALED);
    CHECK(game_cell(&g, 3, 3)->state == CELL_HIDDEN);
    CHECK(g.revealed == 20 && game_safe_remaining(&g) == 3);

    game_new(&g, 24, 60, 1, 7); /* largest possible fill */
    game_reveal(&g, 0, 0);
    CHECK(g.revealed >= 1430);
}

static void test_marks(void)
{
    game_load(&g, 5, 5, "*...." "....." "....." "....." ".....");
    game_toggle_flag(&g, 0, 0);
    game_toggle_flag(&g, 1, 1);
    CHECK(g.flags == 2);
    game_reveal(&g, 0, 0); /* flags block reveals */
    CHECK(g.status == GAME_READY && g.revealed == 0);
    game_toggle_question(&g, 1, 1);
    CHECK(g.flags == 1 && game_cell(&g, 1, 1)->state == CELL_QUESTION);
    game_toggle_question(&g, 1, 1);
    game_toggle_flag(&g, 0, 0);
    CHECK(g.flags == 0 && game_cell(&g, 1, 1)->state == CELL_HIDDEN);
}

static void test_win_and_loss(void)
{
    const char *map = "*...." "....." "....." "....." ".....";
    game_load(&g, 5, 5, map);
    game_reveal(&g, 4, 4);
    CHECK(g.status == GAME_WON && g.flags == 1);
    CHECK(game_cell(&g, 0, 0)->state == CELL_FLAG);
    game_toggle_flag(&g, 0, 0); /* finished games are frozen */
    CHECK(g.flags == 1);

    game_load(&g, 5, 5, map);
    game_reveal(&g, 1, 1);
    game_reveal(&g, 0, 0);
    CHECK(g.status == GAME_LOST && g.exploded == 0);
    game_reveal(&g, 4, 4);
    CHECK(g.revealed == 1);
}

static void test_chord(void)
{
    const char *map = "*...." "....." "....." "....." "....*";

    game_load(&g, 5, 5, map);
    game_reveal(&g, 1, 1);
    game_chord(&g, 1, 1); /* no flags yet */
    CHECK(g.revealed == 1);
    game_toggle_flag(&g, 0, 0);
    game_chord(&g, 1, 1);
    CHECK(g.status == GAME_WON);

    game_load(&g, 5, 5, map);
    game_reveal(&g, 1, 1);
    game_toggle_flag(&g, 0, 1); /* wrong tile */
    game_chord(&g, 1, 1);
    CHECK(g.status == GAME_LOST && g.exploded == 0);

    game_load(&g, 5, 5, map);
    game_reveal(&g, 1, 1);
    game_toggle_flag(&g, 0, 0);
    game_toggle_flag(&g, 0, 1); /* too many flags */
    game_chord(&g, 1, 1);
    CHECK(g.revealed == 1 && g.status == GAME_PLAYING);
}

static void test_validation_and_bounds(void)
{
    int r, c;
    uint64_t n;

    CHECK(!game_config_valid(4, 9, 1) && !game_config_valid(9, 61, 1));
    CHECK(!game_config_valid(25, 9, 1) && !game_config_valid(9, 9, 0));
    CHECK(!game_config_valid(9, 9, 81) && game_config_valid(9, 9, 80));
    CHECK(!game_new(&g, 0, 0, 0, 1));
    CHECK(!game_load(&g, 5, 5, "..."));
    CHECK(parse_size("12x16", &r, &c) && r == 12 && c == 16);
    CHECK(!parse_size("12", &r, &c) && !parse_size("x16", &r, &c));
    CHECK(!parse_size("12x16x2", &r, &c) && !parse_size("-9x9", &r, &c));
    CHECK(!parse_size("99999999999999999999x9", &r, &c));
    CHECK(parse_u64("18446744073709551615", &n) && n == UINT64_MAX);
    CHECK(!parse_u64("18446744073709551616", &n));
    CHECK(!parse_u64("", &n) && !parse_u64("+1", &n) && !parse_u64("1a", &n));

    game_new(&g, 5, 5, 3, 1);
    CHECK(!game_cell(&g, -1, 0) && !game_cell(&g, 0, 5));
    game_reveal(&g, -1, 0);
    game_reveal(&g, 5, 5);
    game_chord(&g, 0, -1);
    game_toggle_flag(&g, 9, 9);
    CHECK(g.status == GAME_READY && g.flags == 0);
}

int main(void)
{
    test_placement();
    test_first_click();
    test_reveal_and_flood();
    test_marks();
    test_win_and_loss();
    test_chord();
    test_validation_and_bounds();
    printf("%d checks, %d failures\n", checks, failures);
    return failures != 0;
}
