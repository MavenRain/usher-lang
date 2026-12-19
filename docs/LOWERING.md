# Why the simulated run preserves the checked program

Fix a successful [build](RUN.md), a new instance, five words,
any initial page and any sequence of returning, typed imports.
Compare the following two executions.

1. Use the [source protocol](RUN.md). Evaluate the selected policy
   and [provider](../provider/simulator.lang) as checked entries.
   Apply their decisions to the frozen input and the simulated
   book, recording each read and any dispatch.
2. Invoke the emitted `run` on the same words and bytes. Give each
   reader the same response and allow the same changes to the
   page during a callback.

The calls and arguments, answer, issue, debit and exact insertion
agree. Bytes outside the record change only through the host.
Neither execution needs a proof as input. No local path traps.
For the interpretation as an S8 delivery, additionally assume
the [history conditions](RUN.md#assumptions). The comparison of
machine results also covers malformed words.

This is a direct proof for this driver and scalar fragment. The
linked laws below are checked by the kernel. The argument about
the compiler and Wasm instructions is by hand.

## Establish independence before erasure

Check the entire unit first. In the [front end](../src/front/check.c),
ordinary resolution rejects a reference to a cubical declaration
with `REFUSE_ERASURE`. An entry admits only Nat and Flag arguments
and result. It cannot receive a path, ticket, evidence field or
closure. Earlier definitions form an acyclic environment. In order,
each ordinary definition can therefore depend only on earlier
ordinary definitions and its binders. Changing a checked proof
while keeping both units admitted and the ordinary definitions
fixed cannot affect this environment.

Ordinary equality may justify a term during checking. In the
[evaluator](../src/front/eval.c), equality operations on resolved
evidence give reflexivity and transport returns the payload.
A blocked operation stays blocked. An unresolved proof operation,
even in a branch, is outside the admitted residual grammar.
A successful finite index exposes only its number. Its dynamic
bounds check remains. The [residual check](../src/front/safety.c)
rules out any surviving way to inspect evidence. It is safe now
to omit proof declarations and static witnesses from the target.

In particular there is no extraction of an affine proof into
a reusable integer. The driver owns the only issue and attempt
paths. Neither the proof of route equality nor the proof of
printability replaces a read or a live test. Book access is
private to the driver. The record contains ordinary observations,
which cannot be supplied in place of a ticket.

The [law harness](../test/run/check.c) also reads the provider
in proof mode. It wraps each signature in `Proof` and copies the
bodies. For this source the two readings agree by induction.
Equal scalar environments give equal variables and constants.
On unsigned words both readings of `natEq` and `natLe` give the
same two flags. Both use subtraction floored at zero. A flag test
selects the same arm. These operations are total even if both
arms are evaluated. Function application extends the environment
by the same arguments. Earlier helpers agree by declaration
order. This exhausts the provider. No claim about a translation
of arbitrary cubical terms is needed.

## From scalar entries to stack code

Take the entry semantics used by `eval`. Admission applies the
definition to fresh scalar variables and quotes the result.
Substitution of the actual arguments commutes with these steps.
A variable reads its binding. Applying a closure extends that
binding with the argument. Unfolding an earlier definition uses
the same closed body. A projection or case on a known constructor
has the same constructor after substitution. A static fold takes
the same finite steps. A primitive on known words gives a constant.
An operation blocked on a variable is retained. These cases give
the substitution claim by induction on the successful evaluation
and quotation, under binders with a fresh variable. A direct alias
uses the same checked result. The [safety check](SAFETY.md) rejects
unsupported residuals. It checks both alternatives and establishes
the ranges before code generation.

Relate each source binding to an initialized IR local or constant
holding the same unsigned value. Flags are 0 and 1. For a successful
`checkedFin` the binding represents its index, usable only by
`indexOf`. In [lower](../src/front/lower.c), induction on the
residual shows that executing the appended statements preserves
old bindings and makes the returned expression denote its value.

* A literal or parameter has the stated representation. The
  environment reads de Bruijn indices from the newest end.
  A binary operation first lowers both operands. Its assignment
  uses a fresh local. The arithmetic cases are below.
* A flag test first lowers the condition. Each arm writes the
  result to the same fresh join local. By induction the chosen
  arm supplies the right value. The other arm has no effect.
  Skipping evaluation of an unused safe expression changes no
  observation, since scalar code is pure.
* A handled option uses its operands and a failure test. On
  failure lower the fallback. On success use the operation's
  value in the extended handler environment. For `checkedFin n i`
  the failure test is `n <= i`. Only its complement binds `i`.
  The handler binding ends before the join. The return reads
  exactly the result of the enclosing term.

For [emission](../src/wasm.c), strengthen the relation with an
arbitrary untouched stack prefix. A constant or local read pushes
one word. A binary expression pushes its left and then right
values above that prefix. Only after both finish may the operation
reuse the two scratch locals. Its code consumes the values and
leaves one. With `M = 2^64 - 1` the cases are as follows.

* Signed LEB constants preserve all bits. Each step removes seven
  low bits and fills with the sign. It stops when sign extension
  recovers the rest, in at most ten bytes. Equality and unsigned
  order zero-extend their boolean result.
* Plain addition and multiplication are exact by their admitted
  bounds. Subtraction selects zero on underflow. Bitwise union
  acts on the word bits and preserves flags on flag inputs.
* A modular sum is below its first operand exactly on carry.
  For a nonzero factor `x`, multiplication overflows exactly
  when `y > floor(M/x)`. At zero the test uses divisor one,
  so it never signals overflow. The success operations are
  therefore exact. The modular carry test is internal.
* Checked division branches away on zero. Plain division has
  a positive divisor by admission. Both the division and the
  multiplication test select a nonzero divisor before `div_u`.
  There is no signed overflow case.

Assignment pops the word into its destination. The emitted
`if` tests for zero and emits the false arm first. Induction
on each block preserves the stack prefix at the join. Only the
final return consumes the result. The [IR verifier](../src/verify.c)
intersects defined locals at joins and rules out uninitialized
reads, early exits, loops, loads and traps in these bodies.
Flag guards cannot reject an internal call. Each such argument
is a single bit, the union of two bits, or a checked flag result.

## One step at a time

The [driver](../src/run-wasm.c) gives each function its own type
index equal to its function index. Indices 0 and 1 are readers,
2 is `run`, 3 is the selected policy and 4 through 13 are the
provider entries. The linker checks each parameter and result,
including the Nat and Flag distinction hidden by `i64`. It
validates both IR programs before writing. The [compiler](../src/run.c)
checks the actual buffered bytes with the pinned validator. The
only targets of calls are these fixed indices.

Start with zero locals beyond the arguments and two zero private
globals. Maintain equality of the source state and the following
live values, with identical import prefixes.

1. Set the entered bit before doing anything that can call out.
   An already set bit leads directly to 6. A callback can invoke
   that path but it touches neither the page nor the book.
2. The native tests require `length <= 32` before subtracting it
   from 65536, then `offset <= 65536 - length`. These are equivalent
   to the slice checks in `simRange`. If either fails the answer
   stays 6. Otherwise test the whole predicate, including target
   and pin validity. For each constant `i` from 0 through 31,
   load only if `i < length`. In that arm the unsigned offset
   is at most 65535, so conversion to 32 bits is exact. The
   effective address `offset + i` is at most 65535.
3. Induct on those 32 positions. The visited bytes are in
   locals. All other positions are zero. The accumulated flag
   is the conjunction of `simAscii` on each visited byte.
   Thus the accepted slice decodes exactly to the source literal.
   Empty input needs no load. Only a true flag and policy reach
   the reader. A false policy gives 2. No later step rereads
   input memory.
4. Each right shift is by a fixed count from 0 through 61.
   Masking with `2^k - 1` extracts exactly the indicated field
   by division and remainder. The disjoint fields cover bits
   0 through 62. `simError` tests the full word first. Subtraction
   of `2^63` yields a reason only for the seven allowed payloads.
   Every other tagged value becomes 6. No decoding branch can
   mistake extra bits for a valid failure.
5. `simCurrent` also checks the record shape and reserved bits.
   A live single issues once. A different target or a missing
   or unequal required pin drops that issue. `simSelect` preserves
   an earlier error. Exactly the selected case enters dispatch,
   allocating the first request and passing the saved observation
   to `events`. In a returning execution each reader runs at most
   once and the second always follows the first.
6. `simPoint` checks the second response. A failure or malformed
   reply disables the gate. Otherwise `simGate` is true exactly
   for an unused, live single at the issued epoch, with the same
   whole target and all required pins. Byte packing is injective
   by successive division by 256. The use test is the union of
   the reported conflict and the private book bit. A conflicting
   report can close the gate but cannot clear a local debit.
7. `simDecide` keeps a read failure. On valid data it chooses
   unsupported if the primitive is absent, then changed for a
   detached history or a closed gate. Otherwise it gives 8, 9
   or 10 for acknowledgement, loss before, or loss after.
   These cases exhaust the two mode bits. Each attempt gives
   a code in 1 through 10. Hence `simSpent` always sets the
   debit and the book here. `simWrote` selects exactly 8 and 10.
   `simCaller` maps both losses to 9. A timeout from a reader
   occurs before any possible insertion. A missing reply after
   a possible insertion must use uncertainty.
8. The nine header stores copy the resulting locals. The two
   payload words and 32 byte stores select the target, length
   and frozen text on a write and zeros otherwise. Each word
   starts at a multiple of eight in 0 through 80. The final
   byte is at 119. These stores are disjoint and always in range.
   In particular an empty insertion differs from no insertion.
   The returned word equals the first record field.

After the second read there is no import, shared memory, thread,
trap or other opportunity to observe an intermediate state.
The simulated transition can therefore take effect at a single
point between that return and publication of the record. A
private memory store sequence alone would give no such guarantee
for an external queue. The two imports never perform delivery.

## Relation to a history

Fix the ambient history, a legal issue cut and a legal delivery
span with the reported facts. Relate the frozen bytes to their
`Literal`, the issued locals to a single session's first ticket,
and the pins to zero or more matching run and prompt witnesses.
The start has no earlier spend. The request names the empty
list of earlier spends. The use ID similarly names the first
issue. Their distinct tags encode different types. Neither
ordinal can advance twice. A report of prior use in a fresh
session is also tested defensively. It grants no authority.

For these observations only, equality of the packed target,
epoch, liveness, unused bit and pins gives precisely the five
[S8 gate conditions](AUTHORITY.md#decide-and-spend). A prompt
pin compares both run and prompt. A non-single route can never
satisfy the first condition, so its other recipients need no
encoding here. The extra link bit represents the suffix test.
Thus no departure and return can restore the old epoch, and a
new incarnation in the same slot cannot pass as the old pane.
This uses the truth of the projection. It does not reconstruct
a history or quotient arbitrary [observations](OBSERVATIONS.md).

Extend the retained ambient tape with one dispatch exactly when
there is a request. Use the observed recipient and literal for
the optional write. Under the relation these equal the requested
pair. Add the issued use ID to the spent list on every dispatch.
The [transition laws](../test/run/transition.lang) check all four
modes for arbitrary link and gate flags, and all seven external
failures. They compare the typed outcome, tape and spent list
for any target, span, basis and literal. A reader failure on an
attempt uses the quiet tape. An earlier refusal has no dispatch.
The [cut laws](../test/run/cuts.lang) derive the worked facts
from the S8 histories. The [report laws](../test/run/worked.lang)
compare the resulting draft reports, including all five changes
and both losses. These are separate from the instruction proof.

The receipt refers to the sole dispatch and its whole insertion.
The two lost cases have the same public projection and the same
debit. Only the private tape, reply facts and write fields can
distinguish the cases. There is no retry or follow-up call.

## Local bounds

Apply the [entry bounds](SAFETY.md#bounds) to both checked units.
They share the arena cap. The driver has five parameters and 44
more words including 32 for the input. At most twelve arguments
are needed for a call. A scalar frame uses at most 4096 locals
including parameters, plus two scratch words. Expression depth
at most 32 leaves at most 32 pending left operands. Five words
suffice above them, including the multiplication carry test.
The driver needs at most 16 operand slots counting temporary
field extraction. Block depths are at most 96 for scalar IR
and less than 16 for the driver. There are at most two active
module frames, including a possible reentry during an import.
A reentry cannot itself import.

There are at most 42 internal calls. Count one policy, one range
test, 32 byte tests and the eight entries from observation to
caller projection. None calls another function. Each body has
at most 65536 IR nodes, fewer than 64 instruction bytes per node
and less than 1 KiB overhead. The driver has two unrolled groups
of 32, each member under 128 bytes, and fewer than 1024 other
instructions of at most 11 bytes each. Its code and the fixed
module headers together fit in 64 KiB. Eleven scalar bodies
therefore keep the module below 48 MiB and all sizes below
`2^32`. With no backward branch, even counting one instruction
per byte gives fewer than `65536 + 42 * (65536 * 64 + 1024)`
local instructions per outer call, excluding time in the two
imports. Rejected reentries have constant work per invocation.

The engine must support these bounds. No code grows memory,
allocates a table, calls indirectly, executes an explicit trap
or uses a partial numeric conversion. The argument covers local
computation. It proves neither progress of a host nor execution
of a physical enqueue.
