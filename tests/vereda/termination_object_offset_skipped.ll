; RUN: -m32 --property-file %S/properties/termination.prp --max-k-step 3
; RUN: -m64 --property-file %S/properties/termination.prp --max-k-step 3
; EXPECT: ^(?:UNKNOWN|FALSE_TERMINATION)$
; EXPECT-NOT: ^TRUE$
; With flag zero the cursor advances forever without a memory access.
; Pointer arithmetic has no inbounds promise; only an actual access can
; supply the termination property's in-bounds-access premise.
@bytes = global [4 x i8] zeroinitializer
declare i32 @__VERIFIER_nondet_int()
define i32 @main() {
entry:
  %choice = call i32 @__VERIFIER_nondet_int()
  %flag = icmp ne i32 %choice, 0
  br label %loop
loop:
  %p = phi ptr [ @bytes, %entry ], [ %next, %latch ]
  br i1 %flag, label %read, label %merge
read:
  %value = load i8, ptr %p
  %continue = icmp ne i8 %value, 42
  br label %merge
merge:
  %go = phi i1 [ true, %loop ], [ %continue, %read ]
  br i1 %go, label %latch, label %exit
latch:
  %next = getelementptr i8, ptr %p, i64 1
  br label %loop
exit:
  ret i32 0
}
