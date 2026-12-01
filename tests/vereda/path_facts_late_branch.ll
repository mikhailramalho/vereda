; RUN: --dump-smt-only
; EXPECT: ^\(assert false\)\n\(check-sat\)
; The comparison precedes the assumption that settles its later branch.
; MODE: KNOWNBUG
; Folding it needs path facts applied to every branch condition
; (Encoder::assuming in the walker's branch), which cost time on small
; tasks and is left out; the rest of #596 folds without it.
declare void @__VERIFIER_assume(i32)
declare void @reach_error()
define i32 @main(i32 %x) {
entry:
  %eq = icmp eq i32 %x, 8
  %small = icmp ult i32 %x, 5
  %arg = zext i1 %small to i32
  call void @__VERIFIER_assume(i32 %arg)
  br i1 %eq, label %error, label %done
error:
  call void @reach_error()
  br label %done
done:
  ret i32 0
}
