; RUN: --property-file %S/properties/valid-memsafety.prp --force-malloc-success
; EXPECT: ^TRUE$
; A by-value copy roots pointers only while its invocation is active.
declare ptr @malloc(i64)
declare void @exit(i32) noreturn
%S = type { ptr }
define void @f(ptr byval(%S) %copy, ptr %original) noinline {
  store ptr null, ptr %original
  %held = load volatile ptr, ptr %copy
  call void @exit(i32 0)
  unreachable
}
define i32 @main() {
  %original = alloca %S
  %p = call ptr @malloc(i64 4)
  store ptr %p, ptr %original
  call void @f(ptr byval(%S) %original, ptr %original)
  call void @exit(i32 0)
  unreachable
}
