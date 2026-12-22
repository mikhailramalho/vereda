; RUN: --unwind 4 --termination --prune-const-writes
; EXPECT: ^FAILED CHECK: non-termination$
; EXPECT-NOT: ^VERIFICATION SUCCESSFUL$
; Checked arithmetic admits this discarded result: neither state overflows.
define i32 @main() {
entry:
  br label %loop
loop:
  %x = phi i32 [ 0, %entry ], [ %next, %loop ]
  %discard = sub nsw i32 %x, 1
  %next = xor i32 %x, 1
  br label %loop
}
