/* Check the command line with fresh files. Calls and both streams go to the gate log. */
#define _DARWIN_C_SOURCE
#define _POSIX_C_SOURCE 200809L
#include "commands.h"
#include <dirent.h>
#include <sqlite3.h>
#include <stdlib.h>
#include <string.h>
#include <sys/stat.h>
#include <unistd.h>

static char dir[] = "build/check/store-XXXXXX";
static char db[160], input[160];
static unsigned checks, programs, replayed, erased, refusals, reloaded;
#define DB compiler, "--db", db
#define REQUIRE(test) do { if (!(test)) return fail("storage line %d: %s", __LINE__, #test); checks++; } while (0)
#define CHECK(test) do { if (!(test)) { ok = fail("storage line %d: %s", __LINE__, #test); goto done; } checks++; } while (0)

static void select_db(const char *file) {
  snprintf(db, sizeof db, "%s/%s", dir, file);
}

static int contains(const char *s, const char *piece) {
  return strstr(s, piece) != NULL || fail("expected '%s' in '%.300s'", piece, s);
}

static int plain(const char *text, const char *code, const char *blame) {
  if (!write_file(input, text)) return 0;
  if (!code) return OK(compiler, "check", input) && expected("check", "ok\n");
  return CALL(1, code, compiler, "check", input) && contains(err, blame);
}

static int put(const char *text) {
  return write_file(input, text) && OK(DB, "add", input);
}

static int get(const char *form, const char *key, const char *value) {
  return OK(DB, "query", form, key) && expected(form, value);
}

static int digest(const char *s) {
  return strspn(s, "0123456789abcdef") == 64 && !strcmp(s + 64, "\n");
}

static int hash_of(const char *name, char id[65]) {
  if (!OK(DB, "query", "hash", name) || !digest(out)) return fail("no digest for %s", name);
  memcpy(id, out, 64);
  id[64] = 0;
  return 1;
}

static int same(const char *name, const char *old) {
  char id[65];
  return hash_of(name, id) && (!strcmp(id, old) || fail("changed %s, %s -> %s", name, old, id));
}

static int identity(void) {
  char id[65], caller[65], alt[65], other[65];
  const char *file =
    "def pick : Nat -> Nat -> Nat := fun x y => x\n"
    "def usePick : Nat := pick 41 42\n";
  select_db("ids.db");
  REQUIRE(plain(file, NULL, NULL));
  REQUIRE(put(file));
  REQUIRE(hash_of("pick", id) && hash_of("usePick", caller));
  REQUIRE(put(file) && same("pick", id) && same("usePick", caller));
  REQUIRE(OK(DB, "rename", "pick", "chooseValue"));
  REQUIRE(expected("rename", "renamed=1\n"));
  REQUIRE(same("chooseValue", id) && same("usePick", caller));
  REQUIRE(get("name", id, "chooseValue\n"));
  REQUIRE(OK(DB, "eval", caller) && expected("hash eval", "41\n"));
  REQUIRE(OK(DB, "eval", id, "77", "3") && expected("apply", "77\n"));
  REQUIRE(get("type", id, "Nat -> Nat -> Nat\n"));
  REQUIRE(get("type", "usePick", "Nat\n"));
  REQUIRE(put("def chooseValue : Nat -> Nat -> Nat := fun x y => y\n"));
  REQUIRE(hash_of("chooseValue", alt) && strcmp(alt, id));
  REQUIRE(hash_of("usePick", other) && strcmp(other, caller));
  REQUIRE(OK(DB, "eval", "usePick") && expected("new", "42\n"));
  REQUIRE(OK(DB, "eval", caller) && expected("history", "41\n"));
  select_db("alpha.db");
  REQUIRE(put("def noise : Nat := 16\n"
              "def other : Nat -> Nat -> Nat := fun a b => a -- different spelling\n"
              "def answer : Nat := other 41 42\n"));
  REQUIRE(same("other", id) && same("answer", caller));
  REQUIRE(put("def order : Nat := other 42 41\n"
              "def leftDigits : Nat := other 1 23\n"
              "def rightDigits : Nat := other 12 3\n"));
  REQUIRE(hash_of("order", alt) && strcmp(alt, caller));
  REQUIRE(hash_of("leftDigits", alt) && hash_of("rightDigits", other) && strcmp(alt, other));
  REQUIRE(put("def count : Nat := 9\ndef less : Nat -> Nat := fun local => natSub count local\n"));
  REQUIRE(OK(DB, "rename", "count", "local") && put("def local : Nat := 10\n"));
  REQUIRE(OK(DB, "eval", "less", "4") && expected("no capture", "6\n"));
  return 1;
}

static int refused_add(const char *text, const char *code, const char *blame, char *detail) {
  if (!write_file(input, text) || !CALL(1, code, DB, "add", input) || !contains(err, blame)) return 0;
  const char *p = strstr(err, "\ndetail ");
  if (!p || !digest(p + 8)) return fail("missing detail for %s", code);
  if (detail) {
    memcpy(detail, p + 8, 64);
    detail[64] = 0;
  }
  return 1;
}

static int inference(void) {
  const char *prog =
    "def inferred := fun (x : Nat) => natSub x 1\n"
    "def sample := inferred 8\n";
  select_db("infer.db");
  REQUIRE(plain(prog, NULL, NULL));
  REQUIRE(plain("def bad := natAdd 18446744073709551615 1\n", "SAFETY_OVERFLOW", ": bad:"));
  REQUIRE(plain("def bad := fun x => x\n", "TYPE_INFER", ": bad:"));
  REQUIRE(plain("def bad := some (Type 1)\n", "TYPE_UNIVERSE", ": bad:"));
  REQUIRE(plain("def bad := pair (Type 1) 0\n", "TYPE_UNIVERSE", ": bad:"));
  REQUIRE(plain("def bad := fun (u : Unit) => some (Type 1)\n", "TYPE_UNIVERSE", ": bad:"));
  REQUIRE(put(prog));
  REQUIRE(refused_add("def bad := some (Type 1)\n", "TYPE_UNIVERSE", ": bad:", NULL));
  REQUIRE(refused_add("def bad := pair (Type 1) 0\n", "TYPE_UNIVERSE", ": bad:", NULL));
  REQUIRE(refused_add("def bad := fun (u : Unit) => some (Type 1)\n", "TYPE_UNIVERSE", ": bad:", NULL));
  REQUIRE(get("type", "inferred", "Nat -> Nat\n") && get("type", "sample", "Nat\n"));
  REQUIRE(OK(DB, "eval", "sample") && expected("inferred", "7\n"));
  return 1;
}

static int bounds(void) {
  const char *good = "def width : Nat := 5\ndef ix : Fin width := fin width 4\n";
  const char *bad = "def width : Nat := 4\ndef ix : Fin width := fin width 4\n";
  char before[65], next[65], id[65], again[65];
  select_db("bounds.db");
  REQUIRE(plain(good, NULL, NULL));
  REQUIRE(plain(bad, "SAFETY_INDEX", ": ix:"));
  REQUIRE(put(good) && hash_of("ix", before));
  REQUIRE(get("refs", "ix", "width transparent\n"));
  REQUIRE(refused_add("def width : Nat := 4\n", "SAFETY_INDEX", ": ix:", id));
  REQUIRE(same("ix", before));
  REQUIRE(refused_add("def width : Nat := 4\n", "SAFETY_INDEX", ": ix:", again));
  REQUIRE(!strcmp(id, again));
  REQUIRE(OK(DB, "query", "detail", id) && contains(out, "SAFETY_INDEX: ix:"));
  REQUIRE(put("def width : Nat := 6\n") && contains(out, "rechecked=1 "));
  REQUIRE(hash_of("ix", next) && strcmp(before, next));
  REQUIRE(get("type", "ix", "Fin 6\n"));
  return 1;
}

static int signatures(void) {
  const char *a = "def poly : (A : Type 0) -> A -> A := fun A a => a\n";
  const char *b = "def x : Nat := 2\ndef poly : (B : Type 0) -> B -> B := fun B b => b\n";
  char id[65], shown[256];
  select_db("poly.db");
  REQUIRE(plain(a, NULL, NULL) && plain(b, NULL, NULL));
  REQUIRE(put(a) && hash_of("poly", id));
  REQUIRE(OK(DB, "query", "type", "poly") && strlen(out) < sizeof shown);
  strcpy(shown, out);
  REQUIRE(contains(shown, "Type 0") && contains(shown, " -> "));
  select_db("poly-other.db");
  REQUIRE(put(b) && same("poly", id));
  REQUIRE(get("type", id, shown));
  return 1;
}

static int details(void) {
  const char *bad = "def missed : Flag :=\n";
  char file[192], first[65];
  select_db("details.db");
  snprintf(file, sizeof file, "%s/other.lang", dir);
  REQUIRE(plain(bad, "PARSE_EXPECT", ": missed:"));
  REQUIRE(refused_add(bad, "PARSE_EXPECT", ": missed:", first));
  REQUIRE(write_file(file, bad) && CALL(1, "PARSE_EXPECT", DB, "add", file));
  REQUIRE(contains(err, first));
  REQUIRE(OK(DB, "query", "detail", first) && contains(out, "missed:") && !strstr(out, dir));
  return 1;
}

static int command_errors(void) {
  char nocreate[180];
  struct stat st;
  select_db("usage.db");
  snprintf(nocreate, sizeof nocreate, "%s/no-create.db", dir);
  REQUIRE(put("def step : Nat -> Nat := fun y => natSub y 1\n"));
  REQUIRE(CALL(2, "EVAL_ARGS", compiler, "eval", input, "step") && contains(err, ": step:"));
  REQUIRE(CALL(2, "EVAL_ARGS", DB, "eval", "step") && contains(err, ": step:"));
  REQUIRE(CALL(2, "EVAL_ARGS", DB, "eval", "step", "bad"));
  REQUIRE(CALL(2, "USAGE", DB, "query", "noQuery", "step"));
  REQUIRE(CALL(2, "USAGE", DB, "query", "noQuery", "missingName"));
  REQUIRE(CALL(2, "USAGE", compiler, "--db", nocreate, "add", input, "--bogus", "step"));
  REQUIRE(stat(nocreate, &st) != 0);
  REQUIRE(CALL(2, "IO", DB, "add", "build/check/no-such-file.lang"));
  return 1;
}

