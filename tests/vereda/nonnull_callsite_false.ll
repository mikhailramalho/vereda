; EXPECT: ^VERIFICATION FAILED$
; EXPECT: null pointer passed as argument
declare void @contract(ptr)
define i32 @main() {
  call void @contract(ptr nonnull null)
  ret i32 0
}
