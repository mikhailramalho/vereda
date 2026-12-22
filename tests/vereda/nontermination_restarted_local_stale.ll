; RUN: -m32 --unwind 8 --termination --prune-const-writes
; RUN: -m64 --unwind 8 --termination --prune-const-writes
; EXPECT: ^(?:VERIFICATION UNKNOWN.*|FAILED CHECK: unwinding)$
; EXPECT-NOT: ^FAILED CHECK: non-termination$
; Each iteration ends and starts %t again, then reads it before writing it.
; Promotion would give that load the 1 stored before the loop on every
; iteration, a repeated state, but after the restart %t holds no value the
; program wrote, so the audit must reject it rather than report
; non-termination.
define i32 @main() {
entry:
  %t = alloca i32, align 4
  call void @llvm.lifetime.start.p0(ptr %t)
  store i32 1, ptr %t, align 4
  br label %loop
loop:
  %v = load i32, ptr %t, align 4
  call void @llvm.lifetime.end.p0(ptr %t)
  call void @llvm.lifetime.start.p0(ptr %t)
  %done = icmp eq i32 %v, 0
  br i1 %done, label %exit, label %loop
exit:
  ret i32 0
}
declare void @llvm.lifetime.start.p0(ptr)
declare void @llvm.lifetime.end.p0(ptr)
