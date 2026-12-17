# Embeddings and choice

Run `make check-embedding`. The [parallel example](../test/embedding/parallel.lang)
uses one frozen [catalog](SEARCH.md) and two model revisions.
Both use two coordinates. The query and document recordings are
synthetic. Neither the checker nor a stored definition calls a model.

| Target | Revision 8 | Revision 9 |
|---|---|---|
| `panel` | second, -10000 | first, 10000 |
| `peer` | first, 10000 | second, -10000 |
| `remote` | unscored | unscored |

All three pass the literal condition. Each column uses its own
space and fixed query. A reader can inspect the attached evidence
even when a document has no score. A choice is a target. It confers
no permission to type.

## Space and vectors

A [space](../embedding/space.lang) records the dimension, model ID,
revision, query and document recipes, pooling, normalization and
scoring rule. The only rule here is Q6. `sameSpace` decides equality
of the whole descriptor. Distinct identifier domains protect the
model, revision, pooling and normalization fields. A role also has
its own tag. It is either `query` or `document`.

`dimension n` accepts 1 through 4096 and returns the predecessor
in `Fin 4096`. `dim s` adds one. A [vector](../embedding/vectors.lang)
has type `V s r`. There is no constructor from a list or from a
`ValidVector`. Only the [checked decoder](../src/cube/embed.c)
builds a concrete vector. `validateVector s r bytes` returns an
option. `checkedVector` requires a proof of success.

The wire format is two bytes per coordinate, high byte first.
Bytes have type `Fin 256`. A word w below 32768 represents w.
Any other word represents w - 65536. Divide the signed number by
32768. All 65536 words are finite. Reject an out-of-range byte,
a missing or extra byte and an all-zero vector. `coords` exposes
the validated coordinates at the dimension of s. `wordAt` takes a
zero-based natural index. It returns the original word as a code
in `Fin 65536`, or `none` beyond the last coordinate.

`similarity s u v` needs a query u and a document v in s. A change
of recipe or revision alone suffices to reject the comparison.
The signed score z has code z + 10000 in `Fin 20001`. The order of
codes is the order of scores. A score is not a probability.

## Why the arithmetic fits

Let p be the dot product and u and v the two sums of squares of
the raw signed words. Both factors of 1/32768 cancel in the cosine.
The [TinyCC implementation](../src/cube/score.c) widens a word
before subtraction or multiplication.

* Each absolute coordinate is at most 2^15. Each product has
  magnitude at most 2^30. Every partial sum has magnitude at most
  4096 times that, or 2^42. A signed 64-bit dot product and unsigned
  64-bit sums of squares suffice. Negating a negative p is safe.
* Reject zero u or v. Set B = uv, so 0 < B <= 2^84. Expanding
  `uv - p^2` gives the sum of `(x_i*y_j - x_j*y_i)^2` over i < j.
  Thus p^2 <= B. The absolute scaled cosine is at most 10000.
* Set A = 10000 times the absolute value of p. Find the largest
  k with `(k*u)*(k*v) <= A^2`. Zero satisfies this test. 10001
  fails it by the previous bound. Binary search keeps the lower
  endpoint feasible and the upper endpoint infeasible. Each step
  strictly decreases their distance. The final lower endpoint is
  the floor of A divided by the square root of B.
* If k is 10000, the result is exact. Otherwise set m = 2k+1.
  Compare `(2*A)^2` with `(m*u)*(m*v)`. Both quantities before
  squaring are nonnegative. The comparison is exactly the test
  against k + 1/2. Increment if greater or if equal and k is odd.
  Restore the sign of p. This rounds once and leaves zero unique.
* Every input to the wide multiply is at most 20000 times 2^42,
  less than 2^57. Both midpoint products are bounded by
  `400000000 * 2^84 < 2^113`. The floor test uses smaller factors.
  With radix R = 2^32, one limb product plus the existing limb
  and carry is at most `(R-1)^2 + 2*(R-1) = R^2-1`. It fits in
  64 bits. The low limb and next carry are each below R. Each
  row writes its last carry to a fresh limb. Four limbs suffice.
  Compare from the most significant limb down.

