# usher-lang

Several terminal tabs are open. One of them runs in the `orchard`
repository and waits with a question. Find it, read it, type an answer
there and send it later. If the focus moves first, the text must not
go to a different tab.

The [design](design/DESIGN.md) gives each step a meaning. A query
reads the evidence for each target and returns a verdict: yes, no,
unknown or conflict. A one-use ticket ties typed text to one target at
one focus epoch. A delivery is queued, refused or uncertain.

**S2 kernel and safe entries.** TinyCC builds the checker. It checks
cubical proofs and rejects unsafe arithmetic before execution. The
evaluator and Wasm run the admitted scalar entries. Ticket transport
is a law about a family. No provider, query, live ticket, database or
execution proof is available yet.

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
| Find, read or type into a terminal with checked delivery | Read the design now. The first checked delivery is planned for S8. | Answer the tab that asks a question in `orchard`, and refuse if the focus moved. |
| Automate files, processes or HTTP today | errand-lang | Run a check and collect diagnostics. |

## Try the sample

From the repository root, use the tools in [PIN](PIN).

```text
make build
build/langc check test/cube/univalence.lang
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

## Files

- [AGENTS.md](AGENTS.md) lists working commands and planned slices.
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
