; RUN: -m32 --property termination --unwind 6
; RUN: -m64 --property termination --unwind 6
; EXPECT: repeated loop-header state
; EXPECT: ^FALSE_TERMINATION$
; Both reads and writes are exactly the width of this flag.
@flag = global i1 true, align 1
define i32 @main() {
entry:
  br label %loop
loop:
  %old = load i1, ptr @flag, align 1
  %next = xor i1 %old, true
  store i1 %next, ptr @flag, align 1
  br label %loop
}
