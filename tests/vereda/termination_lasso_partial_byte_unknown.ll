; RUN: -m32 --property termination --unwind 6
; RUN: -m64 --property termination --unwind 6
; EXPECT: ^UNKNOWN$
; EXPECT-NOT: ^FALSE_TERMINATION$
; Storing a bit does not justify reading a byte at the header.
define i32 @main() {
entry:
  %a = alloca [1 x i8], align 1
  store i1 true, ptr %a, align 1
  br label %loop
loop:
  %x = load i8, ptr %a, align 1
  %next = xor i8 %x, 2
  store i8 %next, ptr %a, align 1
  br label %loop
}
