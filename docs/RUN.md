# Run a simulated draft

S9 builds a core Wasm executable for one part of the
[worked request](WORKED.md). Given a chosen pane, optional pins
and a draft, inspect the current route and try to insert the
whole draft. Stop for review. There is no Enter, inference, live
desktop access or retry. The model budget is zero calls and zero
bytes. Neither budget exhaustion nor its choice of failure arises.
The [native C11 target](NATIVE.md) uses the same wire and outcomes.

## Try it

From the project root, with the [pinned tools](../PIN), run

```text
make build
build/langc build provider/draft.lang --run reviewThis -o build/review.wasm
wasm-objdump -x build/review.wasm
node test/run-wasm.mjs build/review.wasm --sim < test/run/draft.txt
```

The [example](../test/run/draft.txt) asks for pane (1,2,3) in
run 5. It supplies the 29 bytes of "Keep it as a regression test."
at offset 128. The route has epoch 2 at both reads. The bridge
prints the interface and a line starting with `8 6 0`. The first
call queued the draft. The second refused reuse. The zero means
that the page checks passed.

The test bridge takes one line per fresh instance. Give the five
arguments, then the two import replies, all as unsigned decimal
words. Finish with the input bytes in hex, padded to 32 bytes.
The bridge also prints a private record in hex and the calls in
order. In `c:6` and `e:432347763334906369:6`, the last field is
the result of trying to reenter during that import. The middle
field of the latter is the argument to the second import. The
bridge checks and overwrites the page in each callback to test
isolation. After the call it tries a valid empty slice on the
same instance, even if the first input was malformed.

## What gets linked

`build PROG --run POLICY -o FILE` checks all of PROG. Choose an
ordinary definition with type

```text
Nat -> Nat -> Nat -> Nat -> Flag
```

The arguments are the packed target, run pin, prompt pin and byte
count. The [sample policies](../provider/draft.lang) allow either
a specific guarded pane with a length limit or any valid draft.
A policy may refuse. It cannot waive a check or create a ticket.

The compiler separately checks the embedded
[provider source](../provider/simulator.lang) with the same
front end. The [linker](../src/run-wasm.c) checks the scalar
types in both units, then includes the policy and ten provider
entries with their helpers inlined. User names cannot replace
the provider, driver or imports. The compiler validates the
buffered module with `wasm-validate` before opening the output.
For a Wasm draft it copies to `FILE.tmp` and renames that file
only after a successful close. Keep that sibling name free.

`check`, `eval`, `ir` and `abi` still describe the source file.
Plain `build` retains the scalar exports. The old `--runtime`
option and `--run` are mutually exclusive.

## Core interface

These are all the imports and exports. Interpret every word as
unsigned. The memory is unshared. Both limits are one 65536 byte
page. There is no start function.

```text
import sim.current () -> i64
import sim.events  (initial: i64) -> i64
export memory
export run (target: i64, runPin: i64, promptPin: i64,
            offset: i64, length: i64) -> i64
```

An instance is one new private session. Set up its memory and
call once. Even an invalid input closes the instance. Further
calls, including reentry, return 6 without importing or changing
memory. The simulator host owns the instance. Pass only the
outcome to the caller. The host knows the simulated events and
can inspect the page. Giving the caller that access would reveal
which uncertain branch ran.

* Pack the target as `provider + 256*endpoint + 65536*incarnation`.
  Each component is in 0 through 255. Keep all three. Use zero for
  an absent pin and 1 through 255 for a present run or prompt.
  A prompt needs a run. These bounds limit the wire domain.
