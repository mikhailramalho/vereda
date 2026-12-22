; RUN: --unwind 6 --termination --prune-const-writes
; EXPECT: ^(?:VERIFICATION UNKNOWN.*|FAILED CHECK: unwinding)$
; EXPECT-NOT: ^FAILED CHECK: non-termination$
; A user-defined abort must not turn a generated overflow edge into a lasso.
define void @abort() {
entry:
  br label %loop
loop:
  br label %loop
}
define i32 @main() {
entry:
  br label %loop
loop:
  %x = phi i8 [ 127, %entry ], [ %next, %loop ]
  %next = add nsw i8 %x, 1
  br label %loop
}