static int graph(void) {
  const char *good =
    "def divisor : Nat := 2\n"
    "def leftUse : Nat := divisor\n"
    "def rightUse : Nat := divisor\n"
    "def relay : Nat := leftUse\n"
    "def share : Nat := natDiv relay rightUse\n"
    "def extra : Flag := flagYes\n";
  char base[65], left[65], shared[65], after[65], other[65];
  const char *callers = "leftUse\nrightUse\n", *all = "leftUse\nrelay\nrightUse\nshare\n";
  select_db("graph.db");
  REQUIRE(plain(good, NULL, NULL));
  REQUIRE(plain("def divisor : Nat := 0\ndef result : Nat := natDiv 12 divisor\n",
                "SAFETY_DIVISOR", ": result:"));
  REQUIRE(put(good) && hash_of("divisor", base));
  REQUIRE(hash_of("leftUse", left) && hash_of("share", shared) && hash_of("extra", other));
  REQUIRE(get("refs", "leftUse", "divisor opaque\n"));
  REQUIRE(get("refs", "share", "relay transparent\nrightUse transparent\n"));
  REQUIRE(get("callers", "divisor", callers) && get("callers", base, callers));
  REQUIRE(get("dependents", "divisor", all) && get("dependents", base, all));
  REQUIRE(get("matches", "extra", "extra\n") && get("matches", other, "extra\n"));
  REQUIRE(get("matches", base, "divisor\nleftUse\nrelay\nrightUse\nshare\n"));
  REQUIRE(refused_add("def divisor : Nat := 0\n", "SAFETY_DIVISOR", ": share:", NULL));
  REQUIRE(same("divisor", base) && same("leftUse", left) && same("share", shared));
  REQUIRE(put("def divisor : Nat := 3\n"));
  REQUIRE(contains(out, "checked=1 rechecked=1 rehashed=4 reused=3 "));
  REQUIRE(hash_of("leftUse", after) && strcmp(after, left));
  REQUIRE(hash_of("share", after) && strcmp(after, shared));
  REQUIRE(same("extra", other) && OK(DB, "eval", "share") && expected("diamond", "1\n"));
  REQUIRE(OK(DB, "rename", "divisor", "size"));
  REQUIRE(same("share", after) && get("callers", "size", callers));
  REQUIRE(put("def size : Nat := 4\n") && OK(DB, "eval", "relay") && expected("rename", "4\n"));
  REQUIRE(put("def size : Nat := 5\ndef leftUse : Nat := size\ndef rightUse : Nat := size\n"
              "def relay : Nat := leftUse\ndef share : Nat := natDiv relay rightUse\n"));
  REQUIRE(contains(out, "checked=1 rechecked=1 rehashed=4 reused=3 "));
  REQUIRE(OK(DB, "eval", "relay") && expected("whole file", "5\n"));
  return 1;
}

static int aliases(void) {
  char before[65], after[65], other[65];
  select_db("aliases.db");
  REQUIRE(put("def a : Nat := 2\ndef b : Nat := 2\n"
              "def viaA : Nat := a\ndef viaB : Nat := b\ndef combine : Nat := natSub a b\n"));
  REQUIRE(hash_of("viaA", before) && same("viaB", before));
  REQUIRE(get("callers", "a", "combine\nviaA\n") && get("callers", "b", "combine\nviaB\n"));
  REQUIRE(hash_of("b", other) && get("callers", other, "combine\nviaA\nviaB\n"));
  REQUIRE(put("def a : Nat := 9\n"));
  REQUIRE(hash_of("viaA", after) && strcmp(before, after) && same("viaB", before));
  REQUIRE(OK(DB, "eval", "combine") && expected("aliased", "7\n"));
  REQUIRE(CALL(1, "REFUSE_NAME", DB, "rename", "b", "a"));
  REQUIRE(CALL(1, "REFUSE_NAME", DB, "rename", "b", "b"));
  REQUIRE(CALL(1, "STORE_NOT_FOUND", DB, "rename", "missing", "missing"));
  REQUIRE(CALL(1, "REFUSE_NAME", DB, "rename", "b", "Nat"));
  REQUIRE(same("b", other));
  return 1;
}

static int changed_type(void) {
  const char *start =
    "def root := 3\ndef lhs := root\ndef rhs := root\n"
    "def shared := natEq lhs rhs\ndef fixed : Nat := 90\n";
  const char *finish =
    "def root := flagYes\ndef lhs := root\ndef rhs := root\n"
    "def shared := flagIf lhs rhs flagNo\n";
  char id[65], last[65], other[65], new_id[65];
  select_db("types.db");
  REQUIRE(plain("def root : Flag := flagYes\ndef lhs : Nat := root\n",
                "TYPE_MISMATCH", ": lhs:"));
  REQUIRE(plain(start, NULL, NULL) && plain(finish, NULL, NULL));
  REQUIRE(put(start));
  REQUIRE(hash_of("root", id) && hash_of("shared", last) && hash_of("fixed", other));
  REQUIRE(refused_add("def root := flagYes\n", "STORE_INCOMPLETE", ": lhs:", NULL));
  REQUIRE(refused_add("def root := flagYes\ndef lhs := root\ndef rhs := root\n",
                      "STORE_INCOMPLETE", ": shared:", NULL));
  REQUIRE(refused_add("def root := flagYes\ndef lhs := root\ndef rhs := root\n"
                      "def shared := natEq lhs rhs\n", "TYPE_MISMATCH", ": shared:", NULL));
  REQUIRE(same("root", id) && same("shared", last));
  REQUIRE(put(finish) && contains(out, "checked=1 rechecked=3 rehashed=3 reused=0 "));
  REQUIRE(same("fixed", other) && get("type", "root", "Flag\n"));
  REQUIRE(get("type", id, "Nat\n") && hash_of("shared", new_id) && strcmp(new_id, last));
  REQUIRE(OK(DB, "eval", "shared") && expected("new shared", "1\n"));
  return 1;
}

static int type_use(void) {
  const char *start =
    "def Scalar : Type 0 := Nat\ndef amountDue : Scalar := 8\ndef inferred := amountDue\n";
  const char *bad = "def Scalar : Type 0 := Flag\ndef amountDue : Scalar := 8\n";
  const char *finish =
    "def Scalar : Type 0 := Flag\ndef amountDue : Scalar := flagYes\ndef inferred := amountDue\n";
  char first[65], last[65];
  select_db("conversion.db");
  REQUIRE(plain(start, NULL, NULL) && plain(bad, "TYPE_MISMATCH", ": amountDue:"));
  REQUIRE(plain(finish, NULL, NULL));
  REQUIRE(put(start) && hash_of("Scalar", first) && hash_of("inferred", last));
  REQUIRE(get("refs", "amountDue", "Scalar transparent\n"));
  REQUIRE(get("refs", "inferred", "amountDue opaque\n"));
  REQUIRE(get("type", "amountDue", "Nat\n") && get("type", last, "Nat\n"));
  REQUIRE(refused_add("def Scalar : Type 0 := Flag\n", "TYPE_MISMATCH", ": amountDue:", NULL));
  REQUIRE(refused_add("def Scalar : Type 0 := Flag\ndef amountDue : Scalar := flagYes\n",
                      "STORE_INCOMPLETE", ": inferred:", NULL));
  REQUIRE(same("Scalar", first) && same("inferred", last));
  REQUIRE(put(finish) && contains(out, "checked=1 rechecked=2 rehashed=2 reused=0 "));
  REQUIRE(get("type", "Scalar", "Type 0\n") && get("type", "inferred", "Flag\n"));
  REQUIRE(OK(DB, "eval", "inferred") && expected("new inferred", "1\n"));
  REQUIRE(OK(DB, "eval", last) && expected("old inferred", "8\n"));
  return 1;
}

static int obligations(void) {
  const char *start =
    "def price : Nat := 3\n"
    "def passes : Flag := natLe 2 price\n"
    "def ceiling : Flag := natLe price 5\n"
    "def witnessPrice : Eq Nat (natSub price 4) 0 := refl\n";
  const char *bad =
    "def price : Nat := 5\n"
    "def witnessPrice : Eq Nat (natSub price 4) 0 := refl\n";
  const char *bad_test =
    "def price : Flag := flagNo\ndef passes : Flag := price\n"
    "def ceiling : Flag := flagYes\n"
    "def witnessPrice : Eq Flag price flagNo := refl\n";
  const char *bad_proof =
    "def price : Flag := flagYes\ndef passes : Flag := price\n"
    "def ceiling : Flag := flagIf price flagYes flagNo\n"
    "def witnessPrice : Eq Flag price flagNo := refl\n";
  char id[65], proof[65], test[65], contract[65];
  select_db("requirements.db");
  REQUIRE(plain(start, NULL, NULL));
  REQUIRE(plain(bad, "TYPE_REFL", ": witnessPrice:"));
  REQUIRE(plain(bad_test, NULL, NULL));
  REQUIRE(plain(bad_proof, "TYPE_REFL", ": witnessPrice:"));
  REQUIRE(write_file(input, start) && OK(DB, "add", input, "--test", "passes", "--contract", "ceiling"));
  REQUIRE(contains(out, "tests=1 contracts=1 proofs=1"));
  REQUIRE(put("def price : Nat := 4\n") && contains(out, "tests=1 contracts=1 proofs=1"));
  REQUIRE(hash_of("price", id) && hash_of("witnessPrice", proof));
  REQUIRE(hash_of("passes", test) && hash_of("ceiling", contract));
  REQUIRE(get("refs", "witnessPrice", "price transparent\n"));
  REQUIRE(refused_add("def price : Nat := 1\n", "STORE_TEST", ": passes:", NULL));
  REQUIRE(refused_add("def price : Nat := 6\n", "STORE_CONTRACT", ": ceiling:", NULL));
  REQUIRE(refused_add("def price : Nat := 5\n", "TYPE_REFL", ": witnessPrice:", NULL));
  REQUIRE(same("price", id) && same("witnessPrice", proof));
  REQUIRE(refused_add(bad_test, "STORE_TEST", ": passes:", NULL));
  REQUIRE(same("price", id) && same("passes", test) && same("ceiling", contract) && same("witnessPrice", proof));
  REQUIRE(refused_add("def price : Flag := flagYes\ndef passes : Flag := price\n"
                      "def ceiling : Flag := flagNo\n"
                      "def witnessPrice : Eq Flag price flagYes := refl\n",
                      "STORE_CONTRACT", ": ceiling:", NULL));
  REQUIRE(same("price", id) && same("passes", test) && same("ceiling", contract) && same("witnessPrice", proof));
  REQUIRE(refused_add(bad_proof, "TYPE_REFL", ": witnessPrice:", NULL));
  REQUIRE(same("price", id) && same("passes", test) && same("ceiling", contract) && same("witnessPrice", proof));
  REQUIRE(put("def price : Flag := flagYes\ndef passes : Flag := price\n"
              "def ceiling : Flag := flagIf price flagYes flagNo\n"
              "def witnessPrice : Eq Flag price flagYes := refl\n"));
  REQUIRE(contains(out, "tests=1 contracts=1 proofs=1"));
  return 1;
}

static int proofs(void) {
  const char *good =
    "def mark : Proof Nat := 3\n"
    "def law : Proof (Path Nat mark 3) := refl 3\n";
  const char *bad =
    "def mark : Proof Nat := 4\n"
    "def law : Proof (Path Nat mark 3) := refl 3\n";
  char law[65];
  select_db("proofs.db");
  REQUIRE(plain(good, NULL, NULL));
  REQUIRE(plain(bad, "CUBE_TYPE", ": law:"));
  REQUIRE(put(good) && hash_of("law", law));
  REQUIRE(get("refs", "law", "mark transparent\n"));
  REQUIRE(refused_add("def mark : Proof Nat := 4\n", "CUBE_TYPE", ": law:", NULL));
  REQUIRE(same("law", law));
  REQUIRE(put("def mark : Proof Nat := 4\ndef law : Proof (Path Nat mark 4) := refl 4\n"));
  REQUIRE(contains(out, "proofs=2"));
  REQUIRE(refused_add("def exposed : Nat := mark\n", "REFUSE_ERASURE", ": exposed:", NULL));
  REQUIRE(OK(DB, "add", "test/cube/path.lang"));
  REQUIRE(OK(DB, "add", "test/cube/ticket.lang"));
  return 1;
}

/* Add the library and its client in separate processes. Both the old
   and new proof closures must replay after replacing a dependency. */
