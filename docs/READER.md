# Reader exchange

Run `make check-reader` to check [D7](../SPEC.md#exchange-d7).
The [client](../test/reader/consumers.lang) asks whether a prompt
needs a choice and which option is highlighted. A tree and a
screenshot can agree on the first question alone.

## Try the cases

The [fixtures](../test/reader/records.lang) use a small text format.
A question mark means a choice. A greater-than sign means an editor.
A marker alone has no label. A colon after the marker introduces
a selected label. Any other character there makes the projection fail.
The screenshot column contains a recorded transcription.

| AX text | Screenshot | Label rule | Kind agrees | Both fields agree |
|---|---|---|---|---|
| `?: Keep` | `?:Keep` | Skip one leading space | Yes | Yes |
| `?: Keep` | `?:Keep` | Exact | Yes | No |
| `?: Keep` | `?:*` | Skip one leading space | Yes | No |
| `?` | `?:Keep` | Skip one leading space | Yes | No |
| `?:` | `?` | Skip one leading space | Yes | No |
| `?` | `?` | Skip one leading space | Yes | Yes |
| `?` | `>` | Skip one leading space | No | No |
| Missing text | Missing answer | Skip one leading space | No | No |

There are two levels of optionality. A successful
[projection](../reader/prompts.lang) returns a prompt kind and an
optional label. The label in `?:` is present and empty. A failed
projection supplies no prompt at all. Even a consumer that always
returns the same value needs two successful projections to use this
comparison. The grammar and the two example rules are simulator
fixtures. They set no policy for a desktop provider.

## Fix the inputs

[`Original`](../reader/originals.lang) keeps a successful
[read](../delivery/inspection.lang) and a private
[observation](../search/evidence.lang) together. A path binds the
request and the complete sample, including its source, to that
record. Both records use the same target, including its incarnation.
Their request and sample IDs must be distinct.

One `PromptArea` fixes the access time and reader, scene, scroll
position, lower time bound, known revision, pane bounds and label
rule. The sample times may differ. Each sample must fall within the
window. The pane must have the chosen bounds at each cut. These
checks cover the visible viewport. A tab title cannot stand in for
its contents.

`fromAX` uses the observed text. `fromShot` reads a successful
transcription through the [recorded answer](../search/recording.lang)
interface. It replays the saved inquiry on the recorded sample.
No new inference runs. A judgment, a failed or unsent call and an
answer outside the access window give no transcription. The
[limits](../test/reader/limits.lang) also check denied and expired
access. All original records stay private.

## Exchange the selected facts

[`compareReaders`](../reader/compare.lang) keeps the inputs on either
decision. Choose all fields or just `kindOf`. The same selection
runs on both successful projections. For facts `a,b : F` the
[decision](../reader/agreement.lang) asks for `Path F a b`.
If either projection is missing, agreement would require a value
of `Fin 0`.

`matching` extracts the values, the path showing both projections
succeeded and the equality between the values. Its `Matched` type
retains the exact inputs, including the normalization function and
recorded answers. A changed reply requires a new comparison even
when the normalized facts stay equal. Conversely, `matchAccepted`
proves that any such match forces a positive decision.

For any `q : F -> A` and `p : Path F a b`,
[`exchange`](../reader/exchange.lang) gives `ap q p`. The square
`prefix` has family `Path A (q a) (q (at p i))`. At `i,j` its
value is `q (at p (meet i j))`. A path reads the first coordinate
of the [connection](KERNEL.md). The [laws](../test/reader/square.lang)
check the interior and all four faces.

| Face | Value |
|---|---|
| `i = 0` | The constant path at `q a` |
| `i = 1` | The full exchange |
| `j = 0` | `q a` |
| `j = 1` | `q (at p i)` |

The square gives no order to the reads. The
[consequences](../test/reader/consequences.lang) rule out full
matches in the conflicting and missing label cases. They also show
why the two original observations differ and why their agreement
cannot establish an arbitrary fact about the world. Reading creates
no ticket. The [report quotient](CELLS.md) remains a separate result
for one fixed proposition.
