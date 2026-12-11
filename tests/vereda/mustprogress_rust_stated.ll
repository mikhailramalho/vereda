; mustprogress without willreturn was not inferred from the body: it is an
; assumption some front end stated, so the module is refused even under a
; Rust symbol name, as is a C or C++ function that carries both attributes
; (mustprogress_c_willreturn.ll).
; RUN: --unwind 1
; EXPECT: carries mustprogress
; EXPECT-NOT: ^VERIFICATION (SUCCESSFUL|FAILED)$
define i32 @_RNvCs1234_7mycrate3one() mustprogress {
  ret i32 1
}

define i32 @main() {
  %v = call i32 @_RNvCs1234_7mycrate3one()
  %r = sub i32 %v, 1
  ret i32 %r
}
