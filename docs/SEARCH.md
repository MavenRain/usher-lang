# Search and completed interactions

S6 uses the [terminal simulator](TERMINAL.md). A survey might see two
panes. A tab switch before the reads can hide both. The
[interruption test](../test/search/interleave.lang) keeps the survey,
both keys, two gaps, the unspent budget and the actual final history.
Neither pane has evidence for a negative answer.

Run `make check-search`. The [driver](../test/gate.c) checks the whole
library in `build/check/search-all.lang`. Each of the three client
programs includes the parts it uses. To check one again, run

```text
build/langc check build/check/search.lang
```

| Program | What to inspect |
|---|---|
| `search.lang` | [Pairing](../test/search/query.lang), [budget across keys](../test/search/round.lang) and [claims](../test/search/recording.lang) |
| `finite.lang` | [Different inputs at one key](../test/finite/profiles.lang) and [whole rows](../test/finite/rows.lang) |
| `calls.lang` | [Legal traces and results](../test/calls/endpoints.lang), [composition](../test/calls/execution.lang) and [membership](../test/calls/probes.lang) |

These are proof declarations. The checker erases them. The examples
use synthetic data. No host call, model inference, live input or
delivery takes place.

## Completed calls

[Interaction A](../search/act.lang) gives the D6 meaning of `Act A`
for ordinary results in `Type 0`. The name `Act` is already reserved
for an abstract type in the affine checker. These proofs give no
conversion from an affine computation or ticket into reusable data.

A relation takes a legal history h, a result x and a legal history k
to a mere proposition. Its second field proves that each completion
extends h. Histories list newest events first. A segment es must give
the exact log of k when put before the log of h. Both histories carry
their S5 replay proofs. `Extends` locally truncates the segment witness.
Concatenation and associativity join two segments. External events
can occur during a call. There need be no completion.

* `returnAct A a` uses the local truncation of the path from
  `(a,h)` to `(x,k)`. This needs no set assumption on A.
* `actual` fixes a start, an actual answer and a certified end.
* `bindAct` hides the intermediate answer, history and witnesses of
  the two completions. It keeps the original start, final result and
  final history as indices of the relation.

[The laws](../search/laws.lang) prove both implications pointwise.
For left unit, move the second completion back along the returned
pair path. For right unit, move the first completion forward. For
associativity, open the two cuts and put them back in the other
order of grouping. Each elimination targets a proposition. Maps
in both directions give an equivalence of propositions. Univalence
and proposition extensionality give a path. The proof of legality
is itself propositional. Its dependent path completes the equality
of the two `Interaction` values.

[Provider calls](../search/provider.lang) use the same survey,
resolve, visit and read checks as S5. A visit that selects a tab
must present the resulting log and ledger, even if reinspection
failed. A resolve requests no selection. A successful resolution
still needs a new read. Gather uses the targets of the inventory.
It never visits a hint on its own.

## Gathering once

[Gather](../search/gather.lang) sequences a survey and a round of
[orders](../search/orders.lang). A failed survey returns its failure
at that cut. A successful one can be followed by external events up
to the read cut. This simulator uses a common read cut for a round.
Each sample still has its own acquisition interval, scope, binding
and optional revision. The provider supplies truthful times, encoded
requests, bindings and replies. The proof does not check a wall clock.

1. Check that each surveyed target has distinct request IDs. A repeated
   request ID makes the plan ambiguous. Refuse it as `unbound` before
   the reads. IDs are local to a target.
2. Process targets in inventory order and orders in list order. An
   order requests one source and at most one question. Check the
   current site and source against the plan. The survey keeps its
   original coverage, including missed areas. A successful survey
   cannot certify a later read.
3. Keep failed reads as gaps. Check a successful sample ID against
   earlier samples at this key. A duplicate gives an `unbound` gap
   before another charge. A failed question keeps its sample and
   records the question and reason.
4. Thread one budget through all keys. Seal the distinct request and
   sample IDs. Freeze the inventory and its evidence together.
   `remaining` reads the final budget. `catalogOf` uses exactly the
   inventory domain. `gather` exposes the inventory and catalog or
   the failure inside the completed interaction.

[The domain proof](../search/frozen.lang) travels with the operation.
Use `fst standardGather` for `gather` and `snd standardGather` for
its law. Every successful completion gives a path between the returned
inventory and catalog domains. This also holds across an external tab
switch. Only the survey supplies the inventory. `freezeSurvey` proves
that finishing the reads preserves the entire inventory on success,
including coverage and stamp, or propagates the failure.

[Evidence](../search/evidence.lang) keeps the observations newest first.
A request names its source, request parameters, policy and result.
A successful reading retains the original indexed sample.
`sampleById` uses the sample ID. `claimAt`, `exchangeAt` and `gapAt`
use the request ID. A model gap and a read gap are distinct. A key
with no orders has empty evidence.

## Claims and access

