; A search without a sentinel must still check the first out-of-bounds load.
; RUN: --max-k-step 4
; EXPECT: array bounds violated
; EXPECT: ^VERIFICATION FAILED$
; EXPECT-NOT: Summarised 1 array loop
target datalayout = "e-p:64:64-i64:64-n8:16:32:64-S128"
target triple = "x86_64-unknown-linux-gnu"

define i32 @main() {
entry:
  %a = alloca [2 x i32]
  store i32 5, ptr %a
  %b = getelementptr i32, ptr %a, i64 1
  store i32 6, ptr %b
  br label %loop
loop:
  %i = phi i64 [0, %entry], [%next, %body]
  %p = getelementptr i32, ptr %a, i64 %i
  %value = load i32, ptr %p
  %stop = icmp eq i32 %value, 0
  br i1 %stop, label %exit, label %body
body:
  %next = add i64 %i, 1
  br label %loop
exit:
  ret i32 0
}
