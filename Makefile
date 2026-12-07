CC = gcc

MODE ?= dev

CFLAGS = -Wall -Wextra -Wpedantic
CFLAGS += -Isrc
CFLAGS += $(shell pkg-config --cflags openssl)

LDFLAGS = $(shell pkg-config --libs openssl)

SRC_DIR = src
BUILD_DIR = build/$(MODE)
TARGET = $(BUILD_DIR)/main.out

SRCS = cli.c dns_proxy.c http.c https.c main.c stringslice.c
OBJS = $(SRCS:%.c=$(BUILD_DIR)/%.o)
DEPS = $(OBJS:.o=.d)

ifeq ($(MODE),dev)
	CFLAGS += -g -O0 -fsanitize=address,undefined
	LDFLAGS += -fsanitize=address,undefined
endif

ifeq ($(MODE),release)
	CFLAGS += -O2
endif

.PHONY: all dev prod clean

all: $(TARGET)

dev:
	$(MAKE) MODE=dev

release:
	$(MAKE) MODE=release

$(TARGET): $(OBJS)
	$(CC) $(LDFLAGS) -o $@ $^

$(BUILD_DIR):
	mkdir -p $(BUILD_DIR)

$(BUILD_DIR)/%.o: $(SRC_DIR)/%.c | $(BUILD_DIR)
	$(CC) $(CFLAGS) -c $< -o $@

clean:
	rm -rf build
