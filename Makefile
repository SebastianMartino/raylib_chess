# Chess — raylib local two-player game
CC      = gcc
CFLAGS  = -std=c11 -Wall -Wextra -O2 -Iinclude -D_DEFAULT_SOURCE
LDFLAGS = -lraylib -lm

BUILD_DIR = build
OBJ_DIR   = $(BUILD_DIR)/obj
BIN_DIR   = $(BUILD_DIR)/bin

SRC    = src/main.c src/board.c src/moves.c src/game.c src/notation.c src/render.c src/input.c src/sound.c src/ai.c src/theme.c src/engine.c
OBJ    = $(patsubst src/%.c,$(OBJ_DIR)/%.o,$(SRC))
TARGET = $(BIN_DIR)/chess

.PHONY: all run clean dirs

all: dirs $(TARGET)

dirs:
	@mkdir -p $(OBJ_DIR) $(BIN_DIR)

$(TARGET): $(OBJ)
	$(CC) $(OBJ) -o $@ $(LDFLAGS)

$(OBJ_DIR)/%.o: src/%.c
	$(CC) $(CFLAGS) -c $< -o $@

run: $(TARGET)
	./$(TARGET)

clean:
	rm -rf $(BUILD_DIR) chess
