; RUN: --memory-leak-check --no-reachable-memory-leak --unwind 2 --force-malloc-success --multi-property
; EXPECT: ^VERIFICATION FAILED$
; EXPECT: FAILED +\[main\.memory-leak\.1\]
; EXPECT-NOT: memory-leak.2
; A tagged exit visited on successive iterations must find its existing slot.
declare ptr @malloc(i64)
declare void @exit(i32)
declare i1 @__VERIFIER_nondet_bool()
define i32 @main() {
  %p = call ptr @malloc(i64 4)
  br label %loop
loop:
  %done = call i1 @__VERIFIER_nondet_bool()
  br i1 %done, label %leave, label %loop
leave:
  call void @exit(i32 0), !vereda.check.origin !0
  unreachable
}
!0 = distinct !{!"main"}
