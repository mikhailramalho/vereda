; RUN: --ub-pointer-check=false
; EXPECT: ^VERIFICATION SUCCESSFUL$
; EXPECT-NOT: null pointer passed as argument
declare void @contract(ptr nonnull)
declare void @__ubsan_handle_nonnull_arg(ptr)
define i32 @main() {
  call void @__ubsan_handle_nonnull_arg(ptr null)
  call void @contract(ptr null)
  ret i32 0
}
