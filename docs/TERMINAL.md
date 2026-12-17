# The S5 terminal simulator

On 2026-12-16 the owner chose an in-language simulator for S5.
Whether to build a macOS binding, its location and its timing are
open. The [provider scopes](../SPEC.md#7-completed-interactions-d6)
still apply. The [design](../design/DESIGN.md) calls the two parts
of this slice D2 and D3.

## Try it

From the repository root, run these commands.

```text
make check-terminal
build/langc check build/check/terminal.lang
```

The first command builds the TinyCC checker. It assembles the
[cell library](../formers/cells.lang) and the [provider](../terminal)
in dependency order, then adds the [clients](../test/terminal).
The second command prints `ok`. To inspect a particular example, start
with [the round trip](../test/terminal/history.lang), [the crop](../test/terminal/pixels.lang)
or [the second read](../test/terminal/reread.lang). The combined file
includes their definitions. Individual fragments can use earlier names.

Each provider function takes explicit simulated inputs. The checker
computes their results while checking paths. There is no host call,
model inference, ABI entry or executable provider here. The full gate
also reopens the library in SQLite before adding the clients.

## Identity and time

[Identifiers](../terminal/identity.lang) have a kind and a word.
A target is a provider, an endpoint and an incarnation. A place is an
application, window, tab and pane. Each is a different kind. Two panes
can display the same title and two providers can use the same endpoint
number. Neither fact makes their targets equal.

A surface records its place, tab selection, viewport, title and optional
run. Panes in one tab agree on selection. In one window at most one tab
can be selected. Each window can have its own selection. The viewport
has an exposure bit, scroll position and rectangle. Only `single t`
means that t is the sole keyboard recipient. The other routes are
`unrouted`, another control and a group of at least two live targets.
For groups compare membership in both directions. A repeated target
is invalid. Reordering recipients leaves the epoch alone.

The [ledger](../terminal/history.lang) starts with no live or retired
targets, no route and epoch zero. A list represents the finite live
map. Arrival requires an unused provider and endpoint pair. Loss of
continuity requires retirement. A retired triple stays in the ledger
even after the endpoint returns. Reuse needs a fresh incarnation.
Redraw changes a live surface while preserving its target. Selection
changes the whole tab in its window. It grants no keyboard authority.
Routing is a separate event. A route change increments the epoch,
including when retirement invalidates the old route. Overflow refuses
the prefix. A trip to a search field and back advances twice.

These are checked construction rules for replay. Raw rows, lists and
states are data. A provider cut must contain a legal history. The most
recent event is at the head of its word. Tails are earlier prefixes.
Replay starts at the oldest event. A failed prefix stays failed under
every extension. `continueHistory` checks a new segment against the
old ledger. `resumeHistory` proves agreement with replay from the start.

Each `Hist` carries its log, final ledger and a path from replay to
success with that ledger. [Decisions](../terminal/discrete.lang)
compare stored words, products, sums and lists. A decision gives a
constant choice on each path type. Adjusting by the chosen loop and
using path induction proves that any two paths with the same endpoints
agree. [The history proof](../terminal/set.lang) applies this argument
to replay results. Equal legal logs determine equal ledgers. The
witnesses of legality then agree. This gives decidable equality of
histories and a checked `isSet Hist`. Equal final states alone do not
identify histories.

`end` reads the state. `Live h t` is the proposition that t is in that
state's map. A behaviour `B A` maps a legal history to an A.
`terminal t` returns an optional surface. `focused` reads the route.
`mapB` operates on an answer. `pairB` supplies both behaviours with
exactly the same history.

## Finite observations

S5 reuses the [S4 cells and duals](CELLS.md). Each bound applies to
the observer and updates stated here. The unbounded descriptions in
proofs are separate from these first-class finite presentations.

### Occurrence over arbitrary event words

Fix a [predicate on events](../terminal/occurrence.lang) and observe
whether it has ever held. The carrier is the free writer of event
words returning unit. A context adds any earlier and later words.
The empty word gives false. Supply a legal history witnessing true.
This requirement rules out claiming two reachable codes for a
predicate that never holds.

Induction on concatenation proves the update. Take the logical OR
of the old bit and the bits from the two added words. The empty
context recovers the old bit. `eventCells` packages the writer,
observer and proof that these two classes are exact.

For legal histories, compare the answers after each common update
with legal results on both sides. `Occurrence` carries legal witnesses
and both directions of this equivalence. In the
[retirement example](../test/terminal/occurrence.lang) the bit for a
retired target stays true when the endpoint returns. The new target
has its own bit. An empty history and one with a newly arrived target
agree that it has never retired. Only the latter allows retiring it
next. Use replay to check legality.

### Scheduled prefixes

[A schedule](../terminal/prefix.lang) fixes a legal history, two
actual events and the two legal extensions. It includes the paths
that check the logs. The event cells for this observer are the two
positions in the schedule. They add a label to the free word.
The carrier is a writer of these words returning unit. A context adds
any earlier and later words. The observer returns a stage and its
optional history. An attempt outside the schedule returns the refused
stage and no history.

| Word in time order | Result starting at the first cut | Code |
|---|---|---|
| Empty | Initial history | 0 |
| First | Middle history | 1 |
| Second | Refusal | 2 |
| First then second | Final history | 3 |
| Every other word | Refusal | 4 |

All five classes have representatives. The second label alone can
follow an earlier first label. No earlier word can rescue a word in
class 4. Reading with no additions and with just that earlier label
recovers the code. Induction over words proves that every update and
read factors through it. `prefixes` packages the bound, writer laws,
reachability and both directions of agreement. This is a restriction
to two named extensions. The separate replay laws hold for arbitrary
finite words of actual events.

### Immutable recorded values

A [chart](../terminal/views.lang) supplies n values of X, a key in
`Fin n` and a proof that every enumerated value gives its own code.
For another x, `Fits` requires a path back to x after decoding the
key. A key alone cannot reconstruct an arbitrary input.

`records` uses a writer of event words returning one chart index.
The word is an annotation. The only updates surround it by any two
words. The observer reads the full recorded value at the index.
Every index occurs with the empty word. Reading in the empty context
and taking the key separates the indices. The code and readout are
unchanged under all the allowed updates. `original` gives the path back
to a supplied value with a `Fits` proof.

[The indexed examples](../terminal/images.lang) cover one particular
sample per source at a fixed target, or the seven failures and one
specified success of `Result A`. The [clients](../test/terminal/images.lang)
also use missing and empty text as separate AX values and a singleton
chart for a particular inventory. A different body, incarnation or
success needs its own evidence. These charts do not update a stored
sample after a redraw.

### Behaviours

`Views` packages d distinct legal histories, a chart of n answers
and a starting position. There is at least one history. A client
supplies a behaviour and proof that its answer fits the chart at
every position. A code is a table `Fin d -> Fin n`. Its bound is
n raised to d. The d digits avoid machine-word exponentiation.

All maps of the d positions to themselves are allowed updates. The
dual is a trace on this monoid. Each observer reads one slot using a
constant map. Reindexing a trace moves each digit to the requested
slot. Reading in the identity context and applying the answer key
separates the tables. The package checks the dual laws, every update,
factorization and exact agreement. It supplies a covered behaviour
for every table. For covered behaviours it checks the equivalence
between code equality and agreement at every slot after every update.
Mapping and pairing answers use the same named cut. To encode a new
answer type, supply its own chart and coverage.

[The example](../test/terminal/window.lang) observes three cuts of a
route round trip with two possible answers. The first and last answers
agree. The middle one distinguishes the trip. These results give no
finite bound for all legal histories, functions, queries or tickets.
Each new observer or update needs its own R3 argument. The S4 report
quotient still concerns one proposition at compatible revisions and
only its support and counterevidence bits. Keep the original records.

## Acquisition

A [cut](../terminal/survey.lang) gives the legal history at acquisition,
scene, call interval and any known content revision. The simulator
accepts explicit replies to individual calls. The provider is responsible
for truthful associations, times, revisions and fresh sample IDs.
Success at one cut gives no promise about the next one.

The [result](../terminal/acquisition.lang) of a completed call has a
value or one of seven failures. In order these are `gone`, `denied`,
`unsupported`, `hidden`, `unbound`, `changed` and `timeout`.
`onFailure` requires all seven branches. Local checks terminate within
the limits of the checker or refuse. No law says a provider will reply.
S6 [wraps and sequences these calls](SEARCH.md#completed-calls) in
the relation for ordinary results.

### Survey and visit

A plan lists application, window and channel triples. Only requested
areas contribute to a survey. Coverage keeps the order of the plan.
Each entry distinguishes three cases.

| Status | Meaning |
|---|---|
| `none` | No report for this area |
| `some (failure f)` | An inspection failed or the report was invalid |
| `some (success unit)` | Inspected, including a successful empty result |

The report must match the scene, interval and any known revision.
An area with duplicate replies, duplicate keys or targets outside
the live map at that site fails as unbound. Hints need the same scene
and a valid rectangle. A bad area contributes no findings. The
inventory includes the stamp, coverage and hints of successful areas.
It enumerates reported targets in live map order with a proof that
they are distinct. Two channels can report the same target.

[Resolution](../terminal/resolve.lang) checks the current scene,
an explicit provider link at the hint rectangle and a live target.
A preview supplies no identity. No link or multiple links give
`unbound`. A stale scene gives `changed`. If inspection requires
selection, `resolve` returns `hidden`.

Only `visit` may select a tab. It records the requested selection and
the resulting ledger even when the second check fails. It requires a
fresh unambiguous link in the same scene to the same target. It never
requests keyboard focus or input. A successful visit returns a target.
Use a new read to see its contents.

### Reading one target

[`read`](../terminal/read.lang) looks up the requested target at the
cut. It never consults the keyboard route. It checks the scene, scope,
scroll position and time. The acquisition interval lies within the call
and starts at or after the requested time. Any requested or known
revision must be present and match. A viewport needs a selected tab
and an exposed pane. A hidden tab can still have an AX label.

A reply needs exactly one recipient. `Binding t` records the scene,
that recipient and a path from t to it. Reusing just the endpoint with
a different incarnation fails. `Sample t s` keeps that binding, the
sample ID, stamp, scope, source evidence and payload. `SomeSample t`
pairs the source with its sample and keeps the target fixed.

* `readAX` retains the element, an opaque tree token, optional text
  and an optional ordered range. A requested range must match the
  exposed range. A supported empty string differs from missing text.
* `snapshot` accepts a frame, pane and clip. The pane must match the
  live surface and fit the frame. The clip must fit the pane. A
  viewport uses the entire pane. A region must match the clip. A
  whole window is allowed only if all three rectangles agree.
  The returned image contains just the crop.

Rectangles use a top left origin and positive dimensions. Check the
last coordinate with checked addition. Compare distances before
adding offsets. Each axis of a crop supplies a function from
`Fin extent` to `Fin limit`. For every input it must prove that
adding the offset gives the output coordinate without overflow.
The crop uses those functions on the private frame. A shot carries
positive dimensions and a function from bounded coordinates to
four channels in `Fin 256`. `pixelAt` checks both indices and returns
`none` outside the image.

[`textRead`](../test/terminal/reread.lang) keeps the AX result.
It tries a separate snapshot only when allowed and AX is unsupported
or text is missing. Each call has its own cut. `reviewSamples` keeps
both samples and requests another inspection on disagreement, a
different scene or scope, or missing or different revisions. The
caller supplies any disagreement about content. Matching stamps
cannot settle it.

## Simulated model budget

[`simulateCall`](../terminal/budget.lang) takes an indexed sample,
its policy, a destination and request bytes. The policy lists allowed
model IDs. It includes an attestation that sensitive regions were
excluded and an exclusive retention deadline. Failure of any check
gives `denied` without dispatch. All examples use synthetic data.

Before dispatch, reserve one call, all request bytes and the maximum
reply size. A short reply gives no refund. Overflow or insufficient
funds stops the call without a transcript. Check the actual length
before decoding. An oversized reply closes the remaining budget.
The caller supplies the failure on exhaustion. Q9 leaves this choice
open within the seven D3 failures.

Every simulated dispatch keeps the request and raw reply or failure
as private evidence. The derived answer and transcript share the
source policy. `privateEvidence` checks it again on access. This is
a model of a policy check. It trusts the supplied exclusion and byte
encoding. It cannot redact actual data, isolate raw values, enforce
deletion or verify inference. Keep real samples, traces and derived
answers out of public programs and logs.
