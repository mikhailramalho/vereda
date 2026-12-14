; RUN: --unwind 14
; EXPECT-NOT: Summarised
; EXPECT: ^VERIFICATION SUCCESSFUL$
; The count is wider than the span proof. Unroll without narrowing it.
target datalayout = "e-p:32:32-i64:64-n8:16:32:64-S128"
target triple = "i386-unknown-linux-gnu"
@a = global [12 x i32] zeroinitializer
define i32 @main() {
entry:
  br label %loop
loop:
  %i = phi i129 [0, %entry], [%inc, %body]
  %p = getelementptr i32, ptr @a, i129 %i
  %more = icmp ult i129 %i, 10
  br i1 %more, label %body, label %exit
body:
  store i32 42, ptr %p
  %inc = add i129 %i, 1
  br label %loop
exit:
  ret i32 0
}
