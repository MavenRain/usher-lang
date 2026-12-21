# Validation

## Current gate

Run `make check` from the repository root with the [pinned tools](../PIN).
TinyCC builds the compiler and the C tests. Clang checks the sources
with warnings as errors. The C driver records calls, results and
diagnostics in `build/check/commands.txt`. It keeps the Wasm modules,
inputs and expected answers beside that file. The separate S9
pass writes `build/check/run.txt`. The native and component
passes keep separate files and command logs in `build/check/native/`
and `build/check/component/`. Execution proofs use
`build/check/execution/`. The local tools keep inputs and replies
under `build/check/tools/`. The local guard check writes MCP
handshakes, HTTP fixtures, counts and the release check under
`build/check/guard/`. Use only private synthetic inputs.

| Check | Current result |
|---|---|
| Parser and original checker refusals | 9 and 19 |
| Former lowering examples now refused | 5 |
| Safety and kernel refusals | 38 and 107 |
| Accepted kernel files | 43, no exports |
| Cell library and client | Both check, no exports, 33 refusals |
| Terminal library and client | Both check, no exports, 72 refusals |
| Search library and client | Both check, no exports, 72 refusals |
| Finite query library and client | Both check, no exports, 24 refusals |
| Interaction library and client | Both check, no exports, 24 refusals |
| Embedding library and client | Both check, no exports, 76 refusals |
| Score summaries and completed calls | Both check, no exports, 8 refusals |
| Finite score charts and archives | Both check, no exports, 10 refusals |
| Ticket and literal library and client | Both check, no exports, 63 refusals |
| Simulated delivery library and client | Both check, no exports, 76 refusals |
| Reader exchange library and client | Both check, no exports, 59 refusals |
| Worked request library and client | Both check, no exports, 41 refusals |
| Gate and trace observations | Library and client check, no exports, 24 refusals |
| Reader and control selections | Library and client check, no exports, 14 refusals |
| Indexed records, scheduled checks and session views | Library and client check, no exports, 18 refusals |
| Completion probes | Library and client check, no exports, 4 refusals |
| Provider observations | Library and client check, no exports, 3 refusals |
| Exact cosine | 4131 checks |
| Executable test files | 10 examples and 6 safety files |
| Explicit evaluations | 88 |
| Lowering | 16 files, 56 entries |
| Wasm | 16 modules validated |
| Evaluator compared with Wasm | 3079 calls, 0 mismatches, 0 traps |
| Wasm draft | 3 policies, 2015 results and traces, 0 mismatches, 0 traps |
| Provider laws | 8 named refusals through files and SQLite |
| Native scalar calls | 3091 comparisons across 17 modules and 61 entries |
| Native draft | 3 policies, 2015 results and traces |
| WASI 0.2 draft | 3 identical nested cores, 2015 results and traces plus 24 boundary cases, 0 mismatches, 0 traps |
| Component laws | 7 named refusals in the checked model |
| Execution laws | 6 laws, empty proof ABI and 7 named refusals |
| Machine records | 12305 checks across the applicable targets |
| Execution arguments | 124 scalar and 81 draft proofs from the comparison inputs, plus focused controls |
| Local tools | 93 command calls, 4 graded examples, 64 MCP replies and 9 measured source files |
| Local discovery and guard check | 1 release law, discovery and OpenAPI checks, 2 MCP handshakes, 20 prices, 3 HTTP and 1 counts fixtures |
| Direct writer limits | 3 boundary calls and 3 refusals |
| Other checks | ASCII, intervals, 11 IR checks, 9 lowering checks, 9 resource checks, domain and review passed |

Read [the kernel rules](KERNEL.md) and [entry safety](SAFETY.md) with
the tests. Run `build/langc check test/cube/univalence.lang` to check
the equivalence proof. The negative controls in `test/cube/expect.txt`
and `test/safety/expect.txt` require the named errors. Safety and IR
refusals also go through `ir`, `abi` and `build`. A failed build must
leave an existing output intact.

