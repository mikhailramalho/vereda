; RUN: --unwind 4 --termination --prune-const-writes
; EXPECT: ^(?:VERIFICATION UNKNOWN.*|FAILED CHECK: unwinding)$
; EXPECT-NOT: ^FAILED CHECK: non-termination$
; The first call violates its call-site noundef/range contract.
declare { i8, i1 } @llvm.sadd.with.overflow.i8(i8, i8)
define i32 @main() {
entry:
  br label %loop
loop:
  %x = phi i8 [ 0, %entry ], [ %next, %loop ]
  %pair = call { i8, i1 } @llvm.sadd.with.overflow.i8(i8 noundef range(i8 1, 2) %x, i8 0)
  %next = xor i8 %x, 1
  br label %loop
}
