# S0 validation

On 2026-12-15, `make check` exited with status 0 on AArch64 Darwin
using the [versions in PIN](../PIN). TinyCC built `build/langc` and
`build/fronttool`. Clang checked both with warnings treated as errors.

| Check | Result |
|---|---|
| Sample programs | 10 checked, 0 failures |
| Expected parser refusals | 9 checked |
| Expected checker refusals | 19 checked |
| Evaluations | 32 checked |
| Lowering | 10 cases |
| Wasm modules | 13 validated and inspected |
| Evaluator compared with Wasm | 813 cases, 0 mismatches |
| Review and domain regressions | Both passed |

The first five [README commands](../README.md#try-the-sample) exited
with status 0 in this checkout. The checker printed `ok` and the
compiler wrote `build/entries.wasm`. The evaluator and the Wasm export
both printed `42` for `addPrice 19 23`.

With inputs `18446744073709551615` and `1`, both reported `trap`.
The evaluator also reported `EVAL_OVERFLOW`. Matching traps count as
agreement in this gate. The sample still fails requirement R1. These
tests cover the kit alone. They check no database, no terminal
provider, no query, no ticket and no proof.

## Design source

The design in `design/DESIGN.md` has a copy of `terminal-tabs.md`. That
file has 30562 bytes. Its SHA-256 is:
`578afc43827dec318aecf9fddf833c288f5812dee5c24351493a7c4b7554714a`.

The last 30562 bytes of `design/DESIGN.md` have the same SHA-256:
`578afc43827dec318aecf9fddf833c288f5812dee5c24351493a7c4b7554714a`.
The 12 lines before the heading "Finding the right terminal" are the
usher-lang preface. They are not part of the source.

The file `terminal-tabs.pdf` has this SHA-256:
`62fb2a824ee6a917a1c65bea229f3dba2d88a0fe5d6f55406dc83e3ac44f490f`.
S0 compared only the nine section headings between the PDF and the
Markdown copy. It did not compare the body text.
