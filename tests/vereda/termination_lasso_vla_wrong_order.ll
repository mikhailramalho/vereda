; RUN: -m64 --max-k-step 9 --termination --prune-const-writes
; EXPECT: ^(?:VERIFICATION UNKNOWN.*|FAILED CHECK: unwinding)$
; EXPECT-NOT: FAILED CHECK: non-termination
target triple = "x86_64-unknown-linux-gnu"
declare ptr @llvm.stacksave.p0()
declare void @llvm.stackrestore.p0(ptr)
declare i32 @__VERIFIER_nondet_int()
define i32 @main() {
entry:
  %n = call i32 @__VERIFIER_nondet_int()
  %count = zext i32 %n to i64
  %saved = call ptr @llvm.stacksave.p0()
  %a = alloca i32, i64 %count, align 4
  %inner = call ptr @llvm.stacksave.p0()
  call void @llvm.stackrestore.p0(ptr %saved)
  call void @llvm.stackrestore.p0(ptr %inner)
  %cell = getelementptr inbounds i32, ptr %a, i64 0
  store i32 1, ptr %cell, align 4
  br label %loop
loop:
  %v = load i32, ptr %cell, align 4
  %again = icmp eq i32 %v, 1
  br i1 %again, label %loop, label %done
done:
  ret i32 0
}
