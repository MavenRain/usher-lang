# Leave the draft in the right pane

The [request in D8](../design/DESIGN.md#8-work-through-one-request)
asks which parser harness is waiting for a decision. Read its question,
put the answer there and leave sending to the user.

Run `make check-worked` to check one usher-lang program from survey
through readback. All targets, samples and replies are private fixtures.
The simulator makes no model calls and sends no keys.

## Locate the question

The [survey](../test/worked/survey.lang) starts with the keyboard on A.
It covers the accessibility tree (AX) and an image of one window.
Another allowed window has no report. The [reads](../test/worked/collect.lang)
leave focus on A. The catalog keeps the inventory, its coverage and stamp,
the replies, the claims and the failed read.

| Pane | Evidence | In orchard and waiting | Topic score |
|---|---|---|---|
| A (`peer`) | AX reads "orchard parser build running". | No | 9600 |
| B (`panel`) | The crop supports both conditions. Its caption includes "Keep the failing example?". | Yes | 8900 |
| C (`remote`) | The inactive tab exposes the title "orchard". Its viewport is hidden. | Unknown | None |

[Replay the recordings](../test/worked/recordings.lang) for the query
"preserve a failing parser example" and the two documents. The synthetic
two-coordinate Q15 replies are (1, 0), (24, 7) and (445, 228).
[Cosine scoring](EMBEDDING.md) gives the table values. A score is not
a probability. The AX text range and the pane crop stay attached to
their [sources](../test/worked/citations.lang).

The survey and ranking use four recorded judgments and three
encodings. They spend the seven calls and 23 bytes set aside for
them. Each later pair of vision questions has its own allowance.
No call needs a default failure for an empty budget.

The [search](../test/worked/rank.lang) tests both mandatory conditions
and measures the topic on each row of the same catalog. A wins on
topic alone. Only B has support for both conditions. C stays in the
rows. A missing score differs from zero. The [membership proof](../test/worked/locate.lang)
selects B from the actual rank. It says nothing about unobserved panes.

## Read before typing

[Reveal B](../test/worked/scenes.lang). The user still has focus on A.
Take a new [snapshot](../test/worked/viewports.lang) of B's visible
viewport. Two recorded vision answers refer to that same sample.
One quotes "Keep the failing example?". The other records the selected
control. Compare the full control with AX at the same revision,
scene, scroll position and bounds.

The [first reading](../test/worked/inspect.lang) gives a menu with
**Keep** highlighted. Leave selection to the user. A later redraw
shows a free-text composer for the same question. The [decision](../worked/inspect.lang)
calls for another look on stale evidence, a conflict, a different
question or a missing answer. One [test](../test/worked/old-editor.lang)
changes only the required revision. Even matching answers from
the earlier editor no longer suffice. Agreement is about recorded
facts. It cannot establish what a real application means.

## Type at the chosen target

The [draft](../test/worked/draft.lang) pairs a checked single-line
literal with the composer decision. The user clicks B.
[`typeThere`](../worked/there.lang) observes `current` at the end of
that extension. The [recipient check](../worked/current.lang) keeps
the original failure or a `wrongTarget` witness. The latter projects
to the existing `changed` refusal. Both branches end at the observation
cut with no attempt.

On equality, transport the ticket to the chosen index. Keep its
nonce, issue cut, route evidence and guards. Add the observed run
guard and call `type`. The [live gate](DELIVERY.md) still has to pass.
The simulator retains the certified tape and the debit. The caller
sees the outcome. Each scenario ends its ticket session after this
request. No branch searches for a replacement.

## Five intervening events

| Change | Checked result |
|---|---|
| B loses focus to A and regains it. | The epoch advances from 2 to 4. The old ticket fails. |
| B closes and a replacement takes its title and slot. | The old incarnation is retired. Its ticket fails. A new observation of the replacement also fails the identity check. |
| The search field takes focus or input would broadcast. | Either route prevents issue. Either change after issue fails the live gate. |
| The harness exits while B survives. | The run guard fails. The pane-only case can still queue text. |
| The enqueue reply is lost. | Zero writes and one whole write give the caller the same uncertainty and final history. Inspect again. |

See the [event histories](../test/worked/interference.lang),
[gate results](../test/worked/events.lang) and
[lost replies](../test/worked/uncertain.lang). Each attempted delivery
spends once. The lost-reply cases keep an inspection for the required
review and never replay the text.

## Stop for review

The sole acknowledged write is "Keep it as a regression test."
The [independent AX read](../test/worked/readback.lang) uses a later
revision and a separate byte fixture. A second fixture reports an
empty buffer. A receipt alone proves neither echo nor acceptance.
The [completed interactions](../test/worked/complete.lang) keep the
outcome alongside the observed result. They end at the read. A
separate submit would need review and fresh authority.

See [validation](VALIDATION.md#worked-request) for the gate and
[status](STATUS.md) for the open host and budget choices.
