/* One private recording layout for core Wasm, C11 and WIT.
   See docs/EXECUTION.md. Branches below on programs and indices
   are public. Branches on wires are constraints, including reads. */
#include "proof/circuit.h"

static Wire is(Circuit *c, Word n, uint64_t k) {
  return equal_word(c, n, literal(k));
}

static void requires(Circuit *c, Wire when, Wire what) {
  set_equal(c, both(c, when, what ^ 1u), 0);
}

static Word masked(Circuit *c, Wire when, Word data) {
  return choose_word(c, when, data, literal(0));
}

static void scalar(Circuit *c, const IrFunc *f, const Recording *r) {
  const Word *h = r->header, *w = r->word;
  Wire invalid = 0;
  set_equal(c, at_most(c, h[2], literal(1)), 1);
  for (unsigned i = 4; i < 22; i++) same_word(c, h[i], literal(0));
  same_word(c, h[22], literal(f->param_count));
  for (size_t i = 0; i < f->param_count; i++) {
    if (f->params[i] == IR_SCALAR_FLAG) {
      Wire high = nonzero(c, field_bits(w[i], 1, 63));
      invalid = either_bit(c, invalid, high);
    }
  }
  for (size_t i = f->param_count; i < 24; i++) same_word(c, w[i], literal(0));
  same_word(c, h[23], boolean(invalid));
  Word answer = invoke(c, f, w);
  same_word(c, w[24], masked(c, invalid ^ 1u, answer));
}

static Word recipient(Circuit *c, Wire typed, const Word *w) {
  Word t;
  Wire fits = 1;
  for (unsigned i = 0; i < 3; i++) {
    Wire small = at_most(c, w[i], literal(255));
    fits = both(c, fits, small);
    if (i) requires(c, typed ^ 1u, is(c, w[i], 0));
  }
  t = literal(0);
  for (unsigned i = 0; i < 24; i++) t.bit[i] = w[i/8].bit[i%8];
  t = choose_word(c, fits, t, literal(16777216));
  return choose_word(c, typed, t, w[0]);
}

static Word pin(Circuit *c, Wire typed, Word present, Word value) {
  set_equal(c, at_most(c, present, boolean(typed)), 1);
  Wire zero = is(c, value, 0);
  requires(c, both(c, typed, present.bit[0] ^ 1u), zero);
  return choose_word(c, both(c, present.bit[0], zero), literal(256), value);
}

/* Preserve the original arm, the payload and the lowered word.
   A missing callback answer cannot satisfy an active read. */
static Word reply(Circuit *c, Wire active, Wire typed, Word arm, Word data) {
  const uint64_t top = UINT64_C(1) << 63;
  Wire observed = is(c, arm, 2);
  Wire failed = is(c, arm, 3);
  Wire malformed = is(c, arm, 4);
  Wire sum = either_bit(c, observed, failed);
  sum = either_bit(c, sum, malformed);
  set_equal(c, sum, both(c, active, typed));
  Wire raw_tag = is(c, arm, 1);
  set_equal(c, raw_tag, both(c, active, typed ^ 1u));
  set_equal(c, is(c, arm, 0), active ^ 1u);
  requires(c, active ^ 1u, is(c, data, 0));
  requires(c, observed, data.bit[63] ^ 1u);
  requires(c, failed, nonzero(c, data));
  requires(c, failed, at_most(c, data, literal(7)));
  Word error = data;
  error.bit[63] = 1;
  Word raw = choose_word(c, failed, error, data);
  Wire preserve = at_most(c, literal(top + 8), data);
  return choose_word(c, both(c, malformed, preserve ^ 1u), literal(top), raw);
}

static Word octet(const Word *w, unsigned i) {
  return field_bits(w[7 + i/8], 8*(i%8), 8);
}

/* The ABI and link_run fix argument counts and every result kind. */
static Wire eligible(Circuit *c, const RunLink *link, const Word *w,
                     const Word *h, Wire fresh, Word t, Word run, Word prompt) {
  Word args[] = {t, run, prompt, w[5], w[6]};
  Word in_range = invoke(c, link->fn[RANGE], args);
  Wire range = both(c, fresh, in_range.bit[0]);
  Wire printable = range;
  for (unsigned i = 0; i < 32; i++) {
    Word b = octet(w, i);
    Word good = invoke(c, link->fn[ASCII], &b);
    Wire outside = at_most(c, w[6], literal(i));
    printable = both(c, printable, either_bit(c, outside, good.bit[0]));
  }
  same_word(c, h[18], boolean(range));
  same_word(c, h[19], boolean(printable));
  args[3] = w[6];
  Word policy = invoke(c, link->fn[POLICY], args);
  return both(c, printable, policy.bit[0]);
}

typedef struct {
  Word target, run, prompt, epoch, route, live;
} Sample;

