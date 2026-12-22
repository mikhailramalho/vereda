; RUN: --unwind 6 --termination --prune-const-writes
; EXPECT: ^FAILED CHECK: non-termination$
; EXPECT-NOT: ^VERIFICATION SUCCESSFUL$
; Both promises hold on every trip; all six checks admit the cycle.
define i32 @main() {
entry:
  br label %loop
loop:
  %x = phi i8 [ 1, %entry ], [ %product, %loop ]
  %sum = add nsw nuw i8 %x, 1
  %difference = sub nsw nuw i8 %sum, 1
  %product = mul nsw nuw i8 %difference, 1
  br label %loop
}
