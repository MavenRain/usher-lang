# Simulated delivery

Run `make check-delivery` with the [pinned tools](../PIN). This
[usher-lang library](../delivery) computes on private, synthetic inputs
inside proofs. It sends no keys. See [validation](VALIDATION.md)
for the file and storage checks.

## Follow one attempt

In [the mixed call](../test/delivery/passages.lang), the user and
the program type the same two characters into the same pane.
In time order the trace shows four events.

| Event | Writes for the program's request |
|---|---|
| The user types a space and a tilde. | None |
| The provider checks the ticket, spends it and queues the two characters. | One insertion of the whole literal |
| The user presses Enter. | None |
| Focus moves to a search field. | None |

The [queued result](../test/delivery/outcomes.lang) names the second
event. The last event stays in the history. A different example
moves focus away and back **before** the decision. The same pane
now has a different epoch. The provider spends the ticket and
writes nothing.

## Show a pane or get a ticket

A [move](../delivery/motion.lang) records a refusal or the exact
requested event. Other events may occur before and after it. Each
cut is a [replayable history](TERMINAL.md).

* `reveal` requests a tab selection and checks visibility at return.
  It can change focus. Success returns unit.
* `focus` requests a single route to the named target. A successful
  request followed by a switch to another pane fails verification.
* `current` observes the final route. It adds no movement. Other
  parties may still move focus during the observation.

The last two operations require a live, single terminal recipient.
Only then does [issue](../delivery/issue.lang) give the caller
a ticket and the next book. `current` pairs the target with its
ticket. A failed issue returns the unchanged book.

The [completed relation](SEARCH.md) takes ordinary results. A
ticket view records the nonce, issuing log and ledger, route proof
and pins. Taking a view drops the authority. The [clients](../test/delivery/clients.lang)
also demonstrate the other choice. They pass the actual affine
result straight to a delivery. A view cannot supply that ticket.

## Count writes at the decision

[The passage](../delivery/passage.lang) fixes the start, the cut
immediately before the decision and the end. The full trace keeps
the two surrounding lists and one dispatch. It runs newest first,
like the S5 log. The dispatch projects to a request notice. A user
write projects to an observation at a live pane. Projection retains
every desktop event but loses the details of writes. The
[accounting proof](../delivery/account.lang) recovers the exact
final log from the start and that projection.

[The request ID](../delivery/trace.lang) counts earlier spends in
this session. The [ticket nonce](AUTHORITY.md) counts issues.
Dropping a ticket advances only the latter. Each uses a list of marks. Neither counter wraps.
The two types also differ from a search request ID. `writes`
scans the full trace for one delivery ID. It skips user input
and dispatches for other IDs. [The freshness proof](../test/delivery/caller-laws.lang)
shows that requests separated by any positive number of spends
cannot count each other's writes.

[One assessment](../delivery/attempt.lang) checks the single route,
epoch, liveness, shared use and every pin. The prompt witness must
refer to this target at this cut. A write also requires the issuing
log to be a suffix of the starting log. The check, debit and optional
enqueue form one simulated event. Without that primitive the result
is `refused unsupported`. A failed gate or a broken history link
gives `refused changed` when the primitive is available.

| Caller outcome | What the [audit](../delivery/post.lang) must prove |
|---|---|
| `queued receipt` | Exactly one write of this input at this target. The receipt names that dispatch. The gate held immediately before it. |
| `refused reason` | No write for this request. |
| `uncertain n` | No write or exactly the same single, gated write. The ID is the fresh request ID. |

An audit description alone cannot spend a ticket. The
[caller interface](../delivery/caller.lang) uses the actual grant.
It checks the debit and returns an outcome and one continuation.
The continuation can release only the book described by the attempt.
[The completion proofs](../test/delivery/caller-laws.lang) tie the
start, answer and final history to the audit for that execution.

## When a reply is lost

The simulator selects a mode and keeps the full trace for review.
It can lose a reply before or after enqueue. Both runs give the
[same caller operation](../test/delivery/loss.lang), including
the continuation. The caller cannot infer which trace occurred.
The ticket is spent in both. To continue after uncertainty, supply
[a successful read](../delivery/inspection.lang) of that target
at or after the ending cut. There is no automatic retry.

`type` inserts a checked literal. It never adds Enter. A receipt
proves neither echo nor acceptance. In [this example](../test/delivery/inspection.lang)
the next read returns different text. The separate `submit` sends
only Enter. Even a direct `deliver` of Enter needs review evidence.
The sample notice must precede issue and no intervening request
may separate it from the start of the submit call.
[`submitAfter`](../delivery/sequence.lang) uses the preceding answer,
a new read and a fresh ticket for the same target. The
[sequence laws](../test/delivery/sequence.lang) connect the histories
and distinguish the nonces.

These checks assume truthful simulated events and provider reports.
There is no claim about host atomicity or about the effects of keys.
Whether, where and when to build a macOS binding remain open.
