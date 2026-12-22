; RUN: -m64 --max-k-step 9 --termination --prune-const-writes
; EXPECT: ^(?:VERIFICATION UNKNOWN.*|FAILED CHECK: unwinding)$
; EXPECT-NOT: FAILED CHECK: non-termination
; A source freeze of poison is outside the integer input audit.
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
  %cell = getelementptr inbounds i32, ptr %a, i64 0
  %v = freeze i32 poison
  store i32 %v, ptr %cell, align 4
  br label %loop
loop:
  %read = load i32, ptr %cell, align 4
  %again = icmp eq i32 %read, 0
  br i1 %again, label %loop, label %done
done:
  call void @llvm.stackrestore.p0(ptr %saved)
  ret i32 0
}
