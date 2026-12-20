# Security of the version 1 argument

Read the [relation](EXECUTION.md) and the [exact protocol](ARGUMENT.md)
first. This is an experimental construction. The conclusions below
are conditional. They apply to public statements and proof bytes,
with no compromise of the prover. They say nothing about external
truth, model accuracy, enqueue, liveness or keeping a local machine
free of leaks.

## Scope and sources

Use the hash-based transparent argument approach of
[STARK](https://eprint.iacr.org/2018/046) and the constrained
Reed-Solomon folds and changes of domain of
[WHIR](https://eprint.iacr.org/2024/1586). For the public-coin
transformation the relevant comparison is the round-by-round
analysis in [Succinct Arguments in the Quantum Random Oracle
Model](https://eprint.iacr.org/2019/834). These references identify
the approaches in [SPEC section 9](../SPEC.md). The implementation
has its own layout, algebraic masks, salted nodes, chained markers
and opening schedule. We give a direct quantum random oracle
analysis below. We take no paper's concrete security estimate,
list decoding conjecture or unverified theorem premise as a bound
for these bytes.

Assume a correct compiler, validated IR and machine simulation,
correct hash and field implementations, independent private coins,
and a trusted choice of expected public inputs. The compiled
machine is fixed by the program for which the verifier checks the
proof. It can be supplied by the adversary if checked and bound
to the expected identity. This trust boundary includes the S3
definition codec and the safety, lowering and host contracts.

Use two disjoint *ideal* quantum random oracle domains for the
proof hashes implemented with SHAKE256. A well-framed node query
returns 384 bits. A well-framed Fiat-Shamir query returns the
entire requested block. Its byte count is part of its input.
Count one reversible XOR query for one full answer. Count
uncomputation too. Different input strings have independent
answers, including strings one of which extends another.
Shorter reads of the same answer use its prefix. Any independent
unused tails or unrelated domains can be given separately.
Allow quantum superpositions of addresses and arbitrary
intervening computation independent of the hidden oracle tables.
Require classical final proof and statement bytes, and classical
verification. Count all queries, including verification and
any oracle preprocessing. There is no oracle-dependent advice
outside this accounting.

Treat the ordinary SHA3-384 calls, including the circuit's
Keccak rounds, as fixed public computation. We state their
separate assumptions below. The idealization of the proof
domains assumes independence from that computation. The tags
and Keccak suffixes specify different inputs and functions.
They do not prove this idealization for a shared permutation.
There is no lattice assumption.

## Local soundness

Set `L0 = 2^384`. In a fresh challenge block the marker is uniform
and independent of the draw. A particular K element has probability
at most

```text
mu = 2 (1 + p/2^64)^8 / p^8 < 2^(-246).
```

Indeed a residue has at most `ceil(2^64/p)` preimages. Each of the
two remappings in [the protocol](ARGUMENT.md#bytes-on-the-wire)
has at most two preimages per output. OUTSIDE always leaves
the base field. Other field draws avoid zero and one. Random
query indices are independent and exactly uniform since the
number of leaves is a power of two. A full read has no sampling
error.

A word can be partial. Missing blocks are erasures. Call a word
close if a polynomial of degree less than n agrees on at least
7/8 of *all* blocks, including every value of each agreeing block.
Use common blocks for a pair. The rate is at most 1/2. Two such
polynomials agree on at least 3/4 of the domain, hence coincide
by the root bound. This applies to each component of a pair.
Include the following two facts even at intermediate binary folds.

**Linear combination.** Fix two partial words U and V on common
known blocks. If `U + s V` is close at three distinct s, its three
nearby polynomials agree with the three combinations on a common
5/8 or more of the domain. Interpolating the first two in s gives
the third there, thus everywhere. The same holds for every other
successful s. Call the interpolated pair of polynomials A and B.
For each known block where (U,V) differs from (A,B), the whole
block can agree with `A + s B` for at most one s. Thus except at
most the number of blocks plus two choices, a close combination
requires a close pair and has the corresponding polynomial.
The two cover the case of fewer than three successes.
This also proves the claim for `(1-s)U + s V` by changing basis.

**One fold.** On the squared domain take E and O from the
opposite points of each known block. Keep half-sized blocks
with the same indices. Agreement on a block for both lifts
to agreement on that old block by `E(X^2) + X O(X^2)`. The
degree bound doubles back to n. Apply the first fact. Except
for its exceptional choices, a close fold therefore comes
from the unique close old polynomial. It has precisely that
polynomial's interpolated coefficient table. This argument
uses no oracle value outside authenticated whole blocks.

### States after challenges

Use the partial words already fixed before the respective draws.
Require the exact previous challenges, all messages so far and
their deterministic checks. In particular, any transmitted answers
to earlier samples must match actual authenticated old blocks.
A state is feasible under the rules below. We bound the chance
of becoming feasible from an infeasible predecessor. At WEIGHT
the premise is that there is no close initial pair whose first
member solves the constraints. Keep this premise throughout
one chain.

* At WEIGHT require a close initial (W,V) with the claimed
  weighted sum zero. Here and below use W and V for coefficients
  of the nearby polynomials. If present they were fixed before r.
  A row violation makes the sum a nonzero polynomial in r of
  degree less than N. The dummy weight and Boolean sum of g
  are zero. The chance is at most `N mu`.
* After each SUM require the same close pair with the true residual
  cube sum equal to the new claim. The actual round polynomial
  has degree at most three. A wrong prior sum forces a different
  polynomial since the endpoints must sum to that prior claim.
  Agreement costs at most `3 mu`. This includes the last round
  with no free bit left.
* After BATCH require the close pair and `<D,W> = a`. The final
  claim defines g at the point from the three sent values.
  If the prior claim was false, at least one of the four values
  is wrong. Their weighted difference has degree at most three
  and is nonzero. The chance is at most `3 mu`.
* After COMBINE require a close combined word with the new dot
  product. Apply the linear combination fact. For a close pair
  with an incorrect W claim, `<D,V> - c + s (<D,W> - a)` is a
  nonzero linear polynomial. Allow one more exceptional choice.
* At every FOLD require a close folded word with the new dot
  product. A folded block exists only when the corresponding
  original block exists. Use the one-fold fact. For the unique
  lifted polynomial, a false incoming dot product forces a
  distinct degree-at-most-two polynomial as in SUM. Allow two
  more exceptional choices.
* At OUTSIDE retain feasibility of the four-times folded old
  word and its carried dot product. No false claim becomes true.
  Fix the new root before this draw. Take the outside answer
  before SAMPLES.
* At each nonterminal SAMPLES require a close polynomial at
  the new root, with the carried dot product, the outside value
  and agreement with the actual old folds at all sampled places.
  It is unique and fixed before sampling if it exists. If it
  meets the carried dot but the old state was infeasible, fewer
  than 7/8 of old blocks can supply matching folded values.
  Otherwise this polynomial would also solve the old claim.
  Missing blocks cannot help. The probability is at most
  `(7/8)^1280`, or zero on a full read.
* After SHIFT require a close polynomial at the new root with
  the combined dot product. Check the old answers against their
  openings. If the sample state was infeasible, a candidate
  must violate a component. The difference has degree at most
  `t+1` in the new draw. Even repeated positions have distinct
  powers. Allow `(t+1) mu`.
* For the last SAMPLES require terminal acceptance. The final
  table has the carried dot product. Agreement everywhere with
  the old authenticated folds implies feasibility already.

Thus at each fresh challenge the exceptional fraction is at most

```text
delta = max((2^23 + 4) mu, (7/8)^1280) < 2^(-222).
```

The first term covers all degree and block counts above. In a
public-coin interaction one could sum the local bounds over
`k+29` draws. For Fiat-Shamir the following argument instead
accounts for the oracle queries that choose the entire chain.

## Quantum random oracle calculation

Here T is the total number of full proof-oracle queries and Vq
is the number by the final verifier. Take a public upper bound
if either is variable. Put `b = min(1,64 T/L0)`. For the exact
protocol, acceptance without recovering a satisfying assignment
has probability at most

```text
E(T,Vq) = [ T (4 sqrt(2 b) + 2 sqrt(2 delta)) ]^2 + 2 Vq/L0.
```

Cap probabilities at one. This includes adaptive choice of the
program, nonce, statement and messages. Recovery uses the simulated
oracle records after classical verification. It need not preserve
a prover's residual state. Here is the proof.

### Records

Purify each random function value of range size L by a register
in the uniform superposition u over its L possible answers.
Answer XOR queries controlled by this register. Tracing the
registers gives exactly the ordinary random function experiment.
Add an extra symbol blank, on which the controlled query is the
identity. Use the change of basis

```text
S = I - |v><v|,     v = blank - u.
```

It swaps blank and u and fixes their orthogonal complement.
In this basis all records start blank. A query has the form
`S X S` on the addressed register, with X the controlled answer
gate. Changes of basis elsewhere cancel. Each basis database
therefore has at most T nonblank records. It suffices to store
the address and value for those entries. Reversibly bring the
queried record into a work register, use blank for a missing
address and return it to the sparse table, omitting blanks.
Canonical ordering avoids leaving lookup history. This has a
polynomial cost in T and the address and response lengths.
The uniform vectors use bit strings of known length.

The label of a node record is its digest. The label of a draw
record is its first 384 bits. A node input references its two
child labels if internal. A draw input references all included
roots and prior markers. Count these references even if the
objects they name are absent. Require unambiguous framing from
the address alone. The version, k, lengths, kind and recursive
machine encoding fix all fields. The machine includes the code
used to generate the constraints. Two source descriptions with
these same transcript bytes give the same calculation. The
address for a draw includes all preceding body messages, the
draw metadata and the previous markers. An input prefix for
one draw cannot also be a complete question for another draw
at that address. There are at most 51 draws and four roots.
Including the record's own label, 64 references or labels per
record is a loose upper bound. Other strings cannot be used
as proof records.

For a database with distinct labels recover each partial oracle
from its recorded root by following recorded hashes at the exact
nonce, stage, size and heap addresses. Require the proper child
order and canonical leaf data. A missing or invalid path leaves
an erasure. Every verifier path that is fully recorded and
accepted supplies exactly that block. Recover earlier challenge
answers by requiring their full exact questions to be recorded
with the indicated markers. Check the public framing, dimensions,
message equations and earlier authenticated samples as in the
local argument. Each eligible draw record then determines one
prefix up to and including its own response.

Call a database bad if two distinct records have equal labels,
or if it contains such a feasible prefix *without* a close
initial pair satisfying the rows for that prefix. This predicate
includes any successful terminal prefix without such a pair.
The empty database is good.

### One query

Fix an address x and the whole basis database D outside it.
For this calculation only, forbid labels that occur as labels
or references in D. The forbidden fraction of answers at x is
at most b. Split u into allowed and forbidden parts. Replace S by

```text
S' = I - |v'><v'|,     v' = blank - allowed part of u.
```

This is a contraction since `||v'||^2 <= 2`. It fixes each
forbidden record and never mixes one with anything else.
The norm of `v-v'` is at most `sqrt(b)`. Expanding the difference
of the rank-one operators gives `||S-S'|| <= 2 sqrt(2 b)`.
This replacement on both sides of X costs at most `4 sqrt(2 b)`
in operator norm.

For blank and the allowed answers at x, every reference from D
to x stays unresolved. Adding, replacing or removing such an
answer cannot change the data supporting any existing prefix
in D. This includes every path through an internal node and
every predecessor reached by a marker. A record that would
complete such a reference is forbidden. A previously referenced
record at x also has a forbidden label and is fixed by S'.
In particular, deleting a record cannot silently invalidate the
close pair of an existing supported prefix in this calculation.

If D was bad, no allowed answer makes it good. If D was good,
an allowed answer cannot create a label collision. A new bad
prefix must be the draw at x itself. Its preceding questions,
messages and partial words are fixed by x and D. In particular
none of its earlier answers can use this same address. If its
initial pair is close and solves the rows, this is no bad prefix.
Otherwise at WEIGHT use the first bound above. At every later
draw the exact predecessor must already be supported, with the
same initial partial word. It was infeasible or D was already
bad. Thus at most fraction delta of all answers can create
badness here, counting only allowed answers.

Let P project onto bad databases. On this block the norm from
good to bad through S' is at most `sqrt(2 delta)`. Indeed if D
is good the bad part of v' has norm at most `sqrt(delta)`.
If D is bad the good part of v' is zero. The identity term
cannot cross. X is diagonal in the record basis and cannot
cross either. Splitting at the two S' gates and adding back
the replacement cost gives

```text
||P S X S (I-P)|| <= 4 sqrt(2 b) + 2 sqrt(2 delta).
```

Different x and outside databases give orthogonal blocks for
this query, so the same bound holds in superposition. Intervening
operations do not touch the database. A prior bad component
contributes at most its old norm. Summing from the empty database
over T queries and squaring bounds the probability of a bad
measured database. This accounts for attempts at all prefixes,
including attempts to guess later links or to remove support.
No independence of events across rounds is needed.

### Verification and recovery

Condition on the classical verification log, keeping copies of
its questions and answers. In the uncompressed basis each
queried register then has its definite answer. In the compressed
basis this very record is seen on measurement with probability
`(1-1/L)^2`, from the diagonal entry of S. By a union bound
the chance of losing any of these records is at most `2 Vq/L0`.
This argument is at the end of verification, with no subsequent
oracle use. Adding that term proves the stated bound. Indeed
with all verifier records and no collision an accepted proof
supplies the entire terminal prefix, with all requested paths.
In a good database it has a close initial pair satisfying the
constraints.

Recover both polynomials in polynomial time. Fill erased points
with zeros. For each word with received values a at points y,
set `d = M/8`. Solve the linear equations

```text
E(y) a(y) = Q(y),    E monic of degree d,    deg Q < n+d.
```

There is a solution. Use a locator vanishing on all errors,
multiplying by extra factors to reach degree d, and take Q to
be its product with the close polynomial. Conversely on at least
`7M/8` points Q agrees with that product for any solution. This
exceeds its degree bound. Exact division recovers the polynomial.
Check common block agreement and all rows directly. Read the trace
and blinds from the bit wires. The [row proof](ARGUMENT.md#arithmetization)
shows what they mean. This extraction is for a proof produced
in the stated oracle experiment. It is neither a way to read a
published proof nor a way to extract from a simulator with access
to oracle programming.

For example, `Vq <= 76595`. With `T <= 2^96` the bound E is
below `2^(-26)`. With `T <= 2^64` it is below `2^(-90)`.
These are conservative bounds in the ideal proof domains.
They cover failure to extract, hence false public statements.
They are not end-to-end bit security ratings. In particular the
sparse simulation and polynomial decoding take extra computation.
One can use linear scans of T records per query and cubic-time
linear algebra in M. No practical extractor speed is claimed.

## Binding to programs and openings

Keep SHA-256 for SQLite v1 identity. We want resistance to
chosen-program substitution beyond the generic quantum collision
scale of a 256-bit digest. For S12 the comparison budget is
`2^96` queries. Hence the additional execution digest allowed
by [Q10](../SPEC.md) is part of the program hash. Require
post-quantum collision resistance of ordinary SHA3-384 on all
the specified program and commitment domains. Charge a joint
collision advantage for reductions with the actual resources
above. This is an assumption, without a concrete bound for the
real hash.

If two different checked programs give the same public identity,
compare their canonical machine strings. A difference gives a
SHA3-384 collision immediately. Otherwise their entry digests,
kind and executable descriptions match. Descend through resolved
definition frames at each differing dependency. The declaration
order is acyclic. A first difference in frames with equal resolved
digests gives a SHA3-384 collision. With no such difference, the
two descriptions identify the same content, allowing the
name and binder equivalences in [the format](EXECUTION.md).
No collision assumption on SHA-256 alone has to carry this
property. This does not change the security of earlier databases.

An accepted proof gives actual matching openings by the recovery
above, except with probability E. If other verified openings for
this statement disagree with those bytes, even just in one blind,
we have two concrete distinct inputs with the same SHA3-384
digest. Thus acceptance together with valid evidence and result
openings that fail the execution check costs at most E plus the
joint collision advantage. Include any supplied openings in the
classical output before measuring the database. This allows
adaptive choices and avoids having to presume knowledge of
the openings just because a witness exists.

## Zero knowledge of the proof

The claim is simulation of one proof for a true statement from
the public program and statement alone. Allow private auxiliary
information and quantum access to the proof oracles before and
after the proof. The simulator can program these oracles. It
neither knows a commitment opening nor programs SHA3-384.

First work in a fresh nonce slice, with independent outputs.
We may assign all distinct tree digests and draw blocks by lazy
sampling. Each tree address includes nonce, stage, size and node
index. Each draw uses a new prefix. Thus the root and all node
digests can initially be treated as independent uniform strings.
We will deal with access to their inputs below.

1. Sample the three sent coefficients at each cubic round
   independently and uniformly. This is exact. Even conditioned
   on the dummy row, each current triple of masks adds a fresh
   uniform triple to degrees 0, 2 and 3, scaled by the nonzero
   number of assignments to the remaining bits. Those masks
   contributed zero at all earlier rounds. The linear coefficient
   is determined by the claim.
2. Sample the three final form values independently and uniformly.
   Each dummy entry enters with coefficient `product_j x_j`,
   nonzero by the field sampling rule. The preceding messages
   left all three dummy entries uniform. Infer g at the point,
   then compute the public D and a. This preserves the joint
   distribution, including the final sum identity.
3. Sample the COMBINE draw block and a uniform F independently,
   then set `c = <D,F> - s a` and place the draw at its prescribed
   prefix *after* c. Indeed in the real proof `F = V + s W`.
   For fixed W the uniform V makes F uniform independently of s.
   On a true instance `<D,W> = a`. In particular D has the
   nonzero coefficient of the first dummy entry. The resulting
   joint distribution of c, the entire draw and F is exact.
4. Run the rest of WHIR on the known F. This includes all its
   claimed openings, terminal coefficients and later oracles.
   All first-tree query positions are now known. They do not
   depend on the unused tail of W. For each distinct queried
   point y in that tree choose a uniform W(y) and set
   `V(y) = F(y) - s W(y)`. Reuse these choices at repeats.
   For h distinct points we have `h <= 16 * 1280`. The evaluation
   matrix on h consecutive unused coefficients is Vandermonde
   times an invertible row scaling by powers of nonzero y.
   It has full rank. Thus these evaluations are jointly uniform
   even given the earlier masks, wires and F. This also explains
   why exposing the last small table in full is safe.
5. Give every needed node address one independent digest and
   each authenticated node one fresh salt. Program the exact
   hashes on revealed paths to the assigned digests. Supply
   unseen siblings as uniform strings. Program the exact
   Fiat-Shamir prefixes to the assigned draw blocks, including
   every marker. Use one consistent table at shared nodes.
   Assigning these outputs in advance is possible since the
   questions are distinct in an honest run. The authentication
   suffix is outside the challenge prefixes. No hidden input
   is needed to form any programmed question.

### Quantum access to the programs

Here is the loss for this simulation. Let `Q0,Q1` bound the
adversary's queries before and after proof delivery. There are
no intervening adversary queries to a partial proof.

For two XOR oracles differing on a set B, the norm difference
on a query state is at most twice the square root of the query
weight on B. This follows by projecting onto B and using the
triangle inequality for the two unitaries. Telescope through a
computation using the unmodified states for the prefix up to
each query. Taking expectations costs at most twice the square
root of the expected weight at each step by concavity. A final
test changes its acceptance probability by at most the resulting
norm bound.

* Replace the entire slice of the fresh 384-bit nonce just
  before proof generation by an independent copy. Compare the
  two experiments using the same post-proof oracle and changing
  the pre-proof oracle on this slice. The independent nonce is
  hidden throughout the prior queries. Every address belongs
  to at most one slice. Expected weight is at most `1/L0` per
  prior query. This costs `2 Q0 / sqrt(L0)`. It remains valid
  when the statement and auxiliary state depend on prior queries.
* In that fresh slice the real experiment can assign the random
  answers above and program every node input, even hidden ones.
  The remaining oracle is independent. Drop the programs for
  all unauthenticated nodes. In the experiment without them
  their salts occur nowhere else. Even given all visible paths,
  digests, statement and auxiliary information from before
  generation, each such salt is independent and uniform.
  Each query address parses as at most one node address with
  one salt position. At that address at most one hidden input
  changed. Thus the expected weight on the union of all changes
  is at most `1/L0` per post-proof query. The cost is at most
  `2 Q1 / sqrt(L0)`, with no factor for the tree size.
* The five steps now give exactly the remaining programmed view.
  Undo the fresh-slice change on the simulator side, again
  charging `2 Q0 / sqrt(L0)`. The simulator needs only a finite
  table of overrides for the revealed nodes and draw prefixes.

The single-proof distinguishing bound is therefore
`(4 Q0 + 2 Q1) / 2^192` in the programmable model, conditional
on successful sampling. The honest sampling abort bound is in
[the protocol](ARGUMENT.md#bytes-on-the-wire). For several
sequential proofs use fresh independent coins throughout.
Hybrid one proof at a time, including later processing in Q1
and earlier processing in Q0. One can separately abort on any
reused nonce at cost at most `m(m-1)/(2 L0)` per experiment
for m proofs. Do not reuse an oracle tree, commitment blind or
mask.

## Hiding the statement

A statement may itself leak information. The program and its
size are public. The target, branch, number of requests, input
length, failure site and result must not change the packet
length for that program. Matrix simplification depends on the
public program and wire handles. Each digest check uses a
constant bit on one side and a state bit on the other.
If the state handle is a literal, every valid digest
has that literal at that bit. Otherwise the equality always
adds one row. Thus neither the row nor wire count on a true
instance depends on a private value or on the random blinds.
See [the protocol](ARGUMENT.md#bytes-on-the-wire) for all three
proof sizes.

For the fixed-size commitments we need one further assumption
on real SHA3-384. For each tag and the same public program,
consider two adversarially selected equal-size fields with
auxiliary data independent of a new 320-bit uniform blind.
Assume that SHA3-384 of the specified tagged concatenation for
either field with that blind is computationally indistinguishable
to a quantum observer. Call the advantages He and Hr. Allow
knowledge of the program, guesses at even very short fields and
access to the public hash computation. Collision resistance alone
does not imply this assumption.

For orientation, in a random function model for a commitment
*alone*, a uniform digest can replace the output at the secret
input. Program one point to that digest. In the experiment with
no programming the blind is absent and independent. Even for a
chosen field the expected weight per query is at most `2^(-320)`.
The same norm argument costs at most `2 Q / 2^160` for Q queries
per replacement. A comparison of two fields costs twice this.
This benchmark does not transfer a programmable oracle into
the Keccak circuit.

First replace the real proof by the simulator. It runs on public
bytes alone, even on intermediate statements. Change the evidence
and result commitments one at a time, with their independent
blinds. Then return to a real proof for the other valid recording.
The distinguishing cost is at most He plus Hr plus the two proof
simulation costs. Charge the work of the simulator in those games.
This gives conditional hiding even for different logical lengths.
It protects neither voluntarily disclosed openings nor facts
already determined by the public program or by other information.

## Limits

* The arithmetic verifier builds the public circuit. Its work
  includes the matrix and a linear-size interpolation vector.
  The proof is transparent and uses a small number of openings
  relative to the initial code, but its byte cost is substantial.
  No claim of sublinear total verifier time is made.
* The code assumes a reliable OS random source and private storage.
  It does not provide secure erasure, constant-time execution,
  resistance to faults, protection against a compromised host
  or crash-atomic publication. Do not expose diagnostics, run
  times, process memory, the input trace or partial files as
  part of the protocol.
* The security results are mathematical arguments in the stated
  models. The tests exercise implementations and counterexamples.
  They cannot certify the assumptions on the real hashes or their
  independence. Independent cryptographic and implementation
  review remain important before relying on these proofs.
* The machine covers the checked scalar entries and the simulated
  draft providers of S9 through S11. A pending interaction has no
  completion proof. No macOS binding, real model protocol, registry
  or deployment is specified here.
