; A false disjoint promise must not turn an overlapping OR into addition.
; The promise produces poison in LLVM; keeping the prior OR interpretation
; conservatively retains this error rather than proving the assertion.
; RUN: --unwind 1 --property-file %S/properties/unreach-call.prp
; EXPECT: ^VERIFICATION FAILED$
target datalayout = "e-m:e-p270:32:32-p271:32:32-p272:64:64-i64:64-i128:128-f80:128-n8:16:32:64-S128"
target triple = "x86_64-unknown-linux-gnu"
@g = global [4 x i32] [i32 11, i32 22, i32 33, i32 44], align 16
declare void @reach_error()
define i64 @merge(i64 %a, i64 %b) noinline {
  %r = or disjoint i64 %a, %b
  ret i64 %r
}
define i32 @main() {
  %a = ptrtoint ptr getelementptr ([4 x i32], ptr @g, i64 0, i64 1) to i64
  %r = call i64 @merge(i64 %a, i64 4)
  %p = inttoptr i64 %r to ptr
  %v = load i32, ptr %p
  %bad = icmp eq i32 %v, 22
  br i1 %bad, label %error, label %exit
error:
  call void @reach_error()
  br label %exit
exit:
  ret i32 0
}
