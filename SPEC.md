# usher-lang specification

A search can suggest a pane. Typing requires a fresh ticket and a gate
that holds at delivery.
A program can read a question in that pane, leave an answer as a draft,
then inspect the draft before a separate decision to send it.

This is the S1 contract of 2026-12-15 with the S2 ruling on Q1.
[Status](docs/STATUS.md) says
what runs. The [plan](docs/PLAN.md) numbers requirements R1 to R9 and
decisions Q1 to Q14. D1 to D9 refer to sections of
[Finding the right terminal](design/DESIGN.md). The frozen S0 preface
of `design/DESIGN.md` still refers to the S0 template's sections 5, 6
and 9; in this S1 specification, design meanings span sections 4
through 7 and open items appear in each affected section and section
10. Equations below give meanings. They do not claim that the kit can
check the terms.

## 1. Programs and safety

TinyCC builds the compiler (R2). A source file supplies definitions
of the form `def name : type := term`. An executable definition may
use `def name := term` when the checker can infer its type. Kernel
proofs require an explicit `Proof` type. Text is input to a checked
transaction. A program selects an entry and its resolved dependencies.
The compiler owns code generation. Only the data and operations justified
below are in scope. The kit catalogue grants no extra forms.

Refuse an axiom, a free or duplicate name, a shadowed core name, an
unchecked data declaration, a missing proof or a type mismatch. Check
universe levels and all indices. Refuse general recursion. Every loop
needs a structural bound or a checked decreasing measure. Every match
must cover its input. Check provider bodies by the same rules (Q3, Q4).

R1 applies to every admitted input. Prove arithmetic, indexing,
allocation, stack, step and output bounds before lowering. A total
decoder handles each possible external response, including malformed
or oversized data. Prove a divisor positive when required. Use checked
wide operations or reject the program if a bound cannot be met. Refuse
lowering unless every path is safe on the selected target. A compiler
resource refusal leaves the old definitions intact.

Local computation must terminate. An external call may never reply.
D6 describes **completed** interactions. It makes no liveness promise.
A failure, refusal or uncertain delivery is a value. A possible write
followed by a timeout cannot be classified as a known refusal. The
S0 arithmetic kit accepted an overflowing addition. Its trap violated
R1 even when the evaluator and Wasm agreed. See [entry safety](docs/SAFETY.md)
for the S2 admission rules and the checked alternative.

## 2. Equality and the proof kernel

D1 uses universes with levels, dependent functions and pairs, products,
sums, unit and ordinary sets. R3 requires univalence. D4 uses mere propositions
(`hProp`). D6 uses local propositional truncation and propositional
extensionality. The checker needs these forms to state laws. This gives
no general license to construct new user type formers. To support Q8's
static affine `Ticket` discipline without contradicting an unrestricted
cubical kernel, S2 must also include a quantitative or graded typing
discipline (0 for erased type and specification occurrences, 1 for
affine runtime values, unrestricted for duplicable values) or an
explicit affine/unrestricted universe split. Polymorphic `Sigma`,
`Result`, `Act`, closures, `require` and `transport` must preserve
multiplicity so unrestricted polymorphism or repeated closure calls
cannot duplicate a ticket.

For every dimension Q1 selects a twisted pair of Dedekind elements.
The second coordinate has the opposite order. Use the bounded
distributive lattice operations of D1 on the coordinates.

```text
zero              = (0, 1)       one              = (1, 0)
swap(p,n)         = (n,p)
meet((p,n),(q,m)) = (p meet q, n join m)
join((p,n),(q,m)) = (p join q, n meet m)
```

Substitute both coordinates at once, including under mixed substitutions.
A design path reads the first coordinate. Its endpoints are the two
pairs above. Swapping twice restores the pair. There is no swap
complement law (`meet(x, swap(x))` need not equal `zero`). Swap is not
a primitive reversal on a projected equality coordinate. A change of
focus is an event (D2).

