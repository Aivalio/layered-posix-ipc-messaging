# Makefile
#
# Layout:
#   src/      source files (.c)
#   include/  header files (.h)
#   tests/    test files (.c)
#   build/    compiled object files (.o)
#   bin/      compiled executables

CC      = gcc
CFLAGS  = -Wall -Wextra -O2 -pthread -I$(INC_DIR)
LDFLAGS = -lrt

BIN_DIR   = bin
BUILD_DIR = build
SRC_DIR   = src
TEST_DIR  = tests
INC_DIR   = include

SHM_DEV_PATH = /dev/shm/cwi_shm

# Object file for common.c inside build/
COMMON_OBJ  = $(BUILD_DIR)/common.o
COMMON_DEPS = $(INC_DIR)/common.h $(INC_DIR)/errexit.h

# All executables
BINS = \
	$(BIN_DIR)/start \
	$(BIN_DIR)/proc \
	$(BIN_DIR)/enc \
	$(BIN_DIR)/chan \
	$(BIN_DIR)/test_common \
	$(BIN_DIR)/test_chain

all: $(BINS)

# --- Create output directories if missing ---
$(BIN_DIR):
	mkdir -p $(BIN_DIR)

$(BUILD_DIR):
	mkdir -p $(BUILD_DIR)

# --- Shared object (placed in build/) ---
$(COMMON_OBJ): $(SRC_DIR)/common.c $(COMMON_DEPS) | $(BUILD_DIR)
	$(CC) $(CFLAGS) -c -o $@ $<

# --- Executables (placed in bin/) ---
$(BIN_DIR)/start: $(SRC_DIR)/start.c $(COMMON_OBJ) $(COMMON_DEPS) | $(BIN_DIR)
	$(CC) $(CFLAGS) -o $@ $(SRC_DIR)/start.c $(COMMON_OBJ) $(LDFLAGS)

$(BIN_DIR)/proc: $(SRC_DIR)/proc.c $(COMMON_OBJ) $(COMMON_DEPS) | $(BIN_DIR)
	$(CC) $(CFLAGS) -o $@ $(SRC_DIR)/proc.c $(COMMON_OBJ) $(LDFLAGS)

$(BIN_DIR)/enc: $(SRC_DIR)/enc.c $(COMMON_OBJ) $(COMMON_DEPS) | $(BIN_DIR)
	$(CC) $(CFLAGS) -o $@ $(SRC_DIR)/enc.c $(COMMON_OBJ) $(LDFLAGS)

$(BIN_DIR)/chan: $(SRC_DIR)/chan.c $(COMMON_OBJ) $(COMMON_DEPS) | $(BIN_DIR)
	$(CC) $(CFLAGS) -o $@ $(SRC_DIR)/chan.c $(COMMON_OBJ) $(LDFLAGS)

$(BIN_DIR)/test_common: $(TEST_DIR)/test_common.c $(COMMON_OBJ) $(COMMON_DEPS) | $(BIN_DIR)
	$(CC) $(CFLAGS) -o $@ $(TEST_DIR)/test_common.c $(COMMON_OBJ) $(LDFLAGS)

$(BIN_DIR)/test_chain: $(TEST_DIR)/test_chain.c $(COMMON_OBJ) $(COMMON_DEPS) | $(BIN_DIR)
	$(CC) $(CFLAGS) -o $@ $(TEST_DIR)/test_chain.c $(COMMON_OBJ) $(LDFLAGS)

# --- Convenience targets ---
test: $(BIN_DIR)/test_common
	./$(BIN_DIR)/test_common

# --- Cleanup ---
clean:
	rm -rf $(BIN_DIR) $(BUILD_DIR)
	-rm -f $(SHM_DEV_PATH)

.PHONY: all test clean