static int cell_packages(void) {
  char algebra[65], d7[65], old[65], next[65], client[65], exported[192];
  static char library[131072], users[32768], update[196608];
  const char *base = "def identityBit : Proof Endo := fun b => b\n";
  const char *edit = "def identityBit : Proof Endo := fun b => (fun (a : Flag) => a) b\n";
  select_db("cells.db");
  REQUIRE(OK(DB, "add", "formers/cells.lang"));
  REQUIRE(hash_of("pool", algebra) && hash_of("signalPackage", old));
  REQUIRE(OK(DB, "add", "test/cells/use.lang"));
  REQUIRE(hash_of("d7", d7) && hash_of("projected", client));
  REQUIRE(OK(DB, "query", "refs", "d7") && contains(out, "reportsFor transparent\n"));
  REQUIRE(CALL(1, "REFUSE_ERASURE", DB, "eval", d7));
  REQUIRE(refused_add("def pool : Proof (ProductOn Verdict) := fun r s => r\n",
                      "CUBE_LEFT", ": poolMonoid:", NULL));
  REQUIRE(same("pool", algebra) && same("d7", d7) && same("projected", client));
  REQUIRE(refused_add("def tagged : Proof (Verdict -> Report tags) := fun v => pack v flagYes\n",
                      "CUBE_LEFT", ": retainTags:", NULL));
  REQUIRE(same("d7", d7) && same("projected", client));
  /* The new hash occurs in the type of endoMonoid. Its callers must
     accompany the edit even though the replacement computes alike. */
  REQUIRE(refused_add(edit, "STORE_INCOMPLETE", ": endoTwist:", NULL));
  REQUIRE(same("signalPackage", old) && same("projected", client));
  REQUIRE(read_file("formers/cells.lang", library, sizeof library));
  REQUIRE(read_file("test/cells/use.lang", users, sizeof users));
  char *at = strstr(library, base);
  REQUIRE(at && !strstr(at + 1, base));
  *at = 0;
  int len = snprintf(update, sizeof update, "%s%s%s\n%s", library, edit, at + strlen(base), users);
  REQUIRE(len > 0 && (size_t)len < sizeof update);
  REQUIRE(plain(update, NULL, NULL) && put(update));
  REQUIRE(hash_of("signalPackage", next) && strcmp(old, next));
  REQUIRE(same("d7", d7));
  char changed[65];
  REQUIRE(hash_of("projected", changed) && strcmp(client, changed));
  REQUIRE(OK(DB, "rename", "signalPackage", "storedSignals"));
  REQUIRE(same("storedSignals", next));
  snprintf(exported, sizeof exported, "%s/cells-export.db", dir);
  REQUIRE(OK(DB, "export", exported));
  select_db("cells-export.db");
  REQUIRE(same("storedSignals", next) && same("d7", d7));
  REQUIRE(CALL(1, "REFUSE_ERASURE", DB, "eval", old));
  REQUIRE(CALL(1, "REFUSE_ERASURE", DB, "eval", next));
  REQUIRE(CALL(1, "REFUSE_ERASURE", DB, "eval", client));
  REQUIRE(put("def reopened : Proof (Path (Prod (CellType d7) (DualType storedSignals))\n"
              "  (pair (classifyCell d7 (oneStep yes)) (classifyTrace storedSignals secondSample))\n"
              "  (pair yes identityBit)) := refl (pair yes identityBit)\n"));
  REQUIRE(refused_add("def observed : Proof (Path Flag (fst (traceReadout storedSignals) flagNo\n"
                      "  (advanceTrace storedSignals alwaysYes identityBit)) flagNo) := refl flagNo\n",
                      "CUBE_TYPE", ": observed:", NULL));
  REQUIRE(put("def observed : Proof (Path (Prod Verdict Flag)\n"
              "  (pair (fst (cellReadout d7) unit (advanceCell d7\n"
              "    (pair (fst (oneStep yes)) (fst (oneStep no))) unknown))\n"
              "    (fst (traceReadout storedSignals) flagNo\n"
              "      (advanceTrace storedSignals alwaysYes identityBit)))\n"
              "  (pair conflict flagYes)) := refl (pair conflict flagYes)\n"));
  REQUIRE(refused_add("def exposed : Nat := reopened\n", "REFUSE_ERASURE", ": exposed:", NULL));
  return 1;
}

/* Check the library as a stored dependency, including its indexed
   families. Replace a computation with the same signature twice. */
static int terminal_packages(void) {
  static char library[524288], users[524288], update[1048577];
  char key[65], time[65], law[65], sample[65], view[65], exported[192];
  const char *test = "bothTrue (sameEndpoint t u) (sameId 2 (snd (snd t)) (snd (snd u)))";
  select_db("terminal.db");
  REQUIRE(terminal_sources());
  REQUIRE(OK(DB, "add", "build/check/terminal-lib.lang"));
  REQUIRE(hash_of("sameTarget", key) && hash_of("fresh", time));
  REQUIRE(OK(DB, "add", "build/check/terminal-use.lang"));
  REQUIRE(hash_of("identityCases", law) && hash_of("textSample", sample));
  REQUIRE(hash_of("sharedViews", view));
  REQUIRE(OK(DB, "query", "refs", "readHere") && contains(out, "readAX transparent\n"));
  REQUIRE(refused_add("def fresh : Proof (Interval -> Request -> Stamp -> Flag) := "
                      "fun call want a => flagYes\n", "CUBE_TYPE", ": freshness:", NULL));
  REQUIRE(same("fresh", time) && same("textSample", sample));
  /* The identity check occurs in the type of a history. Supply the
     whole closure so that we also reach the law about endpoint reuse. */
  REQUIRE(refused_add("def sameTarget : Proof (Target -> Target -> Flag) := "
                      "fun t u => sameEndpoint t u\n", "STORE_INCOMPLETE",
                      ": continueHistory: include this dependent of record", NULL));
  REQUIRE(read_file("build/check/terminal-lib.lang", library, sizeof library));
  REQUIRE(read_file("build/check/terminal-use.lang", users, sizeof users));
  char *at = strstr(library, test);
  REQUIRE(at && !strstr(at + 1, test));
  *at = 0;
  int len = snprintf(update, sizeof update, "%ssameEndpoint t u%s\n%s", library,
                     at + strlen(test), users);
  REQUIRE(len > 0 && (size_t)len < sizeof update);
  REQUIRE(plain(update, "CUBE_TYPE", ": identityCases:"));
  REQUIRE(refused_add(update, "CUBE_TYPE", ": identityCases:", NULL));
  REQUIRE(same("sameTarget", key) && same("identityCases", law) && same("sharedViews", view));
  REQUIRE(OK(DB, "rename", "textSample", "savedAX") && same("savedAX", sample));
  snprintf(exported, sizeof exported, "%s/terminal-export.db", dir);
  REQUIRE(OK(DB, "export", exported));
  select_db("terminal-export.db");
  REQUIRE(same("savedAX", sample) && same("sharedViews", view));
  REQUIRE(put("def reopenedSet : Proof (isSet Hist) := historySet\n"
              "def reopenedLog : Proof (Path Hist extended h3) := matchingHistory extended h3 (refl back)\n"));
  REQUIRE(CALL(1, "REFUSE_ERASURE", DB, "eval", sample));
  REQUIRE(CALL(1, "REFUSE_ERASURE", DB, "eval", view));
  REQUIRE(refused_add("def staleCopy : Proof (Path (Result (Sample panel ax))\n"
                      "  (readAX atRedraw panel previous receiveAX) (success (Sample panel ax) savedAX)) :=\n"
                      "  refl (success (Sample panel ax) savedAX)\n", "CUBE_TYPE", ": staleCopy:", NULL));
  REQUIRE(put("def replayTerminal : Proof (Path (Prod Epoch (Prod (SomeSample panel) (Result (Sample panel ax))))\n"
              "  (pair (epochOf (end h3)) (pair (fromSource shot) (readHere receiveAX)))\n"
              "  (pair (epoch 3) (pair (pack shot shotSample) (readStatus (fin 8 7))))) :=\n"
              "  refl (pair (epochOf (end h3)) (pair (fromSource shot) (readHere receiveAX)))\n"));
  REQUIRE(refused_add("def runProvider : Nat := replayTerminal\n", "REFUSE_ERASURE", ": runProvider:", NULL));
  return 1;
}

static int search_packages(void) {
  char policy[65], law[65], locate[65], query[65], pair[65], act[65], exported[192];
  select_db("search.db");
  REQUIRE(search_sources());
  REQUIRE(OK(DB, "add", "build/check/search-lib.lang"));
  REQUIRE(hash_of("mandatory", policy) && hash_of("locatePair", locate));
  REQUIRE(OK(DB, "add", "build/check/search-use.lang"));
  REQUIRE(hash_of("requirements", law) && hash_of("showGap", query));
  REQUIRE(hash_of("observedChange", pair) && hash_of("leftAct", act));
  REQUIRE(OK(DB, "query", "refs", "gather") && contains(out, "standardGather transparent\n"));
  REQUIRE(OK(DB, "query", "refs", "standardGather") && contains(out, "certifiedGather transparent\n") &&
          contains(out, "runCollection transparent\n"));
  REQUIRE(OK(DB, "query", "refs", "certifiedGather") && contains(out, "allGathers transparent\n") &&
          contains(out, "gatherWith transparent\n"));
  REQUIRE(OK(DB, "query", "refs", "gatherWith") && contains(out, "surveyAct transparent\n") &&
          contains(out, "bindAct transparent\n") && contains(out, "afterSurvey transparent\n"));
  REQUIRE(OK(DB, "query", "refs", act) && contains(out, "useCut transparent\n"));
  REQUIRE(OK(DB, "query", "refs", locate) && contains(out, "zipByKey transparent\n"));
  REQUIRE(refused_add("def mandatory : Proof (Verdict -> Flag) := fun v => fst v\n",
                      "CUBE_TYPE", ": requirements:", NULL));
  REQUIRE(refused_add("def mandatory : Proof (Verdict -> Verdict) := fun v => v\n",
                      "STORE_INCOMPLETE", ": requireAll: include this dependent of mandatory", NULL));
  REQUIRE(same("mandatory", policy) && same("requirements", law));
  REQUIRE(OK(DB, "query", "refs", law) && contains(out, "mandatory transparent\n"));
  REQUIRE(OK(DB, "rename", "showGap", "savedGap") && same("savedGap", query));
  REQUIRE(same("observedChange", pair));
  snprintf(exported, sizeof exported, "%s/search-export.db", dir);
  REQUIRE(OK(DB, "export", exported));
  select_db("search-export.db");
  REQUIRE(same("savedGap", query) && same("observedChange", pair));
  REQUIRE(same("locatePair", locate) && same("leftAct", act));
  REQUIRE(put("def reloadedDomain : Proof (Path TargetSet twoTargets (fst blankCatalog)) :=\n"
              "  keepDomain standardGather beforeVisit atTabs (idleCut beforeVisit) search (report reports)\n"
              "    atTabs (idleCut beforeVisit) quietKeys gone funding beforeVisit partialScan blankCatalog\n"
              "    beforeVisit quietResult\n"));
  REQUIRE(refused_add("def shrinkDomain : Proof (Path TargetSet twoTargets oneKey) := reloadedDomain\n",
                      "CUBE_TYPE", ": shrinkDomain:", NULL));
  REQUIRE(CALL(1, "REFUSE_ERASURE", DB, "eval", "reloadedDomain"));
  REQUIRE(OK(DB, "query", "refs", pair) && contains(out, "savedGap transparent\n"));
  REQUIRE(put("def replayPair : Proof (Path (Rows (Prod Target (Option Gap)))\n"
              "  (locate (Prod Target (Option Gap)) keyAndGap afterRead)\n"
              "  (zipByKey Target (Option Gap) (locate Target showKey afterRead)\n"
              "    (locate (Option Gap) savedGap afterRead) (refl oneKey))) :=\n"
              "  locatePair Target (Option Gap) showKey savedGap afterRead\n"));
  REQUIRE(refused_add("def replayGap : Proof (Path (Option Gap)\n"
                      "  (snd (locate (Option Gap) savedGap afterRead) firstOnly) none) :=\n"
                      "  refl (absent Gap)\n", "CUBE_TYPE", ": replayGap:", NULL));
  REQUIRE(same("observedChange", pair) && same("mandatory", policy));
  REQUIRE(CALL(1, "REFUSE_ERASURE", DB, "eval", "replayPair"));
  REQUIRE(CALL(1, "REFUSE_ERASURE", DB, "eval", act));
  REQUIRE(refused_add("def runSearch : Nat := gather\n", "REFUSE_ERASURE", ": runSearch:", NULL));
  return 1;
}

