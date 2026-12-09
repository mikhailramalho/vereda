; RUN: --property termination --unwind 2
; EXPECT: ^UNKNOWN$
; EXPECT-NOT: ^FALSE_TERMINATION$
; EXPECT-NOT: ^TRUE$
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
