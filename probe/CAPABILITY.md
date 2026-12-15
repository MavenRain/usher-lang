# TinyCC and the arithmetic kit

On 2026-12-15 we rebuilt the kit from seed `3ce46d5` in a fresh
directory on AArch64 Darwin 25.4.0. TinyCC 0.9.28rc (mob@0fb54300)
embedded the domain and compiled the driver with C99, `-Wall` and
`-Werror`. See [PIN](../PIN) for the tool versions. The compiler and
fixtures in the seed are unchanged.

## 1. Commands and Wasm emission

From a built checkout, use the following commands separately. To
measure a command, prefix it with
`probe/guard.py --rss-mb 3072 --timeout 90 --`. This is the kit's
existing process and memory monitor. It polls the process group.
It also reports the largest child. A short run can end between polls.

| Command | Observation |
|---|---|
| `build/langc check examples/entries.lang` | `ok`, exit 0 |
| `build/langc eval examples/entries.lang addPrice 19 23` | `42` |
| `build/langc build examples/entries.lang -o build/entries.wasm` | 1366 bytes, exit 0 |
| `wasm-validate build/entries.wasm` | Exit 0 |
| `wasm-objdump -x build/entries.wasm` | Ten exports, i64 arguments and results for addition |
| `node test/run-wasm.mjs build/entries.wasm addPrice 19 23` | `42` |

The driver writes the Wasm module itself. For first-order `Nat` or
`Flag` entries, `build/langc eval` accepts decimal CLI arguments and
prints the scalar result (`Nat`, `0` or `1` for `Flag`, or `trap`).
For non-entry definitions invoked with no CLI arguments, it prints the
surface-syntax normal form via `value_print` (bounded by `PRINT_MAX` 65536 bytes in
`src/front/check.c` and `PRINT_DEPTH_MAX` 200 in `src/front/eval.c`,
reporting `EVAL_PRINT` on truncation). The command list also offers
`ir` and `abi`. These exports predate the planned `run` ABI.

## 2. Input and memory

Giving `check` both `examples/entries.lang` and `examples/laws.lang`
returned `USAGE`, exit 2. Pass one source file per check. The host
embeds the domain at build time.

| Limit | Evidence |
|---|---|
| Source size | An input of 1048576 spaces checked. One more space gave `IO_SIZE`, exit 2. |
| Wasm memory | The emitted memory declares 1 initial page and at most 16384 pages of 64 KiB each. The declared maximum is 1 GiB. |
| Compiler arena | `src/main.c` sets a 1 GiB cap. We did not fill the arena. |
| Evaluator | `src/front/core.h` sets a depth of 2000 and fuel of 20000000 steps. These are source constants. |

The guard limit, kit settings and measured resident sizes answer
different questions. We did not test memory exhaustion. None of these
figures is a bound for a future kernel or a guarantee of safe execution.

## 3. Recursion

`test/check/rec.lang` gave `REFUSE_REC` for `loop`, exit 1. A Nat
`fold` in `square 7` computed 49. `examples/laws.lang` checked.

## 4. Numbers

The kit uses unsigned 64-bit naturals. `natAdd` and `natMul` can
overflow. `natSub` floors at zero. The evaluator returned 0 for
`discount 3 5`.

A C probe compiled and run by TinyCC observed 8 bits per byte.
Sizes in bytes were 1 for char, 2 for short, 4 for int, and 8 each
for long, long long, a pointer, size_t, int64_t and uint64_t.
Checked unsigned addition reached 18446744073709551615. Adding one
more reported overflow. Multiplying 4294967295 by 4294967297 reached
the same maximum. Squaring 4294967296 reported overflow. Multiplying
zero by the maximum gave zero.

## 5. Result boundary

For `scale`, the evaluator prints a `Nat` (entry evaluation prints a
`Nat`, `0` or `1` for `Flag`, or `trap`). Node calls the Wasm export. Both gave
18446744073709551615 for `scale 4294967295 4294967297`. A larger
source literal gave `LEX_NAT_RANGE`. For
`addPrice 18446744073709551615 1` both printed `trap`. The evaluator
also printed `EVAL_OVERFLOW`. Matching traps count as agreement in
the kit gate. The kit still fails R1.

## 6. One cost sample

Generate N lines of `def probeK : Nat := K` with decimal K from 0
through N minus one. End every line with LF. Check the file, build
it and call the last export with no arguments. Each cell gives wall
seconds and peak child MiB from the guard. Other machine load was
uncontrolled. These single observations include startup.

| Operation | N = 100, 2380 bytes | N = 1000, 25780 bytes |
|---|---|---|
| Check | 0.211 s, 1.9 MiB | 0.111 s, 4.2 MiB |
| Build | 0.123 s, 2.0 MiB | 0.239 s, 4.9 MiB |
| Node | 1.169 s, 41.9 MiB, result 99 | 1.064 s, 40.5 MiB, result 999 |

The largest child in the host work was an external `errand-lang`
fixture generator check kept outside this repository at 252.7 MiB
(used to generate the N = 100, N = 1000 and 1 MiB test inputs). No
run reached the guard limit.

## 7. Families

The family `box A = Option A` checked at `Type 0`. The term
`some 7` at `box Nat` eliminated to 7. The test used the kit's
existing constructor. It gives no new user declaration rule.

## 8. Dependent pairs

The projections in `examples/sigma.lang` checked. We expected the
following eta test to fail. The checker accepted it twice.

```text
def eta : (s : Sigma (n : Nat) (Eq Nat n n)) ->
  Eq (Sigma (n : Nat) (Eq Nat n n)) (pack (witness s) (payload s)) s :=
  fun (s : Sigma (n : Nat) (Eq Nat n n)) => refl
```

Replacing the reconstructed pair with `pack 0 refl` gave `TYPE_REFL`,
as expected. Only this family was probed; `src/front/eval.c`
(`conv_pair`) implements general `Prod` and `Sigma` eta against
neutrals.

## 9. Equality

`examples/equality.lang` checked `Eq`, `refl`, `symm`, `trans`,
`transport` and `cong` at Nat indices. The negative control in
`test/check/bad-refl.lang` failed with `TYPE_REFL` for 1201 and 1200.

## 10. Axioms

`test/check/axiom.lang` gave `REFUSE_AXIOM` for `magic`, exit 1.
There is no axiom listing command.

These checks establish kit behaviour only. The S2 checker must still
justify twisted dimensions, Kan operations, transport for indexed
tickets, Glue and the safety of all accepted entries.
