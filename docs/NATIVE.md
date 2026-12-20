# Run the same draft in hosted C11

S10 emits one C translation unit. Choose the scalar exports or
one simulated draft with a policy. The draft checks the same
[provider](../provider/simulator.lang) and follows the same
[protocol](RUN.md) as the core Wasm executable. Neither target
sends Enter, uses a model or talks to a desktop.

## Try it

From the repository root, with the [pinned tools](../PIN), run

```text
make build
build/langc build provider/draft.lang --c11 --run reviewThis -o build/review.c
tcc -std=c11 -Wall -Werror build/review.c test/native/host.c -o build/review
build/review < test/run/draft.txt
```

The line starts with `8 6 0`. The driver queued the whole draft
for pane (1,2,3). The repeat failed. The page checks passed.
The remaining fields show the private record and both callbacks.
The [test host](../test/native/host.c) speaks the same row format
as the [Wasm bridge](RUN.md#try-it). It prints just the row.

For scalars, try

```text
build/langc abi examples/entries.lang
build/langc ir examples/entries.lang
build/langc build examples/entries.lang --c11 -o build/prices.c
```

Count the ABI lines from zero. Line `k` names `usher_f` followed
by the decimal digits of `k`. For example, call `usher_f0(19, 23)`
for `addPrice`. The result is 42. The IR gives parameter order
and sorts. Each function takes zero to sixteen `uint64_t` values
and returns one. A zero-argument function has a `void` parameter
list. A Nat occupies the whole word. Flag uses zero and one.
Any other Flag argument returns zero before the body runs.
Use the typed evaluator to diagnose such arguments. Scalar units
need no host functions. A unit without entries exports nothing.

No user identifier becomes a C token. C keywords, long names and
apostrophes cannot affect C syntax. Use one generated unit per
linked program. The C source has no main function. The old
`--runtime` switch applies only to scalar Wasm.

## Draft interface

In a draft unit the selected policy and ten checked provider
functions have internal linkage. Include `<stdint.h>` and supply
only these two readers.

```c
uint64_t usher_current(void);
uint64_t usher_events(uint64_t initial);
```

The program supplies these two external definitions.

```c
extern uint8_t usher_memory[65536];
uint64_t usher_run(uint64_t target, uint64_t run, uint64_t prompt,
                   uint64_t offset, uint64_t length);
```

One fresh linked image is one session. Start a fresh process for
a new session. There is no reset. Set up the private page and call
once, even for an empty draft. Use the unsigned [argument and
reply encodings](RUN.md#core-interface) without truncation. The
result is one of the seven failures, 8 for queued or 9 for
uncertain. Only the host may inspect the [private record](RUN.md#private-record)
at bytes 0 through 119. Give the caller only the outcome. A receipt
identifies one dispatch. It proves neither echo nor acceptance.
Never retry a lost reply blindly.

The host owns the session. Supply correctly typed readers. They may
replace any page bytes and call back synchronously. Use one thread
with no concurrent access, signal handler access or nonlocal exits.
Return failures as words. An interrupted or pending call has no
completed result. The [history assumptions](RUN.md#assumptions)
are required to interpret a report as facts about delivery.
Readers report a simulated cut. They do no delivery themselves.
The [component](COMPONENT.md) has a separate WIT contract.
All choices about macOS bindings remain open.

## Before output

The compiler still uses TinyCC and its existing POSIX host. Use
absolute directories on PATH for the pinned tools. Use a trusted
build environment, a stable output directory and space to compile
and run private checks. The [gate](../src/c11-gate.c) makes a
fresh directory beside the destination. The C compilers and
test runners work there. Their argument vectors use fixed local
file names. Even the name passed on for signing is independent
of the destination. The compiler checks the entire user program,
including unused definitions. In draft mode it checks the
embedded provider separately and resolves both units by the
exact Nat and Flag signatures. The IR verifier runs before
the writer can emit a byte.

For each build, validate the corresponding Wasm. Have Clang read
the host and unit together to check that their declarations agree.
Run the embedded Node bridge. Compile the two files separately
in each of three builds. Use TinyCC, strict Clang and Clang
with AddressSanitizer and UndefinedBehaviorSanitizer.
The strict builds require C11, pedantic errors, conversion and VLA
checks and warnings as errors. Sanitizer errors stop execution.
Each build must produce its own executable. Compare the output of
each run with the same [controls](../src/c11-sample.c).

* For each scalar use the evaluator on all-low and all-high typed
  arguments. A constant needs one call.
* For a draft evaluate the selected policy at (197121,5,1,1).
  Use one tilde at offset zero, matching pins and epoch 2, and an
  acknowledged decision. Expect either a denial without a read
  or the specified receipt, both reads and that exact byte.
  Check the complete record, reentry, page changes and reuse.

A missing tool, failed validation, build failure, trap or mismatch
stops publication. Compiler and probe diagnostics do too. Rename
the checked source over the destination only on success.
The samples test the actual output. The wider
[gate](VALIDATION.md#native-c11) also runs the independent S9
provider interpreter. The argument below establishes the general
claim for the admitted subset.

## Why the translation is safe

Assume a conforming hosted C11 implementation with exact
`uint64_t` and `uint8_t`, eight-bit bytes, unsigned int no wider
than 32 value bits, and `SIZE_MAX` at least 65536. The file checks
the widths and uses the required types. Supply the object, stack
and translation capacities below. Link the given declarations
without changes. This proof by hand concerns the generated unit
and the stated host contract.

For each typed scalar input we prove agreement with evaluation.
For each draft start with the same five words, page and fresh
session. Give corresponding reads the same replies and page
changes. We prove equality of the calls and arguments, the
public outcome, the entire private record and the remaining
page. This includes malformed inputs and replies. No local
operation needs a trap or has undefined behavior under these
assumptions.

### Proof independence and lowering

First use [independence before erasure](LOWERING.md#establish-independence-before-erasure).
Both targets start at the same successful admission. A reference
from ordinary code to a cubical proof is refused. In declaration
order, changing proofs while preserving admission and ordinary
definitions thus keeps the ordinary environment fixed. An ordinary
transport reduces to its payload. Any blocked evidence operation
that survives quotation is outside the admitted scalar grammar.
Proof fields cannot enter the ABI, control a branch or supply a
reader value. Finite indices keep their dynamic tests. Only now
omit proofs and static witnesses.

Use the [substitution and IR argument](LOWERING.md#from-scalar-entries-to-stack-code)
up to the representation by locals. It applies to the same
residuals, including both alternatives of each handled operation.
In particular the check for a finite index `i` of bound `n`
branches to failure exactly when `n <= i`. Using the successful
number in the handler loses no observable information. The
checked source still supplies every live test. Neither a static
proof nor a wire number can be reused as a ticket.

### Scalar invariant

Write L for the local count. The [verifier](../src/verify.c)
checks both arms, even on an unselected path. It marks parameters
initially, checks reads before marking a destination and intersects
marks at joins. Only the last statement of the outer block may
return. There are no loops, traps or memory operations in this IR
subset. Thus every path to a local read has assigned that local.
The [writer](../src/c11.c) makes one fixed array of L + 33 words.
Keep the related bindings in positions below L. A parameter is
copied by value after its Flag check. No other position is assumed
to have an initial value.

An expression of height h starting at scratch slot s writes only
s through s+h and leaves its value at s. A leaf copies a constant
or a marked local. A binary node computes the left child at s,
then the right at s+1. Their heights are at most h-1. The right
computation preserves the left result. The final assignment
reads both initialized words and replaces the first. This proves
the claim by induction. Starting at L with h at most 32 stays
inside the array. No local can alias scratch.

Take M = 2^64 - 1. All operands in slots have unsigned 64-bit
type. Integer promotion cannot change them to signed int.
The decimal ULL constants fit unsigned long long and their casts
preserve the word. Literal zeros and ones convert exactly.
Masks and the page size are positive. The common type can hold
both operands. Even on a host with narrow int and a signed long
wider than 64 bits, these conversions preserve the values.
Comparisons and logical operations give zero or one. Both values
are exact on conversion.

* Unsigned addition and multiplication implement the IR word
  operations. The admitted plain operations are in range. A
  checked sum overflows exactly when y exceeds M-x. At x = 0 a
  product fits. Otherwise overflow is exactly y > floor(M/x).
  Short circuiting excludes division by zero in the carry test.
  Only a successful branch uses the mathematical sum or product.
* Subtraction gives zero below the subtrahend and the exact
  difference otherwise. The division expression selects the
  denominator or one before dividing. Plain division has a
  positive denominator. Checked division takes its failure arm
  on zero. Unsigned division has no signed overflow case.
* Equality and order compare the full words. Bitwise union
  preserves flags. A nonzero condition selects the true block.

Each assignment, test and return has its own full expression.
An assignment updates the slot after computing the value.
Operand expressions have no competing writes. By induction on
a block, a set preserves the local relation, the selected arm
establishes it at the join and the last return gives the related
value. Other branches have no effect. The emitted body reads no
object after its lifetime ends. It makes no further calls.

### Memory and external calls

The [driver](../src/c11-driver.inc) uses just the following objects.
The page, entered flag and book have static storage duration. They
start at zero. Each invocation owns distinct automatic objects.
All observed words have explicit initial values. Before use the
driver clears all 32 automatic bytes and copies just the slice.

Arrays have their declared element types and natural alignment.
Every subscript is relative to the start of the same live array.
The compiler emits no pointer from a number, pointer cast,
pointer difference, overlapping word view or unaligned access.
There is no dynamic allocation. No address of an automatic
object escapes. The only shared data is the byte array itself.
The readers get scalar values. Changes to the page cannot alias
the private words, scratch or frozen copy. Calls have matching
prototypes. Argument expressions only read initialized objects
and constants. Their order of evaluation is immaterial. Each
reader call is the whole right side of an assignment. The store
finishes before the next full expression.

1. On a repeat, including reentry, return 6 before any page
   access, global write or reader call. The first call sets
   entered before testing any argument. It stays set.
2. Short circuiting checks length at most 32 before subtracting
   it from 65536. Next require offset at most that difference.
   Thus, for each i below length, offset+i is at most 65535
   and i at most 31. Neither sum wraps. Even the empty slice
   at 65536 forms no address. `simRange` also checks the target,
   pins and slice. `simAscii` sees every byte with no sign
   extension. Their conjunction accepts exactly U+0020 through
   U+007E. There is no trimming or repair. Bad input gives 6.
   A false policy gives 2. Neither path reads the host.
3. Read current once. Shifts of unsigned words use only 8, 24,
   32, 40, 56, 58, 59, 60 and 61, all below 64. The masks select
   exactly the [specified fields](RUN.md#read-two-facts-about-a-simulation).
   Pass the full raw word too. `simCurrent` checks the tagged
   failure, record constraints, reserved bits, single route and
   liveness. Tag 16 marks issue only on success. `simSelect`
   preserves errors and compares all three target bytes and
   every requested pin. In particular a prompt needs its run.
4. Only selection success sets request 32 and calls events with
   the exact first word. Decode fresh fields and pass the whole
   second word to `simPoint`. At either read a tagged failure
   must have one of the seven exact payloads. A malformed record
   gives changed. No high bit is discarded in the status test.
5. Read the local book and the reported shared bit together.
   The gate requires a valid point, neither use spent, a live
   single recipient, equal epochs, the entire requested target
   and both requested pins. Use the observed gate in the log even
   when history is detached. `simDecide` keeps the second error.
   On a valid point it refuses a missing atomic primitive as
   unsupported before considering the link or gate. With a
   primitive it requires both. All checked Flag arguments are
   single bits or the union of two bits. Their guards pass.
6. The resulting event is in 1 through 10. Therefore `simSpent`
   debits every completed attempt, even on reader failure, and
   the book records it. Exactly 8 and 10 insert. The caller gets
   8 on acknowledgement, 9 on either loss, otherwise the exact
   failure. Earlier refusals do not start an attempt.
7. Store eleven words with base offsets 0, 8, ..., 80. Each
   store uses indices base through base+7. The mask to 255 and
   shift by eight give the next low byte at each step. Every
   conversion to a byte is exact. The encoding is little endian
   on either host byte order. Write 32 more bytes at 88 through
   119. The target, length and frozen bytes occur only on a
   write. All unused bytes are zero. A written empty slice keeps
   its write flag. This exhausts the page accesses. All loop
   counters stop by 32 and cannot wrap.

The initial relation is preserved at each step by the scalar
invariant. The only transfers of control to the host are the
two reads in the same order as in Wasm. After the second read,
nothing outside the driver can intervene in the live decision,
debit and possible whole enqueue. The simulator can take this
transition at a single point before return. A sequence of C
stores cannot establish that property for a physical queue.
Apply the same [history relation](LOWERING.md#relation-to-a-history)
to identify the use, request and dispatch. Neither uncertainty
nor reentry can start another attempt. The [new laws](../test/native/laws.lang)
check concrete slots, both books, changes at the cut, complete
effects and the payload under replacement of the page. They
supplement the argument about C.

### Local bounds

The scalar frame has at most 4129 words in its array (33032
bytes) and at most 16 parameters. Each call visits at most
65536 IR nodes. A node adds one executed assignment, test or
return. Parameter copies and guards add at most 32. Static IR
limits count both arms and bound block depth by 96. Expression
depth is at most 32. There are at most 1024 entries and 1048576
nodes per input unit. No array has a variable length.

The draft uses the page, two private static words and, per
invocation, 32 automatic bytes and fewer than 32 named automatic
words including parameters. A store helper needs three more
words. No scalar calls another function. During a callback a
reentry returns immediately. Two simultaneous program frames
suffice, apart from the host and implementation overhead.

Count a complete expression, including a loop test or update,
as one step apart from its callees. Each has bounded size.
There are at most 42 scalar calls (range, 32 bytes, policy and
eight more). Three loops of at most 32 iterations and eleven
eight-byte stores together with the straight-line driver take
fewer than 2048 further steps. Thus
`2048 + 42 * (65536 + 32)` bounds the outer local work. Each
reentry has constant cost. Neither the number of host actions
nor the time to return from a reader follows from this bound.
