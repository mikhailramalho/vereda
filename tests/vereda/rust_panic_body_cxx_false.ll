; RUN: --property unreach-call
; EXPECT: ^VERIFICATION FAILED$
; A C++ function keeps its body, whatever its name: only Rust symbols count.
target datalayout = "e-m:e-p270:32:32-p271:32:32-p272:64:64-i64:64-i128:128-f80:128-n8:16:32:64-S128"
target triple = "x86_64-unknown-linux-gnu"
declare void @reach_error()
define void @_ZN4core9panicking5panicEv() {
  call void @reach_error()
  ret void
}
define i32 @main() {
  call void @_ZN4core9panicking5panicEv()
  ret i32 0
}
