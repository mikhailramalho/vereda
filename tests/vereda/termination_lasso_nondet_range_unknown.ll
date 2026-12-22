; RUN: --unwind 3 --termination --prune-const-writes
; EXPECT: ^(?:VERIFICATION UNKNOWN.*|FAILED CHECK: unwinding)$
; EXPECT-NOT: ^FAILED CHECK: non-termination$
; The ABI extension leaves all byte values available, but range excludes
; zero. The lasso audit must reject that extra promise on the declaration.
declare zeroext range(i8 1, 0) i8 @__VERIFIER_nondet_uchar()
define i32 @main() {
entry:
  %step = call zeroext i8 @__VERIFIER_nondet_uchar()
  br label %loop
loop:
  %x = phi i8 [ 0, %entry ], [ %next, %loop ]
  %next = add i8 %x, %step
  %continue = icmp ult i8 %next, 100
  br i1 %continue, label %loop, label %exit
exit:
  ret i32 0
}
