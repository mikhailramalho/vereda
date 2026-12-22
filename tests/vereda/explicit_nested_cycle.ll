; From #1790
; RUN: --max-k-step 1 --termination --prune-const-writes
; EXPECT: ^FAILED CHECK: non-termination$
; Choosing 2 on every visit returns to the same outer state in one step.
; Choosing 1 instead cycles in the inner loop.
declare i32 @__VERIFIER_nondet_uint()
define i32 @main() {
entry:
  br label %outer
outer:
  %x = call i32 @__VERIFIER_nondet_uint()
  %stop = icmp eq i32 %x, 0
  br i1 %stop, label %done, label %inner
inner:
  %bit = phi i1 [false, %outer], [%next, %inner]
  %next = xor i1 %bit, true
  %again = icmp eq i32 %x, 1
  br i1 %again, label %inner, label %outer
done:
  ret i32 0
}
