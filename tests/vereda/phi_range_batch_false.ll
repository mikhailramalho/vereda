; EXPECT: ^VERIFICATION FAILED$
; The same addition is small on one edge and can be large on the other.
; Reusing its range across edges would prune the failure.
target datalayout = "e-p:64:64"
@sink = global i32 0
declare i32 @__VERIFIER_nondet_int()
declare void @__VERIFIER_error()

define i32 @main() {
  %x = call i32 @__VERIFIER_nondet_int()
  %next = add i32 %x, 1
  %low = icmp ult i32 %x, 10
  br i1 %low, label %a, label %b
a:
  br label %merge
b:
  br label %merge
merge:
  %first = phi i32 [%next, %a], [9, %b]
  %second = phi i32 [9, %a], [%next, %b]
  store volatile i32 %first, ptr @sink
  store volatile i32 %second, ptr @sink
  %bad = icmp ugt i32 %second, 10
  br i1 %bad, label %fail, label %pass
fail:
  call void @__VERIFIER_error()
  unreachable
pass:
  ret i32 0
}
