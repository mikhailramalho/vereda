; Querying a private object's size must not add its base to the address
; space an integer pointer can reach.
; RUN: --dump-smt-only
; EXPECT-NOT: declare-const \|base#
; EXPECT: \(check-sat\)

target datalayout = "e-p:64:64-i64:64-n8:16:32:64-S128"
target triple = "x86_64-pc-linux-gnu"
@bytes = private constant [8 x i8] c"example\00"
declare i64 @__vereda_object_size(ptr)
declare i64 @__VERIFIER_nondet_ulong()
declare void @__VERIFIER_assert(i1)

define i32 @main() {
  %known = call i64 @__vereda_object_size(ptr @bytes)
  %address = call i64 @__VERIFIER_nondet_ulong()
  %p = inttoptr i64 %address to ptr
  %n = call i64 @__vereda_object_size(ptr %p)
  %zero = icmp eq i64 %n, 0
  call void @__VERIFIER_assert(i1 %zero)
  ret i32 0
}
