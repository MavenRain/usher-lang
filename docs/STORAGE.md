# Checked SQLite storage

See [the sample](../README.md#try-checked-storage) and
[commands](#commands). This file specifies the format used by
[the store](../src/store) under R7, R8, Q10 and Q11.

## Definition encoding, version 1

A definition ID is the lower-case hex SHA-256 digest of one byte
sequence. The input consists of the literal ASCII bytes
`usher.definition.v1` followed by three frames in order. A frame
starts with its byte length as an unsigned big-endian 32-bit integer.
There is no terminating zero or padding. Integers below are unsigned
and big-endian. Tags are single ASCII bytes. A digest inside a tree
is the 32 raw bytes, in digest order.

1. The **syntax** frame starts with `D` for an ordinary definition or
   `P` for a kernel proof. It gives the written type and then the body.
   Record an omitted type as `-`. Preserve explicit annotations.
2. The **signature** frame starts with `usher.type.v1`. For `D` append
   `D` and the checked type in normal core form. This includes the
   result type even when the checker inferred it. For `P` append `P`
   and the resolved syntax of the required proof type, including the
   `Proof` marker. Proof signatures compare by resolved syntax.
3. The **core** frame for `D` gives the elaborated type and body in
   that order. This records the checker's choice of operation and
   instance. For `P` it is empty. Replay the resolved proof in the
   separate kernel. A proof never supplies executable code.

The syntax tree uses these tags and fields.

| Tag | Fields in order |
|---|---|
| `-` | No node. Only for an omitted type or a bare lambda parameter. |
| `v` | Bound variable, 32-bit de Bruijn index. |
| `g` | Global reference, target digest. |
| `p` | Primitive, one frame of ASCII spelling. |
| `n`, `u` | Nat literal or universe, 64-bit value. |
| `a` | Function and argument. |
| `l`, `f`, `s` | Lambda, function type or dependent pair. Domain then body. |

Resolve a variable in the innermost scope first. The nearest binder
has index zero. A binder scopes only over its body. An unnamed arrow
also adds one level. On read, give each level a fresh internal name
that source text cannot use. Resolve globals before hashing. Never
encode a user name, file path, comment, position, pointer or row ID.

Core uses the same rules for binders, variables, globals, literals,
universes and applications. Its operation tag is `o`, followed by
the operation number, instance, field and argument count as four
32-bit integers. Append the arguments from left to right. Version 1
fixes the zero-based [Op and Carrier orders](../src/front/core.h)
from S2. Changing those numbers requires a new version. Trap terms
and kit families have no encoding.

The [cell library](CELLS.md) uses proof definitions. Its data forms
use the existing primitive names in version 1. The checker rebuilds
their proof terms from resolved syntax. The kernel's in-memory tags
and free variable sets never enter a frame. The library can be stored,
reopened and used by a second file. Evaluation still refuses a proof.

The [terminal simulator](TERMINAL.md) follows the same rule. S5 uses
the existing primitive frame for proof syntax, including `Target`,
`Text`, `natEq`, `fin` and `fold`. The elaborator checks the arity and
the types again on replay. The new decisions, dependent sum cases
and target fields have no new core operation numbers. An old ticket
still uses the same target index. No proof has a Wasm export.

[Search and interaction](SEARCH.md) use the same version 1 frames.
Store the library before its clients. A later process can use a
renamed query and the pairing law after export. Replacing a verdict
test can invalidate a proof even if the type is unchanged. An invalid
replacement rolls back the definition graph and keeps the refusal
detail. The database stores definitions. Keep private model inputs
and replies out of shared sources and logs.

[Embedding proofs](EMBEDDING.md) use the same primitive frame.
The eight new spellings end in `?`. None was a legal name in S6.
Store their exact bytes. On reload the checker validates the indices
and replays the reductions. The coordinate tree, wide products and
checker caches never enter a frame. The score and selection functions
are proof definitions. Query references by hash after renaming
`similarity` and use the checked definition again after export.
An attempt to evaluate the proof still fails with `REFUSE_ERASURE`.

Write a tree in preorder. Expand sharing at each occurrence. Keep
distinct occurrences, even with equal hashes. The name table gives
each live binding a stable slot. Outside the hash, keep the target
slot for each global occurrence in syntax order, then core order.
Two names can have the same content. Replacing one must leave uses
of the other alone. The checker records body use separately from
these routes. Compare all three frames on a hash hit. A different
frame is a conflict.

Test and contract roles belong to the live binding. The same checked
Flag can serve as a value or as an obligation. Diagnostic IDs use
`usher.detail.v1` and three frames for the code, definition and
message. Execution commitments belong to a separate domain and slice.

## Commands

Run `make build` with TinyCC, the SQLite headers and the SQLite library.
The Makefile uses `-lsqlite3`. Set `SQLITE_CFLAGS` and `SQLITE_LIBS`
as make variables for another installation. Use this checkout's compiler.

```text
build/langc --db FILE [--namespace NAME] add PROG [--test NAME | --contract NAME]...
build/langc --db FILE [--namespace NAME] rename FROM TO
build/langc --db FILE [--namespace NAME] query FORM KEY
build/langc --db FILE [--namespace NAME] eval KEY [ARGS...]
build/langc --db FILE export NEW_FILE
```

`add` creates a store if needed. Use a dedicated path. The default
namespace is `main`. A namespace name is one identifier of at most
255 bytes distinct from a hash. A definition name has the same limits
and cannot be a primitive or domain name.
A new definition can use earlier definitions in the file and existing
names in this namespace. Supply replacements in dependency order.
Forward references and cycles fail.

`rename` changes one indexed name row. It reads no callers. Their
hashes, routes and roles stay fixed. An occupied destination fails.
The next input must use the new name.

### Queries and evaluation

Give a name or all 64 lowercase hex digits of a definition ID. Lists
are sorted by name. An empty list prints nothing. A missing key is
an error.

| Form | Result |
|---|---|
| `hash` | Definition ID. |
| `name` | Current names with this ID. |
| `type` | Resolved type. References in kernel proof types use `#` and the target ID. |
| `refs` | Direct dependencies with `opaque` or `transparent`. |
| `callers` | Direct users, including uses in types and proofs. |
| `dependents` | All transitive users, once each. |
| `matches` | Live names with an identical signature frame, including the key itself if live. |
| `detail` | Recorded diagnostic for a detail ID. |

Graph queries use current bindings in the chosen namespace. A name
selects one binding. A hash selects every binding with those bytes.
Objects and details are shared across namespaces. An old object can
have no remaining name. Its type and evaluation remain available.

`eval` follows immutable target hashes. It reconstructs and rechecks
the entire closure, compares all three frames and runs the evaluator.
It needs no source file. Printed bound variables may have fresh names.
The separate proof kernel has no executable entry.

### An update with obligations

Save this text as `build/price.lang`.

```text
def price : Nat := 3
def passes : Flag := natLe 2 price
def ceiling : Flag := natLe price 5
def witnessPrice : Eq Nat (natSub price 4) 0 := refl
```

```text
build/langc check build/price.lang
build/langc --db build/shop.db add build/price.lang --test passes --contract ceiling
build/langc --db build/shop.db query refs witnessPrice
```

The last command prints `price transparent`. The proof uses `price`
in its type. Now replace the input file with `def price : Nat := 4`
and repeat `add` without the role options. The three obligations pass.
Trying `1` fails the test. Trying `6` fails the contract. Trying `5`
passes both and fails the proof. After each failure, `eval price`
still returns `4`.

A test or contract is a named, zero-argument `Flag` entry. It must
evaluate to `flagYes`. Its references identify what it checks.
Declare the role when supplying the entry. The binding keeps the role
across updates and renames. The checker also tracks definitions ending
in `Eq` and declarations marked `Proof`. A replacement cannot silently
remove a role. Executing an obligation counts separately from typing
it. A false test can fail even when its typing was reused.

A refused update rolls back the names, objects, roles and references
together. The compiler prints the error code, subject and constraint.
It records the diagnostic separately after rollback and prints its
detail ID. Use `query detail ID` to read it later. Input locations use
the label `input` so moving the file preserves the ID. Usage and file
errors are outside this mechanism. A database failure can prevent
recording a detail.

## Replacement rules

The writer starts `BEGIN IMMEDIATE`. It follows the old caller edges
to find the obligations, even when the proposed edit drops an edge.
It checks dependencies before users in the proposed graph. It checks
the resulting program through [entry safety](SAFETY.md) and lowering
before making the new bindings visible. A reader uses one snapshot.

* An opaque use needs only the callee's type. For example, a direct
  alias can share the admitted residual. If the callee's type stays
  fixed, rebind the checked core and rehash the alias. Skip its typing
  check even if the input repeats the same resolved syntax.
* The evaluator reports callee body use during conversion and R1
  admission, including a cached value. The kernel reports proof use.
  Such edges are transparent. Recheck them after a body change.
  A new `Fin` bound can invalidate an index. A new zero can invalidate
  a division. Recheck affected proofs and run affected tests and
  contracts in either case.
* If the signature changes, supply every old transitive dependent in
  the same input. Check them all, including callers whose new bodies
  drop an old reference. This rule also applies when `def name := term`
  gets a different inferred type. A missing caller gives
  `STORE_INCOMPLETE`. No general type search is performed.

The summary counts newly checked or directly supplied roots as
`checked`. For users of changed targets, `rehashed` counts the new
encodings, `rechecked` counts repeated typing checks and `reused`
counts saved typing checks. A shared caller counts once. The remaining
fields count affected tests, contracts and proofs. Loading prerequisites
is separate. Reuse still runs admission and lowering where needed.

## File and resource limits

The compiler writes SQLite application ID `0x55534852` and
`user_version` 1. `objects` stores the three frames and a printable type. `names` holds
the namespace, slot, spelling, current hash and role. `refs` holds
ordered slot references and body use. `details` holds diagnostics.
Use stores made by this compiler. The digest checks detect changed
bytes. They do not authenticate the writer or arbitrary SQLite edits.
There is no migration or garbage collection in this version.

The live store uses write-ahead logging. A reader opens it read-only
first. Some SQLite builds need write access to recreate missing side
files. On an open or read-only error the reader retries with SQL writes
disabled and without creating a main file.

Copying just the main file can lose committed changes.
`export` copies a consistent version of
all namespaces, history and diagnostics with the SQLite backup API.
It closes the copy in delete journal mode, reopens it read-only and
checks integrity, foreign keys and object hashes. It publishes the
closed file with a hard link in the destination directory. Use a new
path with no preexisting journal or WAL side files. Move this one file.

The front end keeps its 1 MiB source limit and 1 GiB arena. Storage
allows 2048 slots per namespace or replay closure, 256 tree levels,
4 MiB per binary frame and 131072 route allocations per operation.
The latter includes the old, proposed and rewritten references.
Executable type displays use a 64 KiB buffer. Proof displays fit
in 1 MiB. The kernel and entry limits still apply.
