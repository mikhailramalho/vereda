; RUN: --property-file %S/properties/unreach-call.prp
; EXPECT: ^FALSE_REACH$
; A program's own memcmp without debug info is walked, not taken for the
; model, nor folded to a byte subtraction.
@a = global i8 0
@b = global i8 0
declare void @reach_error()
define i32 @memcmp(ptr %a, ptr %b, i64 %n) noinline {
  call void @reach_error()
  ret i32 0
}
define i32 @main() {
  %r = call i32 @memcmp(ptr @a, ptr @b, i64 1)
  ret i32 %r
}
