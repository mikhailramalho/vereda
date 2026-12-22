; RUN: -m64 --max-k-step 4 --termination --prune-const-writes
; EXPECT: ^FAILED CHECK: non-termination$
; EXPECT: (repeated loop-header state|reachable closed recurrent set)
; A typed allocation used directly, with an index beyond the first pair.
target triple = "x86_64-unknown-linux-gnu"
declare i32 @__VERIFIER_nondet_int()
define i32 @main() {
entry:
  %n = call i32 @__VERIFIER_nondet_int()
  %count = zext i32 %n to i64
  %a = alloca i16, i64 %count, align 2
  %ok = icmp uge i64 %count, 5
  br i1 %ok, label %init, label %done
init:
  %dst = getelementptr i16, ptr %a, i64 4
  store i16 12, ptr %dst, align 2
  br label %loop
loop:
  %src = getelementptr i16, ptr %a, i64 4
  %v = load i16, ptr %src, align 2
  %again = icmp eq i16 %v, 12
  br i1 %again, label %loop, label %done
done:
  ret i32 0
}
