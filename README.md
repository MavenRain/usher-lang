# usher-lang

Several terminal tabs are open. One of them runs in the `orchard`
repository and waits with a question. Find it, read it, type an answer
there and send it later. If the focus moves first, the text must not
go to a different tab.

The [design](design/DESIGN.md) gives each step a meaning. A query
reads the evidence for each target and returns a verdict: yes, no,
unknown or conflict. A one-use ticket ties typed text to one target at
one focus epoch. A delivery is queued, refused or uncertain.

**S14 local proposal.** [Check a guard change](docs/DISCOVERY.md).
Try the price quote, the two verdicts and the counters with synthetic
data. There is no live service. [GitHub Sponsors](https://github.com/sponsors/MavenRain)
is the primary way to support the project.

**S13 local tools.** Start with [four checked examples](SKILL.md).
[Format a file or get a JSON diagnostic](docs/TOOLS.md). A local
MCP client can send source over standard input. Compare
[token counts for three tasks](docs/TOKENS.md).

**S12 execution proofs.** [Prove a recorded call](docs/EXECUTION.md).
The verifier checks the program, recording and result without
calling a reader. Even a lost reply has a proof. The caller still
learns only that the outcome is uncertain. See the
[security assumptions](docs/SECURITY.md) before using this experiment.

**S11 WASI 0.2.** [Run the draft as a component](docs/COMPONENT.md).
Supply the two readers in the [WIT world](component/world.wit).
The component runs the same core Wasm bytes. Only the simulator
host sees the journal that distinguishes the two lost replies.

**S10 hosted C11.** [Build the draft in C](docs/NATIVE.md).
The generated program needs two readers. Try a lost reply
and compare the private record with Wasm. You can also emit
the scalar entries as functions with no host calls.

**S9 core Wasm.** [Run a simulated draft](docs/RUN.md).
The module reads the current route and the facts at the decision.
It checks the ticket and inserts the text only at the chosen pane.
See [why the lowering preserves the result](docs/LOWERING.md),
even when the simulator loses a reply.

**S8 delivery.** [Check a simulated ticket](docs/AUTHORITY.md)
and [trace one delivery](docs/DELIVERY.md). Move focus away and back.
The same pane has a new epoch, so delivery fails. Lose the reply to
a valid request and see why the caller must inspect the pane again.
[Compare two readers](docs/READER.md) that agree a choice is needed
but disagree about the selected option.
[Follow the worked request](docs/WORKED.md) from a frozen search to
a draft left for review. The best topic score belongs to the pane
that is still building. Only the other visible pane has a question.
[Check what each observer can tell](docs/OBSERVATIONS.md). The same
lost reply can hide two different audit tapes.

**S7 ranking.** [Compare recorded documents](docs/EMBEDDING.md)
with a fixed query. Keep every tied source. See how a model revision
can change the order of two targets. Choose a member of one frozen
shortlist. A choice names a target and grants no input authority.

**S6 search.** [Gather evidence once](docs/SEARCH.md). Ask two
questions of the same catalog. Check that pairing their answers
preserves every key. A failed read leaves a gap. Conflicting reports
retain both sources. The interaction laws cover completed calls,
including intervening events.

**S5 terminal simulator.** Check how a [simulated provider](docs/TERMINAL.md)
tracks terminal identities, changes routes and reads text or pixels.
Switch away and back to see the epoch change. Reuse an endpoint to see
why a cached sample cannot identify the replacement. These checks run
inside the proof checker with synthetic inputs.

**S4 finite observations.** Check [cell monads, duals and finite
quotients](docs/CELLS.md). For one proposition at compatible revisions,
the kernel checks why exactly four answers suffice when only the
support and counterevidence bits are visible.

**S3 checked storage.** TinyCC builds the checker and links SQLite.
The checker verifies cubical proofs and rejects unsafe arithmetic
before execution. Store checked definitions by hash, rename them and
update their callers in one transaction. The evaluator and Wasm run
the admitted scalar entries. Search, ranking and the full delivery
model also compute inside proofs. Live providers remain open.

usher-lang will be a language for scripts that find, read and drive
terminals. The [plan](docs/PLAN.md) requires the compiler to reject
every program that could fail at run time. It calls for a single file
of checked definitions, a Wasm executable, native C11 source, a WASI
0.2 component and post-quantum zero-knowledge proofs of executions
without lattice assumptions.

## When to use usher-lang

| Task | Use | Example |
|---|---|---|
| Try the checker today | This checkout | Check univalence or compare `addPrice` in the evaluator and Wasm. |
| Write and check a law | `build/langc check --json FILE` | [Check both sides of a limit](examples/skill/1-limit.lang). |
| Format a source file | `build/langc fmt FILE` | [Print canonical source](docs/TOOLS.md#format-a-file) to stdout. |
| Check a buffer from an editor or agent | `build/langc mcp` | [Call check or fmt over local pipes](docs/TOOLS.md#use-local-mcp). |
| Test a change to a ticket guard | `make check-guard` | [Try a move with a missing pin](docs/DISCOVERY.md#try-it). |
| Check a simulated read | `make check-terminal` | [Select a hidden tab and read it again](test/terminal/reread.lang). |
| Check a simulated search | `make check-search` | [Keep both gaps when another tab becomes visible](test/search/interleave.lang). |
| Compare two model revisions | `make check-embedding` | [Show both ranks for each target](test/embedding/parallel.lang). |
| Check a proposed input attempt | `make check-authority` | [Refuse a stale ticket](test/authority/gate.lang). |
| Check a simulated delivery | `make check-delivery` | [Inspect the pane again before a separate submit](test/delivery/inspection.lang). |
| Compare a tree and a screenshot | `make check-reader` | [Ask about prompt kind alone](test/reader/consumers.lang). |
| Follow one request through readback | `make check-worked` | [Check the five intervening events](docs/WORKED.md#five-intervening-events). |
| Compare what a caller and an auditor can see | `make check-protocol` | [Inspect the finite proofs](docs/OBSERVATIONS.md). |
| Run a draft in Wasm | `make check-run` | [Try the checked policy and provider](docs/RUN.md#try-it). |
| Compare native C11, Wasm and the evaluator | `make check-c11` | [Try the same draft in C](docs/NATIVE.md#try-it). |
| Embed a draft with typed readers | `make check-component` | [Run the component in Wasmtime](docs/COMPONENT.md#try-it). |
| Prove a completed call | `make check-execution` | [Verify the proof](docs/EXECUTION.md#try-it) without the trace or openings. |
| Automate files, processes or HTTP today | errand-lang | Run a check and collect diagnostics. |

## Try the sample

From the repository root, use the tools in [PIN](PIN).

```text
make build
build/langc check test/cube/univalence.lang
build/langc check formers/cells.lang
build/langc check examples/entries.lang
build/langc eval examples/entries.lang addPrice 19 23
build/langc build examples/entries.lang -o build/entries.wasm
node test/run-wasm.mjs build/entries.wasm addPrice 19 23
make check
```

The checker prints `ok`. The evaluator and the Wasm export each print
`42`. Try `18446744073709551615 1` in place of `19 23`. Addition fails
and the sample handles the failure by returning zero. The companion
export `added` gives zero on failure and one on success. The original
unchecked version in `test/safety/add.lang` fails to check. Any trap
fails the gate.

## Try checked storage

Use fresh paths under `build/`. Each call opens the store again.

```text
build/langc --db build/prices.db add examples/entries.lang
build/langc --db build/prices.db query type addPrice
build/langc --db build/prices.db query callers addPrice
build/langc --db build/prices.db query dependents addPrice
build/langc --db build/prices.db query hash addPrice
build/langc --db build/prices.db export build/snapshot.db
build/langc --db build/snapshot.db eval addPrice 19 23
```

`addPrice` has type `Nat -> Nat -> Nat`. Its callers are `dbl` and
`shareArms`. The dependents also include `shareTwice` through `dbl`.
The snapshot returns `42`. Save the hash and use it in place of the
name to evaluate that version after an update. See [checked storage](docs/STORAGE.md)
for replacements, obligations, diagnostics and portable exports.

## Files

- [AGENTS.md](AGENTS.md) lists working commands and planned slices.
- [Discovery](llms.txt) links the local tools and the
  [funding proposal](funding.json).
- [The plan](docs/PLAN.md) records requirements and the 2026-12-15 S1
  rulings.
- [The design](design/DESIGN.md) gives the meanings, the laws and one
  worked request.
- [The kernel](docs/KERNEL.md) explains the proof rules. [Entry safety](docs/SAFETY.md)
  describes the accepted programs and their bounds.
- [SPEC.md](SPEC.md) gives the language contract and
  [the host probe](probe/CAPABILITY.md) records the S1 TinyCC
  capability results.
- [The kit guide](docs/host/README.md), [type formers](formers/FORMERS.md)
  and [Wasm support](formers/tcc-wasm.md) describe the starting kit.
- [Status](docs/STATUS.md) and [validation](docs/VALIDATION.md) record
  what works and what the tests cover.

## License

[MIT](LICENSE-MIT) OR [Apache-2.0](LICENSE-APACHE).
