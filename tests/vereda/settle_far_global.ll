; RUN: --property no-overflow --max-k-step 1
; EXPECT: ^No overflow check is left after IR preparation$
; EXPECT: ^VERIFICATION SUCCESSFUL$
; A reader keeps g in memory. The distance to the last store cannot
; change the proof when none of these calls write g.
@g = global i32 0
@sink = global i32 0
declare {i32, i1} @llvm.sadd.with.overflow.i32(i32, i32)
declare void @llvm.ubsantrap(i8 immarg)
declare i32 @__VERIFIER_nondet_int()
define void @observe() noinline {
  %z = load i32, ptr @g
  store volatile i32 %z, ptr @sink
  ret void
}
define i32 @main() {
entry:
  br label %loop
loop:
  %i = phi i32 [0, %entry], [%next, %ok]
  %x = call i32 @__VERIFIER_nondet_int()
  %y = and i32 %x, 127
  store i32 %y, ptr @g
  call void @observe()
  call void @observe()
  call void @observe()
  call void @observe()
  call void @observe()
  call void @observe()
  call void @observe()
  call void @observe()
  call void @observe()
  call void @observe()
  call void @observe()
  call void @observe()
  call void @observe()
  call void @observe()
  call void @observe()
  call void @observe()
  call void @observe()
  call void @observe()
  call void @observe()
  call void @observe()
  call void @observe()
  call void @observe()
  call void @observe()
  call void @observe()
  call void @observe()
  call void @observe()
  call void @observe()
  call void @observe()
  call void @observe()
  call void @observe()
  call void @observe()
  call void @observe()
  call void @observe()
  %v = load i32, ptr @g
  %pair = call {i32, i1} @llvm.sadd.with.overflow.i32(i32 %v, i32 %y)
  %bad = extractvalue {i32, i1} %pair, 1
  br i1 %bad, label %trap, label %ok
trap:
  call void @llvm.ubsantrap(i8 0)
  unreachable
ok:
  %next = add i32 %i, 1
  %done = icmp eq i32 %next, 1000000
  br i1 %done, label %exit, label %loop
exit:
  ret i32 0
}