[Questions](../search/claims.lang) fix the source and answer schema.
`askText` needs an AX sample, text model and text question.
`askImage` needs a shot, vision model and image question. A model
records a destination and revision. A claim includes at least one
sample for this incarnation, its anchors and its method. These calls
use the actual sample, its text range if available or its crop
rectangle, and the selected model.

The synthetic wire format for a judgment is one byte. Values 0, 1,
2 and 3 mean unknown, yes, no and conflict. Other values or lengths
fail as `unsupported`. For transcription, one byte represents one
scalar from U+0000 through U+00FF. This fixture convention makes no
claim about a host wire format. The request bytes and external reply
are inputs. The proofs neither encode real captures nor infer an
answer from them.

[runAsk](../search/ask.lang) checks time and text availability.
It uses the [S5 budget](../terminal/budget.lang) for the permitted
destination, exclusion attestation, retention deadline, call count
and bytes. Reserve the request and the reply limit before dispatch.
An oversized reply closes both budgets before decoding. Exhaustion
takes an explicit value of the existing seven-way failure type.
Which failure a provider should use remains open.

[Recording](../search/recording.lang) keeps the time, question, model
and starting budget. A stopped request keeps its reason without the
offered bytes. A dispatched one retains the request and reply, even
when the model failed. Replay reconstructs its claim with the same
sample and policy. Importing a supplied result through `recordAnswer`
requires a path from the simulation to that result. See the
[time checks](../test/search/replay.lang) and
[stopped call](../test/search/no-dispatch.lang).

Lookups and individual record views check access and expiry.
A reader may see a sample before
the model replied. The reply, derived claim and model gap wait until
the recorded time. Raw values, transcripts, fixture sources and logs
are private. Policy checks on these views do not provide isolation
from someone who can read the underlying proof terms. A host would
still have to enforce capture exclusions, access and deletion.

## Intent and query

[An intent](../search/intent.lang) asks about a history and a target.
`Wanted I h` pairs a live target with a proof of its intent. A
`Query A` gets a target and its frozen evidence. For a fixed query
and target, `equalEvidence` applies the query to an evidence path.
An intent can change without changing that answer.

A key carries proof of membership in a target set. `hasKey` uses
the equality decision for the complete target. [Positions](../search/rows.lang)
give keys and each key has a position. Recovering a key this way
gives the original key. A `Catalog` supplies evidence at every key.
`Rows A` supplies an A at every key. Both retain the domain.

`pureQ` is constant. `mapQ` acts on the answer. `pairQ` uses one
target and one evidence value for both questions. `locate` keeps
the entire domain. `zipByKey` needs a path between the domains and
transports the key along it. On one catalog, that path is constant.
Both sides of `locatePair` compute to the same domain and the same
pair at every key. Its proof is a constant path at the full
`Rows (Prod A B)` type. Filtering rows or gathering again loses
this argument.

## Verdicts

[Verdicts](../search/verdict.lang) have two independent bits.
Unknown has neither, yes has support, no has counterevidence and
conflict has both. Negation swaps the bits. For different conditions
`both` takes the conjunction of support and disjunction of objections.
`eitherVerdict` reverses these operations. The name `either` already
eliminates a sum. `mandatory` accepts only yes. `requireAll` applies
that test to every mandatory condition.

[The five queries](../search/conditions.lang) concern a repository,
a particular harness run, a pending question, a visible diff or a
literal mention. `required` combines the repository and question.
First check access, scene, exact scope, lower acquisition bound,
reader time and a known equal revision. Check the original reading
and every supporting sample. Keep only judgments on the requested
condition. A nonempty literal occurrence in AX text also supplies
positive evidence. Missing text or a missing line supplies no
counterevidence. A transcription alone supplies no judgment.

Only then use the [S4 pool](CELLS.md) for the same proposition.
It takes disjunction on both bits. A negative judgment and a literal
match can conflict even on one sample. Each contribution cites the
request and carries the claim or sample. That request can appear
twice. Neither pooling nor rejection as stale changes the record.

## Finite observations

