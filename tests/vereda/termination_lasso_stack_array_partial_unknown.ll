; RUN: -m32 --unwind 8 --termination --prune-const-writes
; RUN: -m64 --unwind 8 --termination --prune-const-writes
; RUN: -m32 --unwind 8 --termination --prune-const-writes
; RUN: -m64 --unwind 8 --termination --prune-const-writes
; EXPECT: ^(?:VERIFICATION UNKNOWN.*|FAILED CHECK: unwinding)$
; EXPECT-NOT: ^FAILED CHECK: non-termination$
; Only three of the four bytes read have been written. The low bit
; keeps the loop going, but a concrete cycle requires a defined load.
define i32 @main() {
entry:
  %a = alloca [2 x i32], align 4
  store i16 1, ptr %a, align 4
  %p = getelementptr i8, ptr %a, i32 2
  store i8 0, ptr %p, align 1
  br label %loop
loop:
  %x = load i32, ptr %a, align 4
  %go = icmp ne i32 %x, 0
  br i1 %go, label %loop, label %exit
exit:
  ret i32 0
}
