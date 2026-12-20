# The execution argument

This specifies proof version 1. Read [the machine](EXECUTION.md)
for the relation and [the analysis](SECURITY.md) for security.
There is no setup key. Both sides build the same sparse constraints
from the checked public program and the statement. The prover also
fills in the wires. The verifier never receives the trace.

## Field and encoding

Use `p = 2013265921 = 15 * 2^27 + 1` and
`K = F_p[X]/(X^8 - 31)`. Write `q = p^8`. The modular checks in
[field.c](../test/execution/field.c) are small enough to repeat
by binary powering. In particular `31^((p-1)/2) = -1`. Every prime
factor of p must then be 1 modulo `2^27`, by the order of 31.
Even two such factors would exceed p. The checks at exponents
`(p-1)/3` and `(p-1)/5` finish the generator test. A root of
`X^8 - 31` has order `8(p-1)`. For odd d the 2-part of `p^d - 1`
is `2^27`. Each doubling adds one factor of two since `p = 1 mod 8`.
The root therefore has degree at least eight. This proves the
quotient is a field.

Use unsigned little-endian words. A K element is eight 32-bit
coefficients in increasing degree. Reject any limb at least p.
The implementation reduces after the first four rows of a product
where later rows could overlap. Four products of residues plus a
residue fit in 64 bits. Twice p fits in 32 bits. All transforms
have power-of-two length at most `2^23`. For size M use
`omega_M = 31^((p-1)/M)`. Multiply coefficient i by `shift^i`
before the forward transform. Bit reversal followed by successive
even and odd butterflies gives the values at `shift * omega_M^i`
in index order. At each doubling, add and subtract the odd half
times the corresponding root. These are the evaluations at opposite
points with that square.

## Arithmetization

In [circuit.c](../src/proof/circuit.c) a row means `A B = C`.
Each capital letter is an affine form over the wires. Slot 0 in the
sparse matrix supplies the constant one. The wire handles 0 and 1
denote the constants zero and one. For each positive slot j, handle
`2j` denotes its value a and `2j+1` denotes the complement `1 - a`.
Only public wire identities and constants simplify the matrix.

* Every input bit satisfies `a^2 = a`, even for a witness over K.
  AND has `ab = out`. XOR has `2ab = a+b-out`.
  Selection has `test (a-b) = out-b`. Equality imposes
  `(a-b) 1 = 0`. These equations preserve and uniquely determine
  bits on the indicated inputs. OR follows by complementation.
* [word.c](../src/proof/word.c) uses low bit first. Equality is the
  conjunction of bit agreements. A higher differing bit overrides
  the previous comparison. The adder uses XOR with carry. The next
  carry is the old carry if the operand bits differ and the common
  bit otherwise. Complementing the second word and starting with
  carry 1 gives subtraction. A lost carry selects zero. The checked
  operations select the success continuation only within range.
* Product rows multiply every pair of packed bytes. The 16 base-256
  columns constrain the low byte and carry of each sum. Include
  one optional extra word in the low columns. Carries have 12
  constrained bits. The first and final carries are zero. One side
  is at most `8 * 255^2 + 4095 + 255`. The other is at most
  `256 * 4095 + 255`. Both are below p, so the equalities hold in
  integers. Even the first bound gives a next carry below 4096.
  A word product plus a word fits in 128 bits. Induction now gives
  both words exactly. The upper word tests overflow.
* For division take `d = y` if nonzero and 1 otherwise. Require
  `x = d * quotient + remainder` with zero high word and require
  `remainder < d`. The two proposed words are unique by Euclidean
  division. The substitute denominator makes the inactive path
  total. The safety check requires a positive lower bound for
  `natDiv`. For `checkedDiv` a zero divisor selects the failure
  arm. Thus an active quotient always uses the actual divisor.

