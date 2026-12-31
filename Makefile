VERSION  := 1.0.0
CC       ?= cc
CFLAGS   ?= -O2
WARNINGS := -Wall -Wextra -Wpedantic -Wshadow -Wconversion -Wstrict-prototypes
ALL_CFLAGS = -std=c11 $(WARNINGS) $(CFLAGS)
CPPFLAGS += -D_POSIX_C_SOURCE=200809L -DVERSION='"$(VERSION)"' -Isrc

BUILD := build
BIN   := $(BUILD)/minefield
TEST  := $(BUILD)/test_game
SRC   := $(wildcard src/*.c)
HDR   := $(wildcard src/*.h)

.PHONY: all test run sanitize clean

all: $(BIN)

$(BUILD):
	mkdir -p $@

$(BIN): $(SRC) $(HDR) Makefile | $(BUILD)
	$(CC) $(CPPFLAGS) $(ALL_CFLAGS) $(SRC) $(LDFLAGS) -o $@

$(TEST): tests/test_game.c src/game.c src/game.h Makefile | $(BUILD)
	$(CC) $(CPPFLAGS) $(ALL_CFLAGS) tests/test_game.c src/game.c $(LDFLAGS) -o $@

test: $(TEST)
	./$(TEST)

run: $(BIN)
	./$(BIN)

sanitize:
	$(MAKE) BUILD=$(BUILD)/sanitize \
	    CFLAGS="-O1 -g -fsanitize=address,undefined -fno-sanitize-recover=all" \
	    LDFLAGS="-fsanitize=address,undefined" all test

clean:
	rm -rf $(BUILD)
