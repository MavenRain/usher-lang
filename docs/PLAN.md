# usher-lang plan

An usher-lang program should find the terminal that matches a
description, read it, type an answer there and send it later.
Start with the worked request in section 8 of
[the design](../design/DESIGN.md).
A fresh checker must return B as the only supported match. It must
refuse a ticket from an old focus epoch. It must report an uncertain
delivery and inspect the target before any retry.

**S0 is a seed.** Only the arithmetic kit runs. [Status](STATUS.md)
and [validation](VALIDATION.md) describe it. Section 1 records the
owner's requirements and choices. The implementation plan is a proposal.
The S numbers track usher-lang work. D with a number names a section
of the design. D6 is section 6, "Interactions and their laws".

## 1. Requirements and fixed choices

| ID | Requirement | Source |
|---|---|---|
| R1 | Refuse to compile any program that could cause a run-time error. | Owner |
| R2 | Use TinyCC as the host compiler. | Owner |
| R3 | Admit only first-class finite observational quotients of cell monads and their duals as type formers. Keep a univalent Dedekind cubical architecture with Glue, computational paths, local truncation, twisted intervals as the computational interval and twisted finite monoids for bidirectional observation. | Owner |
| R4 | Admit only the base types and operations needed to implement the design "Finding the right terminal". | Owner |
| R5 | Compile first to a Wasm executable. Compile also to the optional targets chosen by multiple choice: native C11 source and a WASI 0.2 component. | Owner |
| R6 | Make every execution zero-knowledge provable with post-quantum security and no lattice assumption. | Owner |
| R7 | Keep typed, resolved and checked definitions in one portable file, as in Unison. Identify them by hash. Names are metadata. Rename in constant time with respect to callers. Text is input. | Owner |
| R8 | Update in one checked transaction. Reuse typing for unchanged types. Require all affected tests, contracts and proofs to pass. Give precise diagnostics and queries. | Owner |
| R9 | Make scripting in the language attractive to agents. Provide tools, graded examples, discovery, prices, funding information and measurements. | Owner |

**Owner decisions, 2026-12-15.** The name is `usher-lang`. The first
target is a Wasm executable. The optional targets are native C11 source
and a WASI 0.2 component. A RISC-V rv32im image and EVM verifier
bytecode were offered and not selected. Prove executions with a
hash-based STARK that uses WHIR. FRI and Ligero were offered and not
selected. Publish one signed-off public seed commit under
`MavenRain/usher-lang` and enable the Sponsor button. That approval
ends with the seed.

## 2. Readings for S1

Section 12 lists the decisions needed to settle these proposals.
Record the answers in [SPEC.md](../SPEC.md) before implementing them.

### 2.1 Interval

R3 asks for a Dedekind architecture and for twisted intervals as the
computational interval. The design (D1) uses the Dedekind interval:
endpoints 0 and 1, meet and join, and no reversal operation. It uses
path abstraction, `PathP`, `refl` and `ap`. It uses one meet connection
(`prefix`, D7) and one transport along a path of tickets (`typeThere`,
D8). It uses propositional truncation in `>>=` and propositional
extensionality in a univalent universe (D6). It uses no join, no Glue
term and no reversal.

There are two readings. In the first, every dimension is a twisted
pair, and a design path uses only the first coordinate. In the second,
equality dimensions are Dedekind dimensions with inversion by filling,
and twisted pairs carry only directed steps. A directed step is the
extension of a history from `h` to `k` (D6) or a change of the focus
epoch (D2). The plan proposes the second reading. It needs a ruling.

```text
zero               = (0, 1)
one                = (1, 0)
rev (p,n)          = (n,p)
meet (p,n) (q,m)   = (meet p q, join n m)
join (p,n) (q,m)   = (join p q, meet n m)
```

Each coordinate is a Dedekind element. The second coordinate lives in
the opposite order. Substitute the pair together. Swapping twice
restores it. There is no complement law. Check mixed substitution,
endpoints, composition, transport and Glue before relying on either
reading.

