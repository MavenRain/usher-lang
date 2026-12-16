# Working on usher-lang (S3)

S1 completed the [language contract](SPEC.md), the
[2026-12-15 rulings](docs/PLAN.md#12-questions-for-s1), the
[host probe](probe/CAPABILITY.md), [status](docs/STATUS.md) and
[validation](docs/VALIDATION.md). Read the [kernel rules](docs/KERNEL.md)
and [entry limits](docs/SAFETY.md) for S2. Read [checked storage](docs/STORAGE.md)
for S3. Start with
[when to use usher-lang](README.md#when-to-use-usher-lang).
Keep [the design](design/DESIGN.md) byte for byte. Use plain English
and ASCII hyphens in the other files.

## Commands

Work from the repository root. Use this checkout's `build/langc`.
A bare `langc` may run a different language. See [PIN](PIN) for
versions and the [kit guide](docs/host/README.md) for background.

| Command | Expected result |
|---|---|
| `make build` | TinyCC builds `build/langc` and `build/fronttool`. |
| `build/langc check test/cube/ticket.lang` | The ticket transport laws check. |
| `build/langc check examples/entries.lang` | The checker prints `ok`. |
| `build/langc eval examples/entries.lang addPrice 19 23` | The evaluator prints `42`. |
| `build/langc --db build/prices.db add examples/entries.lang` | A fresh store accepts 12 definitions. |
| `build/langc --db build/prices.db query callers addPrice` | The callers are `dbl` and `shareArms`. |
| `build/langc build examples/entries.lang -o build/entries.wasm` | The compiler writes a Wasm module. |
| `node test/run-wasm.mjs build/entries.wasm addPrice 19 23` | The Wasm export prints `42`. |
| `make check` | The full gate exits with status 0. Run it before handoff. |

Keep the overflow inputs. Report any mismatch with the input, expected
result and actual result. A trap on either side fails the comparison.
Keep proof declarations out of the ABI. The terminal examples in the
design describe future checks.

## Slices

These are milestones in [the plan](docs/PLAN.md), including commands
that do not exist yet.

| Slice | Status / planned work |
|---|---|
| S1 | Done (2026-12-15): settled the open questions, wrote [SPEC.md](SPEC.md) and probed TinyCC, SQLite and twisted pairs. |
| S2 | Check the [ruled interval](SPEC.md#2-equality-and-the-proof-kernel), cubical proofs, affine ticket use and safe lowering. See [status](docs/STATUS.md) for limits. |
| S3 | [Store checked definitions](docs/STORAGE.md) in SQLite. Update them in transactions. Query by name or hash and export a single file. |
| S4 | Check cell monads, duals, finite observational quotients and twisted finite monoids. Check the four-class report quotient. |
| S5 | Check targets, histories, samples and inventories with in-language provider code (Q3; simulator first is a proposal, order open). |
| S6 | Check evidence, queries, the pairing law, verdicts and the laws of interactions. |
| S7 | Check embedding spaces, valid vectors, scores, the union law, ranking and choice. |
| S8 | Check tickets, gates, delivery and its obligations. Replay the worked request and its five intervening events. |
| S9 | Produce a core Wasm executable exporting `run` with explicit host-operation imports for checked provider code. |
| S10 | Emit native C11 source. |
| S11 | Produce a WASI 0.2 component. |
| S12 | Prove executions with a hash-based STARK and WHIR. |
| S13 | Add `langc fmt`, `langc check --json`, `SKILL.md`, `langc mcp` and a token comparison with Python and Rust. |
| S14 | Prepare discovery, pricing and funding files. Offer one paid endpoint and measure usage. |

Support [MavenRain on GitHub Sponsors](https://github.com/sponsors/MavenRain).
