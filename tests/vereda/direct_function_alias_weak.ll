; RUN: --property unreach-call
; EXPECT: ^VERIFICATION UNKNOWN
; A replacement definition could change the implementation.
@replaceable = weak alias i32 (), ptr @target
@slot = global ptr @replaceable
define i32 @target() {
  ret i32 1
}
define i32 @main() {
  %f = load volatile ptr, ptr @slot
  %v = call i32 %f()
  ret i32 %v
}
