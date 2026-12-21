# usher-lang status

S1 defines the [language contract](../SPEC.md) and records the
[decisions](PLAN.md#12-questions-for-s1) of 2026-12-15. S2 implements
a bounded proof checker and entry checker in TinyCC. S3 adds
[checked storage](STORAGE.md) in SQLite. S4 adds [finite observations](CELLS.md)
in the proof language. S5 adds a [terminal simulator](TERMINAL.md)
written in usher-lang. S6 adds [search and interactions](SEARCH.md).
S7 adds [embeddings and choice](EMBEDDING.md).
S8 checks [tickets and literal input](AUTHORITY.md),
[simulated delivery](DELIVERY.md), [reader exchange](READER.md),
the [worked request](WORKED.md) and [finite observations](OBSERVATIONS.md).
S9 builds a [simulated draft](RUN.md) as a core Wasm executable.
S10 emits [hosted C11](NATIVE.md) for the scalar entries and draft.
S11 wraps the same draft module in a [WASI 0.2 component](COMPONENT.md).
S12 adds [execution proofs](EXECUTION.md) for all three targets.
S13 adds [formatting, JSON diagnostics and a local MCP server](TOOLS.md).
S14 prepares [discovery and funding files](../llms.txt). It tests
[one priced check](DISCOVERY.md) locally with synthetic requests.
Start with the [sample](../README.md#try-the-sample) or one of the
[four checked examples](../SKILL.md). You can also reproduce the
[token comparison](TOKENS.md).

## What runs

The [kernel](KERNEL.md) checks proof declarations with the same parser
as executable definitions. It checks pair substitution, paths, dependent
transport, tubes, filling, Glue, univalence and local truncation. The
Q1 ruling keeps swap on pairs. A path can read only first coordinates.
The tests include general D7 consumers, D6 proposition laws and D8
transport with affine use. Proof declarations have no run-time exports.

The [cell library](../formers/cells.lang) checks unary writer cells
and their duals. A package supplies the laws and the evidence for a
finite class type. The tests include noncommuting updates, two-sided
contexts and a dual with two observers. For one fixed proposition at
compatible revisions, observing only the two pooled bits gives exactly
four classes. The original words retain their sources.

The simulator checks legal event prefixes, focus epochs and reuse of
endpoints. The kernel checks `isSet Hist` and that the event log
determines a legal history. A behaviour can observe selected histories
with a finite chart of answers. A recorded sample can retain its source,
target and payload through a change to the surrounding log.

Survey reports coverage gaps. Resolution can fail without changing a
tab. A visit can select a tab and still fail on reinspection. Reads
check target identity, scope, visibility, time and revision. The
simulator crops pixels and keeps unavailable text distinct from an
empty string. Model tests account for a bounded exchange of synthetic
bytes. These operations compute in proofs. They make no host calls.

Search freezes evidence for every surveyed key. The kernel checks
`locatePair` at the whole rows type. Reports about a condition must
fit the selected scene, scope, time and revision. A conflict cannot
satisfy a mandatory condition. The D6 relation keeps each actual
answer and final history. Return locally truncates the path of this
pair. Both unit laws and associativity hold for the whole relation
with its proof of legality.

The simulator checks query and document recordings against their
space, source and budget. The kernel validates signed 16-bit vectors
and computes exact rounded cosine scores. The proof of `bestUnion`
covers arbitrary lists from one space. The tests keep every winning
reference, remove a stale winner and rank only supported targets.
One frozen membership witness suffices to choose a target.

The simulator checks ticket issuance, transport and shared use.
It distinguishes showing a pane, requesting focus and observing
the current recipient. A single decision checks the sole recipient,
epoch, liveness, unspent use ID and every provider guard. It spends
the ticket even on refusal or a lost reply. The trace proves which
writes belong to this request. Literal input admits printable ASCII.
Observed text keeps its wider range. A separate submit needs another
read and a new ticket.

Two readers can agree on a prompt kind even if the highlighted
labels differ. The comparison keeps both private recordings. A
consumer of the agreed facts can use either reader. The tests check
all four faces of the dependent square. Agreement gives no guarantee
of truth.

The worked request chooses B from one frozen shortlist. A has the
best topic score but no question. The inactive tab C has a title
and an unresolved read. The client checks a menu and then a composer
at B. It simulates a draft, reads B again and leaves the text for
review. It checks all five intervening events in D8.

The S8 clients pass finite images with their laws. They compare
gates at listed cuts, count writes to one request and distinguish
the caller's reply from the provider's tape. Reader choices and
completed calls use selected slots. A full record needs a chart
and proof that the value fits. Reopening a stored proof never
recreates an issuer, ticket or continuation.

The [entry checker](SAFETY.md) rejects unsafe programs before evaluation
or lowering. Checked arithmetic
and indexing give results the program can handle. The old overflowing
definition fails to check. The [gate](VALIDATION.md) treats every trap
as a failure.

The Wasm `run` driver combines a bounded policy and checked
provider entries. Two imports supply synthetic observations.
The module spends on every attempt, including refusals and
uncertain outcomes. It can insert one literal of up to 32 bytes.
The [lowering proof](LOWERING.md) relates the checked decisions,
private record and caller result to the emitted instructions.

The [C writer](../src/c11.c) uses the verified scalar IR.
The native draft has a private book and one page per linked
image. The compiler checks the actual source with TinyCC, strict
Clang, ASan and UBSan before releasing it. See the [C safety
argument](NATIVE.md#why-the-translation-is-safe) and [comparisons](VALIDATION.md#native-c11).

The component imports two typed readers and exports one entry.
It gives the simulator host the outcome and a private journal.
The [component tests](VALIDATION.md#wasi-02-component) check
the WIT surface and the nested module. They run all three policies
in Wasmtime, including refusals and lost replies.

The offline prover and verifier use one recording format. The
public inputs are the program hash and two commitments. The
prover checks a completed scalar call or draft, including the
checked provider, reader order, private decision and caller result.
A refusal has a proof. A waiting callback has no final result.
The [STARK with WHIR](ARGUMENT.md) includes the SHA3-384 openings
in its constraints. The [security argument](SECURITY.md) gives
conditional zero knowledge and post-quantum bounds. The proof
only checks consistency with recorded data. See the
[validation cases](VALIDATION.md#execution-proofs).

The store keeps resolved syntax, types and checked core terms.
Use `--db` to add or replace definitions, rename a binding, query
the graph, evaluate by name or SHA-256 hash and export one portable
file. Readers see complete versions. An update must satisfy the
affected tests, contracts and proofs. See [replacement rules](STORAGE.md#replacement-rules)
for when to supply all callers. See [validation](VALIDATION.md)
for the rollback, replay and live WAL checks.

## What S1 tested

* The [host probe](../probe/CAPABILITY.md) measured word sizes,
  checked 64-bit boundaries and validated a Wasm module.
* A TinyCC build of SQLite kept a reader on a complete version across
  a two-definition update. A failed update rolled back. A main-file
  copy missed a live WAL commit. A consistent single-file export kept it.
* A finite model exercised twisted pairs for every dimension. A separate
  checker accepted examples of substitution, composition, the D7 meet
  square and D8 transport. See [validation](VALIDATION.md) for limits.

## What remains

Some open compositions remain as typed terms until a face or family
computes. See [the kernel limits](KERNEL.md#limits). The checker
does not supply a general canonicity theorem. The finite proofs cover
the [S4 presentations](CELLS.md), [S5 observers](TERMINAL.md#finite-observations),
[S6 charts and call programs](SEARCH.md#finite-observations),
[S7 score observations](EMBEDDING.md#finite-observations)
and [S8 delivery and reader observations](OBSERVATIONS.md).
Richer observations need new proofs. No finite bound on arbitrary
histories, queries or completed relations follows. The relation
accepts ordinary result types. The affine checker keeps its own
abstract interaction type.

On 2026-12-16 the owner chose the in-language simulator for S5.
This settles the S5 order left open in [Q3](PLAN.md#12-questions-for-s1).
Keep [both provider scopes](../SPEC.md#7-completed-interactions-d6).
Whether to build a macOS binding, where and when remain open. There
has been no desktop operation. The budget exhaustion failure is still
open. The completed relation records ordinary views and outcomes.
Only the affine operations can pass on a ticket or the book.
The simulated decision gives no host guarantee.

The first executable covers one simulated draft. Search, ranking
and the other proof clients have no general executable lowering.
Independent review of the execution argument and implementation
remains open. No security level for the real hashes is certified.
The MCP tools take source only and remain free. The registry entry,
OpenAPI description and price are proposals. The guard demo has no
listener. It measures no real traffic or payments. Any public action
needs fresh explicit approval.
