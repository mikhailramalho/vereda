; RUN: -m32 --property termination --unwind 8
; RUN: -m64 --property termination --unwind 8
; EXPECT: ^UNKNOWN$
; EXPECT-NOT: ^FALSE_TERMINATION$
@counter = global i32 1, align 4
define i32 @main() {
entry:
  br label %loop
loop:
  %p = getelementptr inbounds i32, ptr @counter, i64 4611686018427387904
  %x = load i32, ptr %p, align 4
  %next = xor i32 %x, 2
  store i32 %next, ptr %p, align 4
  br label %loop
}
