; RUN: --unwind 4
; EXPECT-NOT: Summarised
; EXPECT: ^VERIFICATION FAILED$
; EXPECT: unwinding assertion loop
; The i64 count times four spans the whole i386 address space.
target datalayout = "e-p:32:32-i64:64-n8:16:32:64-S128"
target triple = "i386-unknown-linux-gnu"
@a = global [12 x i32] zeroinitializer
define i32 @main() {
entry:
  br label %loop
loop:
  %i = phi i64 [0, %entry], [%inc, %body]
  %p = getelementptr i32, ptr @a, i64 %i
  %more = icmp ult i64 %i, 1073741824
  br i1 %more, label %body, label %exit
body:
  store i32 42, ptr %p
  %inc = add i64 %i, 1
  br label %loop
exit:
  ret i32 0
}
