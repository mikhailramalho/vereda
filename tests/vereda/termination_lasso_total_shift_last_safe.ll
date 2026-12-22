; RUN: --unwind 4 --termination --prune-const-writes
; EXPECT: ^VERIFICATION SUCCESSFUL$
; EXPECT-NOT: ^FAILED CHECK: non-termination$
; The discarded result tests the audit before IR preparation erases it.
define i32 @main() {
entry:
  br label %loop
loop:
  %x = phi i32 [ 0, %entry ], [ %next, %loop ]
  %discard = lshr i32 %x, 31
  %next = xor i32 %x, 1
  %done = icmp eq i32 %next, 0
  br i1 %done, label %exit, label %loop
exit:
  ret i32 0
}