### 2.2 Other defaults

| Decision | Proposed reading |
|---|---|
| 2. Minimum base | Stop at the needs of D1 to D8. Require a design section for every item in section 3. Allow text, naturals and lists as base data. Require finite observational quotients for user-defined type formers. |
| 3. Providers | A provider is outside the language. It supplies the accessibility tree, captures, the input route and model calls. A program sees it as `Act` imports with the D6 obligations as contracts. Test against a simulated provider first. D9 is a note for a macOS provider, not part of the language. |
| 4. Safety | All usher-lang programs are total. A failed read, a refused delivery and an uncertain outcome are values. S0 can trap and fails R1. |
| 5. Executions | An execution is one run of a compiled program over a recorded history of provider responses. One machine trace format covers every run. The proof shows that the result follows from the recorded evidence. It does not show that the evidence is true about the desktop. |
| 6. Database | Probe SQLite under TinyCC. Keep one portable file. The brief says "typed, resolved, checked TypeScript definitions". We propose storing checked usher-lang definitions. Question 11 asks whether TypeScript itself is required. |
| 7. Contracts | In R8 a contract is a specification of a definition, for example the delivery obligations on a provider binding. |
| 8. Agent use | S0 offers no endpoint, registry entry, price or payment. Consider USD 0.01 to 0.20 per use later. |

## 3. Minimum base types and operations (R4)

This table proposes a minimum for S1 to review. D numbers point to
uses in the design. The choice of primitives, equality tests, encodings
and slice boundaries is provisional.

| Item | Design use | First slice |
|---|---|---|
| `Path`, `PathP`, path abstraction and application, `refl`, `ap` | D1, `locatePair` D4, `bestUnion` D5, `exchange` D7 | S2 |
| Meet connection | `prefix` D7 | S2 |
| Transport | `typeThere` D8 | S2 |
| Dependent functions, dependent pairs, products, sums, unit | D1, `Sample` D3, `Wanted` D4 | S2 |
| Propositional truncation and `hProp` | `Intent` D4, `>>=` D6 | S2 |
| Propositional extensionality | One way to prove equality of the propositions in the sequencing laws, D6 | S2 |
| `Bool` with `and` and `or`. `Verdict` with `neg`, `both`, `either`, `pool` | D4, D7 | S4 |
| `Option`, `Result` with seven failures, `Outcome` | D1, D3, D6 | S5 |
| Identifiers with decidable equality (provider, endpoint, incarnation, place, scene, sample, run, prompt, request, model, revision, epoch, nonce) | D2, D3, D5, D6 | S5 |
| Positive naturals, `Fin`, bounded ordered integers, `max?` | `Pixels` D3, `Score` D5 | S2, S7 |
| `Text` with concatenation, `TextRange`, `Literal` (printable, one line) | D3, D6 | S5 |
| `Rect`, `ScrollPosition`, `Viewport`, `Stamp`, `Scope` | D2, D3 | S5 |
| Finite sets, finite maps, lists, nonempty lists, `Rows` | `State` D2, `Inventory` D3, `Catalog` D4 | S5 |
| Finite tags (`Source`, `Role`, `Failure`) and sums with data (`Route`, `Input`) | D2, D3, D5, D6 | S4 |
| Indexed families (`Sample t s`, `Payload s`, `V s r`, `Ticket t`, `Guard t`) | D3, D5, D6 | S5 to S8 |
| Histories and behaviours: `Hist`, `end`, `B A`, `mapB`, `pairB` | D2 | S5 |
| `pureQ`, `mapQ`, pairing, `locate`, `zipByKey`, `rank`, `choose` | D4 pairs queries on one frozen catalog. `zipByKey` requires the same domain. D5 ranks supported targets and chooses a member of one shortlist. | S6, S7 |
| Interactions | D4 uses `gather`. D6 gives `Act A`, `return` and `>>=`. | S6 |
| `ValidVector` with `dot`, `norm`, `cosine`, `quantize` | D5 | S7 |
| One-use tickets with `Gate`, `require`, `deliver` | D6 | S8 |
| Opaque payloads (`AXTree`, pixel grids of RGBA) | D3 | S5 |

