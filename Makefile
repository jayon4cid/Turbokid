# ============================================================
# PLATINUM - Build System
# Linux / raylib / GCC
# ============================================================

CC = gcc

PROJECT = platinum
RAYLIB_DIR = vendor/raylib
RAYLIB_LIB = $(RAYLIB_DIR)/libraylib.a
BUILD_DIR = build

CFLAGS = -std=c11 -O2 -Wall -Wextra -Wno-unused-parameter
CPPFLAGS = -Isrc -I$(RAYLIB_DIR)

LDFLAGS =
UNAME_S := $(shell uname -s)
ifeq ($(UNAME_S),Linux)
  LDLIBS = -lGL -lm -lpthread -ldl -lrt -lX11
else ifeq ($(UNAME_S),Darwin)
  LDLIBS = -framework OpenGL -framework Cocoa -framework IOKit -framework CoreAudio -framework CoreVideo
else
  LDLIBS = -lopengl32 -lgdi32 -lwinmm -lws2_32
endif

# ============================================================
# SOURCE FILES
# ============================================================

SIM_SRC = \
	src/sim/player.c \
	src/sim/camera.c \
	src/sim/world.c \
	src/sim/actors.c \
	src/sim/boss.c

GAME_SRC = \
	src/main.c \
	src/gfx/render.c \
	$(SIM_SRC)

TEST_SRC = \
	tests/sim_test.c \
	$(SIM_SRC)

GAME_OBJ = $(patsubst %.c,$(BUILD_DIR)/%.o,$(GAME_SRC))
TEST_OBJ = $(patsubst %.c,$(BUILD_DIR)/%.o,$(TEST_SRC))

DEP_FILES = $(GAME_OBJ:.o=.d) $(TEST_OBJ:.o=.d)

# ============================================================
# TARGETS
# ============================================================

.PHONY: all clean run check release debug

all: $(PROJECT)

# ============================================================
# RAYLIB BUILD
# ============================================================
# PLATFORM_DESKTOP is raylib's own enum (a bare DESKTOP leaves its
# GRAPHICS variable unset and emits a broken -D to gcc)

$(RAYLIB_LIB):
	$(MAKE) -C $(RAYLIB_DIR) PLATFORM=PLATFORM_DESKTOP RAYLIB_RELEASE_PATH=.

# ============================================================
# COMPILE SOURCE FILES
# ============================================================

$(BUILD_DIR)/%.o: %.c
	@mkdir -p $(dir $@)
	$(CC) $(CPPFLAGS) $(CFLAGS) -MMD -MP -c $< -o $@

# ============================================================
# LINK GAME
# ============================================================

$(PROJECT): $(GAME_OBJ) $(RAYLIB_LIB)
	$(CC) $(LDFLAGS) -o $@ $(GAME_OBJ) $(RAYLIB_LIB) $(LDLIBS)

# ============================================================
# RUN GAME
# ============================================================

run: $(PROJECT)
	./$(PROJECT)

# ============================================================
# SIMULATION TESTS
# ============================================================

check: $(TEST_OBJ)
	$(CC) $(LDFLAGS) -o $(BUILD_DIR)/sim_test $(TEST_OBJ) -lm
	$(BUILD_DIR)/sim_test
	@echo "Simulation tests passed."

# ============================================================
# RELEASE BUILD
# ============================================================

release:
	$(MAKE) clean
	$(MAKE) CFLAGS="-std=c11 -O3 -DNDEBUG -Wall -Wextra -Wno-unused-parameter" all

# ============================================================
# DEBUG BUILD
# ============================================================

debug:
	$(MAKE) clean
	$(MAKE) CFLAGS="-std=c11 -O0 -g3 -Wall -Wextra -Wno-unused-parameter" all

# ============================================================
# CLEAN
# ============================================================

clean:
	rm -rf $(BUILD_DIR)
	rm -f $(PROJECT)
	$(MAKE) -C $(RAYLIB_DIR) clean 2>/dev/null || true

# ============================================================
# AUTOMATIC HEADER DEPENDENCIES
# ============================================================

-include $(DEP_FILES)
