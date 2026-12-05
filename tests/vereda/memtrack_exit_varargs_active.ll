; RUN: --property-file %S/properties/valid-memsafety.prp --force-malloc-success
; EXPECT: ^TRUE$
; A variadic save area roots pointers only while its invocation is active.
target triple = "x86_64-unknown-linux-gnu"

declare ptr @malloc(i64)
declare void @exit(i32) noreturn
define void @f(i32 %n, ...) noinline {
  call void @exit(i32 0)
  unreachable
}
define i32 @main() {
  %p = call ptr @malloc(i64 4)
  call void (i32, ...) @f(i32 0, ptr %p)
  call void @exit(i32 0)
  unreachable
}
