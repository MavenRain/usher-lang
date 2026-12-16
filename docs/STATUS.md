# usher-lang status

S1 defines the [language contract](../SPEC.md) and records the
[decisions](PLAN.md#12-questions-for-s1) of 2026-12-15. S2 implements
a bounded proof checker and entry checker in TinyCC. S3 adds
[checked storage](STORAGE.md) in SQLite. Try the
[sample](../README.md#try-the-sample).

## What runs

The [kernel](KERNEL.md) checks proof declarations with the same parser
as executable definitions. It checks pair substitution, paths, dependent
transport, tubes, filling, Glue, univalence and local truncation. The
Q1 ruling keeps swap on pairs. A path can read only first coordinates.
The tests include general D7 consumers, D6 proposition laws and D8
transport with affine use. Proof declarations have no run-time exports.

The [entry checker](SAFETY.md) rejects unsafe programs before evaluation
or lowering. Only bounded scalar entries reach Wasm. Checked arithmetic
and indexing give results the program can handle. The old overflowing
definition fails to check. The [gate](VALIDATION.md) treats every trap
as a failure.

The store keeps resolved syntax, types and checked core terms.
Use `--db` to add or replace definitions, rename a binding, query
the graph, evaluate by name or SHA-256 hash and export one portable
file. Readers see complete versions. An update must satisfy the
affected tests, contracts and proofs. See [replacement rules](STORAGE.md#replacement-rules)
for when to supply all callers. See [validation](VALIDATION.md)
for the rollback, replay and live WAL checks.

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

Some open compositions remain as typed terms until a face or family
computes. See [the kernel limits](KERNEL.md#limits). The checker
does not supply a general canonicity theorem. User type formers still
need the R3 derivations. D6 still needs a choice of return rule for
interactions. The kernel checks laws with their stated hypotheses.

Checked provider code, terminal queries, live tickets and the worked
terminal request remain future work. [SPEC.md](../SPEC.md#7-completed-interactions-d6)
gives the written scope for a simulated provider and an optional D9
macOS binding. Simulator order, and the location, timing and whether
to build a macOS binding at all, remain open. No desktop operation has
been tested. See the [design](../design/DESIGN.md).

The first domain target is a core Wasm module exporting `run`.
Native C11 source and a WASI 0.2 component follow. Execution proofs
with a hash-based STARK and WHIR remain unimplemented. Prices,
endpoints and registry publication wait for S14 and fresh approval.
