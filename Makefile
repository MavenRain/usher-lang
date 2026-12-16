# Build usher-lang with TinyCC. See README.md.
TCC ?= tcc
CC ?= cc
CFLAGS = -std=c99 -Wall -Werror -Isrc
CLANG_FLAGS = -std=c99 -Wall -Wextra -Wswitch-enum -Werror -fsyntax-only -Isrc
FRONT = src/front/base.c src/front/lexer.c src/front/parser.c src/front/front.c src/front/eval.c src/front/check.c src/front/safety.c src/front/lower.c
TARGET = src/wasm.c src/verify.c
CUBE = src/cube/interval.c src/cube/term.c src/cube/kernel.c src/cube/kan.c src/cube/logic.c src/cube/glue.c src/cube/affine.c
SRC = src/main.c $(FRONT) $(CUBE) $(TARGET)
FRONT_TOOL = test/fronttool.c $(filter-out src/front/front.c src/front/lower.c,$(FRONT)) $(CUBE)
HEADERS = $(wildcard src/*.h src/front/*.h src/cube/*.h)

.PHONY: build check check-clang clean

build: build/langc build/fronttool

build/domain.c: domain/domain.lang gen/embed.c
	mkdir -p build
	$(TCC) -run gen/embed.c domain/domain.lang build/domain.c

build/langc: $(SRC) $(HEADERS) build/domain.c
	$(TCC) $(CFLAGS) -o build/langc $(SRC) build/domain.c

build/fronttool: $(FRONT_TOOL) $(HEADERS)
	mkdir -p build
	$(TCC) $(CFLAGS) -o build/fronttool $(FRONT_TOOL)

build/gate: test/gate.c
	mkdir -p build
	$(TCC) $(CFLAGS) -o $@ $<

build/interval: test/interval.c src/cube/interval.c src/front/base.c $(HEADERS)
	mkdir -p build
	$(TCC) $(CFLAGS) -o $@ $< src/cube/interval.c src/front/base.c

build/ir-check: test/ir-check.c $(TARGET) $(HEADERS)
	mkdir -p build
	$(TCC) $(CFLAGS) -o $@ $< $(TARGET)

build/lower-test: test/lower.c src/front/lower.c $(filter-out test/fronttool.c,$(FRONT_TOOL)) src/verify.c $(HEADERS)
	mkdir -p build
	$(TCC) $(CFLAGS) -o $@ $(filter %.c,$^)

check-clang: build/domain.c
	$(CC) $(CLANG_FLAGS) $(SRC) build/domain.c
	$(CC) $(CLANG_FLAGS) $(FRONT_TOOL)
	$(CC) $(CLANG_FLAGS) test/gate.c test/interval.c test/ir-check.c test/lower.c

check: build/langc build/fronttool build/gate build/interval build/ir-check build/lower-test check-clang
	rm -rf build/check
	mkdir -p build/check
	build/interval
	build/ir-check
	build/lower-test
	build/fronttool
	build/gate

clean:
	rm -rf build
