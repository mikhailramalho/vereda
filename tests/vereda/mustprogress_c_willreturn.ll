; A C or C++ function may carry willreturn because of a stated mustprogress
; (a must-progress function without side effects must return), so both
; attributes together are still refused outside Rust.
; RUN: --unwind 1
; EXPECT: carries mustprogress
; EXPECT-NOT: ^VERIFICATION (SUCCESSFUL|FAILED)$
define i32 @one() mustprogress willreturn {
  ret i32 1
}

define i32 @main() {
  %v = call i32 @one()
  %r = sub i32 %v, 1
  ret i32 %r
}
