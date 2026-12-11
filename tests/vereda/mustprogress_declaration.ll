; inferattrs marks a C library declaration willreturn and LLVM then infers
; mustprogress from it. A declaration has no loop to lose, so the module
; loads; the Rust standard library declares strlen, malloc and free so.
; RUN: --unwind 1
; EXPECT: ^VERIFICATION SUCCESSFUL$
; EXPECT-NOT: carries mustprogress
@s = constant [3 x i8] c"ab\00"

declare i64 @strlen(ptr) mustprogress willreturn

define i32 @main() {
  %n = call i64 @strlen(ptr @s)
  %r = trunc i64 %n to i32
  %z = sub i32 %r, 2
  ret i32 %z
}
