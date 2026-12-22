; RUN: --unwind 4 --termination --prune-const-writes
; EXPECT: ^(?:VERIFICATION UNKNOWN.*|FAILED CHECK: unwinding)$
; EXPECT-NOT: ^FAILED CHECK: non-termination$
; One branch restarts the lifetime after writing. The merge must not
; preserve the written state from the other branch or the old lifetime.
declare void @llvm.lifetime.start.p0(ptr)
declare void @llvm.lifetime.end.p0(ptr)
declare i32 @__VERIFIER_nondet_int()
define i32 @main() {
entry:
  %slot = alloca i32, align 4
  br label %loop
loop:
  call void @llvm.lifetime.start.p0(ptr %slot)
  %choice = call i32 @__VERIFIER_nondet_int()
  %take = icmp ne i32 %choice, 0
  br i1 %take, label %restart, label %write
restart:
  store i32 0, ptr %slot
  call void @llvm.lifetime.end.p0(ptr %slot)
  call void @llvm.lifetime.start.p0(ptr %slot)
  br label %join
write:
  store i32 1, ptr %slot
  br label %join
join:
  %value = load i32, ptr %slot
  call void @llvm.lifetime.end.p0(ptr %slot)
  %again = icmp eq i32 %value, 0
  br i1 %again, label %loop, label %exit
exit:
  ret i32 0
}
