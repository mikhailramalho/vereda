; RUN: --property unreach-call
; EXPECT: ^VERIFICATION UNKNOWN
; A strong alias cannot make a weak target safe to substitute.
@name = alias i32 (), ptr @target
@slot = global ptr @name
define weak i32 @target() {
  ret i32 1
}
define i32 @main() {
  %f = load volatile ptr, ptr @slot
  %v = call i32 %f()
  ret i32 %v
}
