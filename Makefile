CC = clang
CFLAGS = -std=c17 -O2 -Wall -Wextra -Werror -Isrc
CORE = $(wildcard src/*.c)
HEADERS = $(wildcard src/*.h)
APP = $(wildcard app/*.m)
TEST_CORE = $(filter-out src/test_%.c,$(CORE))

.PHONY: all clean test
all: build/DepthFoundry.app/Contents/MacOS/DepthFoundry

build/DepthFoundry.app/Contents/MacOS/DepthFoundry: $(TEST_CORE) $(HEADERS) $(APP) app/Info.plist
	mkdir -p $(@D)
	cp app/Info.plist build/DepthFoundry.app/Contents/Info.plist
	$(CC) $(CFLAGS) -fobjc-arc $(TEST_CORE) $(APP) -framework Cocoa -framework UniformTypeIdentifiers -o $@

# 纯 C 核心在非 macOS 平台也可用系统 C 编译器验证：make test CC=gcc
build/test/test_%: src/test_%.c $(TEST_CORE) $(HEADERS)
	mkdir -p build/test
	$(CC) $(CFLAGS) $(TEST_CORE) $< -lpthread -lm -o $@

test: build/test/test_scheduler build/test/test_view_logic build/test/test_thin_edge build/test/test_stress
	@for t in $^; do echo "== $$t =="; ./$$t || exit 1; done

clean:
	rm -rf build
