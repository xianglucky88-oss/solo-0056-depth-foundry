CC = clang
CFLAGS = -std=c17 -O2 -Wall -Wextra -Werror -Isrc
CORE = $(wildcard src/*.c)
HEADERS = $(wildcard src/*.h)
APP = $(wildcard app/*.m)
TEST_BIN = build/paint_tests

.PHONY: all clean test
all: build/DepthFoundry.app/Contents/MacOS/DepthFoundry

build/DepthFoundry.app/Contents/MacOS/DepthFoundry: $(CORE) $(HEADERS) $(APP) app/Info.plist
	mkdir -p $(@D)
	cp app/Info.plist build/DepthFoundry.app/Contents/Info.plist
	$(CC) $(CFLAGS) -fobjc-arc $(CORE) $(APP) -framework Cocoa -framework UniformTypeIdentifiers -o $@

# Core logic has no AppKit dependency, so the paint suite builds on any C toolchain.
test: $(TEST_BIN)
	./$(TEST_BIN)

$(TEST_BIN): $(CORE) $(HEADERS) tests/paint_tests.c
	mkdir -p $(@D)
	$(CC) $(CFLAGS) $(CORE) tests/paint_tests.c -lm -o $@

clean:
	rm -rf build
