# Prove a recorded execution

One proof covers one completed call. It checks a private recording
against a public program, including the selected entry and, for a
draft, the checked simulator. It checks the result of the computation.
It does not call either reader, retry the draft or run an inference.

A verifier needs the program identified by the public hash. It can
get it from a trusted local catalog or check a proposed source file
and compare the hash. The file name is immaterial. Check the expected
statement independently. Accepting a proof for a statement supplied
by a stranger alone establishes no link to a particular session.

Read the [argument](ARGUMENT.md) and [security analysis](SECURITY.md)
before relying on this experimental implementation. The analysis is
conditional. It includes a quantum random oracle model for the proof
hashes and separate assumptions for the actual commitments.

## Try it

From the project root, run `make check-execution`. This builds the
TinyCC tool and supplies a synthetic recording of the first S9 draft.
Use a private directory you control. Choose four fresh output names.
Here the directory is under the ignored build tree. Stop on any error.

```text
mkdir -m 700 build/example
build/execution prove draft provider/draft.lang reviewThis build/check/execution/sample.trace build/example/public build/example/proof build/example/evidence build/example/result
build/execution verify draft provider/draft.lang reviewThis build/example/public build/example/proof
build/execution open-evidence draft provider/draft.lang reviewThis build/example/public build/example/evidence
build/execution open-result draft provider/draft.lang reviewThis build/example/public build/example/result
```

The same commands work for `scalar` with an ordinary executable entry.
Use `make build` if you already have a recording. The command prints
`ok` on success. It exits 1 for a refused program, failed proof or
failed opening. Usage, file framing and file access errors can give
exit 2. Any nonzero exit is a failure. Discard partial outputs
after an error or interruption. Creation uses exclusive opens
with mode 0600. The four files are separate. They can survive
a crash independently.

| File | Bytes | Who needs it |
|---|---:|---|
| Trace | 224 | Prover only |
| Public statement | 176 | Both |
| Proof | 8433500 for this example | Both |
| Evidence opening | 256 | Private, first 216 trace bytes then its 40-byte blind |
| Result opening | 48 | Private, last eight trace bytes then its own 40-byte blind |

The opening checks recompute the indicated commitment. They do
not check the proof. Opening evidence can reveal the result and
the private branch of an uncertain call. Never give the caller a
journal, proof secret or evidence opening as part of returning the
outcome. The verifier uses neither opening.

## One recording

All words below are unsigned little-endian 64-bit integers.
The header has 24 one-byte entries. Then come 24 evidence words
`w0` through `w23`. Word `w24` at byte 216 is the caller result.
Unset fields, unused words and absent replies must be zero.
The format records the state read by the machine. An unrelated
byte of a host page or an event never observed by the machine is
outside this statement.

| Header offset | Meaning |
|---|---|
| 0 | Format 1 |
| 1 | 0 scalar or 1 draft |
| 2 | 0 core Wasm, 1 hosted C11, 2 component (draft only) |
| 3 | Completion marker 1 |
| 4, 5 | Entry latch and initial local spent bit |
| 6 | New journal present |
| 7, 8 | Current request 1, then events request 2, or 0 in each unused slot |
| 9, 10 | Current and events reply arms |
| 11, 12 | Typed run and prompt option tags, 1 present |
| 13 | 0 first call, 1 reentry during current, 2 during events, 3 repeat |
| 14, 15, 16 | Live gate, debit and whole insertion flags |
| 17 | Private event from `simDecide` on a completed attempt |
| 18, 19 | Fresh and in range, then also printable |
| 20, 21 | Model calls and bytes, both zero |
| 22, 23 | Scalar arity and invalid-Flag bit |

### Scalar

Use at most 16 argument words in order starting at `w0`. Use zero
at offsets 4 through 21. Arity comes from the checked entry. A raw
Flag above one sets offset 23 and forces result zero, the target
ABI behavior. The source evaluator gives `EVAL_ARGS` on that input.
Otherwise use the exact scalar result, including any selected
overflow or division handler. There are no imports.

### Draft

