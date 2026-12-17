# Tickets and literal input

Run `make check-authority` to check the first part of S8. The
[library](../authority) uses the [terminal simulator](TERMINAL.md).
It checks a proposed attempt at one cut. It sends no input.

## Issue once

Suppose a pane has focus. You look away and come back. The route
again names the same pane, yet the epoch has changed. A ticket
from the first visit fails the [gate](../test/authority/gate.lang).

1. [Start a session](../authority/ticket.lang) with `ticketSession`.
   Its function receives an affine `Issuer`. The function can return
   ordinary data. It cannot return the book, a ticket or a closure
   that holds either one.
2. Supply a legal history, a path from its route to `single t` and
   proof that the incarnation is live. The path is `At t h`. No
   path from a broadcast, even a singleton broadcast, will do.
3. Pass the book to `issue`. Use `split` once on the result to get
   the next book and the private `Ticket t`. The ticket retains
   the history, its route evidence and the live check. The cut
   exposes the log and ledger. Its final state gives the epoch.

The book counts issues in this simulation. A use ID has one more
mark for each earlier issue. Each step adds a unit to a list. This
avoids machine word wraparound. Dropping or spending a ticket never
rewinds the book. [The freshness proof](../test/authority/attempt.lang)
rules out a return to any earlier ordinal after a positive number
of steps. No global identity across simulations is assumed.

## Carry the evidence

[Run and prompt witnesses](../authority/guard.lang) name a target
and an observed history. A run has to occur in the report for that
target. The simulated provider also supplies a prompt ID within the
run. The S5 log alone does not establish that ID. Matching screen
text cannot substitute for a provider check.

Use `require` for each condition. It moves the ticket and adds a
pin. Earlier pins remain in force. A prompt check compares both
the run and the prompt. Missing evidence fails. The provider in
this simulation is an explicit input. Checking a path against one
report makes no claim about its truth on a host.

Transport along a target path moves the ticket. It carries the
route proof along the same segment. The issue cut, use ID and
pins stay fixed. See [the general laws](../test/authority/ticket.lang).
The [affine rules](KERNEL.md#affine-use) allow dropping and repeated
specification observations alongside one use.

## Decide and spend

At one [gate point](../authority/gate.lang), check all five facts.

| Fact | Required evidence |
|---|---|
| Route | The sole recipient is the original target. |
| Epoch | The route epoch equals the one at issue. |
| Liveness | That incarnation is still present. |
| Shared use | Its use ID is absent from the spent list. |
| Guards | Every run and prompt pin holds at this cut. |

`gateDecision` gives evidence for the conjunction or a refutation.
Anyone can describe a hypothetical point. A decision on those
ordinary facts carries no authority. `assess` takes the actual
book and ticket together. It uses the book's spent list and adds
the use ID to the successor book on either outcome.
`checkAndSpend` exposes a flag and that book. Its last argument
passes to a one-use function.

The library does not connect two cuts by a completed interaction.
It does not enqueue, issue receipts or claim host atomicity.
The gate and spend must be part of the same simulated decision as
any future enqueue. A prior check alone cannot justify a write.
There is no finite summary of arbitrary histories or tickets here.

## Check literal input

[A literal](../authority/literal.lang) pairs text with a proof that
every scalar lies in U+0020 through U+007E. To supply static text,
use `literal` with that proof. `checkLiteral` checks observed text
before it can become input. Observation itself keeps the full text.

`decodeLiteral` takes bytes and returns an optional literal. Every
allowed UTF-8 encoding uses a single byte for each scalar. A high
byte therefore always fails. So do controls, escape, line breaks
and DEL. An invalid byte anywhere rejects the whole value. No
prefix, trimming or replacement gets through. Empty text, spaces
and printable punctuation survive. See [the cases](../test/authority/literal.lang).
