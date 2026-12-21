# Check a guard change locally

A move can type check even when it drops a guard. Try a replacement
for the body of `guardedMove` in [example 4](../examples/skill/4-pins.lang).
The checker keeps the surrounding declarations and tests fixed. This
saves the caller from having to write or trust a new law for each edit.

This is a local x402 exercise. Use only synthetic input. There is no
listener, facilitator, wallet or real money. The proposed price is
USD 0.05 per completed verdict. No price or service has been approved.

## Try it

From the repository root, use the [usual build tools](../AGENTS.md#commands).

```text
make check-guard
build/guard-demo quote
build/guard-demo mock < test/guard/valid.txt
build/guard-demo mock < test/guard/missing.txt
build/guard-demo measure
```

The first demo prints a 402 quote. Each `mock` command starts a fresh
driver. It reads a file or pipe and simulates approval and confirmation.
Read the HTTP status, then the JSON body. A printed refusal also counts
as a successful demo run. A driver or usage error exits with status 2.

| Expression after `fun s t p g w =>` | HTTP | Result | Mock cents |
| --- | ---: | --- | ---: |
| `require g (retarget s t p w)` | 200 | `ok` is true. All 8 definitions and both laws pass. | 5 |
| `retarget s t p w` | 200 | `ok` is false. 7 definitions and one law pass. `addsPin` fails with `CUBE_TYPE`. | 5 |
| `g` | 422 | The body has the wrong type. No verdict. | 0 |

The fixed `keepsData` law checks `retarget`. It preserves the use ID
and ticket data. The law for the proposed move is `addsPin`. For
every source, target, path, guard and source ticket, it checks the
same use ID and exactly one new guard pin at the head of the old
list. A second copy of the pin also fails. A refusal means the
fixed proof failed. It supplies no runtime counterexample.

These are proof observations. They cannot authorize input, show that
a target exists, run a draft or establish delivery. To check arbitrary
source for free, use the [local CLI or MCP tools](TOOLS.md).

## Request and price

The [OpenAPI proposal](../discovery/openapi.json) describes one
operation, `POST /v1/check-guard`. Its address uses the reserved
`.invalid` suffix. Do not send requests there. The local client calls
a C function with the method, path, media type, body and payment field.
It does not parse a network stream.

Use exactly `text/plain` and one ASCII expression of 1 to 512 bytes.
Letters, digits, underscore, `?`, `(`, `)`, `=`, `>`, spaces, tabs,
CR and LF are allowed. Include a nonspace token. All bytes count,
including the final LF. Leave out declarations, strings and comments.

1. Without a matching approval the handler returns 402. Decode
   `PAYMENT-REQUIRED` as standard Base64 to get the same JSON as the
   body. Read `accepts[0].extra.price` for USD 0.05. The exact amount
   is the string `"5"` in mock US cents. The network is `fixture:local`
   and the payee is `fixture-only`. All terms are synthetic.
2. The local driver must separately approve that price and those
   exact bytes. A quote grants nothing. Supply one `PAYMENT-SIGNATURE`
   with the matching Base64 payload. Its serial refers to an in-memory
   record. A match can be used once, from issue until just before
   60 synthetic seconds have elapsed. A changed body, field or fee
   cannot use the grant. Expiry requires new approval.
3. The handler closes the grant before checking. It prepares a
   verdict privately. Only confirmation returns 200 with that report
   and a `PAYMENT-RESPONSE` receipt. An explicit decline returns 402
   with a failure receipt and a quote. Uncertain settlement returns
   503 and freezes further approvals. Further quote or non-matching
   calls while frozen also return 503 with `unresolved` without adding
   another unresolved settlement. Stop and reconcile. Never retry
   a payment automatically.

Malformed input or duplicate fields give 400. Wrong paths, methods,
sizes and media types give 404, 405, 413 and 415. Reusing the current
closed grant gives 409. An older field no longer matches a new grant.
Input that fails before the law gives 422. If the checker cannot
produce a recognized verdict, the handler fails closed with 500.
None of these delivers a report or counts as a settlement.

The exercise uses the x402 v2 header names and a local payload.
The serial is predictable. There is no authentication or durable
replay protection. Each driver is single threaded and starts empty.
Do not expose it on a network. The [release law](../test/guard/release.lang)
models the rule for returning a price and report. It does not prove
the transport, implementation or a payment system correct.

## Count only synthetic events

`measure` runs a fixed sequence. It prints one aggregate.

```json
{"scope":"synthetic","requests":7,"paymentRequired":2,"refused":2,"unresolved":1,"settled":2,"mockCents":10}
```

Count each accepted request once, including the quote and replay.
The quote and decline make two 402 replies. Replay and the ill-typed
body make two refusals. One settlement is unresolved. The two
completed checks cost ten mock cents in total. The four buckets sum
to seven. At one million requests the local counter stops. Further
calls return 503 with `unavailable` and cannot issue a grant or settle.

Counters contain no source, verdict, caller ID, payment field or
recording. They are in memory only. Responses request `no-store`.
Keep all source, evidence, proofs, openings and results private.
The demo and its test outputs measure neither real usage nor revenue.

## Discovery and support

[GitHub Sponsors](https://github.com/sponsors/MavenRain) is the
primary human channel. [Funding details](../funding.json) (a
project-local review draft, not a `fundingjson.org` manifest) and the
[repository setting](../.github/FUNDING.yml) point there.
Agent-assisted support is welcome with the principal's permission.
Show the human the choice. A funding file grants no authority to pay.

[The discovery index](../llms.txt) links the [skill](../SKILL.md)
and the [MCP registry draft](../discovery/server.json). The proposed
registry name and version identify a draft. The running server still
identifies itself as `usher-lang` version `S13`. Build with `make build`
and run `build/langc mcp` from the repository root on private pipes.
Its only tools are `check` and `fmt`. Neither requires payment.
There is no selected package, remote, donation site or registry listing
in this work.

## Before any public action

Obtain fresh explicit approval for each action. The owner still needs
to decide the following.

- Choose where to publish each file and whether to use a site at all.
  Review the registry, namespace, distribution, release version and
  current submission rules before listing a server. Decide whether to
  adopt the `fundingjson.org` v1.0.0 manifest schema before publishing
  a root `funding.json`.
- Select a host, payment network, asset, unit, payee and facilitator.
  Agree on fees and a per-verdict price within USD 0.01 to 0.20.
  Decide how to handle expiry, settlement finality, duplicates,
  uncertain outcomes, refunds and lost replies. Review isolation,
  authentication, rate limits and payment security before any trial.
- Before collecting traffic, agree on consent, the counting window,
  retention, access and deletion. Decide how to distinguish real
  agent calls from tests and people. Reconcile confirmed amounts
  separately from requests and unresolved payments. Do not upload
  source, evidence or results for analytics.

No listing, publication, deployment, live collection or payment
is part of this exercise. Larger campaigns and escrow are outside it.
