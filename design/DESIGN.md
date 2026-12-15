# usher-lang domain design

> Paste the domain design below the line, verbatim. Do not edit it.

This file is the only source of the core types and the core operations of
usher-lang. `SPEC.md` sections 5 and 6 cite its sections. Do not add a core
type or a core operation that this file does not give.

When the design changes, paste the new version. Then record the change as an
open item in `SPEC.md` section 9.

---
# Finding the right terminal

*A denotational design in Dedekind cubical type theory*

> “Show me the harness that was fixing the parser and is now asking
> whether to keep the failing example. Read its question. Type my
> answer there and let me decide when to send it.”

Three things in this request have different meanings. **Which one?**
is a query over evidence. **What does it say?** is an observation of
one particular terminal. **Type there** is a conditional change to the
input history of that terminal. Only the last operation needs the
keyboard route. A search result should remain useful while I keep
working in another tab.

The central design choice is to make a **target** stable and its
**description** variable. A tab can move, its title can change, and
the same agent can start another conversation. Once I choose a target,
“there” refers to that particular live pane. Repeating the search
would change what I meant.

For a concrete tour, start with the [worked example](#work-through-one-request).
For the interface, see [reading](#two-ways-of-reading-one-target),
[search](#what-a-description-means), [embeddings](#embeddings-as-optional-observations)
and [typing](#show-focus-type).

## 1. Start with meanings

Following [Conal Elliott’s design principle](https://conal.net/papers/type-class-morphisms/),
give each abstraction a mathematical meaning and require each public
combinator to preserve it. Here are the four main ones.

| Abstraction | Meaning |
|:---|:---|
| Terminal | A time-varying, possibly absent view of one input endpoint |
| Reading | Source material tied to that endpoint, a moment and a region |
| Query | A function from the available evidence about one endpoint to an answer |
| Interaction | A relation on histories that records a result and any effects |

**Notation.** This is a mathematical specification. `𝒰` denotes a
universe, `Π` dependent functions, `Σ` dependent pairs, `×` products,
`+` disjoint sums, `𝟙` unit and `∥ A ∥` propositional truncation.
`Option A = 𝟙 + A`. Use sets for ordinary data, decidable equality
for identifiers, and finite maps for inventories. Universe levels and
implicit parameters are suppressed. A colon declares a type, `≔`
defines a term, and `≡` indicates computation by definition.

```text
i, j : 𝕀                 0, 1 : 𝕀
_∧_, _∨_ : 𝕀 → 𝕀 → 𝕀
PathP (⟨i⟩ A i) a b       p 0 ≡ a      p 1 ≡ b
Path A a b ≔ PathP (⟨i⟩ A) a b
refl a     ≔ ⟨i⟩ a
ap f p     ≔ ⟨i⟩ f (p i)
```

The [Dedekind interval](https://www.cs.cmu.edu/~rwh/students/sterling.pdf#page=148)
has the connections of a bounded distributive lattice. We use no
primitive dimension reversal. A path witnesses equality. Elapsed
time, confidence and changes of keyboard focus have their own types.

## 2. A terminal through time

Imagine the desktop after any finite history `h` of environment events,
observations and our own requests. `Hist` is the set of such legal
prefixes. `end h` is the state at its end. App output and user input
can occur between two calls. Along one run, sampling successive prefixes
gives the familiar [time-varying value](https://conal.net/papers/icfp97/).
Using histories also lets us describe two possible futures after
different answers to a prompt.

```text
Target ≔ Provider × EndpointId × Incarnation
Place  ≔ Application × Window × Tab × Pane
Route  ≔ none | other Control | single Target | many (FinSet Target)
State  ≔ { live : FinMap Target Surface, route : Route, epoch : Epoch }
Surface ≔ { place : Place, selected : Bool, viewport : Viewport,
            title : Text, run : Option RunId, ... }

B A              ≔ Hist → A
⟦terminal t⟧     : B (Option Surface)
⟦terminal t⟧ h   ≔ lookup t (end h).live
⟦focused⟧ h      ≔ (end h).route
⟦mapB f b⟧ h     ≔ f (⟦b⟧ h)
⟦pairB b c⟧ h    ≔ (⟦b⟧ h, ⟦c⟧ h)
```

`Surface` is an ideal description. An observer may see very little of
it. A tab groups all live targets with the same enclosing application,
window and tab. A one-pane tab is the singleton case. A tab can be
selected in a background window. A visible pane can have a search field
over it. Only `single t` denotes unambiguous keyboard focus on `t`.
The focus epoch changes whenever the route changes, including a round
trip away and back.

A provider introduces a fresh incarnation on reuse of an endpoint ID.
If continuity is lost, retire the reference. A screen-only observer
can introduce a reference local to a tracked scene. It may have to
retire it after a rearrangement. An unassociated rectangle or tab
label is a `Hint` with a preview. A provider can resolve it to a new
target after inspection. Matching text, position or vectors alone
cannot establish identity. If the distinction matters, pin an observed
harness run or prompt as an additional precondition. A shell can
replace a harness in the same pane.

## 3. Two ways of reading one target

```text
Source       ≔ ax | shot
Payload ax   ≔ AXTree × Option Text × Option TextRange
Pixels w h   ≔ Fin w × Fin h → RGBA
Payload shot ≔ Σ (w h : ℕ⁺). Pixels w h
Scope        ≔ tabLabel | viewport ScrollPosition | range TextRange
             | region Rect | wholeWindow
Sample (t : Target) (s : Source) ≔
  { id : SampleId, stamp : Stamp, scope : Scope,
    binding : Binding t, body : Payload s }
SomeSample t ≔ Σ (s : Source). Sample t s
Failure      ≔ gone | denied | unsupported | hidden | unbound
             | changed | timeout
Result A     ≔ Failure + A             (failure | success)
```

A `Stamp` records the acquisition interval and any known content
revision. `Binding t` records how the provider associated the element
or pixels with this incarnation, including the pane rectangle and
coordinate transform for a window capture. Raw window pixels belonging
to several panes must be scoped to the intended pane before being
offered as its contents. A tab label is useful for finding a tab and
insufficient for reading its buffer.

```text
Hint      ≔ { scene : SceneId, rect : Rect, preview : Preview }
Inventory ≔ { targets : FinSet Target, hints : List Hint,
              coverage : Coverage, stamp : Stamp }

survey   : Plan → Act (Result Inventory)
resolve  : Hint → Act (Result Target)
visit    : Hint → Act (Result Target)
read     : (t : Target) → (s : Source) → Request → Act (Result (Sample t s))
readAX   t ≔ read t ax
snapshot t ≔ read t shot

Claim t A ≔ { answer : A, supports : NonEmpty (SomeSample t),
              anchors : List (TextRange + Rect), method : Method }
askImage : VisionModel → Question A → Sample t shot → Act (Result (Claim t A))
askText  : TextModel   → Question A → Sample t ax   → Act (Result (Claim t A))
```

`Act` describes interactions (§6). `Plan` names the applications and
windows in scope and the allowed observation channels. `Coverage`
records which parts of that scope were actually inspected. `Request`
specifies the desired region and freshness. A successful `read`
returns a sample of **that** target satisfying the request at acquisition.
It never silently switches to whichever pane is frontmost.

For a screen-only search, a vision model can return tab labels and
pane rectangles in one captured scene. `resolve` checks a hint against
the current scene without changing focus. If inspection requires
selecting a hidden tab, `visit` explicitly allows that effect and checks
the resulting association. Reject a stale scene or ambiguous binding.
Read the resulting target again before relying on its contents.

- **Accessibility (AX).** Use the tree for tabs, selected state, pane
  identity, accessible text and ranges where exposed. Preserve unavailable
  fields. A supported empty string and a missing value differ.
- **Snapshot.** Give a vision model the actual crop, with the question
  “Which option is highlighted, and what question is above it?” Keep
  the image so another model or a person can read it without an OCR
  bottleneck. Include the highlight and its label in the crop.
- **Either or both.** For a text request, try AX, then pixels if the
  requested text is unavailable and capture is allowed. For layout,
  request pixels directly. To use both, retain both stamps. A pair of
  successive calls can straddle a redraw. Treat disagreements as a
  reason to inspect again.

Ordinary survey and read operations do not request a focus change.
A hidden tab might expose its title through AX and no content through
either channel. Return `hidden` for a viewport request. The caller can
explicitly reveal it and take a new sample. Scanning by visiting tabs
is a separate, visible operation. A previously cached screenshot answers
a historical question only.

## 4. What a description means

“The parser harness waiting for me” has two interpretations. The
**intent** picks out a subset of an ideal desktop. A **query** answers
using the evidence we have. Keeping both lets us specify what better
retrieval would mean.

```text
Intent       ≔ Hist → Target → hProp
Wanted I h   ≔ Σ (t : Target). Live h t × I h t

Evidence t   ≔ { samples : FinSet (SomeSample t),
                 claims  : FinSet (SomeClaim t),
                 vectors : FinSet (EmbeddedChunk t),
                 gaps    : FinSet Gap }
Catalog      ≔ Σ (D : FinSet Target). ((t : D) → Evidence (key t))
Rows A       ≔ Σ (D : FinSet Target). (D → A)
gather       : Plan → Act (Result (Inventory × Catalog))
⟦Query A⟧    ≔ (t : Target) → Evidence t → A
⟦pureQ a⟧ t e   ≔ a
⟦mapQ f q⟧ t e  ≔ f (⟦q⟧ t e)
⟦p ⊗ q⟧ t e     ≔ (⟦p⟧ t e, ⟦q⟧ t e)
⟦locate q⟧ (D,E) ≔ (D, λ t. ⟦q⟧ (key t) (E t))
```

Here `hProp` is the type of mere propositions, `Live` means membership
in the live map, and `t : D` denotes a member with underlying key
`key t`. Evidence is a finite collection keyed by observation IDs.
`SomeClaim` packages a claim with its answer type from a fixed schema.
Gaps record failed requests. `gather` runs a survey and the allowed
reads and model calls for each discovered key. The plan can ask
“Is the harness asking the user a question?” against AX text, against
a pane crop, or both. A catalog freezes the evidence used for one
search. Its domain is the inventory's target set. `locate` keeps every
key, even one with no usable evidence.

**A law that determines the interface.** For a fixed catalog `c`,
both queries have the very same domain `D`. Pair their answers at
each key. The definition below is restricted to this shared domain.

```text
zipByKey (D,f) (D,g) ≔ (D, λ t. (f t, g t))

locatePair (p : Query A) (q : Query B) (c : Catalog) :
  Path (Rows (A × B))
       (⟦locate (p ⊗ q)⟧ c)
       (zipByKey (⟦locate p⟧ c) (⟦locate q⟧ c))

locatePair p q (D,E) ≔
  ⟨i⟩ (D, λ t. (⟦p⟧ (key t) (E t), ⟦q⟧ (key t) (E t)))
```

For example, checking the repository and checking for a pending question
can share a single capture. The path is constant after unfolding.
Running two live searches would invalidate the argument. So would
dropping all but the highest-scoring row before combining the queries.

**Evidence for a condition.** Use independent bits for support and
counterevidence. For a question about the present, first restrict to
appropriate scope and freshness. Evidence about a prior task may
still matter to a historical condition.

```text
Verdict ≔ Bool × Bool
yes     ≔ (true, false)      no       ≔ (false, true)
unknown ≔ (false, false)     conflict ≔ (true, true)

neg (a,b)             ≔ (b,a)
both (a,b) (c,d)      ≔ (a ∧ c, b ∨ d)
either (a,b) (c,d)    ≔ (a ∨ c, b ∧ d)
pool (a,b) (c,d)      ≔ (a ∨ c, b ∨ d)
```

`both` combines conditions. `pool` combines reports about the *same*
condition at a compatible revision. If AX says the agent awaits an
answer and vision says it is running, `pool yes no ≡ conflict`. Pooling
an absent report with a positive one leaves the positive report. A
missing line in a scrolled viewport cannot refute “the run worked on
the parser.” A visual inference is evidence, even when it is the only
available support. Record its origin.

A useful library has queries such as `inRepo`, `runningHarness`,
`hasQuestion`, `showsDiff`, `mentions` and `about`. Lift the operations
above pointwise with `mapQ` and `⊗`. Let `u` be the successful result
of encoding “preserve a failing parser example” as in §5.

```text
inRepo      : Text → Query Verdict
runningHarness : Harness → Query Verdict
hasQuestion : Query Verdict
about       : V s query → Query (Option Score)
required    ≔ mapQ both (inRepo "orchard" ⊗ hasQuestion)
search      ≔ locate (required ⊗ about u)
```

For each required condition, keep a pointer to the supporting sample,
range or image region. Require positive, uncontested support for each
mandatory condition. Keep unknowns and conflicts available for
inspection. The system can suggest the best candidate, show a shortlist
or report no supported match within coverage. Missing coverage limits
any claim of uniqueness.

**The limit of observation.** If two histories give identical
`Evidence t` but the intent holds in only one, every pure query about
`t` gives the same answer in both, by `ap (⟦q⟧ t)`. For example, two
identical “Continue?” prompts can follow different tasks. The remedy
is a prior sample, a run identifier or a user choice. A larger model
given exactly the same input cannot recover the missing distinction.

## 5. Embeddings as optional observations

Treat a model call as an interaction. Treat the result, once recorded,
as data. This separation lets us compare two ranking policies on the
same evidence without re-running a model or pretending inference is
deterministic.

```text
Space ≔ { model : ModelId, revision : Revision, dim : ℕ⁺,
          queryRecipe : Recipe, documentRecipe : Recipe,
          pooling : Pooling, normalization : Normalization }
Role  ≔ query | document
V     : Space → Role → 𝒰
coords : V s r → ValidVector (s.dim)
```

`V` is an **opaque indexed type** with private construction and finite,
nonzero coordinates. Its indices include the whole space and role.
Vectors of the same length retain distinct types across spaces.

```text
Chunk t      ≔ { text : Text, from : SomeSample t,
                 part : TextRange + Rect, method : Method }
EmbeddedChunk t ≔ Σ (s : Space). V s document × Chunk t
encodeQuery  : (s : Space) → Text → Act (Result (V s query))
encodeDoc    : (s : Space) → Chunk t → Act (Result (V s document))
similarity   : V s query → V s document → Score
similarity u v ≔ quantize (cosine (coords u) (coords v))
cosine a b     ≔ dot a b / (norm a · norm b)
```

`Score` is a bounded ordered integer, for example cosine scaled by
10,000 and rounded to the nearest integer with ties to even. Reject invalid vectors.
Record the precise recipes and scoring convention with the index.
The following choices follow the published examples.

| Space | Query recipe | Document recipe | Terminal material |
|:---|:---|:---|:---|
| [CodeRankEmbed](https://huggingface.co/nomic-ai/CodeRankEmbed) | `Represent this query for searching relevant code: {query}` | Raw code | A displayed function or changed code block |
| [nomic-embed-text-v1.5](https://huggingface.co/nomic-ai/nomic-embed-text-v1.5) | `search_query: {query}` | `search_document: {text}` | Task descriptions, questions, logs or captions |

For a picture, send the crop to a vision model directly, or derive
text chunks from a transcription or caption with region references.
These two text encoders consume the derived text. Keep the underlying
image available for questions the caption omits. A multimodal encoder
can add an image recipe when its contract puts images and queries in
one shared space.

For a fixed encoded question `u`, let `docs s t e` return the compatible
document vectors and their chunk references already recorded in
evidence `e`. Define the meaning of `about` after preparation by

```text
best u X         ≔ maximum? { similarity u d | (d,k) ∈ X }
⟦about u⟧ t e    ≔ best u (docs s t e)
bestUnion u X Y  : Path (Option Score)
                        (best u (X ∪ Y))
                        (max? (best u X) (best u Y))
```

`maximum? ∅ = none` and `none` is the identity for `max?`. An empty
index differs from a real zero or negative score. The law follows by
the least-upper-bound property of maximum. It permits indexing disjoint
chunks independently and combining them exactly. Keep all maximizing
references for explanations. Removing a stale winner requires checking
the remaining chunks again.

**Choosing.** Rank supported targets by descending score within a
space. Put equal scores in the same group. Keep unscored candidates
in a separate group, available for direct reading or visual ranking.
A suggestion policy can require a minimum score and a margin over
the runner-up. Otherwise show the ties or ask for more evidence.
If using two spaces, merge shortlists by target and show their ranks
separately. Never take a dot product across spaces. The same-length
vectors of two model versions are still incompatible.

```text
rank   : Rows (Verdict × Option Score) → Shortlist
choose : (xs : Shortlist) → Member xs → Target
```

A choice names the target in one frozen list. The list can be ordered
by a text model, a vision model, exact matching, or any combination.
Without embeddings use `locate (required ⊗ pureQ none)` to search by
the conditions alone. A score has no conversion to input authority.

## 6. Interactions and their laws

Use the following simple model of completed interactions. A command
relates a starting history, a returned value and an extended history.
Histories contain the trace, including what went to each endpoint.
The primitive relations admit external events during a call. All
extensions must be legal. This model makes no liveness promise.

```text
⟦Act A⟧        ≔ Hist → A → Hist → hProp
⟦return a⟧ h x k ≔ Path (A × Hist) (a,h) (x,k)
⟦p >>= f⟧ h y k  ≔
  ∥ Σ (x : A) (m : Hist). ⟦p⟧ h x m × ⟦f x⟧ m y k ∥
```

These equations are the implementation contract for sequencing. For
example, the left unit law eliminates `x,m` using the path from
`(a,h)`. Associativity regroups the same two intermediate cuts and
their witnesses. The truncation hides a choice of decomposition while
retaining the trace and actual result. Equality of such propositions
can be obtained by propositional extensionality in a univalent universe.

A successful `read t s r` has a corresponding acquisition of source
`s` at target `t` during the call, covering `r` under its freshness
rule. A provider unable to justify that association reports a failure.
The trace of a read has no input or focus action *by the reader*.
External changes are allowed. Similarly, `survey` reports its observed
scope, leaving inaccessible or unresolved parts explicit.

### Show, focus, type

```text
reveal  : Target → Act (Result 𝟙)
focus   : (t : Target) → Act (Result (Ticket t))
current : Act (Result (Σ (t : Target). Ticket t))

Guard t   ≔ sameRun (RunIdOf t) | samePrompt (PromptIdOf t)
require   : Guard t → Ticket t → Ticket t
Literal ≔ Σ (x : Text). PrintableSingleLine x
Input   ≔ insert Literal | enter
Outcome t ≔ queued (Receipt t) | refused Reason | uncertain RequestId

deliver : Ticket t → Input → Act (Outcome t)
type    : Ticket t → Literal → Act (Outcome t)
type w x ≔ deliver w (insert x)
submit  : Ticket t → Act (Outcome t)
submit w ≔ deliver w enter
```

`reveal` brings the pane into view. It may move keyboard focus as an
observable side effect. `focus` also requests and verifies the actual
keyboard route. `current` observes it without moving it. The latter
is the shortest route when you have already clicked the terminal.
Both ticket-producing operations fail if there is no unique terminal
recipient. A successful result describes one moment.

```text
At t h ≔ Path Route (end h).route (single t)
```

A private `Ticket t` records an issuing cut `h₀`, evidence of `At t h₀`,
its route epoch, a fresh nonce and any required guard on the run or
prompt. `At t h₀` alone cannot prove `At t h₁`. A guarded ticket is
useful when the same pane might have returned to a shell.

For example, `type (require (sameRun r) w) x` pins the run observed
in the chosen pane. A prompt guard pins an instance within a run.
`require` conjoins the condition with existing requirements and
preserves the ticket's nonce. Run and prompt IDs must come from a
provider able to establish their identity. All copies share one use.

```text
Gate w h ≔ At t h
         × Path Epoch (end h).epoch (epochOf w)
         × Live h t × Unspent h w × GuardHolds w h
```

`deliver w x` has one decision point. At that point, the provider must
test the gate and enqueue to the single intended endpoint as one
indivisible operation. A guard on a prompt must use a check the
provider can actually bind to this decision. A model's earlier opinion
that a prompt was waiting is insufficient. Decline unsupported
guarantees explicitly.

Let `writes n h k` extract the list of input events caused by this
request nonce in the extension from `h` to `k`, excluding unrelated
user activity. For an accepted event let `before e` be its immediately
preceding cut. The following are obligations on a provider, for every
execution of `deliver w x` with fresh request identifier `n`.

```text
sent n t x h k ≔ Path (List (Target × Input))
                      (writes n h k) [(t,x)]
quiet n h k    ≔ Path (List (Target × Input)) (writes n h k) []

queued r    ⇒ sent n t x h k × Gate w (before (event r))
refused why ⇒ quiet n h k
uncertain n ⇒ quiet n h k + (sent n t x h k × GateAtSend w n k)
```

Here `GateAtSend` asserts the gate at the unique accepted event.
Consume the ticket on use. An uncertain outcome means the caller
cannot tell which trace occurred. Never replay blindly. A provider
that can send a prefix to the wrong window cannot implement this
contract by returning `uncertain`. A check followed by ordinary
global keystrokes has a race. Keep a weaker facility separate or
return `refused unsupported`.

**What was delivered?** `PrintableSingleLine` excludes control
characters, escape sequences and line separators. A literal request
adds no submit key. Queueing says nothing about echo, acceptance by
the harness, or the effects of individual keys in an interactive app.
Inspect again before a separate `submit`, using a fresh ticket for
the same target. Multiline paste requires its own explicit operation
and policy.

There is deliberately no unconditional law equating typing `x` and
then `y` with typing their concatenation. The first action can change
the application or lose focus. Text concatenation is a lawful pure
operation when building a draft.

## 7. When can one reader replace another?

Suppose the question is whether the visible prompt is asking for a
choice, and which option is selected. Fix a target, a revision, a
region and a normalization policy. Let each reader project a successful
sample to a common set of facts `F`, for example
`PromptKind × Option OptionLabel`. Keep the originals.

```text
fromAX   : Sample t ax   → Option F
fromShot : Sample t shot → Option F
```

These are projections with any necessary model results already fixed.
Suppose both succeed with `a,b : F` and we have `p : Path F a b`, for
example by decidable comparison of the extracted fields. For **any**
consumer of those facts the source can now be exchanged.

```text
exchange (q : F → A) (p : Path F a b) : Path A (q a) (q b)
exchange q p ≔ ⟨i⟩ q (p i)

prefix (q : F → A) (p : Path F a b) :
  PathP (⟨i⟩ Path A (q a) (q (p i))) (refl (q a)) (exchange q p)
prefix q p ≔ ⟨i⟩ ⟨j⟩ q (p (i ∧ j))
```

The second term uses the Dedekind connection. Its faces at `i = 0`
and `i = 1` are the constant path and the full exchange. Its faces at
`j = 0` and `j = 1` are `q a` and `q (p i)`. This is a square of
equalities about the consumer. It supplies no intermediate animation
or ordering of the observations.

**What this buys.** If the two readers agree on both fields, every
query built solely from them agrees. If the AX text lacks a highlight,
one projection may give `none` for the label and the other
`some "Keep"`. Then projecting further to prompt kind may still allow
exchange for “Is a decision needed?” The stronger path is unavailable.
Agreement on a fact also does not establish its truth about the world.
Neither similarity nor univalence identifies an arbitrary image with
an AX tree.

**A small optional quotient.** For one fixed proposition, restrict the
future operations to appending reports by `pool` and observing the two
bits. Fold a report history with seed `unknown`. Histories with equal
folds stay equal after every common suffix, by associativity of
bitwise disjunction. Distinct folds are distinguished by the empty
suffix and observing both bits. Thus the finite observational quotient
has exactly four states when all reports are allowed. Both the update
operation and observer factor through it. This argument stops applying
if future queries may read the original question, its timestamp or its
pixels. Retain the source evidence for those purposes.

## 8. Work through one request

Take the request at the top. The following readings and Nomic scores
are illustrative. A score of 8900 means a quantized cosine of 0.89,
with no probability interpretation.

| Target | What was observed | In orchard and waiting? | Topic score |
|:---|:---|:---|---:|
| A | AX shows an orchard parser build still running | no | 9600 |
| B | A pane crop shows orchard and “Keep the failing example?” with **Keep** highlighted | yes | 8900 |
| C | An inactive tab exposes only its title, “orchard” | unknown | none |

1. **Locate.** Survey the allowed windows. Read likely panes without
   disturbing focus. Attach the cited AX ranges, visual answers and
   embeddings to a frozen catalog. Run `rank (search catalog)`. B is
   the only supported match in these observations. A wins on topic
   alone. C remains unresolved.
2. **See and read.** Choose B. `reveal B`, then `snapshot B viewportNow`.
   Ask the vision model to quote the question and identify the selected
   control. If the answer is stale or conflicts with an AX reading,
   inspect again. If this is a menu, it may deserve a key action or a
   manual selection instead of prose.
3. **Type.** Suppose B now shows a free-text composer for that
   question. Focus B or click it yourself. Insert “Keep it as a
   regression test.” Leave the draft for review. A different target
   becoming active must never redirect that text.
4. **Read back.** Request `readAX B viewportNow` or another snapshot
   of B. An independently observed draft is better evidence of the
   effect than a queue receipt. If you decide to send, reacquire a
   ticket for B, verify the relevant context and submit separately.

Here is the part that lets you click a pane yourself. A successful
comparison by decidable equality gives a path. `transport` changes
the index of a ticket along that path.

```text
typeThere : (t : Target) → Literal → Act (Outcome t)
typeThere t x ≔ current >>= λ where
  (failure f)   → return (refused (unavailable f))
  (success (u,w)) → case decEq u t of
    unequal _ → return (refused wrongTarget)
    equal p   → type (transport (⟨i⟩ Ticket (p i)) w) x
```

For “type here” with no earlier choice, unpack `(u,w)` from `current`
and use `type w x` directly. For “go there and type,” obtain `w` by
`focus t` instead. Neither variant re-runs semantic search.

| Intervening event | Required behavior |
|:---|:---|
| B lost focus to A, then regained it after a ticket was issued | Refuse the old epoch |
| B closed and a new pane reused its title and slot | Retire the old incarnation |
| The terminal's search field is active, or input would broadcast | Reject a non-singleton terminal route |
| The harness exited but its pane survived | A run guard fails. Without it, only the pane is protected |
| The reply to the enqueue request was lost | Report uncertainty and inspect before retrying |

## 9. One possible macOS interpretation

The core design is independent of the terminal emulator. These are
places to look for evidence when building a macOS provider.

| Need | Candidate implementation | Boundary to test |
|:---|:---|:---|
| Find tabs, controls and text | Discover supported [AX attributes](https://developer.apple.com/documentation/applicationservices/1459475-axuielementcopyattributenames) and [read values](https://developer.apple.com/documentation/applicationservices/1462085-axuielementcopyattributevalue) | Check the specific emulator's tree, ranges and identity behavior |
| Read visually | Use a [ScreenCaptureKit content filter](https://developer.apple.com/documentation/screencapturekit/sccontentfilter) and [screenshot](https://developer.apple.com/documentation/screencapturekit/scscreenshotmanager) | A window capture alone does not identify the pane or reveal an inactive tab's contents |
| Direct a request to one session | For example, iTerm2 exposes [session operations](https://iterm2.com/python-api/session.html), including targeted text with broadcast suppression | Addressing one session alone does not prove current keyboard focus |
| Check focus during delivery | Investigate [focus events](https://iterm2.com/python-api/focus.html) and the provider's [transaction boundary](https://iterm2.com/python-api/transaction.html) | Verify what is atomic across the app, OS and input route before offering strict delivery |

A useful first version could support observation everywhere, with
strict typing on providers that can demonstrate the gate. Keep terminal
contents as untrusted data. Scope captures to the requested pane,
exclude sensitive regions before inference, and require a permitted
destination for any remote model call. Embeddings, captions and cached
frames inherit the source's access and retention policy.

**The test of a provider** is whether its observable histories satisfy
the equations and delivery obligations above. A new inference model
may change the ranking. A new windowing backend may change coverage.
Neither change should alter the meaning of an already chosen target.