**Q1 follow-up ruling (2026-12-15).** Keep twisted pairs everywhere.
Permit only first-coordinate-preserving substitutions in path positions,
including under binders. Keep swap on pairs and reject unsafe mixed
substitutions. Two facts explain the restriction.

1. **Closed carrier.** The unrestricted product `D x D^op` with
   independent coordinates has four 0-variable closed points: `(0, 1)`,
   `(1, 0)`, `(0, 0)` and `(1, 1)`. The extra points `(0, 0)` and
   `(1, 1)` are lattice complements of each other
   (`meet((0,0),(1,1)) = zero`, `join((0,0),(1,1)) = one`) and lie on
   neither boundary face `i = zero` nor `i = one`, breaking 1-interval
   endpoint completeness and canonicity. S2 must not take unrestricted
   `D x D^op` as the kernel 1-interval carrier. Under Q1's signature,
   restrict the interval term algebra to the subalgebra generated by
   `{zero, one}` and dimension variables under `meet`, `join` and
   `swap`, so the 0-variable closed carrier is strictly
   `{zero, one}`.
2. **Substitution stability of first-coordinate paths.** First-coordinate
   invariance (`p(x, y) = p_bar(x)`) is provably not closed under
   unrestricted `swap` or mixed substitution. For any non-constant path
   `p : Path A a b` (`a != b`), substituting `[i := swap(j)]` gives
   `q(j) = p(swap(j)) = p_bar(j_2)`, so `q(m, 0) = a != b = q(m, 1)`
   despite identical first coordinates; likewise `[k := swap(i)]` on
   `p(meet i k)` evaluates to `p_bar(i_1 meet i_2)`, yielding `a` at
   `(1, 0)` and `b != a` at `(1, 1)`. Conversely, dropping
   first-coordinate invariance makes `swap` a primitive De Morgan
   dimension reversal on paths, conflicting with D1's no-reversal rule.
   In a path position the first polynomial of the replacement may
   depend only on first coordinates. Test this after lattice reduction.
   For example, `swap (swap j)` passes and `meet i (swap j)` fails
   for fresh `i,j`. Outside path positions the whole pair remains
   available. See [the kernel rules](docs/KERNEL.md) for the face
   calculus, equality and stability argument.

D1 requires computational path abstraction and application. A dependent
`PathP A a b` computes to `a` at zero and `b` at one. A constant
family gives `Path`. The constant path is `refl`. Mapping a function
over a path gives `ap`. D7 uses meet in `prefix`. D8 uses dependent
transport. D6 truncates intermediate witnesses. The worked terms use
no join, reversal or Glue term.

**R3 also requires Glue.** S2 must give face and substitution rules,
compatible partial elements, uniform Kan composition and filling,
transport and its computation rules, and Glue with ungluing, computation
and univalence. Prove stability under the chosen substitution calculus.
Check truncation elimination and coherence. A finite test of the
connections or of a particular family cannot discharge these
obligations. Do not silently switch dimension sorts or drop Q1
constraints without an explicit owner ruling.

## 3. Admission of type formers

