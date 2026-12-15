# usher-lang

Several terminal tabs are open. One of them runs in the `orchard`
repository and waits with a question. Find it, read it, type an answer
there and send it later. If the focus moves first, the text must not
go to a different tab.

The [design](design/DESIGN.md) gives each step a meaning. A query
reads the evidence for each target and returns a verdict: yes, no,
unknown or conflict. A one-use ticket ties typed text to one target at
one focus epoch. A delivery is queued, refused or uncertain.

**S1 contract, S0 runnable kit.** S1 settled the specification and ran
host, SQLite and interval probes. Only the TinyCC Wasm kit's arithmetic
sample runs today. It can trap on overflow. This checkout has no
terminal provider, no query, no ticket, no database and no proof system.

usher-lang will be a language for scripts that find, read and drive
terminals. The [plan](docs/PLAN.md) requires the compiler to reject
every program that could fail at run time. It calls for a single file
of checked definitions, a Wasm executable, native C11 source, a WASI
0.2 component and post-quantum zero-knowledge proofs of executions
without lattice assumptions.

## When to use usher-lang

| Task | Use | Example |
|---|---|---|
| Try the kit today | This checkout | Compare `addPrice` in the evaluator and Wasm. |
| Find, read or type into a terminal with checked delivery | Read the design now. The first checked delivery is planned for S8. | Answer the tab that asks a question in `orchard`, and refuse if the focus moved. |
| Automate files, processes or HTTP today | errand-lang | Run a check and collect diagnostics. |

## Try the sample

From the repository root, use the tools in [PIN](PIN). The existing
test scripts also use ripgrep and awk.

```text
make build
build/langc check examples/entries.lang
build/langc eval examples/entries.lang addPrice 19 23
build/langc build examples/entries.lang -o build/entries.wasm
node test/run-wasm.mjs build/entries.wasm addPrice 19 23
make check
```

The checker prints `ok`. The evaluator and the Wasm export each print
`42`. The full gate also counts matching traps as agreement. Passing
that gate leaves the run-time safety requirement open.

## Files

- [AGENTS.md](AGENTS.md) lists working commands and planned slices.
- [The plan](docs/PLAN.md) records requirements and the 2026-12-15 S1
  rulings.
- [The design](design/DESIGN.md) gives the meanings, the laws and one
  worked request.
- [SPEC.md](SPEC.md) gives the S1 language contract and
  [the host probe](probe/CAPABILITY.md) records the S1 TinyCC
  capability results.
- [The kit guide](docs/host/README.md), [type formers](formers/FORMERS.md)
  and [Wasm support](formers/tcc-wasm.md) describe the starting kit.
- [Status](docs/STATUS.md) and [validation](docs/VALIDATION.md) record
  what works and what the tests cover.

## License

[MIT](LICENSE-MIT) OR [Apache-2.0](LICENSE-APACHE).
