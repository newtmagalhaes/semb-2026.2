CC ?= cc
OPT ?= -O0
CFLAGS := -std=c11 $(OPT) -g -Wall -Wextra -Werror
CPPFLAGS := -I../Inc
BUILD_DIR := build

.PHONY: all size clean

all: $(BUILD_DIR)/bench_pc

$(BUILD_DIR):
	mkdir -p $(BUILD_DIR)

$(BUILD_DIR)/heap.o: ../Src/heap.c ../Inc/heap.h | $(BUILD_DIR)
	$(CC) $(CPPFLAGS) $(CFLAGS) -c $< -o $@

$(BUILD_DIR)/bench_pc.o: bench_pc.c ../Inc/heap.h | $(BUILD_DIR)
	$(CC) $(CPPFLAGS) $(CFLAGS) -c $< -o $@

$(BUILD_DIR)/bench_pc: $(BUILD_DIR)/bench_pc.o $(BUILD_DIR)/heap.o
	$(CC) $^ -o $@

size: $(BUILD_DIR)/bench_pc $(BUILD_DIR)/heap.o
	@size -m $(BUILD_DIR)/bench_pc
	@size -m $(BUILD_DIR)/heap.o

clean:
	rm -rf $(BUILD_DIR)