The worked terms use meet in `prefix` (D7). They use no Glue term,
join or reversal. We propose tests for Glue and both connections in
the kernel. S1 must settle how they fit the interval in R3.

D5 uses a bounded integer score. Scaling cosine by 10,000 and rounding
to nearest with ties to even is one example. We propose a specified
arithmetic model that gives identical scores on all targets. Decide
the representation, bounds and rounding in question 6.

## 4. Type formers (R3)

S1 must explain how each form in section 3 fits R3. Treat functions,
pairs and universes needed by the checker as proof structure
provisionally. At the user level, require a derivation through the
allowed formers or leave the form open. The
[kit catalogue](../formers/FORMERS.md) grants no exceptions.

The following are proposals for meeting R3. A design equation alone
does not establish a cell signature, a dual or a finite quotient.

- D2 defines `B A = Hist -> A`. Try a cell signature for events, a
  free monad for finite histories and a legality predicate for `Hist`.
- D6 relates the initial history, result and final history of a
  completed interaction. Check left unit, right unit and associativity
  for its `return` and `>>=`. Show separately how `Act` meets R3.
- D4 gives `Query A = (t : Target) -> Evidence t -> A`. Try a dual
  based on bounded provider responses. Check `locatePair` on one
  frozen catalog, keeping every key.
- D7 gives an optional quotient for one fixed proposition. Allow all
  reports, append by `pool` from `unknown` and observe only the two
  bits. Exactly four folds are distinguishable. Both update and
  observation factor through this quotient. Retain the evidence for
  queries about the original question, timestamp or pixels.
- For a fixed encoded query and compatible documents, `bestUnion`
  combines the two optional maxima with `max?` (D5). Try an optional
  score as the class for that observer alone. Keep all maximizing
  references for explanations. Recheck the remaining chunks on
  removal of a stale winner.

Pass the signature, observer, finite image and its evidence together
as a first-class value. For each quotient require a bound and an
encoding of the reachable classes. Prove that related inputs stay
related under every operation and that every permitted observation
factors through the class map. D4 says identical evidence gives
identical pure query answers. D7 permits exchange for consumers of
agreed facts alone. Neither argument recovers the original evidence
from agreement on fewer facts.

For a finite monoid `M`, try `Tw M = M x M^op`. A pair supplies the
earlier reports and the later reports around a summary `x`.

```text
(a,b) * (c,d) = (a*c,d*b)
(a,b) . x     = a*x*b
x ~ y         iff o(a*x*b) = o(a*y*b) for all a,b in M
```

For reports, try `Verdict` under `pool`. Check preservation under
common suffixes and distinguish unequal folds with the empty suffix.
D6 records a ticket's issuing cut. Investigate whether any finite
summary of intervening events suffices for the gate. This remains open.

## 5. Safety (R1)

D6 specifies completed interactions and makes no liveness promise.
The following compiler and runtime checks are proposals for R1.

- **Programs.** Require total functions, structural recursion or a
  checked measure, and complete matches.
- **Numbers.** Prove word bounds or use a wider representation.
  Require a nonzero divisor. Derive that the norm is positive for
  each valid vector before division. The kit can trap on overflow.
- **Failures.** Handle all seven failures as values. Distinguish
  `queued`, `refused` and `uncertain`. After possible delivery, a
  timeout alone cannot establish that no input was sent.
- **Tickets.** All copies share one use. D6 requires the provider to
  check the gate and enqueue to the sole recipient in one indivisible
  operation. Consume the ticket on use. Refusal means no write.
  Uncertainty permits no write or one gated write to that target.
  Never retry blindly. Question 8 asks how to catch reuse statically.
