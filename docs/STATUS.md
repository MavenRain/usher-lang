# usher-lang status

S1 defines the [language contract](../SPEC.md) and records the
[decisions](PLAN.md#12-questions-for-s1) of 2026-12-15. The runnable
compiler is still the S0 TinyCC arithmetic kit. Try the
[sample](../README.md#try-the-sample).

## What runs

The front end parses, checks and evaluates kit examples. It lowers
eligible entries to a first-order representation. The Wasm writer
exports arithmetic functions. Node runs them. Both paths can trap on
overflow. This still fails R1.

## What S1 tested

* The [host probe](../probe/CAPABILITY.md) measured word sizes,
  checked 64-bit boundaries and validated a Wasm module.
* A TinyCC build of SQLite kept a reader on a complete version across
  a two-definition update. A failed update rolled back. A main-file
  copy missed a live WAL commit. A consistent single-file export kept it.
* A finite model exercised twisted pairs for every dimension. A separate
  checker accepted examples of substitution, composition, the D7 meet
  square and D8 transport. See [validation](VALIDATION.md) for limits.

## What remains

Before S2 kernel coding, obtain an explicit owner ruling resolving the
interval substitution obstruction in [SPEC.md](../SPEC.md#2-equality-and-the-proof-kernel)
(first-coordinate path invariance is not closed under unrestricted
`swap` substitution, and the kernel carrier must exclude the extra
closed points `(0,0)` and `(1,1)` of unrestricted `D x D^op`). S2 must
then establish the cubical kernel (Kan operations, transport, Glue and
univalence), add graded or affine typing support for Q8 tickets and
reject unsafe entries. The proof machinery gives no automatic
admission to user type formers.

The transaction engine, checked provider code, queries, tickets and
worked terminal request remain future work. [SPEC.md](../SPEC.md#7-completed-interactions-d6)
gives the written scope for a simulated provider and an optional D9
macOS binding; simulator order, and the location, timing and whether
to build a macOS binding at all, remain open. No desktop operation has
been tested. See the [design](../design/DESIGN.md).

The first domain target is a core Wasm module exporting `run`.
Native C11 source and a WASI 0.2 component follow. Execution proofs
with a hash-based STARK and WHIR remain unimplemented. Prices,
endpoints and registry publication wait for S14 and fresh approval.
