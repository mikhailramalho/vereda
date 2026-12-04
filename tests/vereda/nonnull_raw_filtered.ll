; RUN: --property=unreach-call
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
