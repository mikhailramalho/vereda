; RUN: -m64 --property-file %S/properties/unreach-call.prp --k-induction --max-k-step 1
; EXPECT: Historical observation: call in main
; EXPECT: ^UNKNOWN$
; EXPECT-NOT: ^TRUE$
; Returning a packed pair does not authorize a by-value aggregate argument.
target triple = "x86_64-unknown-linux-gnu"
%record = type { ptr, { i8, ptr } }
declare ptr @malloc(i64)
declare i32 @__VERIFIER_nondet_int()
declare void @reach_error()
define %record @pack(ptr %a, ptr %b, i8 %c) noinline {
  %p = insertvalue %record poison, ptr %a, 0
  %q = insertvalue %record %p, i8 %c, 1, 0
  %r = insertvalue %record %q, ptr %b, 1, 1
  ret %record %r
}
define i8 @code(%record %r) noinline {
  %result = extractvalue %record %r, 1, 0
  ret i8 %result
}
define i32 @main() {
entry:
  %start = alloca ptr
  store ptr %start, ptr %start
  br label %loop
loop:
  %old = phi ptr [ %start, %entry ], [ %new, %next ]
  %i = phi i32 [ 0, %entry ], [ %j, %next ]
  %coin = call i32 @__VERIFIER_nondet_int()
  %end = icmp eq i32 %coin, 0
  br i1 %end, label %done, label %step
step:
  %new = call ptr @malloc(i64 8)
  %null = icmp eq ptr %new, null
  br i1 %null, label %done, label %put
put:
  store ptr %old, ptr %new
  %prev = load ptr, ptr %old
  %masked = and i32 %coin, 7
  %small = trunc i32 %masked to i8
  %pair = call %record @pack(ptr %old, ptr %prev, i8 %small)
  %value = call i8 @code(%record %pair)
  %err = icmp ugt i8 %value, 7
  br i1 %err, label %error, label %next
error:
  call void @reach_error()
  ret i32 1
next:
  %j = add i32 %i, 1
  br label %loop
done:
  ret i32 0
}