The S0 entry set changed. The old closure, lazy application, proof
overflow, list spine and tree files are refusal cases. Three extra
Wasm modules from the kit left the comparison. Six safety modules
joined it. The gate uses the full product of ten Nat inputs and two
Flag inputs at the corresponding argument types. It also repeats the
scalar fixtures on both sides. A missing result, trap or diagnostic
on a successful call fails the test. The old grid allowed two traps
to agree. Its count measures a different set of calls.

The old `addPrice 18446744073709551615 1` input remains. The raw sum
in `test/safety/add.lang` gets `SAFETY_OVERFLOW`. The checked sample
returns zero and reports failure through `added`. On `0 0` it returns
zero and reports success. The product of 4294967295 and 4294967297
fits exactly. Squaring 4294967296 selects the failure arm. Both
controls run in the evaluator and Wasm.

## S4 cells and finite observations

Run `build/langc check formers/cells.lang` for the [library](CELLS.md).
After `make check`, `build/gate --cells` repeats the library and client
cases. It writes `build/check/cells.txt`. The driver checks the library,
then adds the [client](../test/cells/use.lang) to the source. It checks
the combined file and requires empty IR and ABI output. For each
[negative case](../test/cells/expect.txt) it appends just that fragment
to the combined file. Both the file and the store must refuse the
expected definition with the expected code.

The cases cover cell and dual equations, missing evidence, both coding
directions, reachability, invalid updates, observers and both directions
of exactness. Constant functions detect the wrong order on the right.
The report tests cover all four inputs, the empty context, both sides
of a word and the loss of source tags in the projection. A separate
group in `test/cube` adds four accepted files and 15 refusals for
dependent cases, bounds, substitution and affine use.

## S5 terminal simulator

Run `make check-terminal` for the [simulator](TERMINAL.md) alone.
It uses the same driver as the full gate. It writes
`build/check/terminal.txt` and assembles the dependency list in
[the driver](../test/gate.c). It checks the library first, then the
combined program. It requires empty IR and ABI output. For each
[refusal](../test/terminal/expect.txt) it adds one bad fragment
and checks the code and definition name in both the file and store.

The clients check legal prefixes, endpoint reuse, routes and epochs,
sets of histories, observers, reindexing and the scope of each bound.
They cover both sources, absent and empty text, pane crops, selection,
missing coverage, redraws, all seven failures and the simulated budget.
Five new kernel files and 17 refusals exercise the underlying rules
for data, decisions and dependent sum elimination. These 17 cases
name the failing definition in the third column. The driver checks
that name for both file and store refusals.

## S6 search and interactions

Run `make check-search` for the three [search](SEARCH.md) suites.
The driver saves `build/check/search.txt`. It checks the complete
library together, then each part alone and with its client.
Each program with its client must have empty
ABI and IR. For each [search](../test/search/expect.txt),
[finite query](../test/finite/expect.txt) and
[interaction](../test/calls/expect.txt) refusal it appends one
fragment. It checks the code and the failing definition through
both the file and SQLite paths.

