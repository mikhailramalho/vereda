; From #1790
; RUN: --max-k-step 1 --runtime-checks=false --sanitizer-checks=false --ub-pointer-check=false --error-call=reach_error --prune-const-writes
; EXPECT: ^VERIFICATION SUCCESSFUL$
; The call returns on zero. Only nonzero inputs could reach the error.
declare i32 @__VERIFIER_nondet_uint()
declare void @reach_error()
define void @spin(i1 %run) {
entry:
  br label %loop
loop:
  br i1 %run, label %loop, label %done
done:
  ret void
}
define i32 @main() {
  %x = call i32 @__VERIFIER_nondet_uint()
  %run = icmp ne i32 %x, 0
  call void @spin(i1 %run)
  br i1 %run, label %bad, label %exit
bad:
  call void @reach_error()
  br label %exit
exit:
  ret i32 0
}

; Vereda: unmet EXPECT: ^TRUE$
; MODE: FUTURE
; Vereda: verdict UNKNOWN
