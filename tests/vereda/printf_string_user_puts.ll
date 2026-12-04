; User-defined output functions keep their ordinary bodies without debug info.
; EXPECT: ^VERIFICATION SUCCESSFUL$
target datalayout = "e-m:e-p270:32:32-p271:32:32-p272:64:64-i64:64-i128:128-f80:128-n8:16:32:64-S128"
target triple = "x86_64-unknown-linux-gnu"
@buffer = global [3 x i8] c"abc"
declare void @__VERIFIER_assert(i32)
define i32 @puts(ptr %p) {
  %c = load i8, ptr %p
  %r = zext i8 %c to i32
  ret i32 %r
}
define i32 @fputs(ptr %p, ptr %stream) {
  %c = load i8, ptr %p
  %r = zext i8 %c to i32
  ret i32 %r
}
define i32 @main() {
  %a = call i32 @puts(ptr @buffer)
  %b = call i32 @fputs(ptr @buffer, ptr null)
  %sum = add i32 %a, %b
  %ok = icmp eq i32 %sum, 194
  %check = zext i1 %ok to i32
  call void @__VERIFIER_assert(i32 %check)
  ret i32 0
}