The cases include two reads at one key, a tab change between survey
and read, and a budget shared across keys. They test access to
records before a reply and after expiry. They check paths for all
rows, including empty evidence. The finite cases distinguish a
changed input at an old key from a change of index. The call cases
keep the result and the final history separate. See the
[limits on observations](SEARCH.md#finite-observations).

## S7 embeddings and choice

Run `make check-embedding` for the [Q6 test](../test/score.c) and
the three [embedding](EMBEDDING.md) suites. The driver records
the compiler calls in `build/check/embedding.txt`. It checks all
libraries together in `embedding-all.lang`. It also checks each
library and client with its prerequisites. Each assembled client
has empty ABI and IR. The [embedding](../test/embedding/expect.txt),
[summary](../test/summary/expect.txt) and [chart](../test/slots/expect.txt)
refusals require the precise error code and declaration on both
the file and SQLite paths.

The arithmetic cases include signed extremes, both parities at
ties, near ties and a decimal check of the rounding interval at
each dimension. The clients check policies, reservations, replay,
roles and same-length revisions. They retain ties and test removing
one occurrence. They check mandatory conditions, no embeddings,
separate ranks and membership in a frozen shortlist. The finite
proofs include every slot of a three-score chart.

## Tickets and literal input

Run `make check-authority` to repeat the [authority checks](AUTHORITY.md).
The command log is `build/check/authority.txt`. The clients check
issuance, fresh use IDs, conjoined pins, transported route evidence
and spending after success or refusal. They exercise old epochs,
replacement panes, missing prompts and changed runs. The literal
cases check static evidence and whole byte sequences. The
[refusals](../test/authority/expect.txt) name each failing declaration
and error. An accepted library and client have no executable entries.

## Simulated delivery

Run `make check-delivery` to repeat the [delivery checks](DELIVERY.md).
The log is `build/check/delivery.txt`. The library uses the search
library, the history extension decision and the four authority files.
The [client](../test/delivery) checks moves, the live gate and the
spent book. It follows one request through unrelated events. It checks
both traces for a lost reply and a fresh issue before submit. Each
[refusal](../test/delivery/expect.txt) appends one control to the
passing program. The file and SQLite checks require the same error
and declaration. The combined proofs have no ABI or IR entries.

## Reader exchange

Run `make check-reader` to repeat the [D7 checks](READER.md).
The log is `build/check/reader.txt`. The [client](../test/reader)
uses two checked reads and a recorded answer. It tests the exact
optional facts, comparison of kind alone, arbitrary consumers, the
dependent square and its four faces. The [controls](../test/reader/expect.txt)
include mismatched records, failed projections and incorrect faces.
Both the file and SQLite checks require the named error and declaration.
The combined program has no ABI or IR entries.

## Worked request

Run `make check-worked` to repeat the [D8 checks](WORKED.md).
The log is `build/check/worked.txt`. One [client](../test/worked)
checks the frozen catalog, the chosen member, both inspections,
the draft, the five events and the independent read. It keeps the
actual outcome through readback. Each [control](../test/worked/expect.txt)
adds one declaration to that client. The file and SQLite checks
require the same error and declaration. The ABI and IR are empty.

## Finite observations of delivery

Run `make check-protocol` for the [S8 images and laws](OBSERVATIONS.md).
The log is `build/check/protocol.txt`. The gate builds each client
from its dependencies and checks every control through a file
and a fresh store. It requires the named error and declaration.
Neither the ABI nor the IR contains the proofs.

| Client and controls | Proof erasures with dependencies |
|---|---|
| [Gate decisions and attributable writes](../test/protocol/expect.txt) | 1555 |
| [Selected projections, steps and replies](../test/observations/expect.txt) | 1539 |
| [Full records, scheduled checks and one-use inputs](../test/recordings/expect.txt) | 1515 |
| [Outcomes at legal cuts](../test/completions/expect.txt) | 1347 |
| [Approved descriptions and provider results](../test/providers/expect.txt) | 1343 |

## Core Wasm executable

Run `make check-run` for the [one-draft program](RUN.md).
The [harness](../test/run/check.c) checks the ordinary provider
and its scalar clients. It also reads the same provider bodies
as proof declarations. It checks the laws and all eight
[negative controls](../test/run/expect.txt) by declaration and
diagnostic. It checks the worked observations on the S8 libraries
and histories through the draft audit. The full S8 gate still
checks its own remaining clients. The [lowering proof](LOWERING.md)
explains the relation between the two readings.

This pass stores five programs. It adds callers for 18 provider
definitions and two groups of 6 and 8 policy definitions. It
checks 1754 proof erasures for the worked comparison and 41 for
the provider laws. Each refusal records its diagnostic and
leaves the definition graph empty.

The [C tests](../test/run/cases.c) evaluate the checked residuals
and compare with explicit expectations. They cover four worked
policy cases, 1188 cases with checked arithmetic and indexing,
and 823 cases with an unrestricted policy. The latter include
all 256 byte values, every supported length at the page boundary,
overlap, wide arguments, malformed replies, all seven failures,
changes to the recipient, pins and epoch, and the product of
eight cuts, four modes, two use states and two link states.

Inspect the emitted types, imports, exports, memory and code
with WABT. Run the actual module with the [Node bridge](../test/run-wasm.mjs).
Check the page on entry to each callback and after reentry.
Try a valid empty slice on the closed instance, even after bad
input. Compare both results, the import order and arguments,
remaining page bytes and all 120 private record bytes.
Reject an incorrect policy, a proof operand, an unsafe sibling
and a wrong provider parameter type. A proof and unrelated user
definitions named like private entries leave the module identical.

## Native C11

Run `make check-c11`. It first builds the fresh S9 controls.
The [native tests](../test/native/check.c) compile and run the
actual output three times. Use TinyCC, strict Clang at O2 and
Clang at O1 with AddressSanitizer and UndefinedBehaviorSanitizer.
Require both sanitizer runtimes on the instrumented drafts.
The [compiler's own checks](NATIVE.md#before-output) also apply
to each build.

Check the generated source and its test host together with Clang
before running them. A name match alone cannot check parameter
types, return types or the size of the page. Build the actual
executable from separate translation units.

Inspect an unoptimized object with `nm -g -P`. Disable stack
canaries and stack probes for this inspection alone. Check every
definition and undefined name against the interface. The linked
executables keep their normal runtime support. Optimizers may
introduce library operations such as `memcpy`. These are separate
from the two host readers. Check that extra proofs and user
definitions with private names leave the draft source identical.
Compare the scalar source with and without its added equalities.

Repeat all 3079 scalar comparisons. Add [ten inputs](../test/native/calls.txt)
for names, checked word arithmetic and the sixteenth argument.
Two invalid Flags must fail in the typed evaluator and return
zero in both raw interfaces. The [separate IR test](../test/native/bounds.c)
reaches 4096 locals, expression depth 32 and block depth 96 in
one function. Compare it with a [source reference](../test/native/deep.lang)
on both flags and check raw rejection on a third word. Refuse
one more local or one more level of either kind before output.
Both writers also run the eleven [IR checks](../test/ir-check.c).

Check the [native laws](../test/native/laws.lang) in the worked
S9 context. Require all three [false claims](../test/native/expect.txt)
to fail by declaration and code. Keep the output marker after a
bad policy, proof input, unsafe sibling, invalid switch or I/O
error. Test a missing validator, a runner reporting a trap and
two compilers that produce no executable. Build a file starting
with a dash in a directory with a space. An existing sibling
ending in `.tmp` must survive a successful C build.

Use the same provider interpreter, explicit expectations, 2015
inputs and Wasm modules as in S9. The [C host](../test/native/host.c)
starts one child per row from a parent that has never entered the
program. It checks zero initialization, fills the page, replaces
it during callbacks and tests reentry and repeat calls. Compare
the complete traces and records, including both losses and all
refusal paths above. See the [safety and preservation proof](NATIVE.md#why-the-translation-is-safe).

## WASI 0.2 component

Run `make check-component` to run the core and C11 checks and
then the [component gate](../test/component/check.c). The tools
and C library are in [PIN](../PIN). The [contract and proof](COMPONENT.md)
give the host assumptions and local bounds.

Check the [model](../test/component/model.lang) and [laws](../test/component/laws.lang)
with the worked S9 declarations, including the provider read
in proof mode. Require no exported proof and all seven
[false claims](../test/component/expect.txt) to fail at the named
declarations. Check all three policies and compare the entire
component before and after adding a checked proof to `anyDraft`.
The old output must survive bad policy types, a proof operand,
overflow, invalid options, I/O errors and four tool faults.
Also check an existing `.tmp` sibling on successful publication.

Use `wasm-tools` to validate the binary and check the
[world](../component/world.wit). Compare the extracted WIT with
the parsed source. Only the package and world labels change to
`root:component` and `root`. Reject a bare core and a world that
changes only the return type. Decode the first section length
and compare its complete body with the S9 module. Match the
rest of the envelope with the separately parsed adapter.

Run the actual component twice per input with a fresh instance
each time. Use the Wasmtime C API from both TinyCC and a strict
Clang build of the [host](../test/component/host.c). The latter
enables ASan and UBSan for the test code. The installed engine
is a separate library. Require both readers at link time.
During callbacks replace the caller's original buffer and try
a nested call at the busy guard. Check the pending prefix of
each reader before it returns. Call the actual export again
after completion and require `changed` with no second journal.

Use the checked [evaluator controls](../test/run/cases.c),
the standalone core and native C11 on the same private rows.
Check all 4 `reviewThis`, 1188 `wordPolicy` and 823 `anyDraft`
cases. The [24 extra cases](../test/component/edges.h) give
separate WIT and core inputs and explicit decisions. They test
high identifier bits, present zero pins, malformed words that
could otherwise impersonate valid replies, and overlap with
adapter storage. Compare the whole reconstructed record, both
callback positions, the exact observation sent to `events`,
attempts at reentry, the first result and the repeat. Missing
or extra rows, traps and unexpected diagnostics fail the gate.

## Execution proofs

Run `make check-execution`. It runs the component and both
earlier targets first. Use the resulting
[recording](EXECUTION.md#try-it) to try the offline commands.
There are no live readers. The execution driver records checker
and CLI calls in `build/check/execution/commands.txt`. Its fresh
session directory contains private synthetic proof products.

Check the [six laws](../test/execution/laws.lang) over the
recorded views and require an empty ABI. The seven false claims
must fail with `CUBE_TYPE` at the named declaration. Include
both pending reads, both failed reads, the two private outcomes
of a lost reply, refusal on a closed session and zero model
budget. A wait gives no completed proof.

The TinyCC tests check hash vectors, field operations, direct
polynomial evaluations, folds, repeated queries, authenticated
paths, word operations and binding to dependencies. Compare the
public circuit to the one with private inputs. On the receipt
case there are 627503 rows including the two SHA3-384 commitments.
Check 15 complete recordings and 60 changes. Exercise a complete proof
and two wrong trace lengths through the command line. Reopen both
commitments and check rejection under a different entry. Protect
existing files.

Read the [comparison inputs and answers](../test/execution/grid.c)
from the preceding gates. Compare hosted C11 on the extra 24
component boundaries too. Build the machine constraints for
both scalar targets on 3091 cases and three direct controls.
For the direct writer boundary use the checked `deepLimit` source
reference. The separate S10 test checks the hand-built IR itself.
For drafts use all three targets on the 2015 cases and 24 extra
ones. Check the original typed and raw inputs, ordered callbacks,
journal and result. Require every row and exact end of input.

The optimized C cross-check proves one case for each scalar entry
and target. For drafts take one per batch, target, stopping point,
insertion bit and caller outcome present in these inputs. This gives
205 proof checks, each with both openings. Separately prove the
15 focused recordings, repeat the receipt with fresh secrets and
prove the large division example on a larger domain. Change public
fields, proof messages, Merkle paths, openings and lengths. Require
the unmodified proof to pass again. These tests complement the
[argument](ARGUMENT.md) and [security analysis](SECURITY.md).

## Local tools

Run `make check-tools` for the [file and pipe interfaces](TOOLS.md).
The TinyCC client runs the actual compiler. Check every
[example](../SKILL.md) for canonical bytes, types, counts and
exports. Evaluate the scalar boundary cases. Compare both spellings
of the surface example, including its comments, applied result and
all four stored hashes. Check scope when two binders use the same
spelling for different types. Require a false proof behind a type
alias to fail even though the alias hides the law from the count.

Use an independent SQLite JSON reader to inspect the reports.
Check integer counts, the failing declaration, code, message,
hint and exit status. Cover a lexical error, a partial parse,
a late proof failure, unsafe entries and file errors. Exercise
the source bound, the nesting limit, a long application spine
and a large group of binders.

Keep two real pipes open during the MCP exchange. Wait for each
reply. Check initialization, tools, notifications, escaped text,
malformed requests and recovery after a long line. Test both sides
of the size, depth and value limits. Check a full-size formatted
reply, EOF and a closed reader. The normal gate verifies the
measured files. See [the separate recount](TOKENS.md) for the
local rank file and token IDs.

## Local discovery and guard check

Run `make check-guard` or the full `make check`. Check and format
[the release law](../test/guard/release.lang). Its four cases cover
both freshness and confirmation. Only the last case returns the
exact price and report. This law describes a model. The C checks
exercise the [local handler](../src/guard/guard.c) separately.

Check the [discovery files](DISCOVERY.md) with an in-memory SQLite
reader. Reject duplicate keys. Match both MCP handshakes and tool
lists, the funding link, terms, request bounds, headers and example
bodies. Compare the checked release report, three complete HTTP
responses and one set of counts under `build/check/guard/`. The
fixtures contain only synthetic data.

The client tests every whole-cent price from 1 to 20. Change the
approved bytes, price, clock, ledger and each byte of the mock field.
Exercise expiry, replay, payment refusal and uncertain settlement.
Try a missing pin, two pins, a different spelling of a valid move,
an unknown name and an oversized request. Check what each caller
can see and which counters change. The gate does no registry lookup
or payment. It does not certify a public registry or payment protocol.

## Checked storage

The following counts cover the gate through S8. The executable
pass above uses its own corpus.

`make check` runs seven SHA-256 vectors. It runs the C storage tests
in fresh directories under `build/check/`. See [the format](STORAGE.md)
and [the tests](../test/store.c). Use `build/gate --store` after the
full gate to run just the focused transaction cases. This writes
`build/check/storage.txt`. The full gate uses `build/check/commands.txt`.

| Check | Result |
|---|---|
| Accepted through SQLite | 76 files, including 43 kernel files and seventeen combined programs |
| Stored refusal controls | 799 matching error codes and empty definition graphs |
| Adding fresh callers | 121 definitions reloaded across 16 executable files |
| Stored evaluation | 88 results and 23120 proof erasure checks |
| Focused checks | 563 passed |

The ticket and literal program adds 836 proof erasure checks.
The delivery program adds 1455, including its dependencies.
The reader program adds 1403, including its dependencies.
The worked request adds 1749, including its dependencies.
The five observation clients add 7299. Each combined program counts
its own dependencies. The 94 new transaction checks add the libraries
and clients separately. They try changing the audit count, the caller
reply, the saved report, the schedule update, a slot change and
the provider tape. Each edit violates a named dependent proof.
The tests check rollback, look up the diagnostic, follow references,
rename an observer and use new proofs after export and reopen.
All 469 earlier checks remain.

S7 adds 1675, 1752 and 1762 proof erasure checks. The 60 new
focused checks add the libraries and clients separately. They
exercise dimension, space, score and choice changes. Refused
edits leave the checked graph intact. The tests follow references
through the union and deletion laws, rename a score function,
export and reopen. They use a score and a frozen choice again.
They also check the two finite score presentations. Evaluation
and executable references to proofs must fail.

S6 adds 1338, 1441 and 1063 proof erasure checks. Each assembled
program counts its prerequisites again. The 50 additional focused
checks load all three libraries and their clients in separate
processes. They check references and hashes, reject changes to
mandatory conditions and retain the graph on failure. They rename
a query, export, reopen and use the pairing and domain laws. They
reject a lost gap, a lost answer, a smaller domain, a changed row
type and executable uses of proofs. A fourth store combines the
query and interaction definitions and uses them together.

S5 adds 27 kernel proof checks and 976 checks for the combined
terminal file. That file includes the 145 cell definitions again.
The 26 new focused checks add the library and client in separate
processes. They reject stale reads and changes that ignore freshness
or incarnation. They check dependency closure, rollback, rename and
export. After reopening, they reuse the history proof, compare two
histories, read the epoch and check both sample sources. Evaluation
by hash and a run-time reference to the proof must fail.

S4 adds 20 kernel, 145 library and 34 client proof erasure checks to
the 145 in S3. It adds 31 focused checks. Separate processes add the
library and client. A broken product and a change of source tags each
break a proof and roll back. An incomplete change of a dependency
fails. A complete replacement changes the affected hashes and keeps
the report package hash. After a rename and export, the test checks
old and new proof hashes. It classifies, updates and reads both
packages. It rejects a wrong reading and a run-time use.

The original checker runs first on each refusal. The store must reject
the same input with the same code and a detail ID. The two higher-order
stored evaluations use canonical binder names. The file and Wasm
comparisons keep their original inputs and answers.

The focused cases compare hashes across files, binder names and
renames. Two fixed digests cover a literal and a reference. An
independent SHA-256 calculation checks the 106 and 154 input bytes.
The tests force a conflict at a digest and check the old bytes.
They cover equal-content aliases, types, proof references, a diamond
of callers, removed edges and a late rollback. They check opaque reuse,
transparent rechecking, inferred type changes, `Fin` and division by
zero. A type alias can change a caller's inferred type even when the
alias keeps type `Type 0`. Tests, contracts and proofs can each block
an update. A SQLite trigger counts one changed row on rename. Another
aborts the last dependent write to test rollback after earlier writes.

One reader pins an old version while another process updates two
linked definitions. A main-file copy misses that commit. Reopening
that checkpoint without either side file gives the old value. The test
exports while the WAL still holds it. It moves only the closed file,
checks it through a separate read-only connection, looks up both new
hashes and evaluates both the new and old caller. A second export
cannot replace it. The same cases run with the system SQLite and a
compiler linked with the TinyCC amalgamation described below.

## S1 validation

On 2026-12-15 we checked the S0 kit and ran three separate probes.
The probes used small untracked external fixtures kept outside this
repository. They do not implement a kernel, a codebase store or a
terminal provider.

## Kit gate

`make check` exited 0 on AArch64 Darwin with the [pinned tools](../PIN).
The S1 baseline and closing run gave the same counts.

| Check | Result per run |
|---|---|
| Sample programs | 10 checked, 0 failures |
| Expected parser refusals | 9 checked |
| Expected checker refusals | 19 checked |
| Evaluations | 32 checked |
| Lowering | 10 cases |
| Wasm modules | 13 validated and inspected |
| Evaluator compared with Wasm | 813 cases, 0 mismatches |
| Review and domain regressions | Both passed |

All six original sample commands (including
`make check`) also passed at S0. The checks below keep the overflow
case in view.

## TinyCC host

A fresh TinyCC build emitted 1366 bytes for `examples/entries.lang`.
The evaluator and Wasm both returned 42 for `addPrice 19 23`.
For `addPrice 18446744073709551615 1` both printed `trap`. The
evaluator reported `EVAL_OVERFLOW`. S0 counted matching traps as
agreement. They violate R1. The [capability report](../probe/CAPABILITY.md)
gives the sizes, costs and limits. It records one wrong prediction.
The checker accepted reconstruction of a dependent pair from its
projections. It rejected the false constant reconstruction.

## SQLite

TinyCC 0.9.28rc compiled the SQLite 3.54.1 amalgamation with
`-DSQLITE_THREADSAFE=0`, `-DSQLITE_OMIT_LOAD_EXTENSION`,
`-DSQLITE_DQS=0`, `-DSQLITE_DEFAULT_MEMSTATUS=0` and
`-DSQLITE_DISABLE_INTRINSIC`. Two connections shared one thread.
This test says nothing about sharing a connection between threads.

The fixture used version labels in place of hashes. One transaction
added two definitions and changed both name mappings. The first
reader held its snapshot across the commit. A new read saw both
changes. A second update changed one name, then tried to insert a
duplicate primary key. SQLite returned `SQLITE_CONSTRAINT` (19).
Explicit rollback removed the new row and restored the mappings.

| Observation | Left | Right | Stored definitions |
|---|---|---|---|
| Reader before, during and in the old snapshot after commit | a1 | b1 | 2 |
| Writer partway through the first update | a2 | b1 | 3 |
| Fresh read after commit | a2 | b2 | 4 |
| Reader and writer after rollback | a2 | b2 | 4 |
| Raw main file copied with a live WAL | a1 | b1 | 2 |
| Single-file snapshot from the same live database | a2 | b2 | 4 |

We checkpointed the base, disabled automatic checkpoints and kept
the writer open. The write-ahead log (WAL) held 12392 bytes. We copied
only the main file through its open file handle. For comparison we ran
`VACUUM INTO`. Both copies opened alone and passed integrity and
foreign key checks. Only the snapshot contained the latest commit.
A separate SQLite 3.51.0 client read both new definitions from the
20480-byte snapshot in a fresh directory. A second trial agreed.

Q11 requires a complete single-file export. Finish and verify the
snapshot before handing it off. The main file of a live WAL database
is insufficient. See SQLite's [WAL notes](https://www.sqlite.org/wal.html)
and [snapshot contract](https://www.sqlite.org/lang_vacuum.html).
The [storage tests](#checked-storage) use real checked definitions.

## Interval

We used the errand-lang guest checker and runner for these tests.
The usher-lang kit rejected the typed input at the reversal token in
the auxiliary composition. The kit lacked these rules.

Use the chain 0 < m < 1 in each coordinate, with the second order
reversed. This finite probe exercises the unrestricted product
`3 x 3^op` (all nine pairs, including `(0,0)` and `(1,1)`). The path
view is the first coordinate. The test used the
[pair equations](PLAN.md#21-interval).

| Input | Check | Result |
|---|---|---|
| One pair | Endpoints, double swap and four meet faces | 9/9 |
| Two pairs | Mixed substitution, swap on meet and projected meet | 81/81 |
| Three pairs | A specified box, its cap and its interior | 729/729 |

The pairs `(m,0)` and `(m,1)` project to `m`. After swap they project
to `0` and `1`. This shows two things: swap does not induce a reversal
on a projected equality coordinate, and first-coordinate invariance of
paths is not closed under unrestricted `swap` substitution. See the
[Q1 ruling](../SPEC.md#2-equality-and-the-proof-kernel). Pair `(m,m)`
meets its swap at `(m,m)`, so there is no swap complement law.
However, in the unrestricted product carrier, `(0,0)` and `(1,1)` are
extra closed points that are lattice complements of each other
(`meet((0,0),(1,1)) = zero`, `join((0,0),(1,1)) = one`) and lie on
neither boundary face `zero` nor `one`, so unrestricted `D x D^op` is
not an admissible closed 1-interval carrier for S2.

* Substitute `(join(x,y),swap(x))` for two variables in meet. For
  `x=(p,n)` and `y=(q,m)` the scalar expansion is
  `(min(max(p,q),n), max(min(n,m),p))`.
  Substitute `(swap(y),x)` again. The result
  is `meet(join(swap(y),x),y)`. A function path also checked these
  equations for arbitrary pairs of integers.
* Fill a box by `meet(i,join(u,j))`. At j=0 the base is `meet(i,u)`.
  The sides at i=0 and i=1 are zero and `join(u,j)`. The cap at j=1
  is i. The distributive expansion agreed throughout.
* The external checker also checked the endpoints of a composition
  by `hcomp`, D7's dependent `prefix` square and D8's transport from
  `Ticket u` to `Ticket t` along a path from u to t. A sample indexed
  family preserved a nonce. This did not check a real ticket or gate.

Seven controls changed the second meet coordinate, a substituted
coordinate, the fill, the D7 connection, the transport, a composition
face or the second substitution. The checker rejected all seven.

The external checker uses its own interval with reversal. The finite
box is one example. Neither supplies a general Kan operation on pairs,
and the 9-pair product carrier is not a valid 0-variable closed
1-interval. S2 uses the generated algebra and checks admissible
substitutions inside usher-lang.

## Design source

The design in `design/DESIGN.md` has a copy of the owner-supplied
external source file `terminal-tabs.md` (kept outside this repository).
That file has 30562 bytes. Its SHA-256 is:
`578afc43827dec318aecf9fddf833c288f5812dee5c24351493a7c4b7554714a`.

The last 30562 bytes of `design/DESIGN.md` have the same SHA-256:
`578afc43827dec318aecf9fddf833c288f5812dee5c24351493a7c4b7554714a`.
The 12 lines before the heading "Finding the right terminal" are the
usher-lang preface. They are not part of the source.

The owner-supplied external source file `terminal-tabs.pdf` (also kept
outside this repository) has this SHA-256:
`62fb2a824ee6a917a1c65bea229f3dba2d88a0fe5d6f55406dc83e3ac44f490f`.
S0 compared only the nine section headings between the PDF and the
Markdown copy. It did not compare the body text.
