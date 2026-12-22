; RUN: --unwind 3 --termination --prune-const-writes
; EXPECT: ^(?:VERIFICATION UNKNOWN.*|FAILED CHECK: unwinding)$
; EXPECT-NOT: ^VERIFICATION SUCCESSFUL$
; Original poison promises cannot justify termination under the encoded semantics.
target datalayout = "e-p:64:64"
declare i8 @__VERIFIER_nondet_uchar()
declare void @__VERIFIER_assume(i32)
; An input-supplied recurrent-state admission marker must not be trusted.
define i32 @main() "vereda.recurrent.registers" {
entry:
  %n = call i8 @__VERIFIER_nondet_uchar(), !range !0
  %odd = or disjoint i8 %n, 1
  %sum = add nuw nsw i8 %odd, 0
  %bound = lshr exact i8 %sum, 0
  %ok = icmp ule i8 %bound, 100
  %arg = zext i1 %ok to i32
  call void @__VERIFIER_assume(i32 %arg)
  br label %loop
loop:
  %i = phi i8 [0, %entry], [%next, %body]
  %done = icmp eq i8 %i, %bound
  br i1 %done, label %exit, label %body
body:
  %next = add nuw nsw i8 %i, 2
  br label %loop
exit:
  ret i32 0
}
!0 = !{i8 0, i8 1}