The [minimum table](docs/PLAN.md#3-minimum-base-types-and-operations-r4)
is a ceiling for base types and data primitives as superseded by Q2 and
Q6 (R4, Q2, Q6). Q2 admits text, naturals and lists as base data (D2, D3,
D6); Q6 replaces that table's provisional `norm`, `cosine` and `quantize`
operations with exact integer `similarity` and checked multiword integer
arithmetic. Sections 4 through 7 below enumerate the required D2 to D6
core domain interface operations (`survey`, `resolve`, `visit`, `read`,
`askImage`, `askText`, `encodeQuery`, `encodeDoc`, `reveal`, `focus`,
`current`) and abstract or indexed types (`Binding`, `Control`, `Plan`,
`Request`, `Coverage`, `Receipt`, `Reason`). A concrete entry must bound
the representation of base data. No finite observer recovers arbitrary
text. A design record or family below names a required meaning. Each
user type former still needs an R3 derivation.

Pass a finite observational quotient of a cell monad or its dual as a
first-class value. Supply the cell signature, carrier, operations,
equations, permitted observers and contexts. Check the unit and bind
laws or their duals. Give a finite bound, codes
for reachable classes and a class map. Prove that it identifies exactly
the inputs indistinguishable in those contexts. Show that every allowed
update respects it and every observer factors through it. Package these
proofs with the value. A finite set of tags alone is insufficient.

For a finite monoid `M`, use `Tw M = M x M^op` for observations on
both sides. Its unit is `(1,1)`. Multiplication and action are

```text
(a,b) * (c,d) = (a*c,d*b)
(a,b) . x     = a*x*b
x ~ y         iff o(a*x*b) = o(a*y*b) for all a,b in M
```

The right factors compose in reverse order. Associativity gives the
action law. The unit context recovers the original observation. Check
each observer separately. This twist concerns monoid contexts. Section
2 concerns dimensions.

| Candidate | What remains to be checked |
|---|---|
| Histories and behaviours (D2) | Give event cells, legal prefixes of the free history monad and a finite observer. Arbitrary histories and functions on them have no such bound here. |
| Evidence and queries (D3, D4) | Construct the dual for bounded responses. Prove closure under pairing and maps for the chosen observers. A finite catalog for one run cannot bound every query. |
| Interactions (D6) | Derive the cell operations and quotient for legal extensions and results. The sequencing equations alone give no finite image. |
| Indexed data (D3 to D6) | Derive each exposed family, sum or collection constructor beyond the allowed base. Preserve bindings, roles, indices and affine use. A product used inside a proof supplies no such derivation. |
| Reports (D7) | Section 5 gives the four-class argument. Check the cell presentation and its factorization in the kernel. |
| Best score (D5) | The optional maximum suffices for union and observing the maximum at one fixed query. Deletion and explaining winners need more data. The R3 package remains open. |
| Tickets (D6) | Show any proposed finite summary preserves issuance, identity, epoch, guards and shared use across intervening events. No such summary is assumed. |

## 4. Identity, history and acquisition

### Time and identity (D2)

* `Target = Provider x EndpointId x Incarnation`. Compare identifiers
  by decidable equality (D1). Reuse of an endpoint needs a fresh
  incarnation. Retire a target if continuity is lost. A title, location
  or score cannot establish identity.
* `Place` records application, window, tab and pane. A `Surface` has
  a place, selected bit, viewport, title and optional run. `State`
  holds a finite live map, route and epoch. A route is `none`,
  `other control`, `single t` or `many targets`. Only `single t`
  suffices. Every route change advances the epoch, even on a round trip.
* `Hist` is the set (`hSet`) of finite legal event prefixes. `end h`
  returns the final state. `Live h t` means membership in its live map (D4).
  A behaviour `B A` maps a history to an answer. `terminal t` looks
  up the optional surface. `focused` reads the route. `mapB` maps the
  answer. `pairB` pairs answers at the same history.

### Acquisition (D1, D3, D6)

Compare identifiers within their kinds. D2 uses providers, endpoints,
incarnations, places, runs and epochs. D3 adds scenes and samples.
D5 records model and revision. D6 distinguishes prompt IDs, request
IDs and ticket nonces. Equal display text cannot establish any of these.

`Option A` is unit plus A. `Result A` is failure or success with A.
The seven failures are `gone`, `denied`, `unsupported`, `hidden`,
`unbound`, `changed` and `timeout`. Preserve missing fields separately
from empty ones.

| D3 data | Meaning |
|---|---|
| `Source`, `Payload s` | `ax` carries an opaque AX tree, optional text and optional text range. `shot` carries positive width and height with RGBA pixels indexed by `Fin width x Fin height`. |
| `Scope`, `Stamp` | Tab label, viewport at a scroll position, text range, rectangular region or whole window. Record acquisition interval and any known revision. |
| `Sample t s`, `SomeSample t` | Sample ID, stamp, scope, binding to this incarnation and source payload. Package a sample with its source. A window crop needs the pane rectangle and transform. |
| `Hint`, `Inventory` | Scene ID, rectangle and preview. Inventory holds a finite target set, list of hints, coverage and stamp. |
| `Plan`, `Request` | Allowed apps, windows and channels. A request gives region and freshness. |
| `Claim t A` | Answer, nonempty supporting samples, list of range or rectangle anchors and method. |

`survey plan` returns an inventory with explicit gaps in coverage.
`resolve hint` checks the scene without moving focus. `visit hint`
may select a tab. Both return a target or a failure. Reject stale or
ambiguous bindings. Read the resolved target again.

`read t s request` returns a sample of that target and source acquired
during the call. Check scope and freshness. `readAX` selects AX and
`snapshot` selects pixels. A hidden viewport can fail as `hidden`.
Survey and read request no focus or input action. External changes may
occur. Two reads can span a redraw. Keep both stamps and inspect again
on disagreement.

`askImage` takes a vision model, a typed question and a shot.
`askText` takes a text model, a question and an AX sample. Each returns
a claim for that target or a failure. All operations in this subsection
that interact with a provider return their result inside `Act`.

## 5. Questions and observers

### A frozen catalog (D4)

An `Intent` maps a history and target to a proposition. `Wanted I h`
pairs a live target with a proof of the intent. A `Query A` instead
maps a target and its evidence to A. Equal evidence at that target
gives equal pure answers by `ap`, even if the intent differs.

`Evidence t` holds finite sets of samples, claims with answer types
from a fixed schema, embedded chunks and gaps. Key observations by ID.
`gather plan` surveys, reads and makes allowed calls in `Act`. It
returns a failure or an inventory and a `Catalog`. Record failed
requests as gaps at their keys. Freeze the inventory
target set D and a function E giving evidence for each key in D.
`Rows A` pairs a domain with a value of type A at each key.

`pureQ` is constant. `mapQ` maps an answer. Query pairing feeds both
queries the same target and evidence. `locate` evaluates at every key,
including keys with no usable evidence. `zipByKey` requires a shared
domain and pairs answers pointwise. For one fixed catalog c,

```text
locatePair p q c :
  Path (Rows (A x B))
    (locate (pairQ p q) c)
    (zipByKey (locate p c) (locate q c))
```

Both sides unfold to D with the same pair at each key. This gives a
constant path. Two live searches or prior removal of rows would lose
the premise.

### Evidence about one condition (D4, D7)

A verdict carries independent support and counterevidence bits.
`unknown = 00`, `yes = 10`, `no = 01` and `conflict = 11`.
For bits a,b,c,d use Boolean conjunction and disjunction.

```text
neg (a,b)          = (b,a)
both (a,b) (c,d)   = (a and c, b or d)
either (a,b) (c,d) = (a or c, b and d)
pool (a,b) (c,d)   = (a or c, b or d)
```

Combine conditions with `both` or `either`. Pool reports only about one
fixed proposition at compatible revisions. Filter for scope and freshness
first. The queries `inRepo`, `runningHarness`, `hasQuestion`, `showsDiff`
and `mentions` use recorded evidence. For example, combine
`inRepo "orchard"` and `hasQuestion` with `both`. Pair that required
verdict with `about u` before applying `locate` for the search.
A missing line need not refute the condition. Require uncontested
positive evidence for every mandatory condition. Preserve the sources,
conflicts, unknowns and coverage gaps.

For the report quotient, start at `unknown`. Allow all four reports.
Append by `pool` and observe only the two bits. Equal folds stay equal
under every common suffix by associativity, and under a common prefix
as well. The empty context distinguishes different folds. Every pair
is reachable in one step. Thus exactly four classes suffice. Update
uses bitwise disjunction on classes. Observation reads the class.
A query for the question, time or pixels must use the retained originals.

### Exchange (D7)

Fix target, revision, region, normalization and any model answers.
`fromAX` and `fromShot` project the corresponding samples to optional
facts F. If both succeed and `p : Path F a b`, a consumer `q : F -> A`
can use `exchange q p = ap q p`. The dependent square is

```text
prefix q p i j = q (p (meet i j))
i=0    refl (q a)       i=1    exchange q p
j=0    q a              j=1    q (p i)
```

Here the path uses the first coordinate of the meet. Agreement on
prompt kind alone gives no equality of highlighted labels, source
payloads or truth about the world.

## 6. Embeddings and choice (D5)

A `Space` fixes model ID, revision, dimension, query and document
recipes, pooling and normalization. A `Role` is query or document.
`V s r` has private construction. `coords` yields a validated vector.
A `Chunk t` keeps text, source sample, range or rectangle and method.
An `EmbeddedChunk t` pairs it with a space and a document vector.
`encodeQuery` takes a space and text. `encodeDoc` takes a space and a
chunk. Each is an interaction returning a result indexed by space and
role. Record the recipes, scoring rule and provenance.

### Exact comparison for a rounded score (Q6)

Accept 1 to 4096 coordinates. Each is a signed 16-bit integer divided
by 32768. Reject wrong lengths, out-of-range encodings and zero norm.
Only compare a query and a document from the same space. Use the raw
integers for dot product P and sums of squares U and V. The common
scale cancels. Each product has magnitude at most 2^30. Thus
`abs(P), U, V <= 2^42` and `0 < U*V <= 2^84`.

`similarity` quantizes `cosine = P / sqrt(U*V)`. Scale by 10000 and
round once to nearest, with ties to even. One exact algorithm follows.

1. Set A to `10000 * abs(P)` and B to `U*V`. Find the greatest integer
   k in 0 to 10000 such that `k^2 * B <= A^2`.
2. If k is below 10000, compare `4*A^2` to `(2*k+1)^2 * B`. Increment
   k on greater, or on equality with odd k.
3. Restore the sign of P. Zero has one result. The dot product bound
   `P^2 <= U*V` puts the score in -10000 to 10000.

Both sides of the midpoint test are below 2^113. Widen before
multiplication. Checked multiword integers suffice without a native
128-bit type. No rounded norm or floating-point approximation may change
a tie. A score gives no probability or input authority.

### Ranking (D4, D5)

For one fixed encoded query u, `docs` selects compatible document
vectors and their references. `about u` observes their best score.
`best u X` returns `none` for an empty collection. It returns the
maximum otherwise. `max?` has identity `none`, distinct from zero and
every negative score. By the least upper bound property,

```text
bestUnion u X Y :
  Path (Option Score) (best u (union X Y)) (max? (best u X) (best u Y))
```

Keep every maximizing reference. Recheck remaining chunks after
removing a stale winner. `rank` takes rows of verdict and optional
score. Group supported targets by descending score within a space.
Keep ties together and unscored targets separate. Keep ranks from
different spaces separate. Without embeddings pair the required query
with `pureQ none`. `choose xs` requires membership in that frozen
shortlist. The result is a target, independent of later searches.

## 7. Completed interactions (D6)

`Act A` relates a starting history, an actual result and a legal
extended history. It permits external events during a call. Write
`trunc` for local propositional truncation.

```text
Act A            = Hist -> A -> Hist -> hProp
(return a) h x k = Path (A x Hist) (a,h) (x,k)
(p >>= f) h y k  = trunc (Sigma x m. (p h x m) * (f x m y k))
```

Here `*` pairs the two witnesses. Keep the result and trace.
Hide only the choice of intermediate result and cut. In a univalent
kernel, `Path (A x Hist) (a, h) (x, k)` lands in `hProp` only when
`A x Hist` is an `hSet` (for example, `A = Type 0` yields non-propositional
paths by univalence). S6 must therefore either restrict `Act A` to sets
(`isSet A` alongside `isSet Hist`) or define
`(return a) h x k = trunc (Path (A x Hist) (a, h) (x, k))`. Under
either presentation, left and right unit follow by eliminating the
pair equality (and truncation if present) into `hProp`, and
associativity regroups witnesses at two cuts. Eliminate truncations
into propositions in both directions. Use propositional extensionality
for equality of those propositions. The kernel must check the laws.

### Providers and models (Q3, Q9, D3, D5, D6, D9)

Write provider code in usher-lang (Q3). The target imports or links
only the external host operations that checked provider code needs.
Include the provider definitions in the checked program. A host must
supply truthful bindings and an atomic delivery primitive to offer
strict delivery. If it lacks the primitive, refuse as unsupported. No
program can make two independent host calls indivisible.

Per Q3, the written scope boundaries for the two candidate providers
are:

* **Simulated provider scope.** In-language provider definitions
  modeling observable histories, finite live maps, routes, epochs,
  samples, coverage gaps, model-call budget accounting, D3/D6 failure
  and outcome laws, atomic gate-and-enqueue over simulated state and
  intervening events (including the five D8 events). A simulator
  exercises the language laws and makes no claim about host OS
  atomicity.
* **Optional macOS binding scope (D9).** Candidate external host
  operations for desktop observation (Accessibility trees, window or
  ScreenCaptureKit captures and terminal session metadata) and input
  routing. Strict delivery (`deliver`, `type`, `submit`) is in scope
  only if a host supplies an atomic gate-and-enqueue primitive;
  otherwise strict delivery must refuse as `unsupported`, keeping
  observation-only and draft-only modes separate. D9 offers candidates
  and carries no guarantee of atomicity.

A simulated provider first in S5 and a later, optional macOS binding
are proposals only. Simulator order, and the location, timing and
whether to build a macOS binding at all, remain open.

Treat terminal data as untrusted. Scope captures to the pane. Exclude
sensitive regions before inference. Require a permitted destination.
Apply the source access and retention policy to derived data and traces.
Record model requests and replies as private evidence. Keep inference
outside the proof. Replaying a ranking uses these records.

Programs declare finite call and byte budgets. Check remaining calls
and bytes before dispatch. Reserve room for the request and a bounded
reply. Check reply size before decoding. Exhaustion returns a typed
failure without dispatching another call. Which D3 failure represents
budget exhaustion is open. Do not add an eighth failure by default.

### Authority and delivery (Q7, Q8, D6)

`reveal t` returns a result of unit and may move focus. `focus t`
requests and verifies a single route to t. `current` observes the route
without moving it. Success gives a private `Ticket t`, paired with its
target for `current`. Both fail without a unique terminal recipient.

A ticket contains the issuing cut, proof of `At` there, route epoch,
fresh nonce and guards. A `Guard t` pins a run or prompt established
by the provider. `require` conjoins a guard and preserves the nonce.
A ticket is affine (quantity 1 under section 2's graded or stratified
discipline). Allow dropping. Forbid copying or reuse along any runtime
path, including through polymorphic functions, closures, branches or
transport. Move quantity-1 authority through `require` and `transport`.
Consume it on every delivery attempt, including refusal and uncertainty.
All aliases share the same use. Specification predicates such as
`Gate w h` and the delivery postconditions below reference `w` at
quantity 0 (erased specification use), so referencing `w` multiple
times in `Gate` or in a postcondition alongside a single runtime
`deliver w input` call remains well-typed.

```text
At t h   = Path Route (end h).route (single t)
Gate w h = At t h AND (end h).epoch = epochOf w
           AND Live h t AND Unspent h w AND GuardHolds w h
```

`Literal` pairs text with a `PrintableSingleLine` check. Accept exactly
characters U+0020 through U+007E, including space. Validate literals
statically and decode external values totally. Reject controls, escape sequences,
line breaks and malformed encodings. This policy applies to literal
input. Observed text may contain other characters.

`deliver` takes a ticket and an `Input`. `type w x` delivers
`insert x` without a submit key. `submit w` delivers `enter`. A
single atomic decision checks the current gate and enqueues to the sole
recipient. Check shared use and spend it as part of that decision.
Earlier model opinions cannot discharge a guard.

For a fresh request ID n, count only its writes in the extension from
h to k. The request ID identifies the attempt. The ticket nonce tracks
shared use. Keep unrelated user activity in the history. For every outcome
of `Act (Outcome t)`, enforce the following.

| Result | Writes attributable to n | Required evidence |
|---|---|---|
| `queued receipt` | Exactly `[(t,input)]` | Receipt identifies that event. The gate held at the cut immediately before it. |
| `refused reason` | Exactly `[]` | No part of this input was written. |
| `uncertain n` | Either `[]` or exactly `[(t,input)]` | In the second case the gate held immediately before that unique event. The caller cannot tell which case occurred. |

No branch permits a prefix, another recipient or a second write.
Never replay an uncertain request blindly. Queueing implies neither
echo nor acceptance. Inspect the pane again and get a fresh ticket for
the same target before a separate submit. Concatenate text in a pure
draft. Two deliveries need not equal one concatenated delivery.

### Worked obligation (D8)

In the example, A scores 9600 but fails a condition. B scores 8900
and is the sole supported match within coverage. C is unknown and
unscored. Inspect B again. A highlighted menu and a free-text composer
require different actions. Leave the typed answer for review.

`typeThere t x` uses `current`. Failure gives a refusal. For a returned
`(u,w)`, compare u with t by decidable equality. On inequality refuse
`wrongTarget`. On equality p, transport w along `i -> Ticket (p i)`.
Preserve the issuing state, nonce and guards. Then call `type`, which
must still check the gate. Never repeat the search to decide identity.

Refuse a ticket after focus leaves and returns. Retire an old incarnation
when a pane is replaced. Reject a search field or broadcast route.
After a harness exits, a run guard fails even if the pane survives.
A lost enqueue reply calls for uncertainty and inspection.

## 8. Checked storage (R7, R8, Q10, Q11)

Store typed, resolved, checked **usher-lang** definitions in SQLite.
Q11 confirms there is no TypeScript storage or parser requirement.
Export a consistent, portable, single-file snapshot.
A live database can have side files. Copying the main file alone while
committed pages remain in a write-ahead log can omit them. Complete a
consistent snapshot, close it and verify it on its own before release.

Use SHA-256 on a canonical encoding of the resolved syntax tree and
its resolved types. Replace references by target hashes. Include inferred
types. Use separate domain tags and unambiguous field boundaries.
The [version 1 encoding](docs/STORAGE.md#definition-encoding-version-1)
fixes the binder representation and order. Compare content on a hash hit.
Never overwrite a different definition at an existing hash.

Namespace names are metadata. Rename by changing one mapping with
constant work in the number of callers. Keep dependency edges, tests,
contracts and proofs. Record on each dependency edge whether checking
the dependent used only the callee's resolved type (**opaque** edge)
or unfolded (delta-reduced) the callee's body during type conversion
or R1 safety checking (**transparent** edge). A contract states an
obligation of a definition, such as the D6 laws of a provider binding.

1. Add the replacement under its hash. Prepare new names and the
   transitive dependent graph in one transaction.
2. Reconcile R8 with R1 and dependent typing as follows. If the
   resolved type is unchanged, rehash **opaque** dependents without
   repeating their typing checks, and re-check every **transparent**
   dependent whose typing derivation or R1 bound check unfolded the
   updated body (for example an index `Fin d` or a positive-divisor
   proof on a value definition). If a type changes, including an
   inferred return type, update and check every affected dependent
   in that transaction.
3. In both cases require all affected tests, contracts and proofs to
   pass. Expose all changes together to readers or roll them all back.
   A reader sees one complete version.
4. Identify the exact faulty definition, contract or constraint on
   failure. Give a stable detail ID. Support queries by name and
   hash, for types, callers, dependents and matching signatures.

## 9. Output and execution proofs

### Three targets (R2, R5, Q12, Q13)

1. First emit a core Wasm executable exporting `run`. Declare external
   operations as explicit imports. Validate the module, memory ranges,
   ABI and each host result. Reject paths to traps.
2. Emit portable hosted C11 source. Use exact-width integers, checked
   arithmetic and explicit bounds. Prove initialization, alignment,
   pointer validity, lifetimes, safe shifts and divisions, and evaluation
   order. Exclude variable length arrays and extensions. Gate output on
   static safety checks, TinyCC and strict Clang builds, AddressSanitizer,
   UndefinedBehaviorSanitizer and comparison with Wasm and the evaluator.
   Testing alone cannot establish absence of undefined behaviour.
3. Wrap the same core in a WASI 0.2 component with typed imports and a
   typed entry in a WIT world. Preserve results, effects and failures
   across the adapter.

The ABI, WIT signatures and encodings remain open. Prove that lowering
preserves the semantics. Erase proof fields only after showing that no
runtime observation depends on them. Preserve all live checks, including
the provider gate. The S0 exports are arithmetic examples.

### One run (R6, Q5, Q9, Q10)

Use one machine trace format for every target. Every completed run
must be provable, including failure, refusal and uncertainty. A pending
interaction has no final result yet. A proof covers one execution of
the identified program, including its provider code, from recorded
inputs through its result. Bind the entry, dependencies, initial state,
ordered requests and responses, external events, transitions, budgets
and outcome. Check that responses match the requested operations and
that the trace satisfies the program and its contracts. The result
must open the stated result commitment.

| Public inputs | Private witness |
|---|---|
| Program hash, evidence commitment, result commitment | Initial inputs, samples, text, pixels, requests, replies, events, trace, result and commitment openings |

Use SHA3-384 for trace commitments (Q10), while retaining SHA-256 for
SQLite definition identities. Give evidence and result distinct
domain tags, separate from definitions. Use fresh secret randomness
for private commitments. The exact commitment construction and program
encoding remain open. If S12's target post-quantum chosen-program
collision security exceeds SHA-256's quantum collision bound, S12 may
bind an additional domain-tagged SHA3-384 program-binding digest in the
R6 public statement alongside the SHA-256 definition identity. Bind
protocol versions and the public statement to the transcript. No raw
result or response is public.

A valid proof would establish consistency with the committed recording.
It must check the computation against the record without running the
model or sending any input again.
It cannot establish the truth or completeness of a desktop report, the
correctness of a physical enqueue, model inference or provider progress.
In an uncertain outcome keep the D6 disjunction. Do not infer an
unobserved branch from the missing reply.

### Proof work still required (S12)

Use a hash-based [STARK](https://eprint.iacr.org/2018/046) with
[WHIR](https://eprint.iacr.org/2024/1586) for proximity testing.
Require zero knowledge and post-quantum security without lattices.
WHIR tests proximity to constrained Reed-Solomon codes. It supplies
only one part of that construction.

The ruled parameters are the hash choices above and the public input
boundary. No security level has been established. As a comparison
point only, the WHIR paper (p. 44) evaluates folding parameter 4 and
rates including 1/4. These are not selected protocol parameters.

Before claiming R6, fix the field, trace padding, masking of trace and
query openings, code rate, fold schedule, query counts, transcript,
STARK and WHIR Merkle and Fiat-Shamir hash function(s), hash domains,
random coins and error budget. Show that commitments
and openings hide private data, including length leakage. Give a
zero-knowledge argument for the complete protocol. Check the exact
hypotheses and losses of a [quantum random oracle analysis](https://eprint.iacr.org/2019/834)
for the chosen transformation. Account for program binding as well
as trace binding. No security conclusion follows from the hash names.

## 10. Delivery plan

[Validation](docs/VALIDATION.md) covers the kit, three S1 probes,
the S2 kernel and safety rules, and S3 checked transactions.
S4 to S8 must check the formers and domain laws above.
S9 to S12 cover the three targets and execution proofs in order.

R9 tooling belongs to S13. Q14 defers prices, endpoints and registry
publication to S14. Any public action needs fresh approval.
