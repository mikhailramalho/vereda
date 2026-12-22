; RUN: -m32 --unwind 8 --termination --prune-const-writes
; RUN: -m64 --unwind 8 --termination --prune-const-writes
; EXPECT: ^FAILED CHECK: non-termination$
; EXPECT-NOT: ^VERIFICATION SUCCESSFUL$
; A constant aggregate initialises the persistent array in the callee.
; Only the second word changes. The first word need not be compared.
@init = private constant [2 x i32] [i32 7, i32 1], align 4
declare void @llvm.memcpy.p0.p0.i32(ptr, ptr, i32, i1 immarg)
define i32 @run() {
entry:
  %a = alloca [2 x i32], align 4
  call void @llvm.memcpy.p0.p0.i32(ptr align 4 %a, ptr align 4 @init, i32 8, i1 false)
  %p = getelementptr [2 x i32], ptr %a, i32 0, i32 1
  br label %loop
loop:
  %x = load i32, ptr %p, align 4
  %next = xor i32 %x, 2
  store i32 %next, ptr %p, align 4
  %go = icmp ne i32 %next, 0
  br i1 %go, label %loop, label %exit
exit:
  ret i32 0
}
define i32 @main() {
  %r = call i32 @run()
  ret i32 %r
}
