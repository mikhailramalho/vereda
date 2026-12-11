; RUN: --property termination --unwind 4
; EXPECT: ^FALSE_TERMINATION$
; EXPECT-NOT: ^TRUE$
; Checked arithmetic admits this discarded result: neither state overflows.
define i32 @main() {
entry:
  br label %loop
loop:
  %x = phi i32 [ 0, %entry ], [ %next, %loop ]
  %discard = mul nuw i32 %x, 2
  %next = xor i32 %x, 1
  br label %loop
}
