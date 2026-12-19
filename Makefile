CC = clang

# TODO: remove `-g -fno-omit-frame-pointer` and add `-DNDEBUG` when done building the compiler, bloats the binary massively
CF = -std=c23 -Isrc -Wall -Wextra -O2 -flto -march=native -D_DEFAULT_SOURCE -g -fno-omit-frame-pointer
DF = -DDEBUG_MODE
LF = -lpthread -lLLVM -lffi -fuse-ld=lld -Wl,--threads=12

SRC_DIR = src
BUILD_DIR = build
BIN_DIR = $(BUILD_DIR)/bin

STD_PATH = $(HOME)/.local/lily

BINARY = $(BIN_DIR)/lilyc

SRCS = $(shell find $(SRC_DIR) -name "*.c")
HDRS = $(shell find $(SRC_DIR) -name "*.h")
OBJS = $(SRCS:$(SRC_DIR)/%.c=$(BUILD_DIR)/%.o)


$(BINARY): $(OBJS) | $(BIN_DIR)
	$(CC) $(CF) $(LF) -o $@ $(OBJS)
	rm -rf $(STD_PATH)
	mkdir -p $(STD_PATH)
	cp -r ./stdlib/core $(STD_PATH)/core
	cp -r ./stdlib/lily $(STD_PATH)/lily
	cp -r ./stdlib/libc $(STD_PATH)/libc

$(BUILD_DIR)/%.o: $(SRC_DIR)/%.c | $(BUILD_DIR)
	mkdir -p $(dir $@)
	$(CC) $(CF) -c $< -o $@

$(BUILD_DIR):
	mkdir -p $@

$(BIN_DIR): | $(BUILD_DIR)
	mkdir -p $@

.PHONY: debug
debug: CF += $(DF)
debug: $(BINARY)

.PHONY: format 
format:
	clang-format -i $(SRCS)
	clang-format -i $(HDRS)

.PHONY: clean
clean:
	rm -rvf $(BUILD_DIR)
	rm -rvf $(BIN_DIR)