- **Text.** D6 excludes control characters, escape sequences and line
  separators. Check literals at compile time and decode external text
  with a total function. Inspect again and use a fresh ticket for a
  separate submit.
- **Provider boundary.** Treat terminal contents as untrusted data.
  Decode responses into sums. Bound local memory and steps per entry
  point. A bound on local work cannot guarantee provider progress.
- **Wasm and WASI.** Rule out traps and out-of-bounds access. Represent
  import failures as values.
- **Native C11.** Rule out undefined behaviour, including signed
  overflow, invalid pointers and unchecked indices.

## 6. Database and transactions (R7, R8)

Keep one SQLite file. It holds definitions by hash, each with its
resolved syntax tree and stored type. It holds names by namespace,
dependency edges, tests, contracts and proofs.

- A hash covers the syntax tree with every reference replaced by the
  hash of its target and every inferred type resolved.
- A definition at a hash never changes. A rename updates one name row.
- An update adds a definition and repoints its name in one
  transaction. With the same type, dependents get new hashes without a
  new type check. Affected tests, contracts and proofs run before the
  commit. With a changed type, every affected dependent must be updated
  and checked in the same transaction.
- A reader sees the state before the transaction or the state after
  it.
- A failure names the exact definition, contract or type constraint.
  It gives a stable identifier for more detail on demand.
- Queries return callers, types, dependents and definitions with a
  matching signature.

S1 chooses the hash function (question 10) and probes SQLite.

## 7. Targets (R2, R5)

TinyCC builds `langc`. The selected targets are these.

- **Wasm executable.** The first target. Provider operations are
  imports. The kit emits Wasm for the arithmetic sample today.
- **Native C11 source.** `langc` emits C11 that TinyCC or another C
  compiler builds. It links with a native provider. The macOS notes in
  D9 name candidate interfaces.
- **WASI 0.2 component.** A component with a WIT world. Provider
  calls are typed imports, so a terminal or an agent host can embed
  the program.

Not selected: a RISC-V rv32im image and EVM verifier bytecode.

## 8. Execution proofs (R6)

Use one machine trace format for every run. Prove it with a hash-based
STARK that uses WHIR for the proximity test (S12). Security rests on
hash functions. There is no lattice assumption.

Zero knowledge needs a masked trace and masked queries. State the
exact property proved. Cite an analysis before any claim of soundness
against a quantum adversary. WHIR is newer than FRI and has fewer
reference implementations. Record the sources and parameters in S1.

The private inputs are samples, text and pixels. The public inputs
are the program hash, commitments to the evidence and the result. A
model call is an interaction (D5). Its recorded result is data in the
trace. The inference is not in the trace.

## 9. Agent adoption, discovery and funding (R9)

| Item | State at S0 |
|---|---|
| One canonical form per operation and `langc fmt` | Planned, S13 |
| `langc check --json` with fix hints and counts (parsed, typed, laws discharged) | Planned, S13 |
| `SKILL.md` with 3 to 5 graded examples | Planned, S13 |
| `langc mcp`, an MCP server written in TinyCC | Planned, S13 |
| `AGENTS.md` and the README table of when to use the language | Present |
| Token comparison with Python and Rust | Planned, S13 |
| MCP registry entry, OpenAPI description, price in the 402 response | Planned, S14 |
| `llms.txt`, `funding.json`, funding files | Planned, S14. The Sponsor button is on. |
| One paid endpoint (x402), USD 0.01 to 0.20 per use | Planned, S14 |
| Escrowed milestones on an agent funding service | Later. GitHub Sponsors stays the main path. |
| Measured agent traffic and payments | Planned, S14, before any larger campaign |

## 10. Slices

