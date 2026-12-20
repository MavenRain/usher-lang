# Count tokens on three small tasks

These are whole-file counts with `cl100k_base`. Each file gives a
function and its expected results. The Python and Rust samples are
inert text. Only the Usher programs ran through the checker.

| Task | Usher | Python | Rust |
|---|---:|---:|---:|
| Compare a size with 29 | [48](../examples/skill/1-limit.lang) | [26](tokens/limit-python.txt) | [44](tokens/limit-rust.txt) |
| Apply the limit after addition | [101](../examples/skill/2-append.lang) | [56](tokens/append-python.txt) | [86](tokens/append-rust.txt) |
| Choose one of three slots | [93](../examples/skill/3-slot.lang) | [34](tokens/slot-python.txt) | [57](tokens/slot-rust.txt) |
| Sum of the three counts | 242 | 116 | 187 |

## Match the work

Use natural numbers from 0 through 18446744073709551615 in all
three columns. Compare returned values on that domain.

1. Accept size 29 and reject 30.
2. Accept 28 plus 1. Reject 29 plus 1 and the largest input plus 1.
   Usher and Rust handle a checked sum. In Python any sum above
   the machine range also exceeds 29.
3. Return slot 2 for 2 and no slot for 3. Usher carries the bound in
   `Fin 3`. The other examples check the bound in the function.

Count the complete Usher files with their checked equalities, the
Python prompts with expected answers and the Rust tests with
assertions. Keep all whitespace and the final LF. The token counts
include different ways of stating and checking a result. Usher
takes more tokens in all three rows. The examples give no estimate
for a whole project, other tokenizers or work with a model. They
measure neither proof strength nor running time.

## Reproduce the counts offline

Use an existing local copy of `cl100k_base.tiktoken`. It contains
100256 mergeable ranks in 1681126 bytes. Its SHA-256 is
`223921b76ee99bde995b7ff738513eef100fb51d18c93597a113bcffe865b2a7`.
From the repository root, substitute the path to that file.

```text
make check-tokens RANKS=/path/to/cl100k_base.tiktoken
```

TinyCC builds [the counter](../test/tools/tokens.c). It verifies the
table, splits each file and applies byte pair encoding. It writes
`build/tokens.tsv` and compares every byte with the
[reference results](tokens/counts.tsv). Each row records the path,
byte length, token count, SHA-256 of the source and SHA-256 of the
ordered IDs. Encode each ID as decimal digits followed by LF.
Tokenize each file separately, with no special tokens or messages.
The three totals are sums, without joining files.

The reference used `tiktoken` 0.13.0 ordinary encoding with these
ranks. Each sequence decoded back to the original bytes. Both
implementations agreed on every row, including the ID digests.
The TinyCC code covers these nine inputs only. It uses printable
ASCII without apostrophes, plus LF. It limits each file to 8192
bytes and each piece before merging to 128 bytes. The regular
`make check` and `make check-tools` verify sample sizes and source
digests without a rank file. No target downloads anything.
