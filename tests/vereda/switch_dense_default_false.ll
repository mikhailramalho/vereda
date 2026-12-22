; EXPECT: ^VERIFICATION FAILED$
; The default still includes the value immediately after the dense span.
target datalayout = "e-p:32:32"
declare i8 @__VERIFIER_nondet_uchar()
declare void @__VERIFIER_error()

define i32 @main() {
  %x = call i8 @__VERIFIER_nondet_uchar()
  switch i8 %x, label %outside [
    i8 2, label %high
    i8 0, label %low
    i8 3, label %high
    i8 1, label %low
  ]
high:
  ret i32 1
low:
  ret i32 0
outside:
  %bad = icmp eq i8 %x, 4
  br i1 %bad, label %fail, label %pass
fail:
  call void @__VERIFIER_error()
  unreachable
pass:
  ret i32 2
}
