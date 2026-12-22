; RUN: --unwind 4 --termination --prune-const-writes
; EXPECT: ^(?:VERIFICATION UNKNOWN.*|FAILED CHECK: unwinding)$
; EXPECT-NOT: ^VERIFICATION SUCCESSFUL$
; EXPECT-NOT: ^FAILED CHECK: non-termination$
; The discarded result tests the audit before IR preparation erases it.
define i32 @main() {
entry:
  br label %loop
loop:
  %x = phi i32 [ -2147483648, %entry ], [ %next, %loop ]
  %discard = sdiv i32 %x, -1
  %next = xor i32 %x, 1
  br label %loop
}
