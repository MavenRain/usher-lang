(component
  ;; The compiler replaces this empty section with the validated
  ;; executable. It keeps the nested module byte for byte.
  (core module)

  ;; World types have names at the component boundary. The equality
  ;; imports below require exactly these shapes. See world.wit.
  (type $errors (enum "gone" "denied" "unsupported" "hidden" "unbound" "changed" "timeout"))
  (import "failure" (type $failure (eq $errors)))
  (type $routes (enum "none" "other" "single" "broadcast"))
  (import "route" (type $route (eq $routes)))
  (type $modes (enum "no-primitive" "acknowledged" "lost-before" "lost-after"))
  (import "disposition" (type $disposition (eq $modes)))
  (type $sample (record
    (field "provider" u8) (field "endpoint" u8) (field "incarnation" u8)
    (field "run-id" u8) (field "prompt-id" u8) (field "epoch" u16)
    (field "routing" $route) (field "live" bool) (field "spent" bool)
    (field "detached" bool) (field "mode" $disposition)))
  (import "observation" (type $observation (eq $sample)))
  (type $response (variant
    (case "observed" $observation) (case "failed" $failure) (case "malformed" u64)))
  (import "reply" (type $reply (eq $response)))
  (type $pin (option u64))
  (type $address (record
    (field "provider" u64) (field "endpoint" u64) (field "incarnation" u64)
    (field "run-id" $pin) (field "prompt-id" $pin)))
  (import "destination" (type $destination (eq $address)))
  (type $words (record
    (field "first" u64) (field "second" u64) (field "third" u64) (field "fourth" u64)))
  (import "octets" (type $octets (eq $words)))
  (type $slice (record (field "offset" u64) (field "length" u64) (field "bytes" $octets)))
  (import "draft" (type $draft (eq $slice)))
  (type $status (variant (case "refused" $failure) (case "queued") (case "uncertain")))
  (import "outcome" (type $outcome (eq $status)))
  (type $record (record
    (field "called" bool) (field "raw-current" u64) (field "use-id" u64)
    (field "request-id" u64) (field "raw-events" u64)
    (field "gate" bool) (field "debit" bool) (field "inserted" bool)
    (field "target" u64) (field "length" u64) (field "payload" $octets)))
  (import "journal" (type $journal (eq $record)))
  (type $audit (option $journal))
  (type $result (record (field "status" $outcome) (field "audit" $audit)))
  (import "report" (type $report (eq $result)))
  (import "current" (func $current (result $reply)))
  (import "events" (func $events (param "initial" $observation) (result $reply)))

  ;; The indirect replies use a page separate from the core. This
  ;; breaks the memory dependency without a start function or table.
  (core module $page (memory (export "memory") 1 1))
  (core instance $scratch (instantiate $page))
  (alias core export $scratch "memory" (core memory $replies))
  (core func $get (canon lower (func $current) (memory $replies)))
  (core func $next (canon lower (func $events) (memory $replies)))
  (core instance $host
    (export "memory" (memory $replies))
    (export "current" (func $get)) (export "events" (func $next)))

  (core module $readers
    (import "host" "memory" (memory 1 1))
    (import "host" "current" (func $current (param i32)))
    (import "host" "events" (func $events
      (param i32 i32 i32 i32 i32 i32 i32 i32 i32 i32 i32 i32)))

    (func $byte (param $offset i32) (param $shift i64) (result i64)
      (i64.shl (i64.load8_u (local.get $offset)) (local.get $shift)))

    ;; Read only the selected arm. Never consume a padding byte.
    (func $word (result i64) (local $tag i32) (local $raw i64)
      (local.set $tag (i32.load8_u (i32.const 0)))
      (if (i32.eq (local.get $tag) (i32.const 1))
        (then (return (i64.add (i64.const 0x8000000000000001) (i64.load8_u (i32.const 8))))))
      (if (i32.eq (local.get $tag) (i32.const 2))
        (then
          (local.set $raw (i64.load (i32.const 8)))
          (return (select (local.get $raw) (i64.const 0x8000000000000000)
            (i64.ge_u (local.get $raw) (i64.const 0x8000000000000008))))))
      (i64.load32_u (i32.const 8))
      (call $byte (i32.const 12) (i64.const 32)) i64.or
      (i64.shl (i64.load16_u (i32.const 14)) (i64.const 40)) i64.or
      (call $byte (i32.const 16) (i64.const 56)) i64.or
      (call $byte (i32.const 17) (i64.const 58)) i64.or
      (call $byte (i32.const 18) (i64.const 59)) i64.or
      (call $byte (i32.const 19) (i64.const 60)) i64.or
      (call $byte (i32.const 20) (i64.const 61)) i64.or)

    (func $field (param $word i64) (param $shift i64) (param $mask i32) (result i32)
      (i32.and (i32.wrap_i64 (i64.shr_u (local.get $word) (local.get $shift))) (local.get $mask)))
    (func (export "current") (result i64)
      (call $current (i32.const 0))
      (call $word))
    (func (export "events") (param $w i64) (result i64)
      (call $events
        (call $field (local.get $w) (i64.const 0) (i32.const 255))
        (call $field (local.get $w) (i64.const 8) (i32.const 255))
        (call $field (local.get $w) (i64.const 16) (i32.const 255))
        (call $field (local.get $w) (i64.const 24) (i32.const 255))
        (call $field (local.get $w) (i64.const 32) (i32.const 255))
        (call $field (local.get $w) (i64.const 40) (i32.const 65535))
        (call $field (local.get $w) (i64.const 56) (i32.const 3))
        (call $field (local.get $w) (i64.const 58) (i32.const 1))
        (call $field (local.get $w) (i64.const 59) (i32.const 1))
        (call $field (local.get $w) (i64.const 60) (i32.const 1))
        (call $field (local.get $w) (i64.const 61) (i32.const 3))
        (i32.const 0))
      (call $word)))
  (core instance $sim (instantiate $readers (with "host" (instance $host))))
  (core instance $session (instantiate 0 (with "sim" (instance $sim))))

  (core module $entry
    (import "session" "memory" (memory 1 1))
    (import "session" "run" (func $run (param i64 i64 i64 i64 i64) (result i64)))
    (global $entered (mut i32) (i32.const 0))

    (func $target (param $p i64) (param $e i64) (param $i i64) (result i64)
      (if (i64.gt_u (i64.or (local.get $p) (i64.or (local.get $e) (local.get $i))) (i64.const 255))
        (then (return (i64.const 16777216))))
      (i64.or (local.get $p) (i64.or (i64.shl (local.get $e) (i64.const 8))
                                     (i64.shl (local.get $i) (i64.const 16)))))
    (func $pin (param $present i32) (param $value i64) (result i64)
      (if (i32.eqz (local.get $present)) (then (return (i64.const 0))))
      (select (i64.const 256) (local.get $value) (i64.eqz (local.get $value))))

    ;; The core is finished. Bytes 0..119 hold its private record.
    ;; Make a separate canonical report and an absent-journal refusal.
    (func $finish (param $code i32) (result i32)
      (if (i32.le_u (local.get $code) (i32.const 7))
        (then
          (i32.store8 (i32.const 128) (i32.const 0))
          (i32.store8 (i32.const 129) (i32.sub (local.get $code) (i32.const 1))))
        (else (i32.store8 (i32.const 128) (i32.sub (local.get $code) (i32.const 7)))))
      (i32.store8 (i32.const 136) (i32.const 1))
      (memory.copy (i32.const 144) (i32.const 8) (i32.const 41))
      (i32.store8 (i32.const 185) (i32.load8_u (i32.const 56)))
      (i32.store8 (i32.const 186) (i32.load8_u (i32.const 64)))
      (memory.copy (i32.const 192) (i32.const 72) (i32.const 48))
      (i32.store16 (i32.const 256) (i32.const 0x0500))
      (i32.store8 (i32.const 264) (i32.const 0))
      (i32.const 128))

    (func (export "run")
      (param $p i64) (param $e i64) (param $i i64)
      (param $has-run i32) (param $run-id i64)
      (param $has-prompt i32) (param $prompt-id i64)
      (param $off i64) (param $len i64)
      (param $a i64) (param $b i64) (param $c i64) (param $d i64) (result i32)
      (if (global.get $entered) (then (return (i32.const 256))))
      (global.set $entered (i32.const 1))

      ;; Copy only a bounded slice. Overlap is intentional. Even on a
      ;; range error the core gets both original words and runs once.
      (if (i64.le_u (local.get $len) (i64.const 32))
        (then
          (if (i64.le_u (local.get $off) (i64.sub (i64.const 65536) (local.get $len)))
            (then
              (i64.store (i32.const 128) (local.get $a))
              (i64.store (i32.const 136) (local.get $b))
              (i64.store (i32.const 144) (local.get $c))
              (i64.store (i32.const 152) (local.get $d))
              (memory.copy (i32.wrap_i64 (local.get $off))
                           (i32.const 128) (i32.wrap_i64 (local.get $len)))))))
      (call $finish (i32.wrap_i64 (call $run
        (call $target (local.get $p) (local.get $e) (local.get $i))
        (call $pin (local.get $has-run) (local.get $run-id))
        (call $pin (local.get $has-prompt) (local.get $prompt-id))
        (local.get $off) (local.get $len))))))
  (core instance $driver (instantiate $entry (with "session" (instance $session))))
  (alias core export $session "memory" (core memory $results))
  (alias core export $driver "run" (core func $start))
  (func $run (param "to" $destination) (param "input" $draft) (result $report)
    (canon lift (core func $start) (memory $results)))
  (export "run" (func $run))
)
