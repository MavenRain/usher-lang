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
NATIVE = src/c11.c src/c11-sample.c src/c11-gate.c
EMBEDDED = build/domain.c build/provider.c build/driver.c build/host.c build/bridge.c
EMBEDDED += build/adapter.c build/world.c
WRITERS = $(TARGET) src/run-wasm.c src/c11.c build/driver.c
SRC = src/main.c src/run.c src/run-wasm.c src/component.c $(NATIVE) $(FRONT) $(CUBE) $(TARGET) $(STORE)
SRC += src/tools/check.c src/tools/output.c src/tools/format.c src/tools/json.c src/tools/mcp.c
GATE = test/gate.c test/store.c test/run/check.c test/native/check.c test/component/check.c
WASMTIME_PREFIX ?= /opt/homebrew/opt/wasmtime
COMPONENT_HOST = test/component/host.c test/component/values.c
COMPONENT_DEPS = $(COMPONENT_HOST) test/component/values.h test/component/edges.h
COMPONENT_LIBS = -L$(WASMTIME_PREFIX)/lib -lwasmtime
COMPONENT_TESTS = build/component-host build/component-checked
# The pinned TinyCC needs SQLite objects first to bind stat once.
# Keep libraries after the sources that use them.
GATE_LINK = $(filter %.o,$(SQLITE_LIBS)) $(GATE) $(filter-out %.o,$(SQLITE_LIBS))
FRONT_TOOL = test/fronttool.c $(filter-out src/front/front.c src/front/lower.c,$(FRONT)) $(CUBE)
HEADERS = $(wildcard src/*.h src/front/*.h src/cube/*.h src/store/*.h)
TOOL_HEADERS = $(wildcard src/tools/*.h)
TOOL_TESTS = test/tools/command.c test/tools/wire.c
# The pipe client and SQLite both use close. Bind it once as for GATE_LINK.
TOOL_LINK = $(filter %.o,$(SQLITE_LIBS)) $(TOOL_TESTS) $(filter-out %.o,$(SQLITE_LIBS))
PROOF = $(filter-out src/proof/main.c,$(wildcard src/proof/*.c))
PROOF += src/run.c src/run-wasm.c src/component.c $(FRONT) $(CUBE) $(TARGET) src/store/hash.c
PROOF += build/domain.c build/provider.c build/adapter.c build/world.c
PROOF_HEADERS = $(HEADERS) $(wildcard src/proof/*.h)
PROOF_TESTS = $(wildcard test/execution/*.c)
PROOF_DEPS = $(PROOF_TESTS) test/execution/fixtures.h test/component/edges.h $(PROOF) $(PROOF_HEADERS)
PROOF_BINS = build/execution build/execution-test build/execution-crosscheck
# The local guard demo keeps the S13 checker and stdio server independent.
GUARD = src/guard/guard.c src/guard/wire.c src/tools/check.c src/tools/output.c
GUARD += $(FRONT) $(CUBE) src/verify.c build/domain.c build/pins.c
GUARD_HEADERS = $(HEADERS) src/tools/tools.h src/guard/guard.h src/guard/wire.h
GUARD_TESTS = test/guard/guard.c test/guard/discovery.c

.PHONY: build check check-terminal check-search check-embedding check-authority check-delivery
.PHONY: check-reader check-worked check-protocol check-run check-c11 check-component check-clang clean force-sqlite-flags

.PHONY: check-execution check-tools check-tokens

build: build/langc build/fronttool build/execution

build/sqlite.flags: force-sqlite-flags
	@mkdir -p build
	@printf '%s\n' '$(SQLITE_FLAGS)' > $@.tmp
	@cmp -s $@.tmp $@ && rm -f $@.tmp || mv $@.tmp $@

build/domain.c: domain/domain.lang gen/embed.c
	mkdir -p build
	$(TCC) -run gen/embed.c domain/domain.lang build/domain.c

build/provider.c: provider/simulator.lang gen/embed.c
	mkdir -p build
	$(TCC) -run gen/embed.c $< $@ provider

build/driver.c: src/c11-driver.inc gen/embed.c
	mkdir -p build
	$(TCC) -run gen/embed.c $< $@ driver

build/host.c: test/native/host.c gen/embed.c
	mkdir -p build
	$(TCC) -run gen/embed.c $< $@ host

build/bridge.c: test/run-wasm.mjs gen/embed.c
	mkdir -p build
	$(TCC) -run gen/embed.c $< $@ bridge

build/adapter.c: component/session.wat gen/embed.c
	mkdir -p build
	$(TCC) -run gen/embed.c $< $@ adapter

build/world.c: component/world.wit gen/embed.c
	mkdir -p build
	$(TCC) -run gen/embed.c $< $@ world

build/langc: $(SRC) $(HEADERS) $(TOOL_HEADERS) $(EMBEDDED) build/sqlite.flags $(SQLITE_DEPS)
	$(TCC) $(CFLAGS) $(SQLITE_CFLAGS) -o build/langc $(SRC) $(EMBEDDED) $(SQLITE_LIBS)

build/execution: src/proof/main.c $(PROOF) $(PROOF_HEADERS)
	$(TCC) $(CFLAGS) -o $@ $(filter %.c,$^)

build/execution-test: $(PROOF_DEPS)
	$(TCC) $(CFLAGS) -o $@ $(filter %.c,$^)

build/execution-crosscheck: $(PROOF_DEPS)
	$(CC) $(CFLAGS) -Wextra -Wswitch-enum -O3 -o $@ $(filter %.c,$^)

build/hash: test/hash.c src/store/hash.c src/store/hash.h
	mkdir -p build
	$(TCC) $(CFLAGS) -o $@ test/hash.c src/store/hash.c

build/fronttool: $(FRONT_TOOL) $(HEADERS)
	mkdir -p build
	$(TCC) $(CFLAGS) -o build/fronttool $(FRONT_TOOL)

build/gate: $(GATE) test/commands.h build/sqlite.flags $(SQLITE_DEPS)
	mkdir -p build
	$(TCC) $(CFLAGS) $(SQLITE_CFLAGS) -o $@ $(strip $(GATE_LINK))

build/tools-test: $(TOOL_TESTS) test/tools/test.h build/sqlite.flags $(SQLITE_DEPS)
	$(TCC) $(CFLAGS) $(SQLITE_CFLAGS) -o $@ $(strip $(TOOL_LINK))

build/token-count: test/tools/tokens.c src/store/hash.c src/store/hash.h
	mkdir -p build
	$(TCC) $(CFLAGS) -o $@ test/tools/tokens.c src/store/hash.c

check-tokens: build/token-count
	build/token-count "$(RANKS)" > build/tokens.tsv
	cmp docs/tokens/counts.tsv build/tokens.tsv

build/run-cases: test/run/cases.c test/component/edges.h $(FRONT) $(CUBE) $(WRITERS) build/domain.c $(HEADERS)
	$(TCC) $(CFLAGS) -o $@ $(filter %.c,$^)

build/component-host: $(COMPONENT_DEPS)
	mkdir -p build
	$(TCC) -std=c11 -Wall -Werror -I$(WASMTIME_PREFIX)/include -o $@ $(COMPONENT_HOST) $(COMPONENT_LIBS)

build/component-checked: $(COMPONENT_DEPS)
	mkdir -p build
	$(CC) -std=c11 -Wall -Wextra -Werror -pedantic-errors -Wconversion -Wvla -Wswitch-enum \
	  -O1 -fsanitize=address,undefined -fno-sanitize-recover=all -isystem $(WASMTIME_PREFIX)/include \
	  -o $@ $(COMPONENT_HOST) $(COMPONENT_LIBS)

build/interval: test/interval.c src/cube/interval.c src/front/base.c $(HEADERS)
	mkdir -p build
	$(TCC) $(CFLAGS) -o $@ $< src/cube/interval.c src/front/base.c

build/ir-check: test/ir-check.c $(WRITERS) src/front/base.c $(HEADERS)
	mkdir -p build
	$(TCC) $(CFLAGS) -o $@ $(filter %.c,$^)

build/native-bounds: test/native/bounds.c $(WRITERS) src/front/base.c $(HEADERS)
	mkdir -p build
	$(TCC) $(CFLAGS) -o $@ $(filter %.c,$^)

build/lower-test: test/lower.c src/front/lower.c $(filter-out test/fronttool.c,$(FRONT_TOOL)) src/verify.c $(HEADERS)
	mkdir -p build
	$(TCC) $(CFLAGS) -o $@ $(filter %.c,$^)

build/score: test/score.c src/cube/score.c src/cube/score.h
	mkdir -p build
	$(TCC) $(CFLAGS) -o $@ test/score.c src/cube/score.c

check-clang: $(EMBEDDED) build/pins.c
	$(CC) $(CLANG_FLAGS) $(SQLITE_CFLAGS) $(SRC) $(EMBEDDED)
	$(CC) $(CLANG_FLAGS) $(FRONT_TOOL)
	$(CC) $(CLANG_FLAGS) $(SQLITE_CFLAGS) $(GATE) test/hash.c test/interval.c test/ir-check.c test/lower.c test/score.c
	$(CC) $(CLANG_FLAGS) test/run/cases.c test/native/bounds.c test/component/fault.c
	$(CC) $(CLANG_FLAGS) -Wvla -Wconversion -pedantic-errors src/proof/*.c $(PROOF_TESTS)
	$(CC) $(CLANG_FLAGS) $(SQLITE_CFLAGS) -Wvla -Wconversion -pedantic-errors src/tools/*.c test/tools/*.c
	$(CC) $(CLANG_FLAGS) $(SQLITE_CFLAGS) -Wvla -Wconversion -pedantic-errors src/guard/*.c $(GUARD_TESTS) build/pins.c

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

check-run: build/langc build/gate build/run-cases
	mkdir -p build/check
	build/gate --run

check-c11: check-run build/ir-check build/native-bounds
	build/ir-check
	mkdir -p build/check/native
	build/gate --c11

check-component: check-c11 $(COMPONENT_TESTS)
	mkdir -p build/check/component
	build/gate --component

# Reuse the exact recordings checked by the three backends. Also run
# the C11 host on the extra packed controls from the component gate.
define execution_checks
mkdir -p build/check/execution
$(TCC) -std=c11 -Wall -Werror -o build/check/execution/edges build/check/native/anyDraft.c test/native/host.c
build/check/execution/edges batch < build/check/component/edges.in > build/check/execution/edges.out
cmp build/check/component/edges.answers build/check/execution/edges.out
build/execution-test
build/execution-crosscheck proofs
endef

check-execution: check-component $(PROOF_BINS)
	$(execution_checks)

define tool_checks
mkdir -p build/check/tools
build/tools-test
build/token-count
endef

check-tools: build/langc build/tools-test build/token-count
	$(tool_checks)

check: build/langc build/fronttool build/gate build/hash build/interval build/score build/ir-check build/native-bounds build/lower-test build/run-cases $(COMPONENT_TESTS) check-clang $(PROOF_BINS) build/tools-test build/token-count
	rm -rf build/check
	mkdir -p build/check
	build/hash
	build/interval
	build/score
	build/ir-check
	build/lower-test
	build/fronttool
	build/gate
	build/gate --run
	mkdir -p build/check/native
	build/gate --c11
	mkdir -p build/check/component
	build/gate --component
	$(execution_checks)
	$(tool_checks)
	$(MAKE) --no-print-directory check-guard

build/pins.c: examples/skill/4-pins.lang gen/embed.c
	mkdir -p build
	$(TCC) -run gen/embed.c $< $@ pins

build/guard-demo: src/guard/demo.c $(GUARD) $(GUARD_HEADERS)
	$(TCC) $(CFLAGS) -o $@ src/guard/demo.c $(GUARD)

build/guard-test: $(GUARD_TESTS) test/guard/test.h $(GUARD) $(GUARD_HEADERS) build/sqlite.flags $(SQLITE_DEPS)
	$(TCC) $(CFLAGS) $(SQLITE_CFLAGS) -o $@ $(filter %.o,$(SQLITE_LIBS)) $(GUARD_TESTS) $(GUARD) $(filter-out %.o,$(SQLITE_LIBS))

.PHONY: check-guard
check-guard: build/langc build/guard-test build/guard-demo
	$(CC) $(CLANG_FLAGS) $(SQLITE_CFLAGS) -Wvla -Wconversion -pedantic-errors src/guard/*.c $(GUARD_TESTS) build/pins.c
	mkdir -p build/check/guard
	build/langc check --json test/guard/release.lang > build/check/guard/release.json
	build/langc fmt --check test/guard/release.lang
	build/langc mcp < test/guard/newer.jsonl > build/check/guard/newer.out
	build/langc mcp < test/guard/older.jsonl > build/check/guard/older.out
	build/guard-demo quote > build/check/guard/quote.http
	build/guard-demo mock < test/guard/valid.txt > build/check/guard/valid.http
	build/guard-demo mock < test/guard/missing.txt > build/check/guard/missing.http
	build/guard-demo measure > build/check/guard/totals.out
	build/guard-test

clean:
	rm -rf build
