; RUN: --unwind 4 --termination --prune-const-writes
; EXPECT: ^FAILED CHECK: non-termination$
; EXPECT-NOT: ^VERIFICATION SUCCESSFUL$
; EXPECT: (repeated loop-header state|reachable closed recurrent set)
; The discarded result tests the audit before IR preparation erases it.
define i32 @main() {
entry:
  br label %loop
loop:
  %x = phi i32 [ 0, %entry ], [ %next, %loop ]
  %discard = urem i32 %x, 1
  %next = xor i32 %x, 1
  br label %loop
}
