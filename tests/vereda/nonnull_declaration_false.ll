; EXPECT: ^VERIFICATION FAILED$
; EXPECT: null pointer passed as argument
declare void @contract(ptr nonnull)
define i32 @main() {
  call void @contract(ptr null)
  ret i32 0
}
