; RUN: -m32 --unwind 8 --termination --prune-const-writes
; RUN: -m64 --unwind 8 --termination --prune-const-writes
; EXPECT: ^(?:VERIFICATION UNKNOWN.*|FAILED CHECK: unwinding)$
; EXPECT-NOT: ^FAILED CHECK: non-termination$
; The back edge starts a new lifetime. It cannot inherit the entry store.
define i32 @main() {
entry:
  %a = alloca [2 x i32], align 4
  call void @llvm.lifetime.start.p0(ptr %a)
  store i32 1, ptr %a, align 4
  br label %loop
loop:
  %x = load i32, ptr %a, align 4
  %go = icmp ne i32 %x, 0
  call void @llvm.lifetime.end.p0(ptr %a)
  call void @llvm.lifetime.start.p0(ptr %a)
  br i1 %go, label %loop, label %exit
exit:
  ret i32 0
}
declare void @llvm.lifetime.start.p0(ptr)
declare void @llvm.lifetime.end.p0(ptr)