static int image_packages(void) {
  char finite[65], calls[65];
  select_db("finite.db");
  REQUIRE(OK(DB, "add", "build/check/finite-lib.lang"));
  REQUIRE(OK(DB, "add", "build/check/finite-use.lang"));
  REQUIRE(hash_of("pairedImage", finite));
  REQUIRE(OK(DB, "query", "refs", finite) && contains(out, "certifyQuery transparent\n"));
  REQUIRE(put("def pairedAgain : Proof (QueryImage 3 searchPoints (Prod Verdict Verdict)) := pairedImage\n"));
  REQUIRE(refused_add("def dropSecond : Proof (QueryImage 3 searchPoints Verdict) := pairedImage\n",
                      "CUBE_TYPE", ": dropSecond:", NULL));
  REQUIRE(same("pairedImage", finite) && CALL(1, "REFUSE_ERASURE", DB, "eval", finite));
  select_db("calls.db");
  REQUIRE(OK(DB, "add", "build/check/calls-lib.lang"));
  REQUIRE(OK(DB, "add", "build/check/calls-use.lang"));
  REQUIRE(hash_of("callFacts", calls));
  REQUIRE(OK(DB, "query", "refs", calls) && contains(out, "callImage transparent\n"));
  REQUIRE(put("def playAgain : Proof (Completed Verdict (fromHome challengeSteps) h1 conflict h3) :=\n"
              "  challengeDone\n"));
  REQUIRE(refused_add("def loseAnswer : Proof (Completed Verdict (fromHome challengeSteps) h1 yes h3) :=\n"
                      "  challengeDone\n", "CUBE_TYPE", ": loseAnswer:", NULL));
  REQUIRE(same("callFacts", calls) && CALL(1, "REFUSE_ERASURE", DB, "eval", "playAgain"));
  select_db("combined.db");
  REQUIRE(OK(DB, "add", "build/check/finite-lib.lang"));
  REQUIRE(OK(DB, "add", "build/check/moves.lang"));
  REQUIRE(put("def answerPoint : Proof (Hist -> Catalog -> RunPoint (Rows Verdict)) :=\n"
              "  fun h c => pair h (pair (locate Verdict (pureQ Verdict unknown) c) h)\n"));
  REQUIRE(OK(DB, "query", "refs", "answerPoint") && contains(out, "RunPoint transparent\n") &&
          contains(out, "locate transparent\n"));
  REQUIRE(CALL(1, "REFUSE_ERASURE", DB, "eval", "answerPoint"));
  return 1;
}

/* The S7 proofs use v1 primitive frames and named transparent edges.
   A failed edit must leave both the definition and its clients intact. */
static int embedding_packages(void) {
  char score[65], joined[65], choice[65], decision[65], dim[65], sorted[65];
  char question[65], maximum[65], image[65], exported[192], detail[65];
  select_db("embedding.db");
  REQUIRE(embedding_sources());
  REQUIRE(OK(DB, "add", "build/check/embedding-lib.lang"));
  REQUIRE(hash_of("similarity", score) && hash_of("bestUnion", joined));
  REQUIRE(hash_of("choose", choice) && hash_of("sameSpace", decision));
  REQUIRE(hash_of("dimension", dim) && hash_of("about", question));
  REQUIRE(OK(DB, "add", "build/check/embedding-use.lang"));
  REQUIRE(hash_of("sortedResult", sorted));
  REQUIRE(OK(DB, "query", "refs", "scoreOf") && contains(out, "similarity transparent\n"));
  REQUIRE(OK(DB, "query", "refs", joined) && contains(out, "best transparent\n") &&
          contains(out, "union transparent\n") && contains(out, "addScore transparent\n"));
  REQUIRE(OK(DB, "query", "refs", question) && contains(out, "best transparent\n") &&
          contains(out, "docs transparent\n") && contains(out, "maySeeQuery transparent\n"));
  REQUIRE(OK(DB, "query", "refs", "docs") && contains(out, "prepare transparent\n") &&
          contains(out, "documentsAt transparent\n"));
  REQUIRE(OK(DB, "query", "refs", "replayDoc") && contains(out, "runDoc transparent\n"));
  REQUIRE(OK(DB, "query", "refs", "chosenPosition") && contains(out, "choose transparent\n"));
  REQUIRE(refused_add("def dimension : Proof (Nat -> Option Dimension) := fun n => none\n",
                      "CUBE_TYPE", ": dimensionBoundary:", detail));
  REQUIRE(same("dimension", dim) && OK(DB, "query", "detail", detail) &&
          contains(out, "dimensionBoundary"));
  REQUIRE(refused_add("def sameSpace : Proof (Space -> Space -> Flag) := fun s t => flagYes\n",
                      "CUBE_TYPE", ": compatibleOnly:", NULL));
  REQUIRE(same("sameSpace", decision) && same("about", question));
  REQUIRE(refused_add("def choose : Proof ((xs : Shortlist) -> Member xs -> Target) :=\n"
                      "  fun xs m => panel\n", "CUBE_TYPE", ": chosenPosition:", NULL));
  REQUIRE(same("choose", choice) && same("sortedResult", sorted));
  REQUIRE(refused_add("def similarity : Proof ((s : Space) -> V s query -> V s document -> Score) :=\n"
                      "  fun s u v => fin 20001 10000\n",
                      "STORE_INCOMPLETE", ": afterRemoving: include this dependent of bestUnion", NULL));
  REQUIRE(same("similarity", score) && same("bestUnion", joined));
  REQUIRE(OK(DB, "query", "refs", "afterRemoving") && contains(out, "bestUnion transparent\n") &&
          contains(out, "rescoreAfter transparent\n"));
  REQUIRE(OK(DB, "query", "refs", "fullUnion") && contains(out, "bestUnion transparent\n"));
  REQUIRE(OK(DB, "rename", "similarity", "savedSimilarity") && same("savedSimilarity", score));
  REQUIRE(OK(DB, "query", "refs", "scoreOf") && contains(out, "savedSimilarity transparent\n"));
  REQUIRE(same("about", question) && same("bestUnion", joined));
  snprintf(exported, sizeof exported, "%s/embedding-export.db", dir);
  REQUIRE(OK(DB, "export", exported));
  select_db("embedding-export.db");
  REQUIRE(same("savedSimilarity", score) && same("bestUnion", joined));
  REQUIRE(same("sortedResult", sorted) && same("choose", choice));
  REQUIRE(put("def reopenedScore : Proof (Path Score\n"
              "  (savedSimilarity baseSpace queryVector opposite) (fin 20001 0)) :=\n"
              "  refl (fin 20001 0)\n"));
  REQUIRE(put("def reopenedChoice : Proof (Path Target (choose shown frozenMember) remote) :=\n"
              "  refl remote\n"));
  REQUIRE(refused_add("def crossed : Proof Score := savedSimilarity baseSpace queryVector nextVector\n",
                      "CUBE_TYPE", ": crossed:", NULL));
  REQUIRE(refused_add("def forgeChoice : Proof Target := choose completelyEmpty frozenMember\n",
                      "CUBE_TYPE", ": forgeChoice:", NULL));
  REQUIRE(CALL(1, "REFUSE_ERASURE", DB, "eval", "reopenedScore"));
  REQUIRE(CALL(1, "REFUSE_ERASURE", DB, "eval", "reopenedChoice"));
  REQUIRE(CALL(1, "REFUSE_ERASURE", DB, "eval", joined));
  REQUIRE(refused_add("def runScore : Nat := savedSimilarity\n", "REFUSE_ERASURE", ": runScore:", NULL));

  /* The other client reconstructs the same primitives and class map. */
  select_db("summary.db");
  REQUIRE(OK(DB, "add", "build/check/summary-lib.lang"));
  REQUIRE(same("similarity", score) && same("bestUnion", joined));
  REQUIRE(hash_of("bestImage", maximum) && hash_of("aboutImage", image));
  REQUIRE(OK(DB, "add", "build/check/summary-use.lang"));
  REQUIRE(OK(DB, "query", "refs", maximum) && contains(out, "maximumImage transparent\n") &&
          contains(out, "queryFold transparent\n"));
  REQUIRE(OK(DB, "query", "refs", "queryFold") && contains(out, "bestUnion transparent\n"));
  REQUIRE(OK(DB, "query", "refs", "encodeImage") && contains(out, "runTruth transparent\n"));
  REQUIRE(OK(DB, "query", "refs", image) && contains(out, "scoreImage transparent\n") &&
          contains(out, "askFixed transparent\n"));
  REQUIRE(OK(DB, "query", "refs", "sampleClass") && contains(out, "collectBest transparent\n"));
  REQUIRE(put("def openedSummary : Proof (BestImage baseSpace queryVector) :=\n"
              "  bestImage baseSpace queryVector\n"));
  REQUIRE(refused_add("def inventTop : Proof ((f : Failure) ->\n"
                      "  Path (Option Score) (fst (sampleClass f)) highScore) :=\n"
                      "  fun f => refl highScore\n", "CUBE_TYPE", ": inventTop:", NULL));
  REQUIRE(same("bestImage", maximum) && same("aboutImage", image));
  REQUIRE(CALL(1, "REFUSE_ERASURE", DB, "eval", "openedSummary"));
  REQUIRE(CALL(1, "REFUSE_ERASURE", DB, "eval", image));

  select_db("slots.db");
  REQUIRE(OK(DB, "add", "build/check/slots-lib.lang"));
  REQUIRE(same("bestImage", maximum) && same("bestUnion", joined));
  REQUIRE(OK(DB, "add", "build/check/slots-use.lang"));
  REQUIRE(hash_of("scoreCells", image));
  REQUIRE(OK(DB, "query", "refs", image) && contains(out, "scoredCells transparent\n") &&
          contains(out, "slotChart transparent\n"));
  REQUIRE(OK(DB, "query", "refs", "scoredCells") && contains(out, "representatives transparent\n") &&
          contains(out, "certify transparent\n"));
  REQUIRE(refused_add("def zeroSlot : Proof (inTable realZero) := refl realZero\n",
                      "CUBE_TYPE", ": zeroSlot:", NULL));
  REQUIRE(same("scoreCells", image) && same("bestImage", maximum));
  REQUIRE(CALL(1, "REFUSE_ERASURE", DB, "eval", image));
  return 1;
}

