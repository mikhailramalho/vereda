; RUN: --property no-overflow
; EXPECT: ^VERIFICATION FAILED$
; EXPECT: ^FALSE_OVERFLOW$
; Forwarding past a transitive writer would hide the overflow.
@g = global i32 0
declare {i32, i1} @llvm.sadd.with.overflow.i32(i32, i32)
declare void @llvm.ubsantrap(i8 immarg)
declare i32 @__VERIFIER_nondet_int()
define void @mutate() noinline {
  store i32 2147483647, ptr @g
  ret void
}
define void @wrapper() noinline {
  call void @mutate()
  ret void
}
define i32 @main() {
  %x = call i32 @__VERIFIER_nondet_int()
  %y = and i32 %x, 127
  store i32 %y, ptr @g
  call void @wrapper()
  %v = load i32, ptr @g
  %pair = call {i32, i1} @llvm.sadd.with.overflow.i32(i32 %v, i32 %y)
  %bad = extractvalue {i32, i1} %pair, 1
  br i1 %bad, label %trap, label %ok
trap:
  call void @llvm.ubsantrap(i8 0)
  unreachable
ok:
  ret i32 0
}
