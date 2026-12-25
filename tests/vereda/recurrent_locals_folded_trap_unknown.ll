; RUN: --property termination --max-k-step 6
; EXPECT: ^VERIFICATION UNKNOWN
; EXPECT-NOT: FALSE_TERMINATION
; The helper divides by the zero it is given and drops the quotient. Inlining
; folds that division away, but it ends the first turn of the loop.
target datalayout = "e-m:e-p270:32:32-p271:32:32-p272:64:64-i64:64-i128:128-f80:128-n8:16:32:64-S128"
target triple = "x86_64-unknown-linux-gnu"

define internal void @set(ptr %place, i32 %divisor) {
  %quotient = udiv i32 10, %divisor
  store i32 1, ptr %place
  ret void
}

define i32 @main() {
entry:
  %v = alloca i32
  store i32 1, ptr %v
  br label %loop

loop:
  %n = load i32, ptr %v
  %done = icmp eq i32 %n, 0
  br i1 %done, label %exit, label %body

body:
  call void @set(ptr %v, i32 0)
  br label %loop

exit:
  ret i32 0
}
