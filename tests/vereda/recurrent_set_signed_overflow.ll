; RUN: --unwind 2 --termination --prune-const-writes
; EXPECT-NOT: ^FAILED CHECK: non-termination$
; Modulo addition preserves oddness, but signed overflow produces poison.
; A candidate collected on the unchecked copy is never a proof.
define i32 @main() {
entry:
  br label %head
head:
  %x = phi i32 [2147483647, %entry], [%next, %body]
  %run = icmp ne i32 %x, 0
  br i1 %run, label %body, label %exit
body:
  %next = add nsw i32 %x, 2
  br label %head
exit:
  ret i32 0
}
