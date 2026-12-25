; RUN: --property termination --unwind 6
; EXPECT-NOT: ^FALSE_TERMINATION$
; freeze poison is some value, but a pass may pick any one for it, so a run
; that repeats under one choice need not be a run of the program walked.
declare i32 @__VERIFIER_nondet_int()
define i32 @main() {
entry:
  br label %loop
loop:
  %k = freeze i32 poison
  %go = icmp ne i32 %k, 0
  br i1 %go, label %loop, label %exit
exit:
  ret i32 0
}
