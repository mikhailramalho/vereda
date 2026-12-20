; EXPECT: ^VERIFICATION UNKNOWN
; EXPECT-NOT: VERIFICATION SUCCESSFUL
; No layout holds an object that reaches into the first or last page; one
; that could only lie there would leave no feasible path and hide the
; failure below, so Vereda refuses it.
target datalayout = "e-p:32:32-i64:64-n8:16:32:64-S128"
target triple = "i386-unknown-linux-gnu"
@a = global [4294963188 x i8] zeroinitializer
declare void @__VERIFIER_assert(i1)
define i32 @main() {
  %v = load i8, ptr @a
  %ok = icmp ne i8 %v, 0
  call void @__VERIFIER_assert(i1 %ok)
  ret i32 0
}
