/* One private session per linked image. Only the owner of the
   simulated session may inspect the page or supply the readers. */
extern uint64_t usher_current(void);
extern uint64_t usher_events(uint64_t initial);
uint8_t usher_memory[65536] = {0};

static void usher_store(uint64_t offset, uint64_t word) {
  for (uint64_t i = 0; i < 8; i++) {
    usher_memory[offset + i] = (uint8_t)(word & 255);
    word >>= 8;
  }
}

uint64_t usher_run(uint64_t target, uint64_t run, uint64_t prompt,
                   uint64_t offset, uint64_t length) {
  static uint64_t entered, book;
  uint8_t text[32];
  uint64_t answer = 6, seen = 0, initial = 0, nonce = 0, request = 0;
  uint64_t cut = 0, gate = 0, debit = 0, wrote = 0;
  if (entered) return 6;
  entered = 1;

  /* Freeze before either callback. Bound the load here as well as
     in the checked provider. The empty slice needs no address. */
  for (uint64_t i = 0; i < 32; i++) text[i] = 0;
  if (length <= 32 && offset <= 65536 - length &&
      simRange(target, run, prompt, offset, length)) {
    uint64_t good = 1;
    for (uint64_t i = 0; i < length; i++) {
      text[i] = usher_memory[offset + i];
      good &= simAscii(text[i]);
    }
    if (good) {
      answer = 2;
      if (usher_policy(target, run, prompt, length)) {
        seen = 1;
        initial = usher_current();
        uint64_t t = initial & 16777215;
        uint64_t r = (initial >> 24) & 255;
        uint64_t p = (initial >> 32) & 255;
        uint64_t issue = simCurrent(initial, t, r, p, (initial >> 56) & 3, (initial >> 58) & 1);
        if (!issue) nonce = 16;
        answer = simSelect(issue, target, run, prompt, t, r, p);
        if (!answer) {
          request = 32;
          cut = usher_events(initial);

          /* No callback from the decision through the whole record. */
          uint64_t u = cut & 16777215;
          uint64_t s = (cut >> 24) & 255;
          uint64_t q = (cut >> 32) & 255;
          uint64_t route = (cut >> 56) & 3;
          uint64_t live = (cut >> 58) & 1;
          uint64_t status = simPoint(cut, u, s, q, route, live);
          gate = simGate(status, target, run, prompt, (initial >> 40) & 65535,
                         u, s, q, (cut >> 40) & 65535, route, live,
                         book | ((cut >> 59) & 1));
          uint64_t event = simDecide(status, (cut >> 61) & 3, (cut >> 60) & 1, gate);
          debit = simSpent(event);
          book = debit;
          wrote = simWrote(event);
          answer = simCaller(event);
        }
      }
    }
  }

  usher_store(0, answer);
  usher_store(8, seen);
  usher_store(16, initial);
  usher_store(24, nonce);
  usher_store(32, request);
  usher_store(40, cut);
  usher_store(48, gate);
  usher_store(56, debit);
  usher_store(64, wrote);
  usher_store(72, wrote ? target : 0);
  usher_store(80, wrote ? length : 0);
  for (uint64_t i = 0; i < 32; i++) usher_memory[88 + i] = wrote ? text[i] : 0;
  return answer;
}
