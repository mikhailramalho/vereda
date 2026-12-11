; RUN: --dump-ir-only
; EXPECT: define i32 @main
; EXPECT-NOT: \b(nsw|nuw)\b
; EXPECT-NOT: call void @llvm.assume
; Settling can use proved no-wrap arithmetic internally, but the final IR
; read by SCEV must be free of those flags and ignored llvm.assume calls.
@out = global i32 0
declare { i32, i1 } @llvm.sadd.with.overflow.i32(i32, i32)
declare void @llvm.ubsantrap(i8 immarg)
declare void @llvm.assume(i1)
declare i32 @__VERIFIER_nondet_int()

define void @assumption(i32 %x) noinline {
entry:
  store volatile i32 %x, ptr @out
  %positive = icmp sge i32 %x, 0
  call void @llvm.assume(i1 %positive)
  ret void
}

define i32 @main() {
entry:
  %x = call i32 @__VERIFIER_nondet_int()
  call void @assumption(i32 %x)
  br label %loop
loop:
  %i = phi i32 [ 0, %entry ], [ %next, %continue ]
  %more = icmp slt i32 %i, 100000
  br i1 %more, label %body, label %exit
body:
  store volatile i32 %i, ptr @out
  %pair = call { i32, i1 } @llvm.sadd.with.overflow.i32(i32 %i, i32 1)
  %next = extractvalue { i32, i1 } %pair, 0
  %overflow = extractvalue { i32, i1 } %pair, 1
  br i1 %overflow, label %trap, label %continue
trap:
  call void @llvm.ubsantrap(i8 0)
  unreachable
continue:
  br label %loop
exit:
  ret i32 0
}