/* Load each library before its client. Replace a definition with
   another of the same type. Check the dependent proof and rollback. */
static int protocol_packages(void) {
  char package[65], audit[65], law[65], book[65], detail[65], exported[192];
  select_db("protocol.db");
  REQUIRE(OK(DB, "add", "build/check/protocol-lib.lang"));
  REQUIRE(hash_of("gateImage", package) && hash_of("basisOf", book));
  REQUIRE(OK(DB, "add", "build/check/protocol-use.lang"));
  REQUIRE(hash_of("demoAudit", audit) && hash_of("lostCounts", law));
  REQUIRE(OK(DB, "query", "refs", "panelObserver") && contains(out, "gateImage transparent\n"));
  REQUIRE(OK(DB, "query", "refs", audit) && contains(out, "traceCode transparent\n"));
  REQUIRE(OK(DB, "query", "refs", law) && contains(out, "demoAudit transparent\n") &&
          contains(out, "noAckFull transparent\n"));
  REQUIRE(refused_add("def demoAudit : Proof (List TraceItem -> AuditCode) :=\n"
                      "  fun log => auditEmpty\n", "CUBE_TYPE", ": lostCounts:", detail));
  REQUIRE(same("demoAudit", audit) && same("lostCounts", law) && same("gateImage", package));
  REQUIRE(OK(DB, "query", "detail", detail) && contains(out, "lostCounts"));
  REQUIRE(OK(DB, "query", "refs", law) && contains(out, "demoAudit transparent\n"));
  REQUIRE(OK(DB, "rename", "demoAudit", "savedAudit") && same("savedAudit", audit));
  REQUIRE(OK(DB, "query", "refs", law) && contains(out, "savedAudit transparent\n"));
  snprintf(exported, sizeof exported, "%s/protocol-copy.db", dir);
  REQUIRE(OK(DB, "export", exported));
  select_db("protocol-copy.db");
  REQUIRE(same("savedAudit", audit) && same("gateImage", package) && same("lostCounts", law));
  REQUIRE(put("def reopenedAudit : Proof (Path AuditCode (savedAudit doubled) auditOther) :=\n"
              "  refl auditOther\n"));
  REQUIRE(put("def reopenedWindow : Proof (GateImage panel 2 twoVisits) := panelObserver\n"));
  REQUIRE(refused_add("def copiedGrant : Proof (Grant panel -> Prod (BasisAt panel) (Grant panel)) :=\n"
                      "  fun g => pair (basisOf panel g) g\n", "CUBE_AFFINE", ": copiedGrant:", NULL));
  REQUIRE(refused_add("def runWindow : Nat := reopenedWindow\n",
                      "REFUSE_ERASURE", ": runWindow:", NULL));
  REQUIRE(CALL(1, "REFUSE_ERASURE", DB, "eval", package));
  REQUIRE(CALL(1, "REFUSE_ERASURE", DB, "eval", "reopenedAudit"));

  select_db("observations.db");
  REQUIRE(OK(DB, "add", "build/check/observations-lib.lang"));
  REQUIRE(same("basisOf", book) && hash_of("selectionImage", package));
  REQUIRE(OK(DB, "add", "build/check/observations-use.lang"));
  REQUIRE(hash_of("atDraft", audit) && hash_of("lostEitherWay", law));
  REQUIRE(OK(DB, "query", "refs", "bothReadings") && contains(out, "selectionImage transparent\n"));
  REQUIRE(OK(DB, "query", "refs", audit) && contains(out, "readCall transparent\n"));
  REQUIRE(OK(DB, "query", "refs", law) && contains(out, "atDraft transparent\n"));
  REQUIRE(refused_add("def atDraft : Proof (Primitive -> CallView) := fun m => queuedReply\n",
                      "CUBE_TYPE", ": lostEitherWay:", detail));
  REQUIRE(same("atDraft", audit) && same("lostEitherWay", law) && same("selectionImage", package));
  REQUIRE(OK(DB, "query", "detail", detail) && contains(out, "lostEitherWay"));
  REQUIRE(OK(DB, "query", "refs", law) && contains(out, "atDraft transparent\n"));
  snprintf(exported, sizeof exported, "%s/observations-copy.db", dir);
  REQUIRE(OK(DB, "export", exported));
  select_db("observations-copy.db");
  REQUIRE(same("atDraft", audit) && same("lostEitherWay", law) && same("selectionImage", package));
  REQUIRE(put("def reopenedCall : Proof (Path CallView (atDraft lostAfter) missedReply) :=\n"
              "  refl missedReply\n"));
  REQUIRE(refused_add("def inventedAck : Proof (Path CallView (atDraft lostAfter) queuedReply) :=\n"
                      "  refl queuedReply\n", "CUBE_TYPE", ": inventedAck:", NULL));
  REQUIRE(refused_add("def runReader : Nat := bothReadings\n",
                      "REFUSE_ERASURE", ": runReader:", NULL));
  REQUIRE(CALL(1, "REFUSE_ERASURE", DB, "eval", package));
  REQUIRE(CALL(1, "REFUSE_ERASURE", DB, "eval", "reopenedCall"));
  return 1;
}

/* Send changes through the ordinary dependency checks. After a
   refusal the original values must still work in an exported copy. */
static int recording_packages(void) {
  char image[65], result[65], law[65], detail[65], runs[65], exported[192];
  select_db("recordings.db");
  REQUIRE(OK(DB, "add", "build/check/recordings-lib.lang"));
  REQUIRE(hash_of("reportRecords", image));
  REQUIRE(OK(DB, "add", "build/check/recordings-use.lang"));
  REQUIRE(hash_of("savedSettlement", result) && hash_of("fullRecord", law));
  REQUIRE(OK(DB, "query", "refs", "lossRecords") && contains(out, "reportRecords transparent\n"));
  REQUIRE(OK(DB, "query", "refs", "recordedCaller") && contains(out, "closeCaller transparent\n"));
  REQUIRE(OK(DB, "query", "refs", law) && contains(out, "savedSettlement transparent\n"));
  REQUIRE(refused_add("def savedSettlement : Proof (Archive Audit) := archiveOne Audit noAckEmpty\n",
                      "CUBE_TYPE", ": fullRecord:", detail));
  REQUIRE(same("savedSettlement", result) && same("fullRecord", law));
  REQUIRE(OK(DB, "query", "detail", detail) && contains(out, "fullRecord"));
  REQUIRE(OK(DB, "query", "refs", "tripCertificate") && contains(out, "onSchedule transparent\n"));
  REQUIRE(refused_add("def afterDeparture : Proof (Steps -> StepAnswer panel) := tripRead\n",
                      "CUBE_TYPE", ": repaired:", detail));
  REQUIRE(OK(DB, "query", "detail", detail) && contains(out, "repaired"));
  snprintf(exported, sizeof exported, "%s/recordings-copy.db", dir);
  REQUIRE(OK(DB, "export", exported));
  select_db("recordings-copy.db");
  REQUIRE(same("reportRecords", image) && same("savedSettlement", result) && same("fullRecord", law));
  REQUIRE(OK(DB, "query", "refs", law) && contains(out, "savedSettlement transparent\n"));
  REQUIRE(put("def reopenedReport : Proof (Path Audit (entryValue Audit (fst savedSettlement))\n"
              "  noAckFull) := fullRecord\n"));
  REQUIRE(put("def reopenedTrip : Proof (Path (StepAnswer panel)\n"
              "  (afterDeparture returnOnly) visitEnd) := refl visitEnd\n"));
  REQUIRE(CALL(1, "REFUSE_ERASURE", DB, "eval", "reopenedTrip"));
  REQUIRE(put("def reopenedBasis : Proof (Unit -> BasisAt panel) :=\n"
              "  fun u => entryValue (BasisAt panel) (fst recordedGrant)\n"));
  REQUIRE(refused_add("def recovered : Proof (Unit -> Grant panel) :=\n"
                      "  fun u => entryValue (BasisAt panel) (fst recordedGrant)\n",
                      "CUBE_TYPE", ": recovered:", NULL));
  REQUIRE(CALL(1, "REFUSE_ERASURE", DB, "eval", "reopenedReport"));
  REQUIRE(CALL(1, "REFUSE_ERASURE", DB, "eval", image));

  select_db("completions.db");
  REQUIRE(OK(DB, "add", "build/check/completions-lib.lang"));
  REQUIRE(hash_of("runImage", runs) && hash_of("thereProbe", image));
  REQUIRE(OK(DB, "add", "build/check/completions-use.lang"));
  REQUIRE(hash_of("exchangeSlots", result) && hash_of("sameCutChoices", law));
  REQUIRE(OK(DB, "query", "refs", "completedThere") && contains(out, "thereProbe transparent\n"));
  REQUIRE(OK(DB, "query", "refs", "ranAtLoss") && contains(out, "checkedCompletion transparent\n"));
  REQUIRE(OK(DB, "query", "refs", law) && contains(out, "swappedBits transparent\n"));
  REQUIRE(refused_add("def exchangeSlots : Proof (Reindex 2) := stay 2\n",
                      "CUBE_TYPE", ": sameCutChoices:", detail));
  REQUIRE(same("exchangeSlots", result) && same("sameCutChoices", law));
  REQUIRE(OK(DB, "query", "detail", detail) && contains(out, "sameCutChoices"));
  snprintf(exported, sizeof exported, "%s/completions-copy.db", dir);
  REQUIRE(OK(DB, "export", exported));
  select_db("completions-copy.db");
  REQUIRE(same("thereProbe", image) && same("exchangeSlots", result) && same("sameCutChoices", law));
  REQUIRE(OK(DB, "query", "refs", "swappedBits") && contains(out, "exchangeSlots transparent\n"));
  REQUIRE(put("def reopenedSlot : Proof (Path Flag (swappedBits (fin 2 0)) flagNo) := refl flagNo\n"));
  REQUIRE(refused_add("def runProbe : Nat := testedLoss\n", "REFUSE_ERASURE", ": runProbe:", NULL));
  REQUIRE(CALL(1, "REFUSE_ERASURE", DB, "eval", "reopenedSlot"));
  REQUIRE(CALL(1, "REFUSE_ERASURE", DB, "eval", image));

  select_db("providers.db");
  REQUIRE(OK(DB, "add", "build/check/providers-lib.lang"));
  REQUIRE(same("runImage", runs) && hash_of("deliveryProbes", image));
  REQUIRE(OK(DB, "add", "build/check/providers-use.lang"));
  REQUIRE(hash_of("completeTape", result) && hash_of("bothObservations", law));
  REQUIRE(OK(DB, "query", "refs", law) && contains(out, "deliveryProbes transparent\n") &&
          contains(out, "completeTape transparent\n"));
  REQUIRE(refused_add("def completeTape : Proof (DeliveryReport panel) :=\n"
                      "  pair (uncertain panel firstNumber) (nil TraceItem)\n",
                      "CUBE_TYPE", ": bothObservations:", detail));
  REQUIRE(same("completeTape", result) && same("bothObservations", law));
  REQUIRE(OK(DB, "query", "detail", detail) && contains(out, "bothObservations"));
  snprintf(exported, sizeof exported, "%s/providers-copy.db", dir);
  REQUIRE(OK(DB, "export", exported));
  select_db("providers-copy.db");
  REQUIRE(same("deliveryProbes", image) && same("completeTape", result) && same("bothObservations", law));
  REQUIRE(OK(DB, "query", "refs", law) && contains(out, "completeTape transparent\n"));
  REQUIRE(put("def reopenedLoss : Proof (Completed (Outcome panel) replyRun h1\n"
              "  (uncertain panel firstNumber) loggedCut) := lostOutcome\n"));
  REQUIRE(refused_add("def runAttempt : Nat := executionProbe\n",
                      "REFUSE_ERASURE", ": runAttempt:", NULL));
  REQUIRE(CALL(1, "REFUSE_ERASURE", DB, "eval", "reopenedLoss"));
  REQUIRE(CALL(1, "REFUSE_ERASURE", DB, "eval", image));
  return 1;
}

