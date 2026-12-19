// Runs entries of a langc Wasm module and prints each result as `langc eval`
// does: a number, or `trap` when the module traps.
// Usage: node test/run-wasm.mjs FILE NAME [ARGS...]
//        node test/run-wasm.mjs FILE -   (one `NAME [ARGS...]` line on stdin per call)
//        node test/run-wasm.mjs FILE --sim   (see docs/RUN.md)
import { readFileSync } from "node:fs";

const [file, name, ...args] = process.argv.slice(2);
if (file === undefined || name === undefined) {
  process.stderr.write("usage: node test/run-wasm.mjs FILE NAME [ARGS...] | FILE - | FILE --sim\n");
  process.exit(2);
}
// Transport only. The C harness supplies the inputs and checks the replies.
// Each line gets a fresh instance. Return the raw memory record, repeated
// call and callback observations to the harness.
function simulate(module, rows) {
  const imports = WebAssembly.Module.imports(module).map(x => [x.module, x.name, x.kind].join("."));
  const exports = WebAssembly.Module.exports(module).map(x => [x.name, x.kind].join("."));
  process.stdout.write([...imports, ...exports].join(" ") + "\n");
  for (const row of rows) {
    const args = row.slice(0, 5).map(BigInt);
    const calls = [];
    let changed = false;
    function observe(label, value) {
      changed ||= !page.equals(original);
      page.fill(0xcc);
      original.fill(0xcc);
      calls.push(label + ":" + run(...args));
      changed ||= !page.equals(original);
      return BigInt(value);
    }
    const { memory, run } = new WebAssembly.Instance(module, { sim: {
      current: () => observe("c", row[5]),
      events: a => observe("e:" + BigInt.asUintN(64, a), row[6])
    }}).exports;
    const page = Buffer.from(memory.buffer).fill(0xa5);
    const offset = args[3];
    if (offset <= BigInt(page.length)) Buffer.from(row[7], "hex").copy(page, Number(offset));
    const original = Buffer.from(page);
    const value = run(...args);
    const result = Buffer.from(page);
    // Try a valid empty slice even when the original arguments were invalid.
    const repeat = run(0n, 0n, 0n, 0n, 0n);
    changed ||= !page.equals(result) || !page.subarray(120).equals(original.subarray(120));
    process.stdout.write([value, repeat, Number(changed), result.subarray(0, 120).toString("hex"), ...calls].join(" ") + "\n");
  }
}

const call = (instance, [entry, ...words]) => {
  const fn = instance.exports[entry];
  if (typeof fn !== "function") throw new Error(`no exported entry '${entry}'`);
  try {
    return BigInt.asUintN(64, fn(...words.map(BigInt))).toString();
  } catch (e) {
    if (e instanceof WebAssembly.RuntimeError) return "trap";
    throw e;
  }
};

const module = new WebAssembly.Module(readFileSync(file));
if (name === "--sim") {
  simulate(module, readFileSync(0, "utf8").trimEnd().split("\n").map(line => line.split(" ")));
} else {
  const instance = new WebAssembly.Instance(module, {});
  const calls = name === "-"
    ? readFileSync(0, "utf8").split("\n").filter(line => line !== "").map(line => line.split(" "))
    : [[name, ...args]];
  process.stdout.write(calls.map(c => call(instance, c) + "\n").join(""));
}