Apply these facts to the [execution induction](EXECUTION.md#which-execution-does-it-describe).
[trace.c](../src/proof/trace.c) uses one layout on all paths.
[seal.c](../src/proof/seal.c) constrains both commitment openings
on these same wires. The messages have 311 and 103 bytes. Append
one byte `86` in hex to each. This includes the SHA3 suffix and
both padding bits. Absorb 104 bytes per block into a zero state
in little-endian lane order. Apply the 24 rounds of Keccak-f[1600]
after every block. The column parities give theta. The bit moves
give rho and pi. Each new row bit uses the old row's next two bits
for chi. Iota complements just the indicated bits of the first lane.
Check the first 384 bits of each final state. A solution over K
therefore gives actual bytes that open both commitments and a
valid execution with exactly that result. Conversely these bytes
let the prover fill every row. This equivalence needs no assumption
about hash security.

### Bounds on a checked entry

These are loose upper bounds before simplification. Count B binary
operators, I flag conditionals and O checked eliminations. In
[the entry traversal](../src/front/safety.c) they have two, three
and four children. Thus `1 + 2B + 3I + 4O <= 4096`. The lowering
evaluates each operand once. Count at most 700 rows per binary
operation. Even division fits by adding 64 for nonzero, 64 for
selection, 128 for hints, 64 byte products, 180 carry bits,
16 column equations and 129 for the strict bound. An if costs
at most 128 rows. An elimination costs at most two operations
and an if. This gives at most `382 * 4095` rows for the entry.

The version 1 provider IR has 696 printed lines including helpers.
Only equality, comparison, subtraction and branches need work.
Count even unused lines at 384 rows each, allowing a subtraction
and a branch. The only repeated call is the nine-line `simAscii`,
with 31 extra copies. This adds at most `975 * 384` rows.
Bound the rest of the driver by 100000. In [trace.c](../src/proof/trace.c)
count fewer than 300 word operations outside the two 32-iteration
loops after expanding the helpers once per call site. Each loop
body uses at most four more besides the provider. Each costs at
most 128 rows. Fewer than 10000 single-bit checks and inputs remain.
The scalar arm fits the same bound.

The four permutations cost at most `4 * 24 * (1280+320+1600+3200)`
rows. Add at most 3328 input XORs, 640 blind bits and 768 digest
checks. This fits 620000 rows. There is at most one new wire
per row. At most nine sparse terms occur in an ordinary row,
including complements. Allow up to 33 in a packed byte product
and 89 in a column. Add `64 * 24 + 16 * 80` terms for each of at
most `B + 2O <= 2047` product gadgets. The row bound is
`382 * 4095 + 975 * 384 + 100000 + 620000 = 2658690`.
The term bound is `9 * 2658690 + 2816 * 2047 = 29692562`.
Both fit the caps of `2^22 - 1` rows and `8 * 2^22` terms.
The largest signed coefficient has magnitude
`256 * 2048`. Even 89 products with field residues fit the signed
64-bit accumulator of the honest prover.

### Resources

Use the same 1 GiB front-end arena limit as `langc`. Keep the
existing 16-parameter and 4096-local bounds. The verifier checks
the source and IR before using either. The sparse arrays have
capacity at most 256 MiB for terms, 64 MiB for endpoints and
16 MiB for assignments on the pinned host. Growth by doubling
occurs before allocating the proof tables.

At the largest size, a length-N vector costs 128 MiB. While
reducing the rows, allow two coefficient vectors, four vectors
for the first codewords and four for the sumcheck. The next
phase frees the sumcheck tables before allocating the two
interpolation vectors. Later codewords and transforms are
smaller. Two consecutive trees together use at most 108 MiB
for digests and salts. Transform roots cost at most 16 MiB.
Allow another 10 MiB for the proof. These are array bounds,
excluding the stack, allocator overhead, code and OS. Memory or
I/O failure can prevent a proof. The verifier checks packet
size before reading any field and uses no private randomness.

## Pad and commit

Choose the first `k` in 20, 21, 22 with `N = 2^k` strictly larger
than the row count and room for the following vector W.

1. Place the assigned wires in slot order starting at index 0.
2. Append three uniform elements of K for a dummy row.
3. Append three more per variable of the sumcheck, in round order.
4. Fill the rest, at least `16 * 1280`, with uniform K elements.

Take all private draws independently. Also draw an independent
uniform N-vector V. Commit to W and V together as coefficients
in increasing degree. That is, encode each on the same M points
`31 * omega_M^i` for `M = 2N`. A leaf j holds 16 evaluations at
indices `j + b L` for `0 <= b < 16`, with `L = M/16`. Interleave
W then V at each point. Send the root before any field challenge.

## Reduce the rows

Use the order of low index bit first on the Boolean cube.
Extend any table by multilinear interpolation. Fixing one
variable z replaces each adjacent pair (a,b) by `a + z(b-a)`.
Let A, B, C be the three tables of form values with zero padding.
Use the three independent dummy values at the last row. Draw
`r = WEIGHT`. Use `H_i = r^i` except for `H_(N-1) = 0`.
At a point x its extension is

```text
H(x) = product_j (1-x_j + x_j r^(2^j)) - r^(N-1) product_j x_j.
```

Let `(a_j,b_j,c_j)` be the three masks for round j. The sumcheck
starts at claim 0 for the sum over the cube of

```text
H (A B - C) + g
g(X) = sum_j [a_j (1-2X_j) + b_j (X_j^2-X_j) + c_j (X_j^3-X_j)].
```

Every summand of g has Boolean sum zero. The residual `A B - C`
vanishes on each satisfied row. For each of k rounds send coefficients
`d0,d2,d3` of the sum over remaining bits with the next variable
free. The degree is at most three. For incoming claim h set
`d1 = h - 2d0 - d2 - d3`. This enforces `d(0)+d(1)=h`.
Draw `x_j = SUM` and replace h by `d(x_j)`.

At x send the values of A, B and C. Infer `g(x) = h - H(x)(AB-C)`.
Draw `tau = BATCH`. Weight these four values by increasing powers
of tau starting with one. In [sumcheck.c](../src/proof/sumcheck.c)
the verifier expands the linear forms for that combination.
Each row gets its interpolation weight, the product of `x_j` for
set bits and `1-x_j` for clear bits. Include the dummy row and
the g basis. Move all constants to the right. Call the result
`<D,W> = a` with the ordinary bilinear dot product.

Send `c = <D,V>`. Draw `s = COMBINE`. Start WHIR on `F = V + s W`
with claim `<D,F> = c + s a`. Compute this same combination on
opened evaluations. The verifier never asks to see either
coefficient vector separately.

## WHIR

This is a unique-decoding variant of constrained Reed-Solomon
proximity testing. A constraint is a dot product on the coefficients.
[whir.c](../src/proof/whir.c) uses four stages. Start each with
n coefficients, a weight vector of the same length, one claim
and an oracle of M values. The initial n is N. The successive
rates `n/M` are 1/2, 1/4, 1/8 and 1/16.

At each stage do four binary folds. Each is a sumcheck round
for the dot product. Pair adjacent entries of both vectors and
interpolate as above in one free variable. Send the constant and
quadratic coefficients of the sum of the pairwise products.
Set `d1 = h - 2d0 - d2`. Draw `z = FOLD`, set `h = d(z)` and
interpolate both vectors at z. Halve n.

For evaluations, the same step uses opposite points.

```text
E(x^2) = (F(x) + F(-x))/2
O(x^2) = (F(x) - F(-x))/(2x)
new value at x^2 = (1-z) E(x^2) + z O(x^2)
```

These are the even and odd coefficients. The Lagrange fold here
equals the monomial fold with parameter `z/(1-z)` scaled by `1-z`.
One old block supplies all four folds, since its points differ
by the 16th roots of unity. The resulting point at index j is
`y_j = (31 * omega_M^j)^16`.

After four folds in each of the first three stages do the following.

1. Commit the folded coefficients on a new domain of size `M/8`
   with shift 31. Each leaf now holds just one field element per
   point. Send the new root. Draw `u = OUTSIDE` and send the
   evaluation at u.
2. Draw `SAMPLES` on the old L blocks. In draw order send the
   folded value for each requested old block. Check each against
   its authenticated opening.
3. Draw `z = SHIFT`. Keep the carried constraint with weight one.
   Add the outside evaluation constraint with weight z. Add the
   sampled evaluations with weights `z^2, z^3, ...` in draw order.
   An evaluation at y has vector `(1,y,...,y^(n-1))`. For old
   indices add repeated weights in a sparse L-vector. Its forward
   transform at i times `31^(16i)` gives just the i-th coordinate
   of their combined constraint. Use this new dot product and
   the new domain for the next stage.

At the fourth stage send all `N/16^4` remaining coefficients.
Check the dot product exactly. Draw `SAMPLES` and check the direct
evaluations at all requested `y_j` against the authenticated folds.
There are at most 1024 blocks here. Read them all.

## Bytes on the wire

Use [transcript.c](../src/proof/transcript.c) and
[tree.c](../src/proof/tree.c). ASCII tags have no terminator.
All numbers outside K elements in the framing are little-endian
32-bit integers. Nonces, salts, markers, roots and node digests
are each 48 bytes.

Start the body with `USHERP01`, k and a fresh public nonce.
Then concatenate the prover messages above in order, starting
with the first root. There is no space for optional data. The
authentication paths for all stages occupy a separate suffix.
Append them in stage and draw order, even for repeats. A path
consists of the whole leaf in the specified order, its salt,
then a sibling hash and parent salt at each step up to the root.

Use a complete binary heap with root 1. Leaf j has index `L+j`.
The digest is the first 48 bytes of SHAKE256 on

```text
"Umt0001" || nonce || stage || L || heap index || fresh salt || data
```

Here stage starts at 0. Data is the leaf bytes or the two child
digests in left to right order. Draw an independent private salt
for every node. Reconstruct each path using the requested index
and require the recorded root.

For Fiat-Shamir use the SHAKE256 stream on the complete prefix.
Start with the following bytes, where machine is exactly
`absorb_machine` in [program.c](../src/proof/program.c).

```text
"Ufs0001" || "USHERP01" || k || nonce || statement || kind || machine
```

The statement is the 176 public bytes. Kind is 0 for scalar and
1 for draft. Machine includes the checked entry IR and, on a
draft, the length-prefixed provider source and ten provider IRs
as in [the identity](EXECUTION.md). Append body messages to the
prefix at their turns. Paths are checked separately. Just before
each draw append the draw number starting at 1, the role and the
requested output length in bytes. Fork the prefix here and squeeze
the requested bytes. Append their first 48 bytes as a marker to
the continuing prefix. The remaining bytes determine the draw.
No draw or marker is sent by the prover.

| Role | Number | Draws |
|---|---:|---:|
| WEIGHT | 1 | 1 |
| SUM | 2 | k |
| BATCH | 3 | 1 |
| COMBINE | 4 | 1 |
| FOLD | 5 | 16 |
| OUTSIDE | 6 | 3 |
| SAMPLES | 7 | 4 |
| SHIFT | 8 | 3 |

For SAMPLES take `t = min(1280,L)` and request `48 + 4t` bytes.
Use the low `log2 L` bits of each successive 32-bit word after
the marker. Sample with replacement. If `t = L` still make the
draw but take all indices in increasing order.

For all other roles request 112 bytes. Reduce eight little-endian
64-bit words modulo p, one per K limb. For OUTSIDE, if in the
base field, set limb 1 to 1, numbering from 0. For the other field
roles map field elements 0 and 1 to 2 and 3 respectively.

For private coins and the nonce use `/dev/urandom`. For a private
K element take independent 32-bit words below `2p`, subtracting p
once when needed. Reject higher words. Abort after 128 rejected
words on any limb. This samples exactly on success. Under ideal
coins the probability of such an abort per proof is below
`2^26 * 2^(-512)`. A failed source or file operation is an error.

| k | Body bytes | Path bytes | Proof bytes | Proof hash queries by verifier |
|---:|---:|---:|---:|---:|
| 20 | 126812 | 8306688 | 8433500 | 59953 |
| 21 | 127420 | 9064448 | 9191868 | 66610 |
| 22 | 128540 | 10260480 | 10389020 | 76595 |

Each path costs its leaf length plus `48 + 96 log2 L` bytes.
These counts include repeated requests and every verifier draw.
Reject wrong size, header, element encoding, path or check.
Require both the body and suffix to be consumed exactly. With
valid coins, enough resources and a valid witness, interpolation,
the sum identities and the folds above give perfect completeness.
