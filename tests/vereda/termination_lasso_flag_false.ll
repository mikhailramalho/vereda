; RUN: -m32 --unwind 6 --termination --prune-const-writes
; RUN: -m64 --unwind 6 --termination --prune-const-writes
; EXPECT: repeated loop-header state
; EXPECT: ^FAILED CHECK: non-termination$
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
