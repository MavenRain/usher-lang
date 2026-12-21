# Working on usher-lang (through S14)

S1 completed the [language contract](SPEC.md), the
[2026-12-15 rulings](docs/PLAN.md#12-questions-for-s1), the
[host probe](probe/CAPABILITY.md), [status](docs/STATUS.md) and
[validation](docs/VALIDATION.md). Read the [kernel rules](docs/KERNEL.md)
and [entry limits](docs/SAFETY.md) for S2. Read [checked storage](docs/STORAGE.md)
for S3, [finite observations](docs/CELLS.md) for S4, the
[terminal simulator](docs/TERMINAL.md) for S5,
[search and interactions](docs/SEARCH.md) for S6,
[embeddings and choice](docs/EMBEDDING.md) for S7 and
[tickets and literal input](docs/AUTHORITY.md),
[simulated delivery](docs/DELIVERY.md), [reader exchange](docs/READER.md),
the [worked request](docs/WORKED.md) and
[finite observations of delivery](docs/OBSERVATIONS.md) for S8.
Read the [core interface](docs/RUN.md) and
[lowering proof](docs/LOWERING.md) for S9. Read the [native
interface and safety proof](docs/NATIVE.md) for S10. Read the
[WIT interface and adapter proof](docs/COMPONENT.md) for S11.
For S12 read the [execution format](docs/EXECUTION.md),
[argument](docs/ARGUMENT.md) and [security analysis](docs/SECURITY.md).
For S13 use the [skill](SKILL.md), [tool guide](docs/TOOLS.md)
and [token comparison](docs/TOKENS.md).
For S14 use the [local guard check](docs/DISCOVERY.md). Use only
synthetic inputs. Keep source, recordings and results private.
Start with
[when to use usher-lang](README.md#when-to-use-usher-lang).
Keep [the design](design/DESIGN.md) byte for byte. Use plain English
and ASCII hyphens in the other files.

## Commands

Work from the repository root. Use this checkout's `build/langc`.
A bare `langc` may run a different language. See [PIN](PIN) for
versions and the [kit guide](docs/host/README.md) for background.

| Command | Expected result |
|---|---|
| `make build` | TinyCC builds `build/langc`, `build/fronttool` and `build/execution`. |
| `build/langc check test/cube/ticket.lang` | The ticket transport laws check. |
| `build/langc check formers/cells.lang` | The cell and dual laws, finite contexts and report quotient check. |
| `make check-terminal` | Check the simulator and its clients, including refusals through files and SQLite. |
| `make check-search` | Check the search, finite query and interaction libraries and clients. Check each refusal through files and SQLite. |
| `make check-embedding` | Check exact scores, recorded exchanges, shortlists and finite score observers. Check refusals through files and SQLite. |
| `make check-authority` | Check ticket use, guards, gate evidence and literal input through files and SQLite. |
| `make check-delivery` | Check simulated focus, one-use delivery and a separate submit through files and SQLite. |
| `make check-reader` | Check the two readers, the exchange square and the refusals through files and SQLite. |
| `make check-worked` | Check the worked request and its five intervening events through files and SQLite. |
| `make check-protocol` | Check the five S8 observation clients, their finite bounds and their refusals through files and SQLite. |
| `make check-run` | Check the provider and its laws. Compare the evaluator and the Wasm draft on synthetic inputs. |
| `make check-c11` | Check generated C with TinyCC, strict Clang and sanitizers. Compare scalar and draft results with Wasm and evaluator controls. |
| `make check-component` | Validate the WIT world and the embedded core. Compare the component in Wasmtime with the evaluator, core Wasm and C11. |
| `make check-execution` | Check private synthetic recordings against the three targets. Prove completed calls and reject altered proofs and openings. |
| `make check-tools` | Check the examples, formatter, JSON reports, local MCP exchange and token input files. |
| `make check-guard` | Test discovery, the guard law, mock payment and synthetic counts locally. |
| `build/langc check --json examples/skill/4-pins.lang` | Both ticket laws check. Inspect the counts and any first failure. |
| `build/langc fmt --check examples/skill/3-slot.lang` | The file is canonical. Expect exit 0 and no output. |
| `build/langc check examples/entries.lang` | The checker prints `ok`. |
| `build/langc eval examples/entries.lang addPrice 19 23` | The evaluator prints `42`. |
| `build/langc --db build/prices.db add examples/entries.lang` | A fresh store accepts 12 definitions. |
| `build/langc --db build/prices.db query callers addPrice` | The callers are `dbl` and `shareArms`. |
| `build/langc build examples/entries.lang -o build/entries.wasm` | The compiler writes a Wasm module. |
| `node test/run-wasm.mjs build/entries.wasm addPrice 19 23` | The Wasm export prints `42`. |
| `make check` | The full gate exits with status 0. Run it before handoff. |

Keep the overflow inputs. Report any mismatch with the input, expected
result and actual result. A trap on either side fails the comparison.
Keep proof declarations out of the ABI. Use synthetic inputs for the
simulator. There is no desktop binding or live delivery in this slice.

## Slices

These are milestones in [the plan](docs/PLAN.md), including commands
that do not exist yet.

| Slice | Status / planned work |
|---|---|
| S1 | Done (2026-12-15): settled the open questions, wrote [SPEC.md](SPEC.md) and probed TinyCC, SQLite and twisted pairs. |
| S2 | Check the [ruled interval](SPEC.md#2-equality-and-the-proof-kernel), cubical proofs, affine ticket use and safe lowering. See [status](docs/STATUS.md) for limits. |
| S3 | [Store checked definitions](docs/STORAGE.md) in SQLite. Update them in transactions. Query by name or hash and export a single file. |
| S4 | Check [unary cells and duals](docs/CELLS.md), finite observational quotients, twisted finite monoids and the four report classes. |
| S5 | Check targets, histories, behaviours and indexed acquisition with the [in-language simulator](docs/TERMINAL.md). All macOS choices remain open. |
| S6 | Check [frozen catalogs, paired queries and completed interactions](docs/SEARCH.md). Use synthetic recordings. |
| S7 | Check [embeddings and choice](docs/EMBEDDING.md) on frozen evidence. Keep model calls outside proofs. |
| S8 | Check tickets, gates, delivery obligations and reader exchange. Replay the worked request and its five intervening events. Check the [finite images](docs/OBSERVATIONS.md). |
| S9 | [Run a simulated draft](docs/RUN.md) with checked provider code and two explicit imports in core Wasm. |
| S10 | [Emit hosted C11](docs/NATIVE.md) for scalars and the same simulated draft. |
| S11 | Wrap the same executable in a [WASI 0.2 component](docs/COMPONENT.md). |
| S12 | [Prove recorded executions](docs/EXECUTION.md) with a hash-based STARK and WHIR. Keep traces and openings private. |
| S13 | [Format and check source](docs/TOOLS.md) from files or local MCP calls. [Count tokens](docs/TOKENS.md) on fixed examples. |
| S14 | [Review discovery and funding](llms.txt). Test one proposed price and a guard check in process. |

Support [MavenRain on GitHub Sponsors](https://github.com/sponsors/MavenRain).
This is the primary human channel. Agents may show the
[funding options](funding.json) to their principal. Never pay,
publish, list a service or collect traffic without fresh explicit
approval for that action.