* Use at most 32 bytes. Require `offset <= 65536 - length`.
  An empty slice at the end is valid. Accept exactly bytes 32
  through 126 inclusive. This is the one-byte UTF-8 encoding of
  the [literal range](AUTHORITY.md#check-literal-input).
  Input may overlap the output. Freeze it before any callback.
* Invalid input gives `changed`. A false policy gives `denied`.
  Neither path calls the host. There is no reserved invalid
  argument that bypasses the checks.

## Read two facts about a simulation

`current` supplies the issue observation. Only after a successful
selection does `events` receive that exact word. It supplies the
decision point after any intervening events, including the
simulated disposition of a reply. Both imports are readers.
Neither moves focus or writes input.

If bit 63 is set, read all 63 low bits as one failure code.
Accept only the following values. Other payloads give `changed`.

| Code | 1 | 2 | 3 | 4 | 5 | 6 | 7 |
|---|---|---|---|---|---|---|---|
| Failure | gone | denied | unsupported | hidden | unbound | changed | timeout |

With bit 63 clear, use this layout. Bit zero is least significant.

| Bits | Meaning |
|---|---|
| 0..23 | Packed target |
| 24..31 | Reported run or zero |
| 32..39 | Reported prompt or zero |
| 40..55 | Route epoch |
| 56..57 | Route kind, 0 none, 1 other control, 2 single, 3 broadcast |
| 58 | The sole recipient is live |
| 59 | The shared use is already spent |
| 60 | The issuing history is detached from the start of delivery |
| 61..62 | 0 no primitive, 1 acknowledged, 2 loss before enqueue, 3 loss after enqueue |

For `current`, bits 59 through 62 must be zero. For either read,
a route other than single must have zero target, run, prompt and
live bit. A dead single must have zero run and prompt. A nonzero
prompt needs a reported run. A malformed record gives `changed`.
An error on either read keeps its failure code.

## Issue, spend and report

A non-single observation gives `unbound`. A dead single gives
`gone`. A live single issues a fresh ticket. If its target or
any requested pin differs, drop the ticket and return `changed`.
Up to here there is no delivery attempt.

Selection starts the sole attempt. Spend on every completed
attempt, including a failed second read. On a valid decision
record, first require the atomic primitive. Without it return
`unsupported`. Otherwise require the history link and the live
[gate](AUTHORITY.md#decide-and-spend). Check the single route,
whole target, epoch, liveness, shared use and every pin. Any
failure gives `changed`. The simulator carries out the check,
debit and possible enqueue in one uninterrupted local step.

| Returned word | Meaning for the caller | Simulated insertion |
|---|---|---|
| 1..7 | Refused with the corresponding failure | None |
| 8 | Queued with the receipt for this session's unique dispatch | One whole draft at the requested target |
| 9 | Uncertain for this session's unique request | None or that same single insertion |

A receipt identifies the dispatch by session and request. It
says nothing about echo or acceptance. Never replay after 9.
Any later submission would need a new inspection and a fresh
ticket for the same target. This program has no such operation.

## Private record

The first completed call writes bytes 0 through 119. Interpret
the header as little-endian unsigned 64-bit words. Flags use
zero and one. An absent field is zero. Test the presence fields
even if a value is zero.

| Offset | Meaning |
|---|---|
| 0 | Returned word |
| 8, 16 | Called current, raw observation |
| 24 | 16 for the first issued use ID |
| 32, 40 | 32 for the first request ID, raw events reply |
| 48 | Gate alone, before testing the history link and mode |
| 56, 64 | Debit, insertion |
| 72, 80 | Insertion target and length, only if inserted |
| 88..119 | Bytes inserted, padded with zeros |

16 and 32 are distinct tags for the two first ordinals. Each
counts zero earlier actions of its kind in this session. There
is no cross-session ID and no handle for resuming an instance.
The host retains the input and surrounding history separately.
This record describes only the program's observations and
contribution to that history. Keep it private.

## Assumptions

Supply a conforming engine with the [local resources](LOWERING.md)
and correctly typed imports. Encode failures as values. An
exception, engine interruption or import that never returns is
outside the completed-call contract. No local bound can force a
host to reply. A pending attempt has no completed result and
cannot be retried through this instance.

To interpret a successful report as facts about a history,
the simulator must supply true projections of legal cuts. Keep
epochs and IDs in range without wrap, truncation or reuse of an
incarnation. Report the actual route, guards, link and shared
use. The module checks the format and all local conditions. It
cannot tell that an otherwise valid report lied. See the
[lowering argument](LOWERING.md) and [gate](VALIDATION.md).

This is a bounded simulator. It gives no guarantee of physical
delivery. The [component](COMPONENT.md) wraps this executable
with a typed WIT interface. Whether, where and when to bind
macOS remain open.
