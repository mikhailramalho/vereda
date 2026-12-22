; EXPECT: ^VERIFICATION FAILED$
; Subtracting one produces the largest offset but a smaller address.
target datalayout = "e-p:64:64-i64:64"
@data = global [16 x i8] zeroinitializer
declare void @__VERIFIER_assert(i1)
define i32 @main() {
  %before = getelementptr i8, ptr @data, i64 -1
  %ordered = icmp ult ptr @data, %before
  call void @__VERIFIER_assert(i1 %ordered)
  ret i32 0
}
