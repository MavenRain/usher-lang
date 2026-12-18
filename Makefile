# Build usher-lang with TinyCC. See README.md.
TCC ?= tcc
CC ?= cc
SQLITE_CFLAGS ?=
SQLITE_LIBS ?= -lsqlite3
SQLITE_DEPS = $(filter %.o %.a %.c %.so %.dylib,$(SQLITE_LIBS))
SQLITE_FLAGS := $(TCC)|$(SQLITE_CFLAGS)|$(SQLITE_LIBS)
CFLAGS = -std=c99 -Wall -Werror -Isrc
CLANG_FLAGS = -std=c99 -Wall -Wextra -Wswitch-enum -Werror -fsyntax-only -Isrc
FRONT = src/front/base.c src/front/lexer.c src/front/parser.c src/front/front.c src/front/eval.c src/front/check.c src/front/safety.c src/front/lower.c
TARGET = src/wasm.c src/verify.c
CUBE = src/cube/interval.c src/cube/term.c src/cube/kernel.c src/cube/kan.c src/cube/logic.c src/cube/glue.c src/cube/affine.c src/cube/data.c
CUBE += src/cube/embed.c src/cube/score.c src/cube/authority.c
STORE = src/store/store.c src/store/db.c src/store/graph.c src/store/query.c src/store/export.c src/store/encode.c src/store/decode.c src/store/hash.c
SRC = src/main.c $(FRONT) $(CUBE) $(TARGET) $(STORE)
FRONT_TOOL = test/fronttool.c $(filter-out src/front/front.c src/front/lower.c,$(FRONT)) $(CUBE)
HEADERS = $(wildcard src/*.h src/front/*.h src/cube/*.h src/store/*.h)

.PHONY: build check check-terminal check-search check-embedding check-authority check-delivery
.PHONY: check-reader check-worked check-protocol check-clang clean force-sqlite-flags

build: build/langc build/fronttool

build/sqlite.flags: force-sqlite-flags
	@mkdir -p build
	@printf '%s\n' '$(SQLITE_FLAGS)' > $@.tmp
	@cmp -s $@.tmp $@ && rm -f $@.tmp || mv $@.tmp $@

build/domain.c: domain/domain.lang gen/embed.c
	mkdir -p build
	$(TCC) -run gen/embed.c domain/domain.lang build/domain.c

build/langc: $(SRC) $(HEADERS) build/domain.c build/sqlite.flags $(SQLITE_DEPS)
	$(TCC) $(CFLAGS) $(SQLITE_CFLAGS) -o build/langc $(SRC) build/domain.c $(SQLITE_LIBS)

build/hash: test/hash.c src/store/hash.c src/store/hash.h
	mkdir -p build
	$(TCC) $(CFLAGS) -o $@ test/hash.c src/store/hash.c

build/fronttool: $(FRONT_TOOL) $(HEADERS)
	mkdir -p build
	$(TCC) $(CFLAGS) -o build/fronttool $(FRONT_TOOL)

build/gate: test/gate.c test/store.c test/commands.h build/sqlite.flags $(SQLITE_DEPS)
	mkdir -p build
	$(TCC) $(CFLAGS) $(SQLITE_CFLAGS) -o $@ test/gate.c test/store.c $(SQLITE_LIBS)

build/interval: test/interval.c src/cube/interval.c src/front/base.c $(HEADERS)
	mkdir -p build
	$(TCC) $(CFLAGS) -o $@ $< src/cube/interval.c src/front/base.c

build/ir-check: test/ir-check.c $(TARGET) $(HEADERS)
	mkdir -p build
	$(TCC) $(CFLAGS) -o $@ $< $(TARGET)

build/lower-test: test/lower.c src/front/lower.c $(filter-out test/fronttool.c,$(FRONT_TOOL)) src/verify.c $(HEADERS)
	mkdir -p build
	$(TCC) $(CFLAGS) -o $@ $(filter %.c,$^)

build/score: test/score.c src/cube/score.c src/cube/score.h
	mkdir -p build
	$(TCC) $(CFLAGS) -o $@ test/score.c src/cube/score.c

check-clang: build/domain.c
	$(CC) $(CLANG_FLAGS) $(SQLITE_CFLAGS) $(SRC) build/domain.c
	$(CC) $(CLANG_FLAGS) $(FRONT_TOOL)
	$(CC) $(CLANG_FLAGS) $(SQLITE_CFLAGS) test/gate.c test/store.c test/hash.c test/interval.c test/ir-check.c test/lower.c test/score.c

check-terminal: build/langc build/gate
	mkdir -p build/check
	build/gate --terminal

check-search: build/langc build/gate
	mkdir -p build/check
	build/gate --search

check-embedding: build/langc build/gate build/score
	mkdir -p build/check
	build/score
	build/gate --embedding

check-authority: build/langc build/gate
	mkdir -p build/check
	build/gate --authority

check-delivery: build/langc build/gate
	mkdir -p build/check
	build/gate --delivery

check-reader: build/langc build/gate
	mkdir -p build/check
	build/gate --reader

check-worked: build/langc build/gate
	mkdir -p build/check
	build/gate --worked

check-protocol: build/langc build/gate
	mkdir -p build/check
	build/gate --protocol

check: build/langc build/fronttool build/gate build/hash build/interval build/score build/ir-check build/lower-test check-clang
	rm -rf build/check
	mkdir -p build/check
	build/hash
	build/interval
	build/score
	build/ir-check
	build/lower-test
	build/fronttool
	build/gate

clean:
	rm -rf build
