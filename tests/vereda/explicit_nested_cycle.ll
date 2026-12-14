; From #1790
; RUN: --property termination --max-k-step 1
; EXPECT: ^FALSE_TERMINATION$
; The inner loop cycles for input 1. Other inputs exit or return to the outer loop.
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

; Vereda: unmet EXPECT: ^FALSE_TERMINATION$
; MODE: FUTURE
; Vereda: verdict UNKNOWN
