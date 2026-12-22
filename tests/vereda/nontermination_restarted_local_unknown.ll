; RUN: -m32 --unwind 8 --termination --prune-const-writes
; RUN: -m64 --unwind 8 --termination --prune-const-writes
; EXPECT: ^(?:VERIFICATION UNKNOWN.*|FAILED CHECK: unwinding)$
; EXPECT-NOT: ^FAILED CHECK: non-termination$
; Each iteration ends and starts %t again, then reads it before writing it:
; the load does not see the 0 stored before the loop, which promotion would
; give it, so the loop shows no repeated state.
define i32 @main() {
entry:
  %t = alloca i32, align 4
  call void @llvm.lifetime.start.p0(ptr %t)
  store i32 0, ptr %t, align 4
  br label %loop
loop:
  %v = load i32, ptr %t, align 4
  call void @llvm.lifetime.end.p0(ptr %t)
  call void @llvm.lifetime.start.p0(ptr %t)
  %done = icmp ne i32 %v, 0
  br i1 %done, label %exit, label %loop
exit:
  ret i32 0
}
declare void @llvm.lifetime.start.p0(ptr)
declare void @llvm.lifetime.end.p0(ptr)
