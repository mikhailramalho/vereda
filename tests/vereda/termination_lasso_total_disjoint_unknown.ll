; RUN: --property termination --unwind 4
; EXPECT: ^UNKNOWN$
; EXPECT-NOT: ^TRUE$
; EXPECT-NOT: ^FALSE_TERMINATION$
; The discarded result tests the audit before IR preparation erases it.
define i32 @main() {
entry:
  br label %loop
loop:
  %x = phi i32 [ 0, %entry ], [ %next, %loop ]
  %discard = or disjoint i32 %x, 1
  %next = xor i32 %x, 1
  br label %loop
}
