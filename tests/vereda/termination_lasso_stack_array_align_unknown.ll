; RUN: -m32 --unwind 8 --termination --prune-const-writes
; RUN: -m64 --unwind 8 --termination --prune-const-writes
; EXPECT: ^(?:VERIFICATION UNKNOWN.*|FAILED CHECK: unwinding)$
; EXPECT-NOT: ^FAILED CHECK: non-termination$
; The source guarantees only four-byte alignment. Do not let folding
; the initial copy into a store erase its stronger alignment promise.
@init = private constant [2 x i32] [i32 1, i32 2], align 4
declare void @llvm.memcpy.p0.p0.i32(ptr, ptr, i32, i1 immarg)
define i32 @main() {
entry:
  %a = alloca [2 x i32], align 4
  call void @llvm.memcpy.p0.p0.i32(ptr align 4 %a, ptr align 8 @init, i32 8, i1 false)
  br label %loop
loop:
  %x = load i32, ptr %a, align 4
  %go = icmp ne i32 %x, 0
  br i1 %go, label %loop, label %exit
exit:
  ret i32 0
}
