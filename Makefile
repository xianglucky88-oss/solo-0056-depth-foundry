CC = clang
CFLAGS = -std=c17 -O2 -Wall -Wextra -Werror -Isrc
CORE = $(wildcard src/*.c)
HEADERS = $(wildcard src/*.h)
APP = $(wildcard app/*.m)

.PHONY: all clean test
all: build/DepthFoundry.app/Contents/MacOS/DepthFoundry

build/DepthFoundry.app/Contents/MacOS/DepthFoundry: $(CORE) $(HEADERS) $(APP) app/Info.plist
	mkdir -p $(@D)
	cp app/Info.plist build/DepthFoundry.app/Contents/Info.plist
	$(CC) $(CFLAGS) -fobjc-arc $(CORE) $(APP) -framework Cocoa -framework UniformTypeIdentifiers -o $@

build/checkpoint-test: tests/checkpoint_test.c $(CORE) $(HEADERS)
	mkdir -p $(@D)
	$(CC) $(CFLAGS) tests/checkpoint_test.c $(CORE) -lm -o $@

test: build/checkpoint-test
	./build/checkpoint-test

clean:
	rm -rf build
