#ifndef TERMINAL_H
#define TERMINAL_H

#include <stdbool.h>
#include <stddef.h>

enum {
    KEY_NONE = 0,
    KEY_UP = 256,
    KEY_DOWN,
    KEY_LEFT,
    KEY_RIGHT,
    KEY_ENTER,
    KEY_ESC,
    KEY_EOF
};

bool term_open(void); /* raw mode, alternate screen, signal handlers */
void term_close(void);
void term_size(int *rows, int *cols);
void term_write(const char *data, size_t length);
int term_read_key(int timeout_ms);
bool term_should_quit(void);
bool term_take_resize(void); /* true once after a resize or resume */

#endif
