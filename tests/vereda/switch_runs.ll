; EXPECT: ^VERIFICATION SUCCESSFUL$
; The first run crosses the signed boundary. The second destination also
; receives the default edge. Duplicate edges must agree on their PHI.
target datalayout = "e-p:64:64"
declare i8 @__VERIFIER_nondet_uchar()
declare void @__VERIFIER_error()

define i32 @main() {
entry:
  %x = call i8 @__VERIFIER_nondet_uchar()
  switch i8 %x, label %join [
    i8 -128, label %inside
    i8 0, label %join
    i8 127, label %inside
    i8 -1, label %join
    i8 -127, label %inside
    i8 126, label %inside
  ]

inside:
  br label %join

join:
  %taken = phi i1 [true, %inside], [false, %entry], [false, %entry], [false, %entry]
  %above = icmp uge i8 %x, 126
  %below = icmp ule i8 %x, 129
  %expected = and i1 %above, %below
  %ok = icmp eq i1 %taken, %expected
  switch i1 %ok, label %fail [ i1 true, label %pass ]

fail:
  call void @__VERIFIER_error()
  unreachable

pass:
  ret i32 0
}
