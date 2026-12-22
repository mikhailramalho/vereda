; RUN: --unwind 4 --termination --prune-const-writes
; EXPECT: ^FAILED CHECK: non-termination$
; EXPECT-NOT: ^VERIFICATION SUCCESSFUL$
; Arithmetic right shift is total in LLVM IR, including for negative inputs.
define i32 @main() {
entry:
  br label %loop
loop:
  %x = phi i32 [ -2, %entry ], [ %next, %loop ]
  %shift = ashr i32 %x, 1
  %flip = icmp eq i32 %x, -1
  %next = select i1 %flip, i32 -2, i32 %shift
  br label %loop
}
