# Finite observations

[The checked library](../formers/cells.lang) gives two ways to build a
class type. Both require the evidence in [SPEC section 3](../SPEC.md#3-admission-of-type-formers).
The [client](../test/cells/use.lang) passes each package to a function.
The result type depends on the package.

## Try the report example

Use a fresh store. Each command opens it again.

```text
make build
build/langc check formers/cells.lang
build/langc --db build/cells.db add formers/cells.lang
build/langc --db build/cells.db add test/cells/use.lang
build/langc --db build/cells.db query refs d7
build/langc --db build/cells.db eval d7
```

The check prints `ok`. The client uses the stored definitions.
The query lists transparent proof dependencies, including `reportsFor`.
The last command must fail with `REFUSE_ERASURE`. The [kernel](KERNEL.md)
checks the constructions and computes with them inside proofs. They
have no executable entry, IR or Wasm export.

Here is a use of the class type in the client.

```text
def classifyD7 : Proof (Reports tags -> CellType d7) := classifyCell d7
```

The package fixes the type on each side. For this package
`CellType d7` computes to `Verdict`. The class of a positive report
followed by a negative report is `conflict`. Their two records remain
in the input.

## Unary cells and the dual

A signature gives a small type M of labels, a neutral label e and a
product. Each cell has one continuation. A neutral cell disappears.
Nesting cells x and y has the effect of one cell with label x*y.
`Monoid` checks the two units and associativity. Lists under
concatenation give free words. A monoid of labels can already identify
words under the stated equations.

| Operation | Writer | Dual |
|---|---|---|
| Carrier at A | `Writer M A = M x A` | `Trace M A = M -> A` |
| Unit or counit | `give a = (e,a)` | `extractCell v = v e` |
| Cell | `putCell x (u,a) = (x*u,a)` | `shiftCell x v y = v (x*y)` |
| Bind or extend | If `f a = (v,b)`, then `thenCell (u,a) f = (u*v,b)`. | `extendCell v f x = f (shiftCell x v)` |

`cellLaws` and `dualLaws` quantify over arbitrary small result types,
inputs and continuations. Each checks both unit laws, associativity,
the neutral cell, composition of cells and compatibility with bind or
extend. In the dual, shifting by x and then y reads the prefix x*y.

`CellPackage` and `DualPackage` carry the signature, result type,
observer index, answer type and observer family. The signature fixes
the operations above. The package also carries the monoid laws, the
appropriate cell laws and the quotient for those very operations.
`CellType` and `DualType` select the certified class type.
`classifyCell` and `classifyTrace` use the corresponding class map.
`advanceCell` and `advanceTrace` act on a class without the original
input. In `cellReadout` and `traceReadout`, the first projection reads
the class. The second proves agreement with the original observation.
The client's `afterUpdate` reads both results after an update.

## What a quotient must prove

Fix the input X, the contexts C, the observers I and the answer type O.
The writer permits every prefix and suffix of labels around the word,
leaving the result alone. The dual permits every shift. These sets of
contexts contain the identity and are closed under composition.

`Quotient` packages Q, a natural bound n, a map q from X to Q and
`EvidenceFor`. Its fields have the following obligations.

| Field | Required evidence |
|---|---|
| `Coding Q (Fin n)` | Encode and decode with both round trips. Every slot is used. |
| `Reaches` | Give a representative of every class and check its image. |
| `Updates` | Give a class update for every context c. Check `q (act c x) = step c (q x)`. |
| `Readout` | Give a reader for every i. Check `see i x = read i (q x)`. |
| `Preserves` | Equal classes stay equal under each allowed update. |
| `Exact` | Class equality implies agreement of every observer in every context, and conversely. |

`preserveClasses` maps the input equality through the class update.
It moves both ends back along the update equations. `exactClasses`
uses the same argument with the read equations after the update.
The reverse implication, `Separates`, needs evidence for the particular
observers. `certify` requires it when building the package.

The dual example `signalPackage` uses the four functions on a bit as
labels. A signal takes such a function and returns a bit. The two
observers sample it at the two constant functions. Its class is the
function from a constant's bit to the answer there. Shifting by g
changes an observation at b to one at g(b). Every class f is reached
by the signal taking h to f(h(false)). The unshifted observations
recover f pointwise. `firstSample` and `secondSample` agree in every
permitted context but differ at the identity function. The client
rules out both keeping the whole signal and keeping only the first bit.

## Two-sided contexts

`Tw M` is the product of M and its opposite. Write (a,b) for a prefix
and suffix. The unit is (e,e). The order on the right follows by
applying the inner context first.

```text
(a,b) * (c,d) = (a*c,d*b)
(a,b) . x     = (a*x)*b
(a,b) . ((c,d) . x) = a*(c*x*d)*b
```

`twMonoid` and `twAction` check unit and composition by reassociation.
For finite M, `twCodes` gives a pair of bounded codes with both
inverses. `twist` packages this evidence. The two constant bit
functions do not commute under composition. The tests check both
orders and a suffix that distinguishes functions agreeing at false.

`TwoSided` requires equality of a given observer on a*x*b and a*y*b
for every a and b. `cancelContext` takes the unit context.
`underContext` uses composition to preserve this relation under a
further context. This construction changes no dimension rule in
[Q1](KERNEL.md#dimensions).

## Four report classes

Fix one proposition and compatible revisions in a scope p. The family
S p v describes the retained sources for verdict v in that scope.
`reportsFor` requires a witness for each v. All four reports must
be allowed. Use the same family for the input and both surrounding
words. The caller must establish scope and freshness before pooling.

| Verdict | Support | Counterevidence | Code |
|---|---:|---:|---:|
| unknown | 0 | 0 | 0 |
| yes | 1 | 0 | 1 |
| no | 0 | 1 | 2 |
| conflict | 1 | 1 | 3 |

* A report pairs v with its source. A writer holds a list of these
  pairs and a unit result. The empty word gives `unknown`. Append uses
  bind. `appendClass` proves that it pools by disjunction on both bits.
* `reportReach` reaches each pair in one step. `verdictCodes` checks the
  enumeration both ways. `fourDistinct` rules out all six mergers.
  A differing bit would give a path from false to true. Transport
  would then produce a code with bound zero.
* `foldCat` uses induction on the first list. The empty case uses the
  unit. The step uses the induction hypothesis and associativity of
  `pool`. This covers every finite length. `reportCells` checks both
  prefixing and binding into another report word.
* `reportUpdates` applies that law twice. Fold the prefix and suffix,
  then act on the two bits. `foldTw` checks composition of these
  contexts. `reportStable` gives stability on both sides.
* The only observer reads both bits. Its class reader is the identity.
  Equal folds therefore agree in every allowed context. The empty
  context already separates different folds. `reportExact` checks
  both directions. `finiteAgreement` proves that the same relation
  holds using the 16 contexts of `Tw Verdict`.

The original evidence stays in the word. The client proves that even
the first source tag cannot in general be read from the two bits.
Keep the originals for questions about content, time or pixels.

## Limits

These packages cover unary monoid cells and their stated observers.
They give no general finite representation of arbitrary histories,
functions, queries, interactions or tickets. An arbitrary continuation
or a new observer needs its own preservation or factorization argument.
The [base ceiling](PLAN.md#3-minimum-base-types-and-operations-r4) still
applies. Proof structure grants no extra run-time constructors.
[Entry safety](SAFETY.md) remains in force. See [validation](VALIDATION.md)
for the negative cases, replay checks and resource limits.
