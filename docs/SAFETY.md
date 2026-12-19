# Entry safety

The [specification](../SPEC.md#1-programs-and-safety) requires a
result on every admitted input. An entry here takes up to 16 scalar
arguments and returns one scalar. A Nat is an unsigned word from 0
through 18446744073709551615. A Flag is zero or one. Other checked
definitions can help build an entry. They have no scalar export.
Printing a helper with `eval` is a separate inspection command.

## Admission

`check`, `eval`, `ir`, `abi` and `build` all check the whole file
and require a valid lowering. A bad entry prevents publication of
any entry in that file. The compiler checks the file before opening
the requested Wasm output.

1. Check names, levels, types and indices. Definitions use earlier
   definitions only. There is no general recursion. Match operations
   require all alternatives. Check cubical [proofs](KERNEL.md) in a
   separate context. They cannot run or admit user formers.
2. [Check the source vocabulary](../src/front/safety.c) before using
   its normal form for bounds. A reference to the kit domain fails
   even under a binder or in a type. A new user family requires R3
   evidence. A name for an existing type adds no constructors.
3. Normalize declared types and bodies. For entries, supply fresh
   unknowns of the declared scalar types. Check the remaining term
   with those inputs still unknown. Reject a trap, an unbounded
   iteration or an unsupported operation. Only variables, constants,
   bounded arithmetic, tests, branches and handled checked results
   can remain in an entry. No run-time closure, heap or list spine
   reaches the backend.
4. [Lower](../src/front/lower.c) the checked term. Check scalar bounds
   again and require each local to have the intended scalar or index
   use. [Validate the IR](../src/verify.c) before any Wasm output.
   The evaluator uses the same residual term as lowering.

## Arithmetic and indices

Use `M = 18446744073709551615`. The range of an unknown Nat is
`[0,M]`. Constants have singleton ranges. For inputs with ranges
`[a,b]` and `[c,d]`, compute the following bounds with unsigned
comparisons before performing the operation.

| Operation | Required condition | Range |
|---|---|---|
| `natAdd` | `b <= M - d` | `[a+c,b+d]` |
| `natMul` | `d = 0` or `b <= M / d` | `[a*c,b*d]` |
| `natSub` | Always | `[max(0,a-d),max(0,b-c)]` |
| `natDiv` | `c > 0` | `[a/d,b/c]` with integer division |
| `natEq`, `natLe` | Always | `[0,1]` |

Each row follows by monotonicity in each argument, reversing the
bound for subtraction and division in the second argument. Check
both arms of a branch and take their enclosing interval. This is
safe even when the evaluator computes both arms. The bounds need
not prove every safe program. In particular they can lose a relation
between two occurrences of one variable.

Where a bound is unavailable use `checkedAdd`, `checkedMul` or
`checkedDiv`. These return `Option Nat`. For example, the caller
in [entries.lang](../examples/entries.lang) chooses a fallback and
also exposes a success flag. A caller can choose a different policy.

```text
def price : Nat -> Nat -> Nat := fun a b =>
  option 0 (fun (x : Nat) => x) (checkedAdd a b)
```

`fin n i` needs a static proof that `i < n`. Use `checkedFin n i`
for the dynamic test. Its success arm receives a value of `Fin n`.
Only that arm may recover the index with `indexOf`. If the size is
bounded above by a positive `b`, the index lies in `[0,b-1]`. A
zero size can never take that arm. Discard the local bound on exit.
The induction on expressions now gives the stated result range on
each execution path. See [the nested tests](../test/safety/nested.lang)
and [the bounded index](../test/safety/bounded-index.lang).

## Target operations

Each IR expression leaves one word. Locals start with the input
parameters. An assignment checks the right side before marking the
destination. A join keeps only locals defined on both branches. The
only return must end the outer block. Reject an invalid reference,
load, trap, allocation, loop or missing return.

The [scalar writer](../src/wasm.c) emits no calls or memory. For a raw
sum or product the range proof makes the machine result exact.
Subtraction selects zero on underflow. For checked addition, unsigned
wrap occurred exactly when the modular sum is smaller than the first
operand. For checked multiplication by a nonzero `x`, compare the
other operand with `M / x`. At zero use one as the divisor of this
test. The test then always succeeds for a word. No failed arithmetic
result reaches the success handler. A division selects a nonzero
divisor **before** `div_u`. There is no signed division instruction.
An index guard tests the strict unsigned inequality.

The evaluator rejects a malformed argument with `EVAL_ARGS`. It
accepts at most 20 decimal digits per word and requires Flag values
to be zero or one. A raw Wasm call has no diagnostic channel. A Flag
word above one returns zero before executing the body. This case is
outside the typed ABI and has its own test.

## Bounds

* Input is at most 1 MiB. The compiler uses a 1 GiB arena limit.
  Normalization has a 20 million step budget. Static Nat folds and
  unfolds have a 4096 step limit. Check the expanded normal form with
  a 4096 node budget and a depth bound of 128. A shared subexpression
  must fit each time it is visited.
* Reserve at least 16 MiB of arena capacity before accepting a file.
  Evaluating the residual tree visits each occurrence at most once.
  A handler introduces one environment cell and is called at most
  once. Each scalar operation takes at most three arguments. Even
  the nested success value of `checkedFin` needs only the index and
  the enclosing option. On the pinned host, 1 KiB per node covers
  these allocations including alignment. The remaining space covers
  inputs and unused tails of 64 KiB chunks. The residual depth and
  the single call per handler fit the evaluator's 2000 level limit.
* Validate at most 1024 entries with unique ASCII names of at most
  255 bytes. Allow at most 4096 locals per function, plus two scratch
  words in the writer. Check both branches within 65536 IR nodes per
  entry and 1048576 nodes per file. Limit block nesting to 96 and
  expression depth to 32. Each pending binary operation keeps at most
  one earlier operand. Allow five more stack words for the primitive.
  The multiplication test can hold the second operand, M, one and
  two copies of the first operand while selecting a safe divisor.
  Blocks join at the same stack depth. There are no backward
  jumps. Each node emits fewer than 64 instruction bytes. Entry headers,
  signatures, names and input guards add less than 1 KiB per entry.
  These limits keep section sizes within 32 bits. A result is one
  word or at most 20 decimal digits and a newline in the evaluator.

The [run driver](RUN.md) adds a fixed page and calls checked entries
and two external readers. See [its proof](LOWERING.md) for bounds
on addresses, frames, calls and the private record.

Compiler resource exhaustion and host I/O errors are diagnostics.
The local bounds assume the stated host resources. They give no
provider liveness guarantee. See [validation](VALIDATION.md) for
same-input comparisons and the original overflow regression.