This is a range and rounding argument for the C code. The kernel
does not verify C. The [independent test](../test/score.c) uses
radix 10000 to check the two boundaries of the rounding interval.
It exercises every dimension. The [proof cases](../test/embedding/rounding.lang)
check both signs at 1.5 and 2.5, either side of 1.5 and a full reply
of 8192 bytes.

## What a recording means

A [chunk](../embedding/chunks.lang) keeps the target index, source,
sample, access policy, chunk ID, text, anchor and method. A text
anchor must lie in the available sample range. A pixel anchor must
lie inside the recorded clip. The model for the method has the
source index. The sample remains available for inspecting what
a caption left out, subject to the access policy.

A [wire recording](../embedding/encode.lang) has private request
bytes, a reply cap and the actual reply or D3 failure. The simulator
takes these as input. It trusts the provider to report the right
bytes, times, model, source and policy. No claim about inference,
serialization or host access control follows.

1. `runQuery` and `runDoc` check exclusions, expiry and permission
   for this model. The document also needs a completed acquisition
   and an anchor in the sample. A failed precondition leaves the
   budget intact and records no dispatch.
2. Reserve one call, all request bytes and the full reply cap.
   Overflow, too few bytes or no calls left stop the operation
   before dispatch. The caller supplies the budget failure from
   the seven D3 cases. There is no default.
3. A dispatched exchange keeps a receipt with the actual space,
   text or indexed chunk, policy, time, budget terms and wire.
   A remote error retains its reason. Check the reply length
   before decoding. An oversized reply exhausts the budget and
   returns the supplied failure. A malformed vector gives
   `unsupported`. The reservation is charged even on failure.
   Pass the remaining funds to the next call.
4. `inspectVector` checks the reader, time and retention policy
   again. The simulator treats the whole recording as private.
   Its proof terms are inspectable data. A host must keep the same
   restrictions on the derived data, receipts and traces.

`encodeQuery` and `encodeDoc` use the [completed relation](SEARCH.md).
Supply the recorded start, end and legal extension. The result is
exactly the indexed success or failure computed from the exchange.
The [success records](../embedding/records.lang) contain the call
terms, both cuts, legality and an equality to that success.
`queryCompletion` and `docCompletion` transport the actual completion
along this equality. `EmbeddedChunk t` retains the space, reference,
document vector and replay proof. There is no inference in a proof
and no assertion that repeating a request gives the same answer.

## Search and choice

A private [index](../embedding/index.lang) is fixed for replay.
A page has a target and a source. Its key must equal the request,
sample and policy used for lookup. `prepare` retains the entire
original evidence, including missing observations. `docs` selects
the entries for the target. It checks the evidence window, the
whole space, permission and the time of the call. It replays the
stored exchange and keeps only successful recorded documents.
`about` also checks release and access for the fixed query. A
hidden query or an empty selection yields `none`.

[Union](../embedding/best.lang) appends lists and preserves
occurrences. `best` folds `max?` with `none` as its identity. A
negative score beats absence. A real zero beats every negative.
For every query u in s and any two lists in that space the kernel
checks the full path

```text
bestUnion s u xs ys :
  Path (Option Score)
    (best s u (union s xs ys))
    (max? (best s u xs) (best s u ys))
```

The empty case uses the identity. The step applies the operation
for the next document to the induction path and uses associativity.
The proof needs no disjointness or ordering assumption.

`winners` keeps all maximizing references in collection order.
`removeRef` removes every match for a target, request and chunk ID.
To drop just one occurrence, use `removeOne` with its split of the
original list. `rescoreAfter` returns the new best and all remaining
winners. The [duplicate case](../test/slots/occurrence.lang) checks
both ways to drop one copy. The [tied case](../test/embedding/best.lang)
drops two winners in turn and recovers the negative score.

[Rank](../embedding/rank.lang) the rows from a single `locate`.
`allRequired` starts at yes and takes the meet with each condition.
It has support only if all have support. Any counterevidence sets
its second bit. Hence only uncontested support for every condition
passes `mandatory`. Unknown and conflicting rows remain in the
original table. Pair with `pureQ none` to skip embeddings.

For each passing key, insert its score before the first lower
score or add it to the equal group. If neither exists, append
a new group. Starting with the empty list, this preserves strict
descent between groups. Folding from the right and adding equal
keys at the front preserves inventory order inside a tie. Each
group has a head target. Keep the unscored list separately.