static int sql(sqlite3 *s, const char *command) {
  fprintf(trace, "sql %s\n", command);
  return sqlite3_exec(s, command, NULL, NULL, NULL) == SQLITE_OK ||
         fail("SQL %s: %s", command, sqlite3_errmsg(s));
}

static int answer(sqlite3 *s, const char *query, const char *want) {
  sqlite3_stmt *st = NULL;
  if (sqlite3_prepare_v2(s, query, -1, &st, NULL) != SQLITE_OK) return fail("prepare %s", query);
  int rc = sqlite3_step(st);
  const char *v = rc == SQLITE_ROW ? (const char *)sqlite3_column_text(st, 0) : NULL;
  fprintf(trace, "sql %s\nexpected %s\ngot %s\n", query, want, v ? v : "(null)");
  int ok = v && !strcmp(v, want) && sqlite3_step(st) == SQLITE_DONE;
  return sqlite3_finalize(st) == SQLITE_OK && ok;
}

static int conflict(void) {
  char taken[65], existing[65], cmd[512];
  sqlite3 *s = NULL;
  int ok = 1;
  select_db("source.db");
  CHECK(put("def fresh : Nat := 913\n") && hash_of("fresh", taken));
  select_db("hit.db");
  CHECK(put("def previous : Nat := 31\n") && hash_of("previous", existing));
  CHECK(sqlite3_open(db, &s) == SQLITE_OK);
  snprintf(cmd, sizeof cmd, "INSERT INTO objects(hash,syntax,signature,core,display) "
           "SELECT '%s',syntax,signature,core,display FROM objects", taken);
  CHECK(sql(s, cmd));
  CHECK(refused_add("def previous : Nat := 32\ndef fresh : Nat := 913\n",
                    "STORE_CONFLICT", ": fresh:", NULL));
  CHECK(answer(s, "SELECT count(*) FROM objects", "2"));
  CHECK(answer(s, "SELECT count(DISTINCT syntax) FROM objects", "1"));
  CHECK(answer(s, "SELECT count(*) FROM names", "1"));
  CHECK(same("previous", existing));
  CHECK(CALL(1, "STORE_CORRUPT", DB, "eval", taken) && contains(err, taken) && !strstr(err, "%h"));
done:
  if (s && sqlite3_close(s) != SQLITE_OK) ok = fail("close conflict db");
  return ok;
}

static int late_write(void) {
  sqlite3 *s = NULL;
  int ok = 1;
  char root[65], mid[65], test[65], detail[65];
  select_db("write.db");
  CHECK(write_file(input, "def base : Nat := 7\ndef alias : Nat := base\n"
                          "def accepted : Flag := natLe alias 9\n"));
  CHECK(OK(DB, "add", input, "--test", "accepted"));
  CHECK(hash_of("base", root) && hash_of("alias", mid) && hash_of("accepted", test));
  CHECK(sqlite3_open(db, &s) == SQLITE_OK);
  CHECK(sql(s, "CREATE TABLE touched(previous TEXT);"
               "CREATE TRIGGER observe AFTER UPDATE ON names BEGIN "
               "INSERT INTO touched VALUES(OLD.name); END;"
               "CREATE TRIGGER refuse BEFORE UPDATE OF hash ON names WHEN OLD.name='accepted' "
               "BEGIN SELECT RAISE(ABORT,'last write refused'); END"));
  CHECK(OK(DB, "rename", "base", "price"));
  CHECK(answer(s, "SELECT previous FROM touched", "base"));
  CHECK(same("price", root) && same("alias", mid) && same("accepted", test));
  CHECK(refused_add("def price : Nat := 8\n", "STORE_SQL", ": accepted: last write refused", detail));
  CHECK(OK(DB, "query", "detail", detail) && contains(out, ": accepted: last write refused"));
  CHECK(answer(s, "SELECT previous FROM touched", "base"));
  CHECK(answer(s, "SELECT count(*) FROM objects", "3"));
  CHECK(same("price", root) && same("alias", mid) && same("accepted", test));
  CHECK(get("refs", "alias", "price opaque\n"));
  CHECK(OK(DB, "rename", "accepted", "ticketTest"));
  CHECK(refused_add("def price : Nat := 10\n", "STORE_TEST", ": ticketTest:", NULL));
  CHECK(same("price", root) && same("alias", mid) && same("ticketTest", test));
done:
  if (s && sqlite3_close(s) != SQLITE_OK) ok = fail("close write db");
  return ok;
}

/* Read only the main file through its existing handle. Opening and closing
   another descriptor could release the process's SQLite file locks. */
static int raw_copy(sqlite3 *s, const char *path) {
  sqlite3_file *file = NULL;
  sqlite3_int64 len = 0;
  unsigned char buf[4096];
  if (sqlite3_file_control(s, "main", SQLITE_FCNTL_FILE_POINTER, &file) != SQLITE_OK ||
      !file || file->pMethods->xFileSize(file, &len) != SQLITE_OK || len <= 0 || len > 16777216) return 0;
  FILE *copy = fopen(path, "wb");
  if (!copy) return 0;
  int ok = 1;
  for (sqlite3_int64 pos = 0; ok && pos < len; pos += sizeof buf) {
    size_t n = (size_t)(len - pos) < sizeof buf ? (size_t)(len - pos) : sizeof buf;
    ok = file->pMethods->xRead(file, buf, (int)n, pos) == SQLITE_OK && fwrite(buf, 1, n, copy) == n;
  }
  return !fclose(copy) && ok;
}

static int alone_file(void) {
  char path[180];
  snprintf(path, sizeof path, "%s/alone", dir);
  DIR *d = opendir(path);
  if (!d) return 0;
  struct dirent *e;
  unsigned files = 0;
  int ok = 1;
  while ((e = readdir(d))) {
    const char *name = e->d_name;
    if (!strcmp(name, ".") || !strcmp(name, "..")) continue;
    if (strcmp(name, "only.db")) ok = fail("unexpected export file %s", name);
    files++;
  }
  return !closedir(d) && ok && files == 1;
}

static int snapshot(void) {
  sqlite3 *reader = NULL, *alone = NULL;
  int ok = 1;
  char before[65], after[65], old[65], now[65], first[132], final[132];
  char dest[200], moved[200], raw[200], wal[220];
  const char *both = "SELECT group_concat(hash,',') FROM (SELECT hash FROM names ORDER BY name)";
  struct stat info;
  select_db("live.db");
  snprintf(dest, sizeof dest, "%s/export.db", dir);
  snprintf(raw, sizeof raw, "%s/raw.db", dir);
  snprintf(moved, sizeof moved, "%s/alone", dir);
  CHECK(!mkdir(moved, 0700));
  snprintf(moved, sizeof moved, "%s/alone/only.db", dir);
  CHECK(put("def base : Nat := 4\ndef derived : Nat := base\n"));
  CHECK(hash_of("base", before) && hash_of("derived", old));
  snprintf(first, sizeof first, "%s,%s", before, old);
  CHECK(sqlite3_open(db, &reader) == SQLITE_OK);
  CHECK(answer(reader, "PRAGMA journal_mode", "wal"));
  CHECK(sql(reader, "PRAGMA wal_checkpoint(TRUNCATE)"));
  CHECK(sql(reader, "BEGIN") && answer(reader, both, first));
  CHECK(put("def base : Nat := 8\n"));
  CHECK(hash_of("base", after) && hash_of("derived", now));
  /* The v1 input sizes are 106 and 154 bytes. The latter embeds the
     raw digest of base in both the syntax and elaborated core. */
  CHECK(!strcmp(after, "68d6e0ddb2f3baecac44c376979545f6e3691f3804988b0b8f4c0a36da958164"));
  CHECK(!strcmp(now, "37bc40841c0603cf643480c25c513d23a5c24ed8c025d3279d3a1605bd78d4bb"));
  CHECK(strcmp(before, after) && strcmp(old, now) && answer(reader, both, first));
  snprintf(final, sizeof final, "%s,%s", after, now);
  snprintf(wal, sizeof wal, "%s-wal", db);
  CHECK(!stat(wal, &info) && info.st_size > 32);
  fprintf(trace, "live WAL %lld bytes\n", (long long)info.st_size);
  CHECK(raw_copy(reader, raw));
  /* A clean WAL-mode main file can outlive both side files. The copy
     here contains the earlier checkpoint, with no journal of its own. */
  CHECK(OK(compiler, "--db", raw, "eval", "derived") && expected("earlier checkpoint", "4\n"));
  CHECK(sqlite3_open(raw, &alone) == SQLITE_OK && answer(alone, both, first));
  CHECK(sqlite3_close(alone) == SQLITE_OK);
  alone = NULL;
  CHECK(OK(DB, "export", dest) && !rename(dest, moved));
  CHECK(answer(reader, both, first) && sql(reader, "COMMIT") && answer(reader, both, final));
  CHECK(sqlite3_close(reader) == SQLITE_OK);
  reader = NULL;
  CHECK(sqlite3_open_v2(moved, &alone, SQLITE_OPEN_READONLY, NULL) == SQLITE_OK);
  CHECK(answer(alone, "PRAGMA journal_mode", "delete"));
  CHECK(answer(alone, "PRAGMA integrity_check", "ok"));
  CHECK(answer(alone, "SELECT count(*) FROM pragma_foreign_key_check", "0"));
  CHECK(answer(alone, both, final) && sqlite3_close(alone) == SQLITE_OK);
  alone = NULL;
  CHECK(OK(compiler, "--db", moved, "eval", now) && expected("moved snapshot", "8\n"));
  CHECK(CALL(1, "STORE_EXPORT", DB, "export", moved));
  CHECK(OK(compiler, "--db", moved, "eval", old) && expected("preserved snapshot", "4\n"));
  CHECK(alone_file());
  snprintf(wal, sizeof wal, "%s-wal", dest);
  CHECK(write_file(wal, "previous side file"));
  CHECK(CALL(1, "STORE_EXPORT", DB, "export", dest));
  CHECK(stat(dest, &info) != 0 && !stat(wal, &info) && info.st_size == 18);
done:
  if (alone && sqlite3_close(alone) != SQLITE_OK) ok = fail("close snapshot alone db");
  if (reader) {
    if (!sqlite3_get_autocommit(reader)) sql(reader, "ROLLBACK");
    if (sqlite3_close(reader) != SQLITE_OK) ok = fail("close snapshot reader db");
  }
  return ok;
}