The following R3 presentations are first-class proof values.
The underlying types also occur as ordinary arguments to the
theorems. Using a type in a proof gives no unrestricted finite
representation of it. All charts have the [S5 contract](TERMINAL.md#finite-observations).
A chart supplies values at its slots and a key function which
recovers every slot. Recovery of an arbitrary value requires a
separate `Fits` proof.

| Data and permitted observation | Finite presentation |
|---|---|
| Support and counterevidence for one compatible condition | S4 report words. Prefix and suffix reports may be added. Four classes suffice for the two bits. |
| One immutable record with its indices and provenance | [Archive](../search/archives.lang). Change only the surrounding event log. Read the complete chart value. |
| Query answers at selected target and evidence pairs | [SearchImage](../search/certified.lang). Reindex those slots. Observe any slot or read a covered catalog. |
| Truth of an intent at selected history and target pairs | [ListedTruth](../search/truth.lang). Reindex the tests and observe membership. |
| Membership in a completed relation at selected start, answer and end triples | The same truth observer, with [legal triples](../search/probes.lang). |
| Words of legal moves on selected history and result pairs | [CallImage](../search/execution.lang). Surround the word on either side. Read both output components at any start slot. |

### Records

`Archive X` includes the chart, value, fit and a recovery law for
every prefix and suffix. `recordCells` recovers the S5 writer
package. Every slot can be returned. The empty context reads the
whole value and distinguishes slots. Changing the annotation log
leaves the value alone.

Use this bound separately for a fixed target, source and schema
where applicable. It covers models, questions, inquiries, replies,
methods, anchors, support lists, claims, observations, gaps and
sealed evidence. The same construction applies to orders, policies,
windows, wanted witnesses, frozen inventories, catalogs and rows.
An [example](../test/search/archives.lang) separates two bodies of
evidence with the same verdict. A one-slot example establishes
recovery only for that record. An arbitrary edit of a body, domain
or binding needs a new certificate.

### Query answers

An [alphabet](../search/bounds.lang) is a finite list and a proof of
occurrence of every letter. A position splits the list at that letter.
Repeated entries are allowed. The class is the value itself.
[Function enumeration](../search/vectors.lang) fills every listed
input with a letter. Its list may contain repeats. With d slots and
n letters there are at most n^d distinct vectors. These are
mathematical bounds. No machine power computation is assumed.

The [dual](../search/signals.lang) is a function on endomorphisms
of the d slots. Its operations and laws come from the S4 dual.
Read it only at constant endomorphisms, after any shift. Its class
is the d answers. A shift reads the old answer at the new index.
The identity shift distinguishes every different vector. A chosen
slot lets every vector be played back on the full function space.
The remaining positions of a function can differ.

A [query profile](../search/profiles.lang) reads the same vector
at a chart of complete inputs. This chart can contain several
acquisitions at one key. Every vector is realized by a query
which uses the chart key. Reindexing may repeat or omit points.
It respects class equality. Agreement in all these contexts is
equivalent to equality of vectors. Replaying a vector need agree
with the original query only on the chart.

The [map and pair proofs](../search/closure.lang) work at every
slot after every shift. Pairing uses the same chart and the product
alphabet. A map to another finite type takes its alphabet. For any
other codomain, `mapRange` bounds the mapped answers by the images
of the supplied letters. It does not bound every value of that type.

When output equality is decidable, [rangeQuery](../search/range.lang)
also supplies an alphabet for the image itself. Each letter pairs
the output with the mere existence of a preimage. Equal outputs
give equal letters, even when several verdicts map to blank text.
Finite search supplies a representative. The only elimination of
the truncated witness is into the empty proposition on a failed
search. The projection recovers the mapped query on every input.
The resulting certificate can be paired and mapped again.

`SearchImage` includes the query with its vector, dual, exactness,
enumerations of the slot changes and classes, and the row proof.
`FitsCatalog` checks each key with its actual evidence. Only under
this premise can `readRows` reconstruct `locate` on that catalog.
The [row enumeration](../search/domain.lang) covers all functions
on a fixed domain. It includes the empty table for an empty domain.
There is no single finite domain of all possible catalogs.

### Membership

For each listed point, supply both implications between its bit
and the proposition. The code has at most 2^d values. Every bit
vector gives a representative. For a call, that representative
requires a legal extension even outside the chart. The proofs
factor every observation through the code, handle every index
change and recover code equality from agreement. They allow
several results for one start. They neither decide all propositions
nor close arbitrary relations under bind on this finite chart.

### Legal move programs

A [move](../search/tables.lang) is a total table on d chart slots.
Each slot holds a legal history and an answer. Every row needs
an extension to its destination. A [suffix test](../search/extensions.lang)
decides extension on the two exact logs. Filtering the finite table
listing gives all legal moves. Equality of the tables lifts over the
proof of legality. There are at most d^d classes.

The [cell](../search/words.lang) is a writer of lists of these
instructions with unit result. Fold a word to its transition table.
Each table is reachable by one instruction. A prefix and a suffix
act by composing their tables on either side. The right factors
compose in reverse order. `wordContexts` gives the finite twisted
monoid and its action. All observations factor through the table.
Reading [the complete endpoint](../search/endpoints.lang) at every
start in the empty context separates tables.

`executeWord` realizes a row as a completed interaction. The empty
word agrees with return at its named start. [Composition](../search/composition.lang)
keeps the actual answer and trace. `playTwo` proves this for two
tables. `followsWords` lifts any such interpreter to concatenation.
The next instruction uses the entire preceding slot. Only this
finite family of programs has this sequencing bound.

The vector and move packages require a selected slot. Their listed
versions need a complete slot enumeration. These results leave
unbounded histories, unrestricted evidence updates, arbitrary
observations and general interaction quotients open. They make
no admission claim for affine results or future ticket protocols.
