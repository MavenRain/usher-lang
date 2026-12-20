# Format and check Usher source

Run `make build` from the repository root with the [pinned tools](../PIN).
Use this checkout's `build/langc`. Run `build/langc --help` for the
command list. All three tools below leave the input alone. They need
no store or provider. They accept up to 1048576 source bytes.

## Format a file

```text
build/langc fmt test/tools/surface.lang
build/langc fmt --check examples/skill/1-limit.lang
```

The first command prints [this source](../test/tools/surface.want).
The second is silent on success. Use `--check` to compare the original
bytes with the printer's output. A difference gives `FMT_DIFFERENT`
on stderr and exit 1. Never redirect the printer onto its own input.
Run the checker on the saved result.

The printer works on syntax. It accepts a well-formed false claim.
It keeps names, binding, declaration order, type annotations and
argument order. It prints one spelling per parsed operation.

* Applications group to the left. Arrows and dependent pairs group to
  the right. Parentheses preserve other groupings. Write a dependent
  pair as `(x : A) * B`. The parser also accepts `Sigma (x : A) B`
  for an atomic body. A universe such as `Type 0` is one atom.
* Join nested lambdas as `fun x y => body`. Group consecutive binders
  of the same kind with identical written types, as in `(x y : A)`.
  The parser expands the names in order. Print numbers in decimal
  without leading zeros. Keep distinct names even for equal terms.
* Separate declarations with a blank line. Break long groups at a
  soft margin of 92 bytes. Indent by two spaces up to 16. End each
  nonempty output with LF. Gather leading and internal `--` comments
  above their declaration, including a note on its last token's line.
  Keep final standalone notes at the end. Preserve their order and
  trim trailing spaces, tabs and carriage returns.

The printer parses the result and checks the entire tree before it
writes. Layout, coordinates and sharing of syntax nodes can change.
Running it on its output gives the same bytes. A lexical or parse
error returns the usual diagnostic. Output over the source bound
gives `FMT_SIZE`. The printer allows 67108864 comparison steps
(`FMT_LIMIT`). A different tree gives `FMT_TREE`. The parser's depth
limit still applies. A refusal emits no partial source. Exit 0 means
success, 1 means refusal and 2 covers usage or I/O failure.

## Read a check report

```text
build/langc check --json examples/skill/1-limit.lang
build/langc check --json test/tools/late.lang
```

Each call prints one JSON object and LF to stdout. The first exits 0.

```json
{"ok":true,"counts":{"parsed":2,"typed":2,"laws_discharged":1},"diagnostic":null}
```

The second exits 1. The wrong slot function always returns slot zero.
Fix that function and keep the law.

```json
{"ok":false,"counts":{"parsed":5,"typed":3,"laws_discharged":1},"diagnostic":{"code":"CUBE_TYPE","definition":"lastSlot","message":"the inferred type differs from the expected type","hint":"Check binder types and the expected result. For a path check both endpoints."}}
```

Count only declarations in the supplied source. Exclude the built-in
domain. A family and its constructors occupy one declaration.

| Count | Meaning |
|---|---|
| `parsed` | Complete declarations returned by the parser. Lexing covers the whole file first. A lexical failure scores zero. A parse error keeps only the completed prefix. |
| `typed` | Declarations accepted in order by the declaration checker. It starts after parsing succeeds and stops before the first failure. |
| `laws_discharged` | Typed definitions with an explicit equality as their written result. Count one per such definition; once all declarations typecheck and admission runs, non-`Proof` `Eq` laws are counted only before the first admission failure. |

For an ordinary definition look for `Eq A x y`. For a `Proof`
definition look inside the marker for `Path A x y` or `PathP A x y`.
In either case skip leading function binders. Count a path on a
product once. A pair of paths, a path only in an argument type,
an inferred type or a result hidden behind an alias adds no count.
The checker does no extra reduction for this measurement. See
[the mixed example](../test/tools/counts.lang) for seven declarations
and three counted laws.

Always check `ok`. Admission, entry safety, lowering or the evaluation reserve
can fail even after the last declaration has passed. For example,
[test/safety/add.lang](../test/safety/add.lang) has one typed
declaration and fails with `SAFETY_OVERFLOW`.

The first diagnostic carries the original code, definition (or
`null`), message and a suggested next step. Controls are escaped.
An invalid UTF-8 byte in a path or truncated message becomes
`\u00XX`. Usage or input failure exits 2 with zero counts.
A write failure can prevent a report and exits 2. Use
`build/langc check FILE` for the original plain output and stderr.
Use `./--json` to name a file literally called `--json`.

## Use local MCP

Start `build/langc mcp` on private pipes. Send one UTF-8 JSON-RPC 2.0
object per line on stdin. Read one line per reply on stdout.
For example, send the first request and wait for its reply. Continue
if the selected protocol version works for the client.

```json
{"jsonrpc":"2.0","id":1,"method":"initialize","params":{"protocolVersion":"2025-11-25","capabilities":{},"clientInfo":{"name":"editor","version":"1"}}}
```

Send the notification without waiting for a reply. Then send the
requests in order.

```jsonl
{"jsonrpc":"2.0","method":"notifications/initialized"}
{"jsonrpc":"2.0","id":2,"method":"tools/list"}
{"jsonrpc":"2.0","id":3,"method":"tools/call","params":{"name":"check","arguments":{"source":"def sample : Nat := 42"}}}
{"jsonrpc":"2.0","id":"f","method":"tools/call","params":{"name":"fmt","arguments":{"source":"def sample:Nat:=042"}}}
```

The server selects `2025-06-18` if requested and offers `2025-11-25`
otherwise. It advertises only tools. It accepts `ping` at any time.
Use a string or integer ID. The reply keeps its spelling. The list
fits one page. Each tool takes exactly one string, `source`. It has
no file, command, evaluation, network or delivery argument.

Read `result.content[0].text`. For `check`, parse this string as the
JSON report above, without the final LF. For `fmt`, it holds the
canonical source or a plain diagnostic. The last reply above is

```json
{"jsonrpc":"2.0","id":"f","result":{"content":[{"type":"text","text":"def sample : Nat := 42\u000a"}],"isError":false}}
```

A source error sets `result.isError` to true. Locations name the
buffer `input`. Each call starts with a fresh arena. No program
or definitions pass to the next call.

| Protocol error | Reason |
|---|---|
| -32700 | Malformed JSON, invalid UTF-8, repeated object key, more than 64 nested containers or more than 2048 values including the root |
| -32600 | Invalid request, batch, second initialization or line over 8388608 bytes before LF |
| -32601 | Unknown method |
| -32602 | Invalid parameters, cursor or unknown tool |
| -32603 | Cannot encode a tool result |
| -32002 | Tool request before initialization completes |

The server drains a long line and can answer the next request.
It accepts CRLF and a final line at EOF. Notifications give no
reply. Close stdin to finish with exit 0. Invocation, allocation
or pipe failure can end the process with exit 2. Use
`make check-tools` to exercise the real exchange.
