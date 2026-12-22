; RUN: -m32 --unwind 6 --termination --prune-const-writes
; RUN: -m64 --unwind 6 --termination --prune-const-writes
; EXPECT: ^(?:VERIFICATION UNKNOWN.*|FAILED CHECK: unwinding)$
; EXPECT-NOT: ^FAILED CHECK: non-termination$
; Even a matching store to the flag cannot initialize its padding bits.
@flag = global i1 false, align 1
define i32 @main() {
entry:
  store i1 true, ptr @flag, align 1
  br label %loop
loop:
  %x = load i8, ptr @flag, align 1
  %next = icmp ne i8 %x, 2
  br i1 %next, label %loop, label %exit
exit:
  ret i32 0
}