static int late_changes(void) {
  char old[65], id[65], last[65];
  select_db("late.db");
  REQUIRE(put("def source : Nat := 9\ndef mid : Nat := source\ndef lastUse : Nat := mid\n"));
  REQUIRE(hash_of("source", old) && hash_of("lastUse", last));
  REQUIRE(refused_add("def source : Flag := flagYes\ndef mid : Nat := 4\n",
                      "STORE_INCOMPLETE", ": lastUse:", NULL));
  REQUIRE(same("source", old) && same("lastUse", last));
  /* A new prerequisite makes source ready after mid and lastUse.
     The old graph still requires both callers to be checked. */
  REQUIRE(put("def ready : Flag := flagYes\ndef source : Flag := ready\n"
              "def mid : Nat := 4\ndef lastUse : Nat := mid\n"));
  REQUIRE(contains(out, "reused=0 "));
  REQUIRE(get("callers", "source", "") && get("dependents", "ready", "source\n"));
  REQUIRE(hash_of("lastUse", id) && strcmp(id, last));
  REQUIRE(OK(DB, "eval", "lastUse") && expected("detached", "4\n"));
  REQUIRE(OK(DB, "eval", last) && expected("old chain", "9\n"));
  REQUIRE(refused_add("def mid : Nat := lastUse\n", "REFUSE_REC", "cycle", NULL));
  REQUIRE(same("lastUse", id));
  return 1;
}

static int opaque_tests(void) {
  char original[65];
  select_db("opaque.db");
  REQUIRE(write_file(input, "def enabled : Flag := flagYes\ndef predicate : Flag := enabled\n"));
  REQUIRE(OK(DB, "add", input, "--test", "predicate"));
  REQUIRE(get("refs", "predicate", "enabled opaque\n"));
  REQUIRE(hash_of("enabled", original));
  REQUIRE(refused_add("def enabled : Flag := flagNo\n", "STORE_TEST", ": predicate:", NULL));
  REQUIRE(same("enabled", original));
  REQUIRE(put("def enabled : Flag := natEq 3 3\n"));
  REQUIRE(contains(out, "rechecked=0 rehashed=1 reused=1 tests=1 "));
  REQUIRE(refused_add("def enabled : Nat := 9\ndef predicate : Flag := natLe enabled 8\n",
                      "STORE_TEST", ": predicate:", NULL));
  REQUIRE(get("type", "enabled", "Flag\n"));
  REQUIRE(put("def enabled : Nat := 7\ndef predicate : Flag := natLe enabled 8\n"));
  REQUIRE(contains(out, "rechecked=1 rehashed=1 reused=0 tests=1 "));
  return 1;
}

static int separate(void) {
  sqlite3 *foreign = NULL;
  int ok = 1;
  char side_wal[200], side_shm[200], side_jrn[200];
  struct stat st;
  select_db("foreign.db");
  CHECK(sqlite3_open(db, &foreign) == SQLITE_OK);
  CHECK(sql(foreign, "CREATE TABLE unrelated(content); INSERT INTO unrelated VALUES(21)"));
  CHECK(write_file(input, "def a : Nat := 1\n") && CALL(1, "STORE_FORMAT", DB, "add", input));
  CHECK(answer(foreign, "SELECT content FROM unrelated", "21"));
  CHECK(answer(foreign, "SELECT count(*) FROM sqlite_master", "1"));
  CHECK(sqlite3_close(foreign) == SQLITE_OK);
  foreign = NULL;
  /* A read-only query on a foreign WAL DB or journal DB must not touch side files. */
  snprintf(side_jrn, sizeof side_jrn, "%s-journal", db);
  CHECK(write_file(side_jrn, "hot journal sentinel"));
  CHECK(CALL(1, "STORE_FORMAT", DB, "query", "hash", "a"));
  CHECK(!stat(side_jrn, &st) && st.st_size == 20);
  select_db("foreign-wal.db");
  CHECK(sqlite3_open(db, &foreign) == SQLITE_OK);
  CHECK(sql(foreign, "PRAGMA journal_mode=WAL; CREATE TABLE other(x); INSERT INTO other VALUES(1)"));
  CHECK(sqlite3_close(foreign) == SQLITE_OK);
  foreign = NULL;
  snprintf(side_wal, sizeof side_wal, "%s-wal", db);
  snprintf(side_shm, sizeof side_shm, "%s-shm", db);
  unlink(side_wal);
  unlink(side_shm);
  CHECK(CALL(1, "STORE_FORMAT", DB, "query", "hash", "a"));
  CHECK(stat(side_wal, &st) != 0 && stat(side_shm, &st) != 0);
  select_db("spaces.db");
  CHECK(put("def temp : Nat := 7\n"));
  CHECK(write_file(input, "def temp : Nat := 8\n") &&
        OK(DB, "--namespace", "other", "add", input));
  CHECK(OK(DB, "eval", "temp") && expected("default space", "7\n"));
  CHECK(OK(DB, "--namespace", "other", "eval", "temp") && expected("other space", "8\n"));
done:
  if (foreign && sqlite3_close(foreign) != SQLITE_OK) ok = fail("close foreign db");
  return ok;
}

static int restored_core(void) {
  char before[65], after[65];
  select_db("restored.db");
  REQUIRE(put(
    "def seed : Nat := 4\n"
    "def choose : Flag -> Nat -> Nat -> Nat := fun f a b => flagIf f a b\n"
    "def subNat : Nat -> Nat -> Nat := fun a b => natSub a b\n"
    "def divNat : Nat -> Nat := fun a => natDiv a 2\n"
    "def cAdd : Nat -> Nat -> Option Nat := fun a b => checkedAdd a b\n"
    "def cMul : Nat -> Nat -> Option Nat := fun a b => checkedMul a b\n"
    "def cDiv : Nat -> Nat -> Option Nat := fun a b => checkedDiv a b\n"
    "def cFin : Nat -> Option (Fin 5) := fun i => checkedFin 5 i\n"
    "def bounded : Nat := indexOf (fin 5 3)\n"
    "def swapPair : Prod Nat Nat -> Prod Nat Nat := fun p => pair (second p) (first p)\n"
    "def pickSum : Sum Nat Nat -> Nat := fun s => either (fun x => natSub x 1) (fun y => natSub y 2) s\n"
    "def optVal : Option Nat -> Nat := fun o => option 99 (fun x => x) o\n"
    "def optMap : Option Nat -> Option Nat := fun o => map (fun x => natSub x 2) o\n"
    "def optBind : Option Nat -> Option Nat := fun o => bind o (fun x => pure (natSub x 3))\n"
    "def optFilt : Option Nat -> Option Nat := fun o => filter (fun x => natLe 5 x) o\n"
    "def sumMap : Sum Nat Nat -> Sum Nat Nat := fun s => map (fun x => natSub x 4) s\n"
    "def listLen : List Nat -> Nat := fun xs => fold (fun (x : Nat) (acc : Nat) => option 0 (fun r => r) (checkedAdd acc 1)) 0 xs\n"
    "def listFilt : List Nat -> List Nat := fun xs => filter (fun x => natLe 2 x) xs\n"
    "def natSum : Nat -> Nat := fun x => fold (fun (acc : Nat) => option 0 (fun r => r) (checkedAdd acc 1)) x 4\n"
    "def mkList : List Nat := unfold (fun (k : Nat) => some (pair k (natSub k 1))) 3 3\n"
    "def depPack : Sigma (n : Nat) (Fin 5) := pack 2 (fin 5 2)\n"
    "def eqRefl : Eq Nat 3 3 := refl\n"
    "def eqSymm : Eq Nat 3 3 := symm eqRefl\n"
    "def eqTrans : Eq Nat 3 3 := trans eqRefl eqSymm\n"
    "def eqCong : Eq Nat 2 2 := cong (fun n => natSub n 1) eqTrans\n"
    "def eqTransp : Nat := transport (fun (n : Nat) => Nat) eqCong 7\n"
    "def emptyOpt : Option Nat := none\n"
    "def opaqueUse : Nat -> Nat := fun x => option (natSub x 1) (fun (y : Nat) => seed) emptyOpt\n"));
  REQUIRE(hash_of("opaqueUse", before));
  /* Second transaction does not re-supply the callees, forcing restore_core(). */
  REQUIRE(write_file(input,
    "def checkOps : Flag :=\n"
    "  flagIf (natEq (choose flagYes 4 9) 4)\n"
    "  (flagIf (natEq (choose flagNo 4 9) 9)\n"
    "  (flagIf (natEq (subNat 9 4) 5)\n"
    "  (flagIf (natEq (divNat 9) 4)\n"
    "  (flagIf (natEq (optVal (cAdd 2 3)) 5)\n"
    "  (flagIf (natEq (optVal (cAdd 18446744073709551615 1)) 99)\n"
    "  (flagIf (natEq (optVal (cMul 3 7)) 21)\n"
    "  (flagIf (natEq (optVal (cDiv 9 0)) 99)\n"
    "  (flagIf (natEq (option 99 (fun f => indexOf f) (cFin 4)) 4)\n"
    "  (flagIf (natEq (option 99 (fun f => indexOf f) (cFin 5)) 99)\n"
    "  (flagIf (natEq bounded 3)\n"
    "  (flagIf (natEq (first (swapPair (pair 2 8))) 8)\n"
    "  (flagIf (natEq (pickSum (inl 5)) 4)\n"
    "  (flagIf (natEq (pickSum (inr 5)) 3)\n"
    "  (flagIf (natEq (optVal (optMap (some 9))) 7)\n"
    "  (flagIf (natEq (optVal (optBind (some 11))) 8)\n"
    "  (flagIf (natEq (optVal (optFilt (some 6))) 6)\n"
    "  (flagIf (natEq (optVal (optFilt (some 3))) 99)\n"
    "  (flagIf (natEq (pickSum (sumMap (inr 10))) 4)\n"
    "  (flagIf (natEq (listLen (listFilt mkList)) 2)\n"
    "  (flagIf (natEq (natSum 3) 7)\n"
    "  (flagIf (natEq (natAdd (witness depPack) (indexOf (payload depPack))) 4)\n"
    "  (natEq eqTransp 7)\n"
    "  flagNo) flagNo) flagNo) flagNo) flagNo) flagNo) flagNo) flagNo) flagNo) flagNo)\n"
    "  flagNo) flagNo) flagNo) flagNo) flagNo) flagNo) flagNo) flagNo) flagNo) flagNo)\n"
    "  flagNo) flagNo\n"));
  REQUIRE(OK(DB, "add", input, "--test", "checkOps"));
  /* Reused non-forwarding opaque dependent must match fresh syntax recheck on eval. */
  REQUIRE(put("def seed : Nat := 11\n") && contains(out, "rehashed=1 reused=1 "));
  REQUIRE(hash_of("opaqueUse", after) && strcmp(before, after));
  REQUIRE(OK(DB, "eval", "opaqueUse", "5") && expected("reused roundtrip", "4\n"));
  return 1;
}