Use zero at offsets 22 and 23. On a first call both initial bits
are zero. A nested or later call starts entered. Only a repeat
can start spent. The latter calls return 6 with no reads, checks
of the literal, new journal or change of state. The reason for
entry is recorded as an initial condition. One such proof cannot
certify the surrounding call.

| Word | Meaning |
|---|---|
| 0..2 | Packed target then two zeros, or typed provider, endpoint and incarnation |
| 3, 4 | Run and prompt values |
| 5, 6 | Offset and length |
| 7..10 | The 32 input octets in order |
| 11, 12 | Original reply payloads, current then events |
| 13 | Exact argument sent to events |
| 14, 15 | Both lowered reply words |
| 16, 17 | Issued use 16 and attempted request 32 if reached |
| 18, 19 | Inserted target and length |
| 20..23 | Whole inserted prefix with zero tail |

Retain the four original octet words for a component. For the raw
targets record the frozen slice when read, with the supplied unused
octets or zero padding. All supplied bytes are committed. A skipped
or out-of-range load needs no page access. The provider observes only
the selected prefix. A recorded input that overlaps the journal is
the value before the write or any callback.

Raw targets use zero option tags and take their pins directly.
For WIT, encode an absent value with zero payload. A present zero
maps to the invalid core value 256. If any target part exceeds 255
the entire target maps to 16777216. See the
[adapter proof](COMPONENT.md). Keep the original typed fields even
on rejection.

