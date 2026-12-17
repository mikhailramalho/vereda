; RUN: --unwind 2
; EXPECT: ^VERIFICATION SUCCESSFUL$
; A write between a byte load and its store makes the restore essential.
; A different index with the same base also needs the store.
@bytes = global [2 x i8] [i8 5, i8 7]
declare void @__VERIFIER_assert(i1)
define i32 @main() {
  %a = load i8, ptr @bytes
  store i8 9, ptr @bytes
  store i8 %a, ptr @bytes
  %b = load i8, ptr @bytes
  %ok = icmp eq i8 %b, 5
  call void @__VERIFIER_assert(i1 %ok)
  %from = getelementptr i8, ptr @bytes, i32 0
  %to = getelementptr i8, ptr @bytes, i32 1
  %v = load i8, ptr %from
  store i8 %v, ptr %to
  %w = load i8, ptr %to
  %same = icmp eq i8 %w, 5
  call void @__VERIFIER_assert(i1 %same)
  ret i32 0
}