static Sample unpack(Word raw) {
  Sample a;
  a.target = field_bits(raw, 0, 24);
  a.run = field_bits(raw, 24, 8);
  a.prompt = field_bits(raw, 32, 8);
  a.epoch = field_bits(raw, 40, 16);
  a.route = field_bits(raw, 56, 2);
  a.live = field_bits(raw, 58, 1);
  return a;
}

static Word observe(Circuit *c, const IrFunc *f, Word raw, Sample a) {
  Word args[] = {raw, a.target, a.run, a.prompt, a.route, a.live};
  return invoke(c, f, args);
}

static void draft(Circuit *c, const RunLink *link, const Recording *r) {
  const Word *h = r->header, *w = r->word;
  const IrFunc *const *fn = link->fn;
  set_equal(c, at_most(c, h[2], literal(2)), 1);
  Wire typed = is(c, h[2], 2);
  set_equal(c, at_most(c, h[13], literal(3)), 1);
  Wire fresh = is(c, h[13], 0);
  same_word(c, h[4], boolean(fresh ^ 1u));
  Wire repeat = is(c, h[13], 3);
  set_equal(c, at_most(c, h[5], boolean(repeat)), 1);
  same_word(c, h[6], boolean(fresh));
  for (unsigned i = 20; i < 24; i++) same_word(c, h[i], literal(0));

  Word target = recipient(c, typed, w);
  Word run = pin(c, typed, h[11], w[3]);
  Word prompt = pin(c, typed, h[12], w[4]);
  Wire current = eligible(c, link, w, h, fresh, target, run, prompt);
  same_word(c, h[7], boolean(current));
  Word initial = reply(c, current, typed, h[9], w[11]);
  same_word(c, w[14], initial);
  Sample a = unpack(initial);
  Word issue = observe(c, fn[OBSERVE], initial, a);
  Wire issued = both(c, current, is(c, issue, 0));
  same_word(c, w[16], masked(c, issued, literal(16)));
  Word select_args[] = {issue, target, run, prompt, a.target, a.run, a.prompt};
  Word selected = invoke(c, fn[CHOOSE], select_args);
  Wire events = both(c, current, is(c, selected, 0));
  same_word(c, h[8], masked(c, events, literal(2)));
  same_word(c, w[13], masked(c, events, initial));
  same_word(c, w[17], masked(c, events, literal(32)));
  Word cut = reply(c, events, typed, h[10], w[12]);
  same_word(c, w[15], cut);
  Sample b = unpack(cut);
  Word status = observe(c, fn[POINT], cut, b);
  Word used = boolean(either_bit(c, h[5].bit[0], cut.bit[59]));
  Word guard_args[] = {status, target, run, prompt, a.epoch, b.target, b.run,
                       b.prompt, b.epoch, b.route, b.live, used};
  Word gate = invoke(c, fn[GATE], guard_args);
  same_word(c, h[14], masked(c, events, gate));
  Word decide[] = {status, field_bits(cut, 61, 2), boolean(cut.bit[60]), gate};
  Word event = invoke(c, fn[DECIDE], decide);
  same_word(c, h[17], masked(c, events, event));
  Word debit = invoke(c, fn[SPENT], &event);
  Word wrote = invoke(c, fn[WROTE], &event);
  Word caller = invoke(c, fn[CALLER], &event);
  same_word(c, h[15], masked(c, events, debit));
  Wire inserted = both(c, events, wrote.bit[0]);
  same_word(c, h[16], boolean(inserted));
  same_word(c, w[18], masked(c, inserted, target));
  same_word(c, w[19], masked(c, inserted, w[6]));
  for (unsigned i = 0; i < 32; i++) {
    Wire present = at_most(c, literal(i + 1), w[6]);
    Word bytes = masked(c, both(c, inserted, present), octet(w, i));
    same_word(c, field_bits(w[20 + i/8], 8*(i%8), 8), bytes);
  }
  Word result = choose_word(c, events, caller, selected);
  Word early = choose_word(c, h[19].bit[0], literal(2), literal(6));
  same_word(c, w[24], choose_word(c, current, result, early));
}

int machine_constraints(Circuit *c, const Program *p, Recording *r,
                        const unsigned char *trace) {
  for (unsigned i = 0; i < 24; i++)
    r->header[i] = read_bits(c, trace ? trace + i : NULL, 8);
  for (unsigned i = 0; i < 25; i++)
    r->word[i] = read_bits(c, trace ? trace + 24 + 8*i : NULL, 64);
  same_word(c, r->header[0], literal(1));
  same_word(c, r->header[1], literal(p->draft ? 1u : 0u));
  same_word(c, r->header[3], literal(1));
  if (p->draft) draft(c, &p->link, r);
  else scalar(c, p->entry, r);
  return !c->failed && c->form == c->rows * 3;
}