static int regressions(void) {
  sqlite3 *s = NULL;
  int ok = 1;
  char chain[65536], id1[65], id2[65], detail[65], dest[200], cmd[512];
  char h[65];
  size_t len = 0;

  /* 1. Reserved/primitive/domain names fail as REFUSE_NAME, not STORE_CORRUPT or REFUSE_REC. */
  select_db("names.db");
  CHECK(put("def a : Nat := 1\n"));
  CHECK(refused_add("def Nat := a\n", "REFUSE_NAME", ": Nat:", NULL));
  CHECK(refused_add("def Nat : Nat := 1\n", "REFUSE_NAME", ": Nat:", NULL));
  CHECK(refused_add("def Color := a\n", "REFUSE_NAME", ": Color:", NULL));

  /* 2. 2000-hop forwarding alias chain accepted by check and add, plus deterministic refs. */
  len += (size_t)snprintf(chain + len, sizeof chain - len, "def u0 : Unit := unit\n");
  for (unsigned i = 1; i < 2000; i++)
    len += (size_t)snprintf(chain + len, sizeof chain - len, "def u%u : Unit := u%u\n", i, i - 1);
  CHECK(len + 128 < sizeof chain);
  select_db("chain.db");
  CHECK(write_file(input, chain) && OK(DB, "add", input));
  CHECK(put("def use : Nat := first (pair 1 u1999)\n"));
  CHECK(OK(DB, "eval", "use") && expected("chain eval", "1\n"));
  snprintf(chain + len, sizeof chain - len, "def use : Nat := first (pair 1 u1999)\n");
  CHECK(plain(chain, NULL, NULL));
  select_db("dup-refs.db");
  CHECK(put("def a : Nat := 2\ndef b : Nat := a\ndef noNat : Option Nat := none\n"
            "def c : Nat := option (natAdd b 1) (fun (x : Nat) => a) noNat\n"
            "def d : Nat := option (natAdd b 1) (fun (x : Nat) => a) noNat\n"));
  CHECK(get("refs", "c", "a opaque\nb transparent\nnoNat transparent\n"));
  CHECK(get("refs", "d", "a opaque\nb transparent\nnoNat transparent\n"));

  /* 3. Missing 64-hex hash eval omits internal %h prefix. */
  CHECK(CALL(1, "STORE_NOT_FOUND", DB, "eval",
             "0000000000000000000000000000000000000000000000000000000000000000"));
  CHECK(contains(err, ": 0000000000000000000000000000000000000000000000000000000000000000:") &&
        !strstr(err, "%h"));

  /* 4. Restored non-dependent CORE_PI matches fresh TYPE_MISMATCH wording and detail ID. */
  select_db("pi-fresh.db");
  CHECK(refused_add("def f : Nat -> Nat := fun x => x\ndef bad : Nat := f\n",
                    "TYPE_MISMATCH", "found a term of type Nat -> Nat", id1));
  select_db("pi-restored.db");
  CHECK(put("def f : Nat -> Nat := fun x => x\n"));
  CHECK(refused_add("def bad : Nat := f\n",
                    "TYPE_MISMATCH", "found a term of type Nat -> Nat", id2));
  CHECK(!strcmp(id1, id2));

  /* 5. Export rejects shadow objects rows (embedded NUL and BLOB hash), and
     query detail rejects NUL-suffixed detail tampering. */
  select_db("tamper.db");
  CHECK(put("def base : Nat := 3\ndef okProof : Proof (Path Nat 0 0) := refl 0\n"));
  CHECK(hash_of("base", h));
  CHECK(refused_add("def bad : Nat := flagYes\n", "TYPE_MISMATCH", ": bad:", detail));
  CHECK(sqlite3_open(db, &s) == SQLITE_OK);
  snprintf(cmd, sizeof cmd,
           "INSERT INTO objects(hash,syntax,signature,core,display) "
           "VALUES('%s'||char(0)||'x',X'deadbeef',X'',X'','Nat')", h);
  CHECK(sql(s, cmd));
  snprintf(dest, sizeof dest, "%s/tamper-nul.db", dir);
  CHECK(CALL(1, "STORE_EXPORT", DB, "export", dest));
  CHECK(sql(s, "DELETE FROM objects WHERE length(hash) != 64"));
  snprintf(cmd, sizeof cmd,
           "INSERT INTO objects(hash,syntax,signature,core,display) "
           "VALUES(CAST('%s' AS BLOB),X'cafe',X'',X'','Nat')", h);
  CHECK(sql(s, cmd));
  snprintf(dest, sizeof dest, "%s/tamper-blob.db", dir);
  CHECK(CALL(1, "STORE_EXPORT", DB, "export", dest));
  CHECK(sql(s, "DELETE FROM objects WHERE typeof(hash) != 'text'"));
  snprintf(cmd, sizeof cmd,
           "UPDATE details SET message=message||char(0)||'x' WHERE id='%s'", detail);
  CHECK(sql(s, cmd));
  CHECK(CALL(1, "STORE_CORRUPT", DB, "query", "detail", detail));
  /* 6. Tampered phantom refs row on kernel proof 'P' is rejected by decode_syntax. */
  CHECK(sql(s, "INSERT INTO refs(owner,seq,target,used) "
               "SELECT p.id,0,b.id,0 FROM names p, names b WHERE p.name='okProof' AND b.name='base'"));
  CHECK(refused_add("def q : Proof (Path Nat 0 0) := okProof\n", "STORE_CORRUPT", ": okProof:", NULL));
done:
  if (s && sqlite3_close(s) != SQLITE_OK) ok = fail("close tamper db");
  return ok;
}

static int corpus_path(void) {
  static char cases[] = "build/check/corpus-XXXXXX";
  static unsigned sequence;
  if (!sequence && !mkdtemp(cases)) return fail("create corpus directory");
  snprintf(db, sizeof db, "%s/%u.db", cases, ++sequence);
  return 1;
}

/* The database under test is a live WAL store. A writer built with a
   different SQLite may remove its side files on close. Let the system
   reader recreate them. The moved export still opens read-only. */
static int live_reader(sqlite3 **s) {
  return sqlite3_open_v2(db, s, SQLITE_OPEN_READWRITE, NULL) == SQLITE_OK &&
         sql(*s, "PRAGMA query_only=ON");
}

int store_refusal(const char *path, const char *code) {
  if (!corpus_path() || !CALL(1, code, DB, "add", path)) return 0;
  const char *p = strstr(err, "\ndetail ");
  if (!p || !digest(p + 8)) return fail("missing refusal detail for %s", path);
  sqlite3 *s = NULL;
  int ok = live_reader(&s) &&
    answer(s, "SELECT (SELECT count(*) FROM objects) + (SELECT count(*) FROM names) + "
              "(SELECT count(*) FROM refs)", "0");
  if (sqlite3_close(s) != SQLITE_OK || !ok) return fail("partial update for %s", path);
  refusals++;
  return 1;
}

/* Adding a caller exercises the stored core decoder. Historical eval
   instead rechecks the syntax and compares the resulting object. */
static int import_all(const char *path) {
  char file[192], text[32768];
  sqlite3 *s = NULL;
  sqlite3_stmt *q = NULL;
  size_t len = 0;
  unsigned count = 0;
  int ok = live_reader(&s) &&
           sqlite3_prepare_v2(s, "SELECT name FROM names ORDER BY id", -1, &q, NULL) == SQLITE_OK;
  int rc = SQLITE_ERROR;
  while (ok && (rc = sqlite3_step(q)) == SQLITE_ROW) {
    const char *name = (const char *)sqlite3_column_text(q, 0);
    int n = name ? snprintf(text + len, sizeof text - len, "def reload%u := %s\n", ++count, name) : -1;
    if (n < 0 || (size_t)n >= sizeof text - len) ok = 0;
    else len += (size_t)n;
  }
  if (sqlite3_finalize(q) != SQLITE_OK) ok = 0;
  if (sqlite3_close(s) != SQLITE_OK || rc != SQLITE_DONE || !ok || !count)
    return fail("cannot make stored callers for %s", path);
  snprintf(file, sizeof file, "%s.lang", db);
  if (!write_file(file, text) || !OK(DB, "add", file)) return 0;
  reloaded += count;
  return 1;
}

/* Keep the original file evaluations and Wasm comparisons independent. */
int store_program(const char *path, int kernel) {
  if (!corpus_path() || !OK(DB, "add", path)) return 0;
  programs++;
  if (kernel) {
    sqlite3 *s = NULL;
    sqlite3_stmt *q = NULL;
    static char ids[2048][65];
    unsigned count = 0;
    int ok = live_reader(&s) &&
      sqlite3_prepare_v2(s, "SELECT hash FROM names ORDER BY id", -1, &q, NULL) == SQLITE_OK;
    int rc = SQLITE_ERROR;
    while (ok && (rc = sqlite3_step(q)) == SQLITE_ROW) {
      const char *raw = sqlite3_column_type(q, 0) == SQLITE_TEXT ?
        (const char *)sqlite3_column_text(q, 0) : NULL;
      if (!raw || sqlite3_column_bytes(q, 0) != 64 || count >= sizeof ids / sizeof ids[0]) ok = 0;
      else {
        memcpy(ids[count], raw, 64);
        ids[count++][64] = 0;
      }
    }
    if (sqlite3_finalize(q) != SQLITE_OK || rc != SQLITE_DONE) ok = 0;
    if (sqlite3_close(s) != SQLITE_OK || !ok || !count) return fail("missing proof in %s", path);
    for (unsigned i = 0; i < count; i++) {
      if (!CALL(1, "REFUSE_ERASURE", DB, "eval", ids[i]) ||
          !contains(err, "a proof has no executable value")) return 0;
      erased++;
    }
  } else if (!import_all(path)) return 0;
  return 1;
}

int store_eval(const char **args, const char *want) {
  const char *cmd[22] = {DB, "eval"};
  unsigned n = 4;
  for (unsigned i = 0; args[i]; i++) {
    if (n >= 21) return fail("stored evaluation arguments");
    cmd[n++] = args[i];
  }
  /* The two higher order fixtures print canonical binder names. */
  const char *printed = want;
  if (!strcmp(want, "fun P => fun u => u\n")) printed = "fun _x0 => fun _x1 => _x1\n";
  if (!strcmp(want, "(A : Type 0) -> (x : A) -> A\n")) printed = "(_x0 : Type 0) -> (_x1 : _x0) -> _x0\n";
  static char original[sizeof out];
  size_t len = strlen(out) + 1;
  memcpy(original, out, len);
  int ok = run(NULL, cmd, 0, NULL) && expected(args[0], printed);
  if (ok) replayed++;
  memcpy(out, original, len);
  return ok;
}

void store_tests(void) {
  unsigned before = failures;
  if (!mkdtemp(dir)) {
    fail("cannot make storage test directory");
    return;
  }
  fprintf(trace, "SQLite %s, directory %s\n", sqlite3_libversion(), dir);
  snprintf(input, sizeof input, "%s/input.lang", dir);
  identity();
  inference();
  signatures();
  details();
  command_errors();
  bounds();
  graph();
  aliases();
  changed_type();
  type_use();
  obligations();
  proofs();
  cell_packages();
  terminal_packages();
  if (search_packages()) image_packages();
  embedding_packages();
  conflict();
  late_write();
  snapshot();
  separate();
  late_changes();
  opaque_tests();
  restored_core();
  regressions();
  if (protocol_sources()) {
    protocol_packages();
    recording_packages();
  }
  if (programs || replayed || erased || refusals) {
    if (programs < 50 || replayed < 88 || erased < 34 || refusals < 146 || reloaded < 121)
      fail("incomplete stored corpus");
    printf("stored corpus: %u programs, %u refusals, %u evaluations, %u proofs erased\n",
           programs, refusals, replayed, erased);
    printf("stored imports: %u definitions\n", reloaded);
  }
  printf("storage: %u checks, %u failures\n", checks, failures - before);
}
