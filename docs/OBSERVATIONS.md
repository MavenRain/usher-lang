# What a finite observation preserves

Losing the reply to a request tells the caller very little. Compare
the two outcomes in [the example](../test/protocol/audit.lang).
Both say `uncertain` with the same request number. In one trace
the request wrote nothing. In the other it wrote the whole literal.
A caller can use the same recovery rule in both cases. An auditor
who needs the tape must keep a different record.

Run `make check-protocol`. The five clients below pass the finite
images and their laws as proof values. They use the [S5 simulator](TERMINAL.md)
and the [S6 completed relation](SEARCH.md). The [worked request](WORKED.md)
still runs separately. Nothing here can issue host input.

| Question | Fixed data | Code bound | Updates |
|---|---|---|---|
| Which checks pass? | One target, issue, use and `d` legal visits | `2^(1+d)` | Add spent uses and pins on either side |
| Would the gate admit? | The same window | `2^d` | The same additions |
| What happened between checks? | One ticket view and two recorded steps | 5 | Add earlier and later position labels |
| Was this write the only one? | One request ID and expected write | 3 | Surround a trace with earlier and later items |
| Which answers can the reader or client see? | A table with `n` inputs and `d` slots | `n^d` | Select, repeat or omit slots |
| Which full record was filed? | One chart with `n` slots | `n` | Add events to its annotation log |
| Which calls completed? | `d` legal triples with checked answers | `2^d` | Reindex those questions |

These bounds count classes for fixed parameters. They say nothing
about the size of the parameters. A chart can contain long texts,
histories and witnesses. Changing the question can change the
equivalence relation. In particular, two records that agree on the
gate can disagree on a pin.

## What needs a derivation

