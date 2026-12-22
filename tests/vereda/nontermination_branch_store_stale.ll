; RUN: -m32 --unwind 8 --termination --prune-const-writes
; RUN: -m64 --unwind 8 --termination --prune-const-writes
; EXPECT: ^(?:VERIFICATION UNKNOWN.*|FAILED CHECK: unwinding)$
; EXPECT-NOT: ^FAILED CHECK: non-termination$
; Each iteration restarts %t and writes it on one branch only before reading
; it, so on the other branch the load reads no value the program wrote:
; promotion would give it the 1 of an earlier iteration, a repeated state.
; The paths join before the load, and the audit must reject it.
declare i32 @__VERIFIER_nondet_int()
define i32 @main() {
entry:
  %t = alloca i32, align 4
  br label %loop
loop:
  call void @llvm.lifetime.start.p0(ptr %t)
  %c = call i32 @__VERIFIER_nondet_int()
  %b = icmp ne i32 %c, 0
  br i1 %b, label %set, label %join
set:
  store i32 1, ptr %t, align 4
  br label %join
join:
  %v = load i32, ptr %t, align 4
  call void @llvm.lifetime.end.p0(ptr %t)
  %done = icmp eq i32 %v, 0
  br i1 %done, label %exit, label %loop
exit:
  ret i32 0
}
declare void @llvm.lifetime.start.p0(ptr)
declare void @llvm.lifetime.end.p0(ptr)
