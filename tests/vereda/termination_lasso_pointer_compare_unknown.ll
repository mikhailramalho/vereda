; RUN: --unwind 2 --termination --prune-const-writes
; EXPECT: ^(?:VERIFICATION UNKNOWN.*|FAILED CHECK: unwinding)$
; EXPECT-NOT: ^FAILED CHECK: non-termination$
; EXPECT-NOT: ^VERIFICATION SUCCESSFUL$
; Integer results do not make a pointer comparison an integer transition.
target datalayout = "e-p:64:64"
declare void @left()
declare void @right()
define i32 @main() {
entry:
  %order = icmp ult ptr @left, @right
  br i1 %order, label %loop, label %exit
loop:
  br label %loop
exit:
  ret i32 0
}