Use the [admission rule](../SPEC.md#3-admission-of-type-formers)
and [the base ceiling](PLAN.md#3-minimum-base-types-and-operations-r4)
with the [Q2 and Q6 amendments](PLAN.md#12-questions-for-s1). Keep
paths, products, dependent pairs, functions, sums, propositions and
truncations as proof structure. The base includes text, naturals,
lists, identifiers, finite indices, flags, failure, option, result,
input and the ticket interface. Q6 uses exact integer similarity.
A new domain family still needs its own observation.

* [Issue and decision](../protocol/issued.lang) fix the target,
  `UseId` and `IssueCut`. The full charts cover `IssueRecord`,
  `RunIdOf`, `PromptAt`, `PromptIdOf`, `Pin` and `GatePoint`.
  A prompt ID is an identifier.
  `GateVisit` and `GateWindow` index a particular experiment.
* [Delivery records](../recordings/records.lang) cover `Motion`,
  `Eligible`, `Recipient`, `TicketView`, `CurrentView`, `BookView`,
  `BasisAt`, `CallCuts`, `Sides`, `DeliverySpan`, `DeliveryId`,
  `Write`, `Ambient`, `Dispatch`, `TraceItem`, lists of trace items,
  `Receipt`, `DeliveryReport`, `Certified`, `Primitive`, `Reading`
  and `Reinspection`. They also cover the concrete `Literal`, `Input`
  and target-indexed `Outcome`.
* [Reader and client records](../recordings/questions.lang) cover
  `RecordIndex`, `Original`, `PromptArea`, `ReaderInputs`, `PromptKind`,
  `OptionLabel`, `PromptFacts`, `Projections`, `Saved`, `Matched`,
  `QuestionRead`, `NextStep`, `DifferentPane`, `StoppedHere`,
  `TypedThere` and `There`.
* [Evidence](../recordings/evidence.lang) includes `Guard`, `SinceRead`,
  `Reviewed`, `Approval`, `Resume`, `ReadyToSend`, `Post` and `Success`.
  Keep the actual gap, reinspection, selected endpoints and paths.
  The predicates `At`, `IssuedRoute`, `Live`, `RunAt`, `Unspent`,
  `GuardHolds`, `GateAt`, `Gate`, `PrintableSingleLine`, `inHistory`,
  `atDecision`, `Quiet`, `SentAtRequest` and `Agreement` constrain
  the original values. A decision bit alone cannot replace those
  records.
* [Affine inputs](../recordings/consume.lang) have consuming
  observations. The finite classes contain ordinary data. A
  representative never creates fresh authority.

## Two ways to observe a gate

Use [the writer and dual laws](CELLS.md) throughout. For a writer,
a unary cell adds a monoid element `m` before the rest of a word.
The carrier is `M x A`. Return pairs the unit with a value. Bind
continues from the value and multiplies the two contributions in
order. `CellLaws` checks both units and associativity. A context
`(l,r)` acts by `l*x*r` on the first component. Its product with
`(s,t)` is `(l*s,t*r)`. The second factors compose in reverse.
This is the monoid twist. The ruled interval is unchanged.

For a [window](../protocol/checks.lang), fix an eligible history,
the target and the use. Each slot names a legal extension of that
history with a prompt observation indexed by the target and cut.
Use `Checks`, a pair of lists of spent uses and pins. The unit is two
empty lists. Multiply by concatenating each list. Take `A = Unit`.
A word can describe more tests than a single ticket can perform.

[GateImage](../protocol/windows.lang) packages the two observations,
the writer equations and the action. A listing of every slot is
required. `watchCode` gives one unspent bit and the conjunction of
the pin checks at each slot. `gateRead` uses the actual gate decision
at one slot. `gateFactors` computes it from the larger code by checking
the route, epoch and liveness at that visit. It can refuse even if
the pins all match.

Both maps take concatenation to pointwise conjunction. For admission
this uses [both directions of the fixed facts](../protocol/verdict.lang).
The update combines the left code, the current code and the right
code. The [image laws](../protocol/range.lang) check that it reaches
a class, preserves equality and gives every contextual read. The
empty context recovers the whole first code or each bit of the
second. Hence agreement in all contexts is exactly class equality.
[After a debit](../test/protocol/gates.lang) two different pin
profiles can have identical admission classes.

Each class pairs its bits with mere evidence of a preimage. The
alphabet lists a finite bound. Repeated visits or a stale route can
exclude some bit patterns. `hitsOutput` proves mere reachability of
every admitted code. No inverse selects a word or recovers a grant.

`IssuedImage` requires the same use and issue cut. It connects the
class to the ordinary view of the ticket and book. The proofs track
real issue, adding a guard, transport across equal targets and a
debit on the shared book. [GateExplanation](../protocol/links.lang)
relates a true bit to the full predicate in both directions.
`checkedSpend` ties the selected bit and next book view to one
`checkAndSpend`. A [return to the same pane](../test/protocol/live.lang)
can change the epoch. The use is spent on either answer. A window
gives no prediction at an unlisted cut or in another session.

## Following the gate through two events

[GateSchedule](../recordings/schedule.lang) keeps the ticket view
and starting book fixed. Its first proof identifies the issue cut
with the start of one [S5 schedule](TERMINAL.md#scheduled-prefixes).
Each event adds a list of spent uses. The previous list remains
as a suffix. These are recorded changes. Reading a slot cannot
spend a ticket.

At each cut, supply an optional prompt record. `PromptAt` checks
the run at a history. Two histories can have the same run and
prompt ID. `RecordedPrompt` keeps the recorded history as well
and requires a path to the selected cut. This checks the record
the simulator supplied. It cannot certify how a host got it.

Use the writer of position labels with unit result, newest first.
A context adds any earlier and later labels. Read the stage and,
at a valid prefix, the gate point and the actual gate decision for
that ticket view. An invalid prefix has no point. This observation
factors through the S5 segment code by `stageLaw`. Its stage alone
recovers the old prefix observation, so the same separating
contexts work. All five codes remain reachable. The two invalid
prefix classes differ after adding an earlier first step.

On the [trip away and back](../test/recordings/trip.lang) the
prompt matches again but the epoch has changed. With
[two notices](../test/recordings/notices-at-cut.lang) focus stays
put. A debit for this use still blocks it. A debit for another
use does not. The bound covers these fixed steps and their supplied
evidence. It gives no summary for arbitrary intervening events.

## Auditing a request

The second writer has `M = List TraceItem` under concatenation
and unit result. Fix one request number and one expected `Write`,
including its target and input. Count only writes attributed to
that number. The [three codes](../protocol/counts.lang) mean no
write, exactly the expected singleton, and everything else. The
empty code is the unit. Combining two singleton codes gives the
third code. The third absorbs every addition.

[Filtering and counting](../protocol/traces.lang) respect append.
[TraceAnalysis](../protocol/meaning.lang) carries the finite twist,
the [writer image](../protocol/audit.lang), representatives and
both shape tests. Use an empty trace, one matching dispatch and two
matching dispatches. These are representative words for the trace
observer. The doubled word does not certify a legal delivery.
Any two surrounding trace lists act through their codes. Reading
the folded code in the empty context separates all three classes.

`Quiet` implies the empty class. `SentAtRequest` implies the singleton
class for that exact target and input. Reading either class back gives
the corresponding list of writes. This leaves the full tape, gate
evidence and postcondition to be checked. An unrelated user write
with identical text contributes nothing. Enter and literal insertion
are different inputs.

## Full records and one-use values

[RecordForm](../recordings/file.lang) takes an S5 chart. Its writer
has an event list and a result in `Fin n`. Each slot names a value.
The chart key recovers each slot. A context can append or prepend
annotations. It cannot change the value. Return at any slot reaches
its class. Reading the entire value in the empty context and then
applying the key distinguishes every pair of different slots.

For any other value, supply `Fits`. `RecordedAt` carries
the slot, the key equation and a recovery path in every context.
`dependentRead` gives a `PathP` for functions whose result type
depends on the recovered value. [Two reports](../test/recordings/losses.lang)
can have the same caller reply and different tapes. A dependent
observation preserves the law about adding ambient events.
[Other checks](../test/recordings/gaps.lang) retain the events
since a read and the actual target of a guard.

The [session client](../test/recordings/session.lang) uses a singleton
chart for each observation after consuming an affine input. This
bound covers only the named value.

| Input | What remains |
|---|---|
| `Issuer`, `HeldBook` | Book view, with its equality witness for a held book |
| `Ticket t`, `CurrentTicket`, `Grant t` | Ticket view, target with view, or basis including spent uses |
| `Pending` | Book view after dropping the continuation |
| `Delivery`, `Settled` | Certified result with book view, or report with book view |
| `DeliveryCall` | The outcome and at most the original resumption |

`logCaller` indexes the resumption by the outcome read from the
archive. `closeCaller` drops it. [Continuing once](../test/recordings/resumption.lang)
retains the debit. An uncertain result still needs a reinspection
at or after the end cut. An archive has no inverse to a ticket,
book or resumption. A copied ordinary record cannot spend anything.

## Selected answers

Take a nonempty set of `d` slots, a starting slot and a complete
listing. The [S6 dual](../search/signals.lang) uses all `d^d`
functions on the slots under composition. A cell shifts the index.
The carrier is a function from index changes to answers. Extract at
the identity. Extend by applying a function to each shifted carrier.
`DualLaws` checks both counits and coassociativity. Observe only the
constant indices after any shift. A vector `v` replays at `g` by
reading `v (g start)`. A shift reads the old slot at the new index.

[Selection](../observations/selection.lang) takes a listed domain
`X` and `f : X -> Y` with decidable equality on `Y`. Inputs are
vectors of choices from `X`. Code each position by its answer and
mere evidence that the answer occurs. Search the listing for one
preimage at each position. This realizes every vector of reachable
answers. A listing of length `n` gives at most `n^d` classes, even
with repeated inputs or outputs. These are mathematical bounds.
The proofs carry the listings.

Selection commutes with all reindexings. Reading a class projects
the actual answer. Agreement in every context implies equality by
taking the identity and reading each slot. Conversely equal classes
give the same answers under every shift and every function of those
answers. Using a smaller result type changes what can be recovered.

* [ReaderImage](../observations/readers.lang) checks two classes
  separately. One retains both optional projections of the selected
  facts. The other retains just the exchange decision. The true bit
  gives `Success` and conversely. Projection failure, an absent label
  and a present empty label remain distinct in the corresponding
  projection type. Agreement about kind cannot recover the labels.
* [Steps and calls](../observations/steps.lang) use `nextStep` and
  `thereSession`. `NextStep` retains the menu label when present.
  `CallView` distinguishes an early failure or a different pane from
  reaching an attempt. `NoticeOfAttempt` records a queued request ID,
  a refusal reason or an uncertain request ID. It omits the provider
  tape. There are four primitive modes, so the bound for this fixed
  call and its mode table is `4^d`. `everyMode` checks the table at
  all modes. [Slot laws](../test/observations/slots.lang) tie the
  reader and control tables to their actual inputs.

## Completed calls

[RunImage](../recordings/runs.lang) uses the same dual on truth
values. Fix a nonempty chart of legal triples of start, result and
end. Supply a decision at each slot. For the actual call, `Says`
gives both implications between each bit and membership in the
completed relation. The [S6 construction](../search/probes.lang)
realizes every vector by a relation that still requires legal
extension. These representatives need not be simulator executions.
Shifts rearrange questions. The identity separates different answer
vectors. No shift sends another request.

`OneRun` uses the positive bit at one exact triple. A completion gives
that package, and `checkedCompletion` recovers the completion from
it. The [provider client](../test/providers) checks a declined reveal,
focus, current, the certified delivery and the caller's outcome.
`executionProbe` takes the basis of an actual grant. Only ordinary
facts enter its reusable proof. The type checks against `executeAct`
with its original approval. The [D8 client](../test/completions)
distinguishes a stop before dispatch from an attempt. At the same
two cuts it accepts a loss, rules out a refusal and swaps both answers
with the probes.

## Earlier limits still apply

* [S4](CELLS.md) has four pooled classes for the support and counterevidence
  bits of one compatible question. The evidence stays separate.
* [S5](TERMINAL.md#finite-observations) has two occurrence classes
  with a hit witness and common legal contexts, five classes for one
  two-step schedule, `n` slots for immutable records and at most
  `n^d` answer vectors with coverage at `d` chosen histories.
* [S6](SEARCH.md#finite-observations) bounds selected query answers
  by `n^d`. Reconstructing rows needs `FitsCatalog`. The `d^d`
  bound for move words requires legal extension tables. A `2^d`
  truth chart tests only its listed points. It gives no closure
  under arbitrary interaction bind.
* [S7](EMBEDDING.md#finite-observations) has at most 20002 optional
  maxima for one fixed query with compatible documents and union.
  Deletion, ties and explanations need other data. [About](../embedding/images.lang) has at
  most `d^d` answer tables at its chosen points. Encoding calls use
  legal triples. A singleton archive covers only its named record.

There is no finite recovery of arbitrary histories, behaviour, text,
evidence or authority. These checks make no host guarantee. Both
[provider scopes](../SPEC.md#7-completed-interactions-d6) remain.
Whether, where and when to bind macOS are open. Budget exhaustion
also remains open. The failure type still has seven cases.
