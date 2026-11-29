CC = clang
CFLAGS = -std=c17 -O2 -Wall -Wextra -Werror -Isrc
CORE = $(wildcard src/*.c)
HEADERS = $(wildcard src/*.h)
APP = $(wildcard app/*.m)
TEST_BIN = build/shadow_test

.PHONY: all clean test
all: build/DepthFoundry.app/Contents/MacOS/DepthFoundry

build/DepthFoundry.app/Contents/MacOS/DepthFoundry: $(CORE) $(HEADERS) $(APP) app/Info.plist
	mkdir -p $(@D)
	cp app/Info.plist build/DepthFoundry.app/Contents/Info.plist
	$(CC) $(CFLAGS) -fobjc-arc $(CORE) $(APP) -framework Cocoa -framework UniformTypeIdentifiers -o $@

$(TEST_BIN): $(CORE) $(HEADERS) tests/shadow_test.c
	mkdir -p $(@D)
	$(CC) $(CFLAGS) $(CORE) tests/shadow_test.c -lm -o $@

test: $(TEST_BIN)
	$(TEST_BIN) tests/data/board_a.obj tests/data/board_b.obj

clean:
	rm -rf build
