; EXPECT: ^VERIFICATION SUCCESSFUL$
define void @contract(ptr nonnull %p) {
  ret void
}
define i32 @main() {
  call void @contract(ptr null)
  ret i32 0
}
