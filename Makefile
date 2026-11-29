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

# 纯 C 核心的剖切验收测试，不依赖 Cocoa，可在 macOS/Linux 上运行
test: build/section_test
	./build/section_test

build/section_test: $(CORE) $(HEADERS) tests/section_test.c
	mkdir -p build
	$(CC) $(CFLAGS) $(CORE) tests/section_test.c -lm -o $@

clean:
	rm -rf build
