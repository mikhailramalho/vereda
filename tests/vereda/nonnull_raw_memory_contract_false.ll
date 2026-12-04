; EXPECT: ^VERIFICATION FAILED$
; EXPECT: null pointer passed as argument
declare ptr @memcpy(ptr nonnull, ptr, i64)
define i32 @main() {
  %p = call ptr @memcpy(ptr null, ptr null, i64 0)
  ret i32 0
}
