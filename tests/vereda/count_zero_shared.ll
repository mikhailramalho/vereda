; The poison on zero never reaches a selected result. Each doubling uses
; its operand twice, but both edges lead to the same masked consumer.
; RUN: --ub-count-zero-check
; EXPECT: ^VERIFICATION SUCCESSFUL$
declare i32 @llvm.ctlz.i32(i32, i1 immarg)
declare i32 @llvm.cttz.i32(i32, i1 immarg)
declare i32 @__VERIFIER_nondet_int()

define i32 @main() {
  %x = call i32 @__VERIFIER_nondet_int()
  %z = icmp eq i32 %x, 0
  %l = call i32 @llvm.ctlz.i32(i32 %x, i1 true)
  %t = call i32 @llvm.cttz.i32(i32 %x, i1 true)
  %v0 = add i32 %l, %t
  %v1 = add i32 %v0, %v0
  %v2 = add i32 %v1, %v1
  %v3 = add i32 %v2, %v2
  %v4 = add i32 %v3, %v3
  %v5 = add i32 %v4, %v4
  %r = select i1 %z, i32 0, i32 %v5
  ret i32 %r
}
