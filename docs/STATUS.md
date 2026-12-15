# usher-lang status

S0 supplies the TinyCC Wasm kit, the [domain design](../design/DESIGN.md)
and the [language plan](PLAN.md). Only the arithmetic sample in
[domain](../domain/) runs today. Try the [sample commands](../README.md#try-the-sample).

## What works

- The front end in `src/front/` parses, checks and evaluates the kit
  examples. It lowers eligible entries to a first-order representation.
- `src/wasm.c` writes Wasm modules. The Node runner calls their exports.
  [Validation](VALIDATION.md) records the comparison with the evaluator.

## Limits and next steps

The kit accepts programs that can trap on overflow. Requirement R1 is
not met. The compiler still needs the safety checks in the plan.

These parts do not exist yet:

- the cubical kernel
- the database
- the terminal provider
- the query
- the ticket
- native C11 output
- the WASI component
- the proof system

The plan covers each part. The three questions of the design have no
checked answer. The design is text only at S0.

S1 starts with the [questions in section 12](PLAN.md#12-questions-for-s1).
It fills [SPEC.md](../SPEC.md) and records [host probes](../probe/CAPABILITY.md).
Both files are templates at S0.
