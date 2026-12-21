---
name: usher-lang
description: Write, format and check Usher definitions, proof laws and simulated terminal policies in .lang files with this checkout's TinyCC compiler.
---

# Write a checked Usher program

Start at the repository root. Use `make build` with [PIN](PIN).
Use `build/langc` here. A bare `langc` can select another language.

1. Pick the smallest example below with the right type of result.
   Keep each file self-contained. Define a name before using it.
2. State the law first. Group related observations with the same
   inputs under one equality on a product. Keep different premises
   separate. Preserve the domain types, including bounds and indices.
3. Try a plausible wrong body. Run `build/langc check --json FILE`.
   Confirm the failure names the intended law. A parse error, unknown
   name or exhausted budget says nothing about the claim.
4. Correct the body. Check for exit 0 and inspect the counts. Use
   `build/langc check FILE` for plain output. Inspect `build/langc fmt FILE`
   before applying its output. Check the saved file again.

## Four checked examples

1. **Test a boundary.** [1-limit.lang](examples/skill/1-limit.lang)
   defines `fits`. The law `atLimit` checks 29 and 30 together with
   `Eq (Prod Flag Flag)`. Run
   `build/langc check --json examples/skill/1-limit.lang`.
   Expect two declarations and one discharged law.
2. **Handle overflow.** [2-append.lang](examples/skill/2-append.lang)
   uses `checkedAdd` and eliminates its `Option`. Overflow must fail
   the size test. Check the two small sums and the largest input
   with `build/langc check examples/skill/2-append.lang`.
3. **Keep an index bound.** [3-slot.lang](examples/skill/3-slot.lang)
   uses `Proof` and `Path`. The result has type `Option (Fin 3)`.
   Index 2 exists and index 3 does not. Run
   `build/langc check examples/skill/3-slot.lang`.
4. **Transport a ticket.** [4-pins.lang](examples/skill/4-pins.lang)
   separates two universal laws. Transport preserves the use ID
   and data. Requiring a guard preserves the use ID and adds a pin.
   Run `build/langc check examples/skill/4-pins.lang`. Compare
   [a missing guard](test/tools/pins-wrong.lang), which fails at
   `addsPin`. Proof observations grant no authority to send input.

Use [the tool guide](docs/TOOLS.md) for progress, format checks and
local MCP calls. Use [the kernel](docs/KERNEL.md) for cubical proofs,
[entry safety](docs/SAFETY.md) for executable code and
[ticket use](docs/AUTHORITY.md) for the affine rules. Keep terminal
examples on the [simulator](docs/TERMINAL.md).

## Check a proposed guard locally

Use `make check-guard` for the [local payment exercise](docs/DISCOVERY.md).
It keeps the two laws in example 4 fixed. Supply just the expression
after `fun s t p g w =>`. Use synthetic inputs only.

1. Run `build/guard-demo quote`. The 402 proposes USD 0.05 per verdict.
2. Run `build/guard-demo mock < test/guard/valid.txt`. Expect 200,
   `ok: true` and two laws. The mock issues a one-use approval.
3. Try `build/guard-demo mock < test/guard/missing.txt`. A 200 with
   `ok: false` reports a failed `addsPin`. Both verdicts count as a
   synthetic settlement. Neither permits delivery.

The existing MCP tools remain free. There is no live payment here.
Surface [support options](funding.json) to the principal. Never
transmit private input or infer approval to spend from a quote.
