; RUN: --property termination --unwind 4
; EXPECT: ^FALSE_TERMINATION$
; EXPECT-NOT: ^TRUE$
; The discarded result tests the audit before IR preparation erases it.
define i32 @main() {
entry:
  br label %loop
loop:
  %x = phi i32 [ 0, %entry ], [ %next, %loop ]
  %discard = lshr i32 %x, 31
  %next = xor i32 %x, 1
  br label %loop
}
