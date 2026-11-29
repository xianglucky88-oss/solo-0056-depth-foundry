CC ?= clang
CFLAGS = -std=c17 -O2 -Wall -Wextra -Werror -Isrc
CORE = $(wildcard src/*.c)
HEADERS = $(wildcard src/*.h)
APP = $(wildcard app/*.m)

.PHONY: all clean test app

all: build/assembly_demo

build:
	mkdir -p build

build/assembly_demo: $(CORE) $(HEADERS) tests/assembly_demo.c | build
	$(CC) $(CFLAGS) $(CORE) tests/assembly_demo.c -lm -o $@

test: build/assembly_demo
	./build/assembly_demo

app: build/DepthFoundry.app/Contents/MacOS/DepthFoundry

build/DepthFoundry.app/Contents/MacOS/DepthFoundry: $(CORE) $(HEADERS) $(APP) app/Info.plist
	mkdir -p $(@D)
	cp app/Info.plist build/DepthFoundry.app/Contents/Info.plist
	$(CC) $(CFLAGS) -fobjc-arc $(CORE) $(APP) -framework Cocoa -framework UniformTypeIdentifiers -o $@

clean:
	rm -rf build
