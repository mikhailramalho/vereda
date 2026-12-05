; EXPECT: ^VERIFICATION SUCCESSFUL$
declare void @user_call()
define i32 @main() {
  call void @user_call()
  ret i32 0
}
!vereda.unsupported.lock = !{!0}
!0 = !{ptr @user_call}