`Member xs` contains a target and its occurrence in this frozen
shortlist. `choose` returns that target. `chosenPosition` recovers
its membership. Neither operation reads a later catalog.
[Two boards](../embedding/boards.lang) use the same catalog,
conditions, access and index. `merged` joins their targets. For
each space, a standing distinguishes absence, unscored membership
and a score with the ordered list of higher groups. A tie shares
one rank. There is no cross-space comparison.

## Finite observations

These are first-class presentations in the sense of
[SPEC section 3](../SPEC.md#3-admission-of-type-formers).
Use a separate domain for each observer. The arithmetic and base
data use the amended Q2 and Q6 ceiling.

### One fixed query

[BestImage](../embedding/maximum.lang) specializes `MaximumImage`
to `queryFold s u`. The carrier is a writer with a list of recorded
documents and a unit result. The unary operation adds a list.
Concatenation and the empty list satisfy the [cell laws](CELLS.md).
A context adds a prefix and a suffix. The right factors compose
in reverse order. The only observation is the optional maximum.

A class is an optional score with a truncated proof that some
word gave it. The class map sends the word to its actual output.
`distinctBest` proves that the projection to `Option (Fin 20001)`
is injective. Thus there are at most 20002 classes. `reachedBest`
proves mere reachability for every class. It selects no preimage.

For context (a,b) and code z, take the maximum of `best a`, z
and `best b` at this query. Two applications of `bestUnion` give
the update square. Map any witness under the same context inside
the truncation. Reading projects the code. These two squares
transport class equality to all observations. Conversely the
empty context recovers the original code. `exactBest` gives both
directions. No claim that every code occurs for every query is
needed.

For an explicit enumeration, [ScoreSlots](../embedding/slots.lang)
asks for a chart, one representative word per slot and proofs
of coverage for the empty word, each letter and every pair of
slots under `max?`. List induction proves coverage for every
word. `scoredCells` then constructs the S4 `CellImage` with
`Fin n` codes, untruncated representatives, updates, readout and
exact agreement. `restrictScores` proves the union law survives
decoding a list of letters. The [three-document test](../test/slots/slots.lang)
checks every slot and pair. Two letters tie. The exact image has
three codes for absence, -10000 and 10000. There is no general
algorithm here to produce such a chart for an arbitrary query.

### Records, answers and completed calls

* [D5Record](../embedding/archives.lang) uses the S6 archive with
  a chart and a proof that this value fits. The writer has a
  slot and an annotation log. Prefixes and suffixes change only
  the log. Every slot has a representative. The empty context
  reads the whole value, so the chart inverse separates slots.
  `readThrough` factors any function of that frozen value. This
  includes coordinates, indexed chunks, receipts, pages, evidence,
  references, rules, rows, shortlists, membership and standings.
  Finite codes and roles have full charts. The
  [two-direction chart](../test/slots/archives.lang) distinguishes
  two vectors. A singleton chart establishes recovery only for
  the named value. Indices and access checks still apply.
* [About](../embedding/images.lang) uses the S6 dual on selected
  target and evidence pairs. Supply d slots, their alphabet and a
  starting slot. The alphabet of scores contains exactly the
  outputs at those points. There are at most d distinct answers
  and at most d^d answer tables. Every table over the attained
  answers has a replay query. Reindexing and reading a slot
  commute with the profile. The identity reindexing separates
  different profiles. `recoverSlots` proves agreement with the
  original query on the chart.
* `encodeImage` specializes the S6 truth observer to legal triples
  of start, indexed result and end. It needs the legal probe
  certificates and a starting slot. On d probes the bound is
  2^d bit tables. Use the S6 construction for reachability,
  reindexing, point reads and exact agreement. The
  [client](../test/summary/image.lang) proves a positive test
  from an actual query completion.

Deleting a document, changing a query and explaining ties fall
outside the maximum observer. Keep the full records for those
operations. Editing a record or the set of observed points needs
a fresh certificate. These proofs give no single finite quotient
for all text, all catalogs, all queries or all legal interactions.
The [S4](CELLS.md), [S5](TERMINAL.md#finite-observations) and
[S6](SEARCH.md#finite-observations) limits still apply.
