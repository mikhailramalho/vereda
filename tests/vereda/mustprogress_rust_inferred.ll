; LLVM infers mustprogress from willreturn on a loop-free function, and the
; optimised Rust standard library carries both on such functions. rustc never
; states mustprogress, so no loop was removed because of it: the module loads.
; RUN: --unwind 1
; EXPECT: ^VERIFICATION SUCCESSFUL$
; EXPECT-NOT: carries mustprogress
define i32 @_RNvCs1234_7mycrate3one() mustprogress willreturn {
  ret i32 1
}

define i32 @main() {
  %v = call i32 @_RNvCs1234_7mycrate3one()
  %r = sub i32 %v, 1
  ret i32 %r
}
