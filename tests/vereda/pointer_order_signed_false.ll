; EXPECT: ^VERIFICATION FAILED$
; A nonwrapping range can still cross the signed address boundary.
target datalayout = "e-p:64:64-i64:64"
@data = global [16 x i8] zeroinitializer, align 1
declare void @__VERIFIER_assert(i1)
declare void @__VERIFIER_assume(i1)
define i32 @main() {
  %base = ptrtoint ptr @data to i64
  %edge = icmp eq i64 %base, 9223372036854775800
  call void @__VERIFIER_assume(i1 %edge)
  %end = getelementptr i8, ptr @data, i64 16
  %ordered = icmp slt ptr @data, %end
  call void @__VERIFIER_assert(i1 %ordered)
  ret i32 0
}
