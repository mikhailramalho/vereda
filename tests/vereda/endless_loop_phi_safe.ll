; Both acyclic phi arms denote live objects from this activation.
; RUN: --unwind 3
; EXPECT: ^VERIFICATION SUCCESSFUL$
; EXPECT-NOT: unwinding assertion
@a = global [3 x i32] zeroinitializer
@b = global [4 x i32] zeroinitializer
declare i1 @__VERIFIER_nondet_bool()
define i32 @main() {
entry:
  %local = alloca [3 x i32]
  %which = call i1 @__VERIFIER_nondet_bool()
  br i1 %which, label %left, label %right
left:
  %p = getelementptr inbounds [3 x i32], ptr %local, i64 0, i64 1
  br label %join
right:
  %q = getelementptr inbounds [4 x i32], ptr @b, i64 0, i64 2
  br label %join
join:
  %r = phi ptr [ %p, %left ], [ %q, %right ]
  br label %loop
loop:
  store volatile i32 1, ptr %r
  br label %loop
}
