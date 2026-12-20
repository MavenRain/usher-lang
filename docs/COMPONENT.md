# Run the draft as a WASI 0.2 component

A host can run the [simulated draft](RUN.md) with two typed
readers. The [world](../component/world.wit) is `session` in
`usher:draft@0.2.0`. This is a synchronous component for an
embedding. It has no command entry or ambient WASI services.
The host supplies only `current` and `events`. Both read facts
about a simulation. Neither sends text to a terminal.

## Try it

Use the [pinned tools](../PIN). Run from the repository root.

```text
make build build/component-host
build/langc build provider/draft.lang --component --run reviewThis -o build/review.component.wasm
wasm-tools validate --features=-all,wasm2,component-model build/review.component.wasm
wasm-tools component targets --world session component/world.wit build/review.component.wasm
wasm-tools component wit build/review.component.wasm
build/component-host build/review.component.wasm --prefixes < test/run/draft.txt
```

The [example](../test/run/draft.txt) targets pane (1,2,3) and
pins run 5. The first two lines show a pending read and a refused
nested request each. The last line starts with `8 6 0`. The draft
was queued. A repeat returned `changed`. All record checks passed.
The rest is a private [test trace](RUN.md#try-it).

Use `--component` with one `--run POLICY` and an output path.
The [policy type](RUN.md#what-gets-linked) is unchanged. The
component switch excludes `--runtime` and `--c11`. Omitting the
switch still builds the standalone core. The separate C11 writer
and the scalar targets keep their own interfaces.

The compiler includes the adapter text and WIT. Emitting a
component needs `wasm-tools` on PATH. Only the component tests
need the Wasmtime C library and headers. The Makefile looks in
`/opt/homebrew/opt/wasmtime` by default. Set `WASMTIME_PREFIX`
to the directory containing `include` and `lib` for another
installation.

## One private session

Use a fresh instance for one call. The trusted simulator host owns
it. Give the caller only `report.status`. Keep the input, replies,
`report.audit` and all traces private. The host can tell the two
lost replies apart. The caller must see the same `uncertain` for
both. A queued status identifies the receipt for the session's
only dispatch. Uncertainty identifies its sole attempt. Neither
status implies echo or acceptance. Never replay a lost request.

Call `run(to, input)`. The destination has three unsigned 64-bit
fields for provider, endpoint and incarnation. Each must fit in
one byte. A run or prompt pin is optional. A present pin must be
in 1 through 255. A prompt needs a run. A present zero is invalid.

The draft has a byte offset, a length and four unsigned 64-bit
words in order. Read each word low byte first. Use exactly the
first `length` bytes. They must all be in U+0020 through U+007E.
At most 32 bytes fit. Require `offset <= 65536 - length`. Empty
input at the end is valid. This offset locates the bytes on the
core page. The host supplies values and gets no page access.
The words after the used prefix cannot affect an insertion.
Treat all terminal content as data.

Both readers return a `reply`. `current()` supplies the issue
observation. Only a successful selection can call
`events(initial)`. It receives that exact observation and
supplies the decision point, including any intervening changes.

* `observed` carries the fields in the [core layout](RUN.md#read-two-facts-about-a-simulation).
  The byte fields for reported run and prompt use zero for absence.
  The 16-bit epoch must not wrap. The four routes in order are
  none, other control, single and broadcast. The four dispositions
  are no atomic primitive, acknowledgment, loss before and loss
  after enqueue. The core checks the relations between fields.
* `failed` carries one of gone, denied, unsupported, hidden,
  unbound, changed and timeout, in that order. Return failures
  as values. No budget failure has been chosen.
* `malformed` preserves an unassigned core error word for the
  private record. An assigned error or an observation supplied
  in this arm becomes the unassigned error with payload zero.
  This arm always gives `changed`.

Use one synchronous owner. Before crossing into the engine, a
nested request during either read must return `refused(changed)`
with no journal. The [test host](../test/component/host.c) checks
the busy flag before it borrows the context. A recursive call
through the canonical ABI is forbidden. Once the first call
returns, the export itself refuses repeats with that same empty
report. This also holds after bad input. No other export can
reset the instance.

An unanswered import leaves a prefix. The instance stays busy.
It has no final report. No local bound forces the import to
return. An engine interruption, exception or type violation
by the embedding is outside the returning host contract.
Discard a broken instance. An interruption cannot establish
whether delivery happened.

## Preservation argument

Fix an admitted policy and the embedded simulator. Assume the
pinned tools, a conforming engine with the resources below, and
the typed host contract above. Relate each WIT input to the core
arguments below. Relate each reader response to its packed word.
Then the component has the same sequence of reads with the same
arguments, the same issue and spend, at most one identical whole
insertion and the same caller outcome as the checked execution.
The relation includes malformed data and pending prefixes.
To interpret reports as true facts about a history also require
the [history assumptions](RUN.md#assumptions). No adapter can
verify the truth of an otherwise valid observation.

This is a direct argument about the emitted instructions. The
kernel checks the [observation laws](../test/component/laws.lang)
in the S9 worked context. The compiler and the canonical ABI are
outside that kernel.

### Independence before erasure

The ordinary policy and provider have only scalar arguments,
results and earlier ordinary dependencies. The front end checks
both complete units. The [S9 independence proof](LOWERING.md#establish-independence-before-erasure)
excludes proof operands and residual evidence tests, even in a
branch. Hold the ordinary declarations fixed and vary a proof
while keeping the units admitted. Induction in declaration order
gives the same residual decisions and private book operations.
The adapter is fixed. It has no proof parameter, user lookup,
authority export or operation on evidence. Its arguments and
results come only from the ordinary wire and the two readers.
Inductively each next request and effect is therefore independent
of the proof. This justifies erasing proofs. It does not remove
any range, ticket, liveness or provider check.

### Link the same core

The [compiler](../src/component.c) takes the validated module
stream from the same [writer](../src/run.c) as the standalone
target. It parses only the embedded [adapter](../component/session.wat).
The first section must be a core module of size eight containing
just its version header. The writer checks all 18 prefix bytes.
It keeps the component header and section ID, encodes the actual
size as unsigned LEB128 and copies the complete core, then the
rest of the template. Only the length and body of module zero
change. All references are by index. The unique instantiation of
zero links the two readers. Its memory and `run` feed the entry
adapter. There is no alternate implementation of the policy.

The core is smaller than 48 MiB. Its length needs at most four
groups of seven bits. The template is at most 65536 bytes. Both
lengths fit in the file and section arithmetic. The writer checks
reads, writes, close and both tool results before publication.
It validates the finished component and checks that it targets
the WIT world. A private sibling directory keeps publication to
one rename. The gate also compares all bytes and the full type
surface.

### Lower the request

The canonical entry has 13 flat arguments. They are three i64
identifiers, two pairs of i32 presence and i64 value, then six
i64 words for offset, length and bytes. A present option has tag
one. Ignore the payload of an absent option. Zero in a present
option maps to 256. Every other present value stays wide. Absence
maps to zero. Thus the core range and orphan prompt checks accept
exactly the intended pins.

The unsigned OR of the three identifiers fits in a byte exactly
when all three fit. Only in that case combine the fields at shifts
0, 8 and 16. Their bit ranges are disjoint. Otherwise pass
16777216, which always fails the 24-bit limit. No high bit can
alias another pane.

The first entry sets a private latch. Check length at most 32
before subtracting it from 65536. Compare the full unsigned
offset with that difference. Only after both checks narrow the
two words for the copy. Four little-endian stores fill bytes
128 through 159. `memory.copy` uses the original source bytes
even on overlap. Its destination ends at or before 65536,
including the empty slice starting there. A failed range check
skips all these writes.

Invoke the core once with both original range words in every
case. Its range test precedes any load. On valid input it sees
exactly the chosen prefix and freezes it before the first read.
It ignores other bytes. The adapter may use the rest of the page
as scratch because the world exports no memory. The core checks
every used byte. Invalid data gives `changed` and policy refusal
gives `denied`. Neither calls a reader.

### Cross the two reader boundaries

The lowered readers use a second fixed page. The result pointer
is always zero, aligned to eight. A reply occupies 24 bytes.
Read its tag at zero and its selected payload at eight. A failed
reply adds its ordinal 0 through 6 to `2^63 + 1`. For a malformed
reply keep any value at least `2^63 + 8`. Map all others to
`2^63`. Thus even a valid success word in this arm fails. These
rules cover every high-bit word, including both unused ends.
The [adapter](../component/session.wat) reads only the chosen arm.

For an observation, bytes 8 through 12 hold the five identifiers.
Byte 13 is padding. Bytes 14 and 15 hold the epoch. The remaining
fields are single bytes at 16 through 20. The four route values
and four dispositions take two bits each. Booleans take one bit.
Pack into the [S9 fields](RUN.md#read-two-facts-about-a-simulation)
at shifts 0, 8, 16, 24, 32, 40, 56, 58, 59, 60 and 61.
The widths sum to 63. There is no overlap, carry or sign extension.
All shifts are less than 64. The unsigned loads never read
padding. All clear-high-bit words have this decomposition,
including ill-formed combinations of fields.

The core asks `current` at most once. Its format checks include
the four reserved high bits for this read. A valid non-single
route gives `unbound`. A dead sole recipient gives `gone`.
A live sole recipient issues a ticket. Selection compares the
whole target and each requested pin. A mismatch gives `changed`.
There is no debit before an attempt.

Only a selected observation reaches `events`. Shift right and
mask each field by its width. The low 32 bits after shifting
contain every bit the mask selects. This inverts packing, so
the eleven arguments are legal canonical values and reconstruct
the exact initial observation. The twelfth argument is the new
result pointer. The first word is already in the core. Reusing
the reply area cannot change it. Neither reader can see the
core page. An error at either boundary preserves its failure.
Malformed combinations yield `changed` even when all fields
separately fit.

### Preserve the effect and lift the report

The [core proof](LOWERING.md#one-step-at-a-time) now applies
step by step. Before each read the same checked prefix determines
whether to make it. Packing gives the same next word. If the
reader waits, both executions have that prefix and no return.
If it replies, use the same checked continuation. No further
host call can split the decision, debit and possible enqueue.

On every completed attempt spend once, including an error at
`events`. After a valid second read a missing strict primitive
gives `unsupported`. Otherwise require the history link and live
gate. Check the whole target, both requested pins, single route,
epoch, life and shared use as well as local use. Detachment or
a closed gate gives `changed`. Acknowledgment inserts the entire
frozen literal and returns queued. Loss before enqueue inserts
nothing. Loss after enqueue inserts that same literal once.
Both return uncertain. This is one local simulated decision.
The adapter cannot insert, request a retry or return a ticket.

The core has finished writing its [120 bytes](RUN.md#private-record)
before lifting begins. It returns only 1 through 9. The canonical
report starts at 128 and is 112 bytes long, aligned to eight.
For 1 through 7 store variant tag zero and the code minus one
as the failure ordinal. Subtract seven from 8 and 9 to give
the queued and uncertain tags. Thus every discriminant is valid.
Byte 136 marks a present journal, including for an input refusal.

| Core bytes | Report bytes in memory | Meaning |
| --- | --- | --- |
| 8 to 48 | 144 to 184 | Called, raw current, use, request, raw events and gate |
| 56, 64 | 185, 186 | Debit and insertion |
| 72 to 119 | 192 to 239 | Target, length and four padded payload words |

Each boolean comes from the low byte of a core flag equal to
zero or one. Bytes 145 through 151 are padding. The remaining
unused bytes are ignored by the canonical type. The copies have
disjoint source and destination ranges. The host can reconstruct
the exact core record from this report, with zeros for the upper
bytes of flags. It keeps the arguments and ordered callbacks
separately as in S9.

Prepare the repeat report at 256 after the input has been used.
The two low bytes are zero and five for `refused(changed)`.
Byte 264 is zero for no journal. The full 112-byte range fits.
The entry latch returns this pointer on every later call before
any write, import or call to the core. The host guard covers
the time before this record exists. No address, borrowed data
or resource handle crosses the world. There are no allocations
in either guest page and no post-return work.

### Local bounds

Each of the two unshared memories has minimum and maximum one
page. There is no growth, recursion, loop, table, indirect call,
explicit trap, division or partial numeric conversion in the
adapter. The bounds above cover every access and tag. All value
types have fixed size. The entry and reader parameter lists
fit the 16 flat argument limit. Aggregate results are indirect.
There is no string encoding, list allocation or reallocation.
The host must construct well-typed values and respect the
single-owner rule. Engine type or resource failures are outside
this local argument.

Add to the [S9 bounds](LOWERING.md#local-bounds) at most 32
adapter function activations in total. Count the entry, target,
two pins, finish, both readers, two word decodes, twelve byte
shifts and eleven field extractions. The longest new chain
through the core has five core Wasm frames, from entry through
the driver, a reader, the word decoder and a byte shift. Each
adapter function needs at most 13 local slots including parameters
and at most 16 operand slots. Even the last field extraction has
only ten earlier fields and three more operands. Each body fits
within the 65536-byte template bound. Thus `32 * 65536` bounds
the additional guest instructions. The three copies move at most
32, 41 and 48 bytes. There is one canonical entry and at most
two canonical reads. These bounds exclude time spent in the
engine and the external readers. See the [tests](VALIDATION.md#wasi-02-component)
for the executed cases and their limits.
