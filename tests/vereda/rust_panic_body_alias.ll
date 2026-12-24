; RUN: --property unreach-call
; EXPECT-NOT: ^VERIFICATION SUCCESSFUL$
; An alias needs a definition behind it, so the function keeps its body.
target datalayout = "e-m:e-p270:32:32-p271:32:32-p272:64:64-i64:64-i128:128-f80:128-n8:16:32:64-S128"
target triple = "x86_64-unknown-linux-gnu"
@other = weak alias void (), ptr @_ZN4core9panicking5panic17h0123456789abcdefE
declare void @reach_error()
define void @_ZN4core9panicking5panic17h0123456789abcdefE() {
  call void @reach_error()
  ret void
}
define i32 @main() {
  call void @other()
  ret i32 0
}
