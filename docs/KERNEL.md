# The proof kernel

Run `build/langc check test/cube/path.lang`. The parser reads ordinary
definitions and declarations of the form `def name : Proof T := t`.
The latter check `t` against `T` in [the kernel](../src/cube/kernel.c).
A proof can use earlier proofs in the file. It cannot install a data
former or supply code to an entry. It has no export. The reverse use
of a proof name in an executable definition fails with `REFUSE_ERASURE`.
See [finite observations](CELLS.md) for two presentations that carry
their [R3 evidence](../SPEC.md#3-admission-of-type-formers).

## Dimensions

Use the [Q1 pair equations](../SPEC.md#2-equality-and-the-proof-kernel)
in every dimension. Generate terms from variables, `zero`, `one`,
`meet`, `join` and `swap`. There is no arbitrary pair constructor for
`Dim`. Each variable has two distinct formal generators. Order the
second coordinate oppositely. Both connections exchange meet and join
on that coordinate. Swap exchanges the two polynomials. It is an
involution. No complement equation is available.

[Interval normalization](../src/cube/interval.c) writes each polynomial
as a join of meets. Each meet is a set of generators. Drop any meet
that contains another one. The empty join is zero. The empty meet is
one. Join takes the union of the two lists. Meet takes all unions of
one clause from each list. Absorb again after each operation.

This normal form decides free bounded distributive lattice equality.
Distributivity expands every expression into this form. If a minimal
clause of one side contains no clause of the other, setting exactly
its generators to one separates the two sides. Otherwise both lists
have the same minimal clauses. `DimEq` compares both lists for each
coordinate. The witness `same` requires equality.

Induction on the generating operations gives a second invariant.
Dualize the first polynomial by exchanging meet with join, zero with
one and each generator with its partner. The result is the second
polynomial. Swap preserves the invariant since dualizing twice is the
identity. Thus a closed expression gives exactly one of the two
endpoints. The independent assignments used to distinguish open
polynomials do not add closed terms.

## Substitution and faces

In a path position the reduced first polynomial must use only first
generators. If a minimal clause contains a second generator, set the
other members of that clause to one and all remaining generators to
zero. Changing just that second generator changes the result. If
there is no such clause, variation of second coordinates is invisible.
For example, `(m,0)` and `(m,1)` project alike. Their swaps project
differently. A path may use `swap (swap i)` but cannot read `swap i`.

The restriction applies to path arguments, faces, filler positions,
coercion endpoints and the truncation path. At an unknown consumer,
check a supplied dimension or dimension function too. A known lambda
exposes the actual uses of its parameter. Pure pair code can still
swap a pair. [Substitution](../src/cube/term.c) checks newly exposed
uses, including those under binders and inside dependent types.
See [mixed pairs](../test/cube/dimensions.lang), [higher-order
substitution](../test/cube/opaque.lang) and [the refusal list](../test/cube/expect.txt).

Write `at0 r` and `at1 r` for the two faces of an admissible term.
`cap` is intersection and `cup` is union. `bot` is empty and `top`
is total. A meet is zero on the union of its zero faces and one on
the intersection of its one faces. A join has the dual rules. Normalize
a face to minimal conjunctions of endpoint assignments. Discard a
conjunction requiring both endpoints of a variable. Do this only for
faces. The union of the two endpoints does not cover a variable.

`FaceEq` compares the resulting lists. To compare two terms on a
face, restrict both terms and their types by each listed conjunction.
Assign the whole endpoint pair and leave every unassigned variable
open. Compare results by conversion. An empty face imposes no
equation. Checking just the vertices would miss two lines with equal
endpoints and different interiors.

## Paths and boxes

`PathP (fun i => A) a b` needs a family of ordinary types and points
at zero and one. `Path X a b` uses a constant family. Check the body
of `line (fun i => u)` at a fresh pair. Compare both restrictions
with the declared endpoints. `at p r` has type `A[r/i]`. At an
endpoint use the declared point, even for a variable path. Inside a
line substitute the argument. `refl x` builds a constant line. `ap f p`
maps the line pointwise with the resulting family.

For D7 take arbitrary `p : Path F a b` and `q : F -> A`. In the
[prefix square](../test/cube/path.lang) use `q (at p (meet i j))`.
At `i = zero` the entire line is `refl (q a)`. At `i = one` it is
`ap q p`. At `j = zero` the point is `q a`. At `j = one` it is
`q (at p i)`. The nested lines check all four faces.

[Composition](../src/cube/kan.c) binds a fresh dimension in a family
`A`. Give a point at zero and a system of sides. The empty system is
`closed`. A side `tube phi (fun i => u) rest` uses an outside face
`phi`. Check `u : A i` there. Its restriction at zero must agree with
the base. Compare every two sides on the intersection of their faces
with `i` still open. Compare systems by equal unions of faces and
agreement on every intersection across the two lists. This permits
permutation, splitting and empty sides.

`fill A a sides r` is a point of `A r`. At zero it returns the base.
On a side it returns that line at `r`. At one it is `comp A a sides`.
`hcomp X` uses the constant family at `X`. The empty system gives
`transport A a`. More generally `coe A r s a` takes a point of `A r`
to one of `A s`. Coincident ends return the argument. Moving from
one to zero changes the source and destination of composition. It
requires no reversal operation on a path.

These are primitive typed boxes. Reduce a constant family with constant
sides at the base to the base. Check constancy with an open variable.
Equal endpoints alone could hide a nonconstant loop. Other rules
compute by the structure of the family.

* For a function, move a destination argument back to each stage.
  Apply the base and each side to the corresponding argument. Compose
  in the resulting codomain.
* For an ordinary dependent pair, fill the first projection. Compose
  the second projection over that filler. At each side the first
  projection is already the required index.
* For a path, evaluate at a fresh dimension. Add the two endpoint
  lines as sides. The original path endpoints give the overlap checks.
* Transport a known injection or truncation constructor by moving its
  contents. The truncation path keeps its dimension.

See [the box laws](../test/cube/kan.lang), [system refinement](../test/cube/system.lang)
and [dependent pairs](../test/cube/coe-pair.lang).

## Glue and univalence

`Equiv A B` packages a function `f : A -> B` with a contraction of
each fiber `Sigma (x : A) (Path B y (f x))`. A contraction consists
of a center and a path from it to each point. The inverse selects
the preimage in the center. Forward and backward maps alone do not
establish an equivalence.

[Glue](../src/cube/glue.c) forms `Glue B phi A e` with a total type
`B`. Only on `phi` does it require the type `A` and the equivalence
`e : Equiv A B`. For `glue G b a`, check `b : B` everywhere. On
`phi` check `a : A` and `fst e a = b`. Compare partial data only on
their extent. On the full face the type and point compute to `A` and
`a`. On the empty face they give `B` and `b`. Gluing over the same
type with both maps computing to identity also reduces to the base.

`unglue G v` returns the base of a matching introduction. On a full
face it uses the map of the **eliminating** equivalence. Another
equivalence may have introduced the point there. Gluing that base
back with the same partial point recovers the original value.

When the destination face is empty, unglue the source and every side,
then compose in the base. For transport from an empty face to a full
face, take the inverse at the destination after the move in the base.
For constant data starting on the full face, retain the original point
on the residual face and its image off it.

`ua A B e` gives the line `Glue B (at0 i) A e`. The face rules give
both endpoints. Forward transport applies `fst e`. Backward transport
selects the center preimage. [The swap example](../test/cube/switch.lang)
checks a nonidentity computation. [The general proof](../test/cube/univalence.lang)
constructs a map from paths to equivalences by moving the contraction
of the identity fibers along prefixes. It proves both inverse laws.
It then retracts each fiber from a contractible one. The checked result
`pathToEquiv` has type `Equiv (Path (Type 0) A B) (Equiv A B)` for
arbitrary small types. The equivalence proof is a source term.

## Local propositions

[The logic rules](../src/cube/logic.c) expand `isProp P` to paths
between any two points of `P`. A set requires this for every path
type. `inc x` puts a witness into `Trunc X`. `truncProp X` gives a
path between any two such elements, including unknown ones.
`recTrunc P pr f t` requires `pr : isProp P` and `f : X -> P`. On an
inclusion it computes to `f x`. On the truncation path it uses `pr`
between the recursively obtained endpoints. Restricting to either
endpoint therefore gives the corresponding recursive call.

[The local laws](../test/cube/truncation.lang) construct propositional
extensionality from two implications and two proposition witnesses.
The two unit laws use a proposition premise at the chosen index.
Reassociation eliminates the two intermediate witnesses into a
truncated result in each direction. In `cuts` the initial history,
final value and final history stay fixed. [The packaged proof](../test/cube/hprop.lang)
also compares the witnesses of propositionality. These rules do not
turn an arbitrary return equality into a proposition.

## Small data in proofs

The [proof rules](../src/cube/data.c) support the following cases of
the base types. The family P maps the input type to `Type 0`.
Each result has type P applied to the scrutinee.

* `flagIf b P y n` takes y at true and n at false. The three-argument
  form for a common result type still works.
* Use `nil A` and `cons x xs` for `List A`, where A is in `Type 0`.
  In `fold P z step xs`, z handles the empty list. The step takes the
  head x, tail t and induction hypothesis of type `P t`. Its answer
  must have type `P (cons x t)`. Reduction on a cons supplies the fold
  of the tail as the hypothesis.
* `Fin n` accepts a Nat bound. The constructor `fin n i` requires
  known naturals with i below n. In `fold P a0 ... aLast i`, give
  one arm at each code in increasing order. The bound must compute
  to the arm count. Check that count before building the table.
  A value of `Fin 0` takes no arms. The application limit permits
  at most 30 arms. Larger bounds still work for codes.
* `fin Failure i` selects one of seven distinct failure constructors.
  Give all seven arms to `fold`. A plain `Fin 7` has a different type.
* `Option A` is `Sum Unit A`. Check `none` and `some x` against that
  expected type. The affine rules for sums still apply. For a small
  ordinary sum, `fold P l r v` checks l at `P (inl x)` and r at
  `P (inr y)`. Each branch is a function of its own payload. Use
  `either` for a common result type, including for affine sums.
* `Text` is a list of Unicode scalar ranks. Each rank is in
  `Fin 1112064`. Skip the surrogate block when mapping back to a
  code point. Text in a proof can include the empty list.

An open case keeps its motive until the input computes. Conversion
compares motives as well as branches. The family cannot capture an
affine value. Flag and code arms are alternatives. A list step is
reusable. These rules add no entry operations or dimension equations.

Proofs can use `natEq x y`, `natLe x y`, subtraction floored at zero
(`natSub`), `checkedAdd`, `checkedFin` and `indexOf`. These have the same
word bounds as the [entries](SAFETY.md). Addition on overflow and an
out-of-bounds index give `none`. An unknown operand can leave a neutral
term. Substitution can resume the computation.

In proofs, `natEq A x y` decides equality for `Nat` or a single
`Fin n`. Its result is the sum of `Path A x y` and a function from
that path to `Fin 0`. Neither the type nor the inputs may use affine
data. On equal constructors the result contains reflexivity. On two
different constructors, compare a point of the proposed path to the
last code. At zero this gives false and at one it gives true.
Transport `unit` in the family that selects `Unit` at false and
`Fin 0` at true. This constructs the refutation without an axiom.
[Tests](../test/cube/decision.lang) check the term on distinct codes.

The existing ticket index `Target` now expands to three fields in the
order provider, endpoint and incarnation. Each field has the type
`Prod (Fin k -> Unit) Nat`, with k respectively 0, 1 and 2. Function
and unit eta make the first component unique. Its domain distinguishes
the kinds. The [history proof](../terminal/set.lang) derives sethood
from decisions on these fields and the other data in a legal prefix.

Substitution checks free variables in both a term and its type.
For up to 32 distinct names the checker can store the exact set.
Larger sets use a conservative bit filter. Drop leading bindings
that cannot apply before looking up a cached substitution. This
shares work across nested packages. Images are simultaneous. The
same capture checks and proof budgets apply.

## Indexed vectors and maxima

The [S7 forms](../src/cube/embed.c) are proof syntax. Only these
eight names and the [authority forms](#authority-forms) below can
end with a question mark. Their arities are fixed.
The indices are ordinary expressions in the existing
universes. See [the descriptor and arithmetic](EMBEDDING.md).

| Form | Check and result |
|---|---|
| `Q15Vector? s r` | Check the full space and role. Form an opaque type in `Type 0`. |
| `Q15Values? n` | Check a dimension predecessor in `Fin 4096`. Form the coordinate type. |
| `q15Decode? s r bs` | Check the indices and a list of bytes. Return an optional vector at those indices. |
| `q15Coords? v` | Require a vector. Project its validated coordinates at the same dimension. |
| `q15At? a i` | Require validated coordinates and a natural index. Return an optional 16-bit code. |
| `q15Score? u v` | Require query then document and convertible spaces. Return a code in `Fin 20001`. |
| `q15Bytes? bs` | Count a byte list, including long replies, without a recursive call per byte. |
| `max? x y` | Require two optional scores. Return the greater present score, or `none` when both are absent. |

Elaborate both operands before reducing a maximum. Dropping an
operand in conversion cannot grant a second affine use. A direct
vector index cannot capture live affine data. A neutral input may
leave an operation stuck. Substitution traverses the arguments and
indices as usual. A successful decoder stores the checked codes
in a balanced tree with at most 12 splits to a leaf. No source
constructor can supply a tree. Comparing trees compares every
branch and word. The checker charges each decoded byte and each
coordinate scored. The [integer routine](../src/cube/score.c)
and the vector reduction rules are part of the trusted checker.

At `Option Score`, a join has the meaning of a finite maximum.
Discard `none` and compute the maximum of known constants. When a
maximum remains open, compare both ways. Each leaf on the left must
have a covering leaf on the right. A known score can be covered by
a greater or equal known score. For all other leaves require ordinary
conversion. Thus each direction implies an inequality under every
substitution. Two directions give equality. The test can miss true
equalities involving unknowns. It gives associativity, commutativity,
idempotence and the empty identity. It gives no rule for a list,
winner or query. The library proves `bestUnion` by induction.

## Affine use

[The two sorts](../src/cube/affine.c) are `Type n` and `Aff n`.
An ordinary type parameter cannot be specialized to a ticket.
`Ticket t` is affine. A dependent pair or sum with an affine field
is affine. `Result X` is a sum with a failure arm. The abstract
`Act X` keeps the sort of `X`. A reusable function may take an
affine argument but cannot close over one. `Once A B` can capture
one and can itself be used at most once. Use `split` to open a
dependent pair once and pass both fields to its continuation.

In a sequence, record the live affine names used so far. A second
use fails. Start each alternative after the scrutinee with the same
set and keep their union afterward. Dropping is legal. Top-level proof
definitions are reusable and cannot have affine types. Specification
observations such as `useId` and `ticketData` have zero use. Reusable
functions, lines (`line`, `refl` and `ap`), tubes, Kan families, `Glue`
and `ua` cannot capture live affine variables. An affine family (or a
function, pair, path or Glue family involving an affine sort) admits
coercion without sides. Transport consumes its argument once.

[The D8 family test](../test/cube/ticket.lang) transports from
`Ticket u` to `Ticket t` along a path from `u` to `t`. One product
path checks that the use identity and payload are unchanged.
`require g w` checks the guard index, preserves the use identity and
adds a pin to the list of conditions.

## Authority forms

The [kernel](../src/cube/authority.c) uses the structural types of
the S5 history and ledger. It takes the replay and observation
functions as checked terms. No definition gets special treatment
because of its name. The [simulator](AUTHORITY.md) uses `replay`
and `isLive` as indices of `Issuer`. Books for different procedures
have different types unless the indices agree by conversion.

| Form | Arguments | Check or result |
|---|---|---|
| `TicketBook?` | replay, liveness | Affine book type |
| `startBook?` | book type, ordinary small result type, reusable function | Apply the function to a fresh book |
| `checkedTicket?` | book, target, history, route path, live path | Next book and ticket in one affine pair |
| `spendTicket?` | book, ticket | Prepend the use ID to the spent list |
| `pinGuard?` | replay, run report, target, history, pin, path | Check the reported run for the pin |
| `pinOf?` | guard | Run or run and prompt |
| `useIndex?` | use ID | List of unit marks |
| `nextUse?` | book | Next use ID |
| `spentUses?` | book | Spent use IDs |
| `issueCut?` | ticket | Original log and ledger |
| `issuedAt?` | ticket | Route path at issue, transported with the target |
| `ticketPins?` | ticket | All required pins |

The last five forms observe affine data at quantity zero. The
constructor of a book, ticket or nonce has no source spelling.
Each issue advances the book even if the ticket is later dropped.
The gate and the literal check are written in usher-lang. No form
performs an enqueue.

## Why the rules are stable

For an admissible substitution, pulling back a typing or equality
derivation gives the corresponding derivation over the new context.
Here admissibility includes the Q1 condition at path uses and
disjoint live uses for affine arguments on each execution path.
The argument is by induction on the derivation.

1. Map each variable to its whole image once. Constants are fixed.
   Both coordinates of meet, join and swap commute with this map by
   their defining equations. Polynomial substitution composes since
   it agrees on generators and distributes through both operations.
   A first-only expression substituted into first-only positions
   remains first-only. Absorption preserves the polynomial.
2. Endpoint pullback commutes with meet and join by the four face
   rules. Opposite endpoint assignments pull back to disjoint faces.
   Thus each consistent clause of a pulled-back face factors through
   a clause of the original face. Apply the induction hypothesis to
   its restricted judgment. This proves preservation of agreement
   on a face and on every overlap.
3. A binder extends the map by a fresh variable at the substituted
   domain. Rename before descent if a name could be captured. A free
   variable retains its identity with its type restricted. Extending
   then instantiating the binder agrees with substituting the body
   and then the argument. This proves the application, projection,
   line, endpoint and mapping cases. Conversion compares binders up
   to renaming and uses the function, pair, path and unit eta rules.
4. A box pulls back its family, base, sides and two positions. The
   bound direction is fresh. The previous steps preserve compatibility.
   On a newly full side every choice agrees by the overlap check.
   At the source the base check gives the same result. Empty sides
   contribute nothing. A constant family or side stays constant.
   The structural rules above use only projections, applications,
   fresh binders and smaller boxes. Their boundary computations agree
   with the pulled-back base and sides, pointwise for functions and
   paths and componentwise for pairs. Thus a filler at any position
   pulls back to the filler at the substituted position.
5. Glue pulls back its base everywhere and its equivalence and point
   on the pulled-back face. The introduction equation makes ungluing
   agree with the forward map wherever that face becomes total.
   On an empty face only the base remains. The identity rule checks
   both maps on their extent. The transport computations
   use the same maps, projections and base box. The truncation path
   and recursor commute by the two computation equations above.
6. An affine variable occurs at most once on each live branch.
   Substitution replaces its use by the uses of the argument on that
   branch. Reusable closures have no such captures. Erased occurrences
   contribute none. Disjointness gives the same bound after substitution.

## Sharing during checking

When checking a lambda against a function type, the
[elaborator](../src/cube/kernel.c) introduces a fresh variable at
the domain. It checks any annotation and the body at the instantiated
codomain. It checks captures before keeping the supplied function
type. With no expected type, it still infers the function type from
the annotated domain and body.

[Conversion](../src/cube/term.c) compares both binder bodies.
When the two binders use the same variable node, its domain and
identity already agree. Otherwise the checker compares domains
and substitutes a common fresh variable. Matching names do not
give this shortcut.

Substitution tracks up to 32 free variable identities exactly,
including occurrences in types. When the exact set is unavailable,
the conservative bit filter can cause extra work. It cannot justify
skipping a possible use. The [boundary examples](../test/calls/wide.lang)
exercise both sides of this cutoff.

Two tables share completed work within one declaration. A conversion
hit needs the same two nodes, eta mode and face assumption. A single
substitution hit needs the same term, binder, argument and assumption.
The latter holds only whole substitutions. Inner simultaneous maps
still use their own generations. Each table has 2048 slots. Allocation
numbers select the slot. Full identities decide a hit, so a collision
only discards work. Only successful results enter the tables. Hits
charge a step. Name lookup and affine use checks still run at every
source occurrence.

## Limits

The implementation checks a bounded fragment of these judgments.
It accepts source levels 0 through 2, with a further internal level.
It allows 32 independent dimensions per comparison, 128 minimal
clauses, 32 arguments per application, 32 supplied sides and 64
live affine binders. It limits nesting to 256 and charges separate
budgets for proof steps and interval normalization. Exceeding a
budget is a refusal. Substitution can make a term larger.

An open box over an unknown family can remain a typed composition.
This also applies to a Glue move with unresolved faces outside the
rules above and to a sum with unknown sides. Recheck after restriction.
There is no general reduction of every closed higher term to a
constructor or claim of a machine-checked metatheory. Proof terms
stay outside the executable fragment.