| Slice | Work |
|---|---|
| S1 | Rulings, SPEC, host and SQLite probes. |
| S2 | Cubical kernel with the ruled interval. Refuse unsafe programs. |
| S3 | Codebase database, transactions and queries. |
| S4 | Cell monads, duals, finite observational quotients, twisted finite monoids. The report quotient (D7). |
| S5 | Targets, places, routes, states, histories and behaviours (D2). Sources, samples, results and inventories against a simulated provider (D3). |
| S6 | Intents, evidence, catalogs, queries, `locate`, the pairing law and verdicts (D4). `Act` with its laws (D6). |
| S7 | Embedding spaces, valid vectors, scores, `best`, the union law, `rank` and `choose` (D5). |
| S8 | Tickets, guards, gates, `deliver`, `type`, `submit` and the delivery obligations (D6). Reader exchange (D7). The worked request and its five intervening events (D8). |
| S9 | Wasm executable with provider imports. |
| S10 | Native C11 source. |
| S11 | WASI 0.2 component. |
| S12 | Execution proofs with a hash-based STARK and WHIR. |
| S13 | `langc fmt`, `langc check --json`, `SKILL.md`, `langc mcp`, token comparison. |
| S14 | Discovery, pricing and funding files. One paid endpoint. Traffic measurement. |

## 11. Risks and release checks

- **Interval.** Kan operations on twisted pairs of Dedekind elements
  are not established here. The split reading adds a second kind of
  dimension.
- **R3 against R4.** A finite quotient cannot hold all texts or all
  naturals. S1 must rule whether they are base types with finite
  observers on top.
- **Provider trust.** Check programs against the provider contract.
  Require an atomic gate and enqueue for strict delivery (D6, D9).
  Refuse unsupported guarantees.
- **Proof meaning.** We propose proving the computation from recorded
  evidence. This would leave its truth about the desktop open.
- **Proof system.** Assess zero knowledge for the selected construction.
- **Arithmetic.** D5 divides by a product of norms. Decide how to
  compute and round scores, then compare all three targets.
- **Privacy.** Evidence holds terminal text and captures. Exclude
  sensitive regions before inference. Apply the access and retention
  policy of the source (D9).
- **Release checks.** No personal path in a tracked file. ASCII outside
  the design. `make check` exits 0.

## 12. Questions for S1

1. Interval: twisted pairs only, or Dedekind equality dimensions plus twisted pairs for directed steps (section 2.1)?
2. Minimum base: accept the table in section 3 as the limit, with text, naturals and lists as base data?
3. Providers: outside the language with a simulated provider first? Is a macOS provider (D9) in this repository, later or never?
4. Safety: accept the reading that provider failures are values and every program is total?
5. Executions: does a proof cover one run over recorded provider responses? Which values are public?
6. Arithmetic: fixed-point integers with a stated rounding rule, or exact rationals with an integer square root? What is the largest dimension?
7. Text: which characters does `PrintableSingleLine` admit: printable ASCII, or Unicode with a category rule?
8. Tickets: how should static one-use checks and the provider gate divide the work? D6 always requires the gate at delivery.
9. Model calls: recorded data outside the proof (D5)? Does a program need a budget for them?
10. Hash: one function for definitions and traces, or separate functions?
11. Database: SQLite in one file or a libSQL (Turso) file? Should the stored definitions be usher-lang or TypeScript (section 2.2)?
12. Wasm executable: a WASI preview 1 command, or a core module with explicit host imports? How does it relate to the WASI 0.2 component?
13. Native C11: which C profile, and which undefined-behaviour checks gate the output?
14. Agent use: confirm that prices and endpoints wait for S14?

## 13. Sources

- [The design](../design/DESIGN.md), kept byte for byte below the
  template header. The supplied PDF and the Markdown copy have the
  same nine section headings.
- Section 1 records the project requirements and choices of 2026-12-15.
- The [kit guide](host/README.md) and the
  [type former catalogue](../formers/FORMERS.md).
- Section 8 proposes using [WHIR](https://eprint.iacr.org/2024/1586)
  for execution proofs.
