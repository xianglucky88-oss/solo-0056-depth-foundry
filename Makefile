CC = clang
CFLAGS = -std=c17 -O2 -Wall -Wextra -Werror -Isrc
CORE = $(wildcard src/*.c)
HEADERS = $(wildcard src/*.h)
APP = $(wildcard app/*.m)
TEST_CC ?= cc

.PHONY: all clean test
all: build/DepthFoundry.app/Contents/MacOS/DepthFoundry

build/DepthFoundry.app/Contents/MacOS/DepthFoundry: $(CORE) $(HEADERS) $(APP) app/Info.plist
	mkdir -p $(@D)
	cp app/Info.plist build/DepthFoundry.app/Contents/Info.plist
	$(CC) $(CFLAGS) -fobjc-arc $(CORE) $(APP) -framework Cocoa -framework UniformTypeIdentifiers -o $@

test:
	$(TEST_CC) $(CFLAGS) tests/overlap_test.c $(CORE) -lm -o build/overlap_test
	./build/overlap_test
	$(TEST_CC) $(CFLAGS) tests/overlap_view_test.c $(CORE) -lm -o build/overlap_view_test
	./build/overlap_view_test

clean:
	rm -rf build
