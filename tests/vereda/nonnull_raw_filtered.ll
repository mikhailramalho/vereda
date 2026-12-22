; RUN: --runtime-checks=false --sanitizer-checks=false --ub-pointer-check=false --error-call=reach_error --prune-const-writes
; EXPECT: ^VERIFICATION FAILED$
; EXPECT-NOT: null pointer passed as argument
declare void @contract(ptr nonnull)
declare void @__ubsan_handle_nonnull_arg(ptr)
declare void @reach_error()
define i32 @main() {
  call void @__ubsan_handle_nonnull_arg(ptr null)
  call void @contract(ptr null)
  call void @reach_error()
  ret i32 0
}
