CC = clang
CFLAGS = -std=c17 -O2 -Wall -Wextra -Werror -Isrc
CORE = $(wildcard src/*.c)
HEADERS = $(wildcard src/*.h)
APP = $(wildcard app/*.m)
TEST_CC ?= cc

.PHONY: all clean check
all: build/DepthFoundry.app/Contents/MacOS/DepthFoundry

build/DepthFoundry.app/Contents/MacOS/DepthFoundry: $(CORE) $(HEADERS) $(APP) app/Info.plist
	mkdir -p $(@D)
	cp app/Info.plist build/DepthFoundry.app/Contents/Info.plist
	$(CC) $(CFLAGS) -fobjc-arc $(CORE) $(APP) -framework Cocoa -framework UniformTypeIdentifiers -o $@

# 核心为纯 C17，可在无 Cocoa 的主机上验证边缘检查逻辑。
check: build/edge_test
	DF_FIXTURE_DIR=tests/fixtures build/edge_test

build/edge_test: tests/edge_test.c $(CORE) $(HEADERS)
	mkdir -p build
	$(TEST_CC) -std=c17 -O2 -Wall -Wextra -Werror -Isrc tests/edge_test.c $(CORE) -lm -o $@

clean:
	rm -rf build
