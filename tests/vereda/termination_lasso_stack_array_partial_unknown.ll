; RUN: -m32 --property termination --unwind 8
; RUN: -m64 --property termination --unwind 8
; RUN: -m32 --property termination --unwind 8 --ub-uninit-check
; RUN: -m64 --property termination --unwind 8 --ub-uninit-check
; EXPECT: ^UNKNOWN$
; EXPECT-NOT: ^FALSE_TERMINATION$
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
