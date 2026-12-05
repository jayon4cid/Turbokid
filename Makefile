# PLATINUM - A Rise-and-Fall Robot Epic
# Build: make            (builds vendored raylib, then the game)
# Test:  make check      (headless feel-contract tests, no display needed)

RAYLIB_DIR := vendor/raylib
RAYLIB_LIB := $(RAYLIB_DIR)/libraylib.a

CC      ?= cc
CFLAGS  := -std=c11 -O2 -Wall -Wextra -Wno-unused-parameter -Isrc -I$(RAYLIB_DIR)
LDFLAGS :=

# Linux/X11 link set; adjust for your platform (see vendor/raylib/README.md)
UNAME_S := $(shell uname -s)
ifeq ($(UNAME_S),Linux)
  LDLIBS := -lraylib -lGL -lm -lpthread -ldl -lrt -lX11
else ifeq ($(UNAME_S),Darwin)
  LDLIBS := -lraylib -framework OpenGL -framework Cocoa -framework IOKit -framework CoreAudio -framework CoreVideo
else
  LDLIBS := -lraylib -lopengl32 -lgdi32 -lwinmm -lws2_32
endif

SIM_SRC := src/sim/player.c src/sim/camera.c src/sim/world.c src/sim/actors.c src/sim/boss.c
GAME_SRC := src/main.c src/gfx/render.c $(SIM_SRC)

.PHONY: all check clean run

all: platinum

# raylib's Makefile wants its own enum (PLATFORM_DESKTOP), not DESKTOP:
# a wrong value leaves GRAPHICS unset and emits a bare -D to gcc.
# RAYLIB_RELEASE_PATH=. keeps the archive next to the flattened sources:
# upstream's default (../src) assumes an unflattened raylib checkout
$(RAYLIB_LIB):
	$(MAKE) -C $(RAYLIB_DIR) PLATFORM=PLATFORM_DESKTOP RAYLIB_RELEASE_PATH=.

platinum: $(GAME_SRC) $(RAYLIB_LIB)
	$(CC) $(CFLAGS) $(GAME_SRC) -o $@ -L$(RAYLIB_DIR) $(LDFLAGS) $(LDLIBS)

run: platinum
	./platinum

# Headless verification: sim is pure C + header-only raymath, so it
# compiles, links and runs with no display and no raylib library.
check:
	$(CC) $(CFLAGS) tests/sim_test.c $(SIM_SRC) -o /tmp/platinum_sim_test -lm
	/tmp/platinum_sim_test
	@$(CC) $(CFLAGS) -fsyntax-only src/main.c
	@$(CC) $(CFLAGS) -fsyntax-only src/gfx/render.c
	@echo "gfx/main syntax OK"

clean:
	rm -f platinum
	$(MAKE) -C $(RAYLIB_DIR) clean 2>/dev/null || true
