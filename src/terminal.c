#include "terminal.h"

#include <errno.h>
#include <poll.h>
#include <signal.h>
#include <stdlib.h>
#include <string.h>
#include <sys/ioctl.h>
#include <termios.h>
#include <unistd.h>

#define ENTER_SCREEN "\x1b[?1049h\x1b[?25l\x1b[?7l\x1b[2J"
#define LEAVE_SCREEN "\x1b[0m\x1b[?7h\x1b[?25h\x1b[?1049l"

static struct termios saved;
static bool active;
static volatile sig_atomic_t quit_signal, resized, suspend_requested;

static void on_signal(int sig)
{
    if (sig == SIGWINCH)
        resized = 1;
    else if (sig == SIGTSTP)
        suspend_requested = 1;
    else
        quit_signal = sig;
}

void term_write(const char *data, size_t length)
{
    while (length > 0) {
        ssize_t n = write(STDOUT_FILENO, data, length);
        if (n < 0 && errno == EINTR)
            continue;
        if (n <= 0)
            return;
        data += n;
        length -= (size_t)n;
    }
}

static bool enter_raw(void)
{
    struct termios raw = saved;

    raw.c_iflag &= ~(tcflag_t)(IXON | ICRNL);
    raw.c_lflag &= ~(tcflag_t)(ECHO | ICANON | IEXTEN); /* ISIG stays on */
    raw.c_cc[VMIN] = 1;
    raw.c_cc[VTIME] = 0;
    if (tcsetattr(STDIN_FILENO, TCSAFLUSH, &raw) != 0)
        return false;
    active = true;
    term_write(ENTER_SCREEN, sizeof ENTER_SCREEN - 1);
    return true;
}

void term_close(void)
{
    if (!active)
        return;
    term_write(LEAVE_SCREEN, sizeof LEAVE_SCREEN - 1);
    tcsetattr(STDIN_FILENO, TCSAFLUSH, &saved);
    active = false;
}

bool term_open(void)
{
    static const int signals[] = {SIGINT, SIGTERM, SIGHUP, SIGQUIT,
                                  SIGWINCH, SIGTSTP};

    if (!isatty(STDIN_FILENO) || !isatty(STDOUT_FILENO) ||
        tcgetattr(STDIN_FILENO, &saved) != 0)
        return false;

    struct sigaction action;
    memset(&action, 0, sizeof action);
    action.sa_handler = on_signal;
    sigemptyset(&action.sa_mask);
    for (size_t i = 0; i < sizeof signals / sizeof *signals; i++)
        sigaction(signals[i], &action, NULL);

    atexit(term_close);
    return enter_raw();
}

static void handle_suspend(void)
{
    if (!suspend_requested)
        return;
    suspend_requested = 0;
    term_close();
    raise(SIGSTOP); /* execution resumes here after `fg` */
    enter_raw();
    resized = 1;
}

bool term_should_quit(void)
{
    return quit_signal != 0;
}

bool term_take_resize(void)
{
    bool was = resized != 0;
    resized = 0;
    return was;
}

void term_size(int *rows, int *cols)
{
    struct winsize ws;

    if (ioctl(STDOUT_FILENO, TIOCGWINSZ, &ws) == 0 && ws.ws_row && ws.ws_col) {
        *rows = ws.ws_row;
        *cols = ws.ws_col;
    } else {
        *rows = 24;
        *cols = 80;
    }
}

/* Returns a byte, -1 on timeout or interruption, -2 if input has closed. */
static int read_byte(int timeout_ms)
{
    struct pollfd fd = {.fd = STDIN_FILENO, .events = POLLIN};
    unsigned char byte;

    int ready = poll(&fd, 1, timeout_ms);
    if (ready <= 0)
        return -1;

    ssize_t n = read(STDIN_FILENO, &byte, 1);
    if (n == 1)
        return byte;
    return n < 0 && (errno == EINTR || errno == EAGAIN) ? -1 : -2;
}

/* Arrows arrive as ESC [ A or ESC O A. A lone ESC has nothing following it
 * within a few milliseconds. Unknown sequences are consumed and ignored. */
static int read_escape(void)
{
    int c = read_byte(40);
    if (c < 0)
        return KEY_ESC;
    if (c != '[' && c != 'O')
        return KEY_NONE;

    do {
        c = read_byte(40);
    } while (c >= 0x20 && c < 0x40);

    switch (c) {
    case 'A': return KEY_UP;
    case 'B': return KEY_DOWN;
    case 'C': return KEY_RIGHT;
    case 'D': return KEY_LEFT;
    default:  return KEY_NONE;
    }
}

int term_read_key(int timeout_ms)
{
    handle_suspend();

    int c = read_byte(timeout_ms);
    if (c == -2)
        return KEY_EOF;
    if (c < 0)
        return KEY_NONE;
    if (c == 27)
        return read_escape();
    if (c == '\r' || c == '\n')
        return KEY_ENTER;
    return c;
}
