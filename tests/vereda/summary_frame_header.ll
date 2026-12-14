; RUN: --unwind 14
; EXPECT-NOT: Summarised
; EXPECT: ^VERIFICATION FAILED$
; EXPECT: array bounds violated
; The last header visit reads one cell past the end of the array.
target datalayout = "e-p:32:32-i64:64-n8:16:32:64-S128"
target triple = "i386-unknown-linux-gnu"
@a = unnamed_addr global [12 x i32] zeroinitializer
define i32 @main() {
entry:
  br label %loop
loop:
  %i = phi i32 [0, %entry], [%inc, %body]
  %p = getelementptr i32, ptr @a, i32 %i
  %v = load i32, ptr %p
  %more = icmp ult i32 %i, 12
  br i1 %more, label %body, label %exit
body:
  store i32 42, ptr %p
  %inc = add i32 %i, 1
  br label %loop
exit:
  ret i32 %v
}
