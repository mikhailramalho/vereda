; RUN: -m32 --unwind 6 --termination --prune-const-writes
; RUN: -m64 --unwind 6 --termination --prune-const-writes
; EXPECT: A linear ranking bounds every continuing iteration
; EXPECT: ^VERIFICATION SUCCESSFUL$
; EXPECT-NOT: ^FAILED CHECK: non-termination$
; The same program as termination_lasso_flag_safe.ll before it gained a
; callee write: @gate stays 0 through @slot, so the memory signs of the
; ranking synthesis prove termination without the repeated-state query.
@gate = global i32 0, align 4
@slot = global ptr @gate, align 8
@flag = global i1 true, align 1
define i1 @flip() {
  %old = load i1, ptr @flag, align 1
  %next = xor i1 %old, true
  store i1 %next, ptr @flag, align 1
  ret i1 %old
}
define i32 @main() {
entry:
  br label %loop
loop:
  %old = call i1 @flip()
  %p = load ptr, ptr @slot, align 8
  %n = load i32, ptr %p, align 4
  %sq = mul i32 %n, %n
  store i32 %sq, ptr %p, align 4
  %one = icmp eq i32 %n, 1
  %go = or i1 %one, %old
  br i1 %go, label %loop, label %exit
exit:
  ret i32 0
}