| Arm | Original payload | Lowering |
|---|---|---|
| 0 | Absent | Both request and response absent |
| 1 | Raw target word | Unchanged |
| 2 | WIT observed, packed as in [RUN](RUN.md#read-two-facts-about-a-simulation) | High bit must be clear |
| 3 | WIT failed, 1 to 7 | Set bit 63 |
| 4 | WIT malformed, any word | Preserve values at least 2^63 + 8. Otherwise use 2^63 |

An active callback requires its matching arm and answer. No
recording can finish the call by skipping a required reply. A
returned `timeout` is data. A still pending request has no final
result or proof of completion.

## Which execution does it describe?

The log is a lossless description of the reachable machine steps.
A fixed checked program, input, initial state and each reached
reply determine the intervening internal states uniquely. Expand
them by the following induction. No unchecked hint chooses a step.

1. The verifier checks the user unit, lowers it, validates the IR
   and selects an entry. For a draft it separately checks and lowers
   the embedded [provider](../provider/simulator.lang) and uses the
   existing `link_run`. This fixes all argument and result kinds,
   the policy and ten provider functions. Trust the same checker,
   bounds and [lowering proof](LOWERING.md) as the target gates.
2. Within a call, parameters fix the initial locals. Each constant,
   local read and binary operation has a unique word value. Each
   assignment extends the state. The lowering gives new temporaries
   to each arm. Only the two last assignments share a result slot.
   Select that slot using the test. An unchosen arm has no visible
   effects or later reads of its private locals. Induction on blocks
   gives precisely the returned word. The circuit can evaluate both
   arms because all word operations are total. Apply this also to
   each invocation of a linked provider function.
3. On a first draft call set the latch. Check the original destination,
   pins, page and 32-byte bounds with `simRange`. On a valid slice
   freeze the prefix. Require `simAscii` for each included byte.
   Invalid input gives 6. Otherwise check the policy, with refusal
   2 on false. Neither refusal imports anything. The synthetic
   simulator makes no model request, so both initial and final model
   budgets are zero. This assigns no D3 exhaustion code.
4. Only on admission consume current. Check its arm and lowering.
   Apply `simCurrent` to the full word and the specified fields.
   Issue only on success. `simSelect` also compares the target and
   requested pins. A failure ends the call with that result. Preserve
   an already issued number. There is no attempt yet.
5. Only after selection consume events. Require the exact initial
   word as its argument. This import reports the decision point
   after intervening events. It includes epoch, shared use, history
   link and primitive disposition. Apply `simPoint` and `simGate`
   with the recorded route, live bit, destination, pins, issue and
   decision epochs and the OR of local and shared use. Retain the
   gate bit independently of detachment and primitive availability.
6. Apply `simDecide` to status, primitive mode, detachment and gate.
   Use `simSpent`, `simWrote` and `simCaller` on that one event.
   A completed attempt debits once even on a failed second read.
   There is no second decision or intermediate callback. Require
   the exact target and whole literal when written, otherwise zeros.
   The local book becomes the debit bit. A fresh call ends with the
   latch set and a journal. The caller gets just the result.

This reconstructs the [private 120 bytes](RUN.md#private-record)
in order. Use the result, called-current bit, `w14`, `w16`, `w17`,
`w15`, header 14 to 16 as words, then `w18` through `w23`.
The [C11](NATIVE.md) and [WIT](COMPONENT.md) simulations give the
same observations after the stated conversions. Writing down these
fields from any completed target run satisfies the checks above.
Conversely, the induction fixes every imported operation, reached
response, intermediate decision, book update and output. There is
no need for a supplied CPU instruction log or a new host action.

The seven [failure codes](RUN.md#read-two-facts-about-a-simulation)
are unchanged. Private events 8, 9 and 10 give caller words 8, 9
and 9 respectively. Only 8 and 10 insert. The private branch
records what the simulator reported. A lost reply alone cannot
select a branch. The caller retains the D6 disjunction. A proof
does not establish the truth or completeness of any report,
physical enqueue, inference, provider progress or the identity
of a process that produced a recording. There is no live binding.

## Program and commitment encoding

The public statement is exactly these concatenated bytes.

| Offset | Bytes | Field |
|---:|---:|---|
| 0 | 32 | Selected entry's binary SHA-256 [v1 definition ID](STORAGE.md) |
| 32 | 48 | SHA3-384 execution digest |
| 80 | 48 | SHA3-384 evidence commitment |
| 128 | 48 | SHA3-384 result commitment |

The first two fields together identify the public program.
[definition.c](../src/proof/definition.c) visits the checked ordinary
definitions in order. The first pass over each v1 field counts
bytes. The second writes the big-endian length and the field to
the hash. It uses the same D syntax, normalized type and checked
core, with binder indices, primitive names and earlier global IDs,
as the store. A source can be checked without allocating SQLite
slots or printing a type. An erased proof has no executable slot.
No stored row, hash or lookup rule changes.

In parallel, compute a resolved digest for each such definition
with SHA3-384. Replace the initial ASCII `usher.definition.v1` by
`usher.resolved.v1` and each global's 32 bytes by its earlier
48-byte resolved digest. Recompute the frame lengths. The type
frame still starts with `usher.type.v1D`. Induction over earlier
declarations binds dependencies independently of the 32-byte
hashes, including dependencies erased by normalization.

[program.c](../src/proof/program.c) hashes the following unambiguous
sequence with SHA3-384. Tags here and below are ASCII without NUL.
Except inside v1 fields, integer encodings are little-endian.

1. `usher.machine.v1`, kind as u32, entry ID and resolved digest.
2. The selected IR function. For drafts append the u32 byte length
   and exact bytes of the checked provider source and the ten IR
   functions from `RANGE` to `CALLER` in link order.
3. Each function gives the parameter count, parameter kinds,
   result kind, local count and outer block. Use u32 for counts,
   indices, and the zero-based tags in [ir.h](../src/ir.h).
   Each block gives the statement count then those statements.
   A statement gives its tag and expression. For a set append the
   destination slot. For a branch append both blocks, yes then no.
   An expression gives its tag then a u64 literal, a local index
   or the binary operator followed by the two expressions.

The machine version fixes the three ABIs, guards and trace rules.
Retain the selected definition by content across namespace and
binder renames. Distinguish the same function used as a scalar or
as a draft policy. The backend of a particular call stays private.

Let `P` be the 48-byte execution digest. Draw independent 40-byte
secret strings `e` and `r` from the system random source on each
proof. Hash each concatenation with SHA3-384.

```text
evidence = SHA3-384("Uev0001" || P || e || trace[0..216))
result   = SHA3-384("Urs0001" || P || r || trace[216..224))
```

Slices exclude their upper endpoint. The different 7-byte tags
and fixed lengths distinguish both uses from the program and store.
The statement contains no target, raw answer, payload or opening.